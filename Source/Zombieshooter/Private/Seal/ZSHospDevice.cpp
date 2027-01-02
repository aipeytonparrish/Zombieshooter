#include "Seal/ZSHospDevice.h"
#include "Algo/RandomShuffle.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarHospTorch(TEXT("zs.Hosp.Torch"), 340.f, TEXT("AMBER WARD: how bright the lamp on his helmet is while he works on the bomb (0 = none)."));

namespace
{
	constexpr int32 WireParts = 14;             // pieces to a wire
	constexpr float CasePanel = 86.f + 21.f;    // (the trolley's top, and the plate inside the case over it)
	constexpr float WireThick = 0.52f;
}

const TCHAR* FZSWirePuzzle::ColourName(int32 C)
{
	static const TCHAR* N[] = { TEXT("RED"), TEXT("BLUE"), TEXT("YELLOW"), TEXT("GREEN"), TEXT("WHITE"), TEXT("BLACK") };
	return N[FMath::Clamp(C, 0, 5)];
}

FLinearColor FZSWirePuzzle::Colour(int32 C)
{
	static const FLinearColor N[] = { FLinearColor(0.52f, 0.012f, 0.010f), FLinearColor(0.010f, 0.075f, 0.50f), FLinearColor(0.75f, 0.42f, 0.010f), FLinearColor(0.012f, 0.24f, 0.040f), FLinearColor(0.72f, 0.70f, 0.64f), FLinearColor(0.008f, 0.008f, 0.009f) };
	return N[FMath::Clamp(C, 0, 5)];
}

FString FZSWirePuzzle::FClue::Text() const
{
	const TCHAR* a = ColourName(A);
	const TCHAR* b = ColourName(B);
	switch (Kind)
	{
	case 0: return FString::Printf(TEXT("%s comes out first."), a);
	case 1: return FString::Printf(TEXT("%s is the last one."), a);
	case 2: return FString::Printf(TEXT("%s before %s."), a, b);
	case 3: return FString::Printf(TEXT("Straight after %s: %s."), a, b);
	case 4: return FString::Printf(TEXT("Not %s first."), a);
	case 5: return FString::Printf(TEXT("Never touch %s."), a);
	case 6: return FString::Printf(TEXT("%s is the second."), a);
	default: return FString::Printf(TEXT("%s and %s are not next to each other."), a, b);
	}
}

bool FZSWirePuzzle::FClue::Fits(const TArray<int32>& Order, int32 Dud) const
{
	const int32 a = Order.IndexOfByKey(A), b = Order.IndexOfByKey(B);
	switch (Kind)
	{
	case 0: return a == 0;
	case 1: return a == Order.Num() - 1;
	case 2: return a >= 0 && b >= 0 && a < b;
	case 3: return a >= 0 && b == a + 1;
	case 4: return a > 0;
	case 5: return Dud == A;
	case 6: return a == 1;
	default: return a >= 0 && b >= 0 && FMath::Abs(a - b) > 1;
	}
}

namespace
{
	/** Every order there is of those colours with one left out. */
	void EachOrder(const TArray<int32>& Colours, TFunctionRef<void(const TArray<int32>&, int32)> Do)
	{
		for (int32 Out : Colours)
		{
			TArray<int32> O;
			for (int32 C : Colours) { if (C != Out) { O.Add(C); } }
			O.Sort();
			for (;;)
			{
				Do(O, Out);
				int32 i = O.Num() - 2;
				while (i >= 0 && O[i] >= O[i + 1]) { --i; }
				if (i < 0) { break; }
				int32 j = O.Num() - 1;
				while (O[j] <= O[i]) { --j; }
				O.Swap(i, j);
				for (int32 a = i + 1, b = O.Num() - 1; a < b; ++a, --b) { O.Swap(a, b); }
			}
		}
	}
	int32 Count(const TArray<int32>& Colours, const TArray<FZSWirePuzzle::FClue>& Clues)
	{
		int32 N = 0;
		EachOrder(Colours, [&](const TArray<int32>& O, int32 Dud) { for (const FZSWirePuzzle::FClue& C : Clues) { if (!C.Fits(O, Dud)) { return; } } ++N; });
		return N;
	}
}

void FZSWirePuzzle::Draw(int32 Num, int32 OnCase, int32 Pages)
{
	Num = FMath::Clamp(Num, 3, 6);
	TArray<int32> All = { 0, 1, 2, 3, 4, 5 };
	Algo::RandomShuffle(All);
	All.SetNum(Num);
	Wires = All;
	Algo::RandomShuffle(All);
	Dud = All.Pop();
	Order = All;
	// Everything true that could be said of it, in any order; take what narrows it down until one is left, then drop what was not needed.
	TArray<FClue> Pool;
	for (int32 A : Wires)
	{
		for (int32 K : { 0, 1, 4, 5, 6 }) { Pool.Add({ K, A, A }); }
		for (int32 B : Wires) { if (A != B) { Pool.Add({ 2, A, B }); Pool.Add({ 3, A, B }); if (A < B) { Pool.Add({ 7, A, B }); } } }
	}
	Pool.RemoveAll([this](const FClue& C) { return !C.Fits(Order, Dud); });
	Algo::RandomShuffle(Pool);
	// (At most one that gives a place away at once: else there is nothing to work out.)
	int32 Plain = 0;
	TArray<FClue> Take;
	int32 Left = Count(Wires, Take);
	for (const FClue& C : Pool)
	{
		if (Left <= 1) { break; }
		const bool bPlain = C.Kind == 0 || C.Kind == 1 || C.Kind == 6;
		if (bPlain && Plain > 0) { continue; }
		Take.Add(C);
		const int32 Now = Count(Wires, Take);
		if (Now < Left) { Left = Now; Plain += bPlain ? 1 : 0; } else { Take.Pop(); }
	}
	for (int32 i = Take.Num() - 1; i >= 0 && Take.Num() > 3; --i) { const FClue C = Take[i]; Take.RemoveAt(i); if (Count(Wires, Take) > 1) { Take.Insert(C, i); } }
	// (Something on every page: when three sentences said it all, the officer's page, the dangerous one to get, had nothing on it.)
	for (const FClue& C : Pool)
	{
		if (Take.Num() >= Pages + 1) { break; }
		const bool bHas = Take.ContainsByPredicate([&C](const FClue& T) { return T.Kind == C.Kind && T.A == C.A && T.B == C.B; });
		if (!bHas && C.Kind != 0 && C.Kind != 1 && C.Kind != 6) { Take.Add(C); }
	}
	// The case carries the most; each page one or two of the rest.
	Notes.Reset();
	OnCase = FMath::Clamp(OnCase, 1, FMath::Max(1, Take.Num() - Pages));
	for (int32 i = 0; i < Take.Num(); ++i) { Notes.Add({ Take[i], i < OnCase || Pages <= 0 ? 0 : 1 + (i - OnCase) % Pages }); }
	FString Say;
	for (int32 C : Order) { Say += FString(ColourName(C)) + TEXT(" "); }
	UE_LOG(LogZS, Log, TEXT("AMBER WARD: %d wires, cut %s, leave %s; %d notes, %d on the case; %d order fits."), Num, *Say, ColourName(Dud), Notes.Num(), OnCase, Left);
	for (const FNote& N : Notes) { UE_LOG(LogZS, Log, TEXT("AMBER WARD:   %d: %s"), N.Where, *N.Clue.Text()); }
}

int32 FZSWirePuzzle::StillPossible(uint32 Found, TArray<int32>* Next) const
{
	int32 N = 0;
	EachOrder(Wires, [&](const TArray<int32>& O, int32 D)
	{
		for (const FNote& C : Notes) { if ((C.Where == 0 || (Found & (1u << C.Where))) && !C.Clue.Fits(O, D)) { return; } }
		++N;
		if (Next && Next->Num() == 0) { *Next = O; }
	});
	return N;
}

AZSHospDevice::AZSHospDevice()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AZSHospDevice::Set(const FZSWirePuzzle& P)
{
	auto Put = [this](const TCHAR* Path, const FVector& At, const FRotator& R, bool bSolid)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(GetRootComponent());
		C->SetRelativeLocationAndRotation(At, R);
		if (bSolid) { C->SetCollisionProfileName(TEXT("BlockAll")); } else { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		C->SetCanEverAffectNavigation(bSolid);
		C->bForceMipStreaming = true;
		C->RegisterComponent();
		return C;
	};
	// (A Meshy piece looks along its own +Y: a quarter turn back to look at him.)
	Put(TEXT("/Game/ZS_Imported/Seal/Props/SM_hp_trolley.SM_hp_trolley"), FVector::ZeroVector, FRotator::ZeroRotator, true);
	Case = Put(TEXT("/Game/ZS_Imported/Seal/Props/SM_hp_device.SM_hp_device"), FVector(0.0, 0.0, 85.0), FRotator(0.f, -90.f, 0.f), false);
	const TCHAR* const Ball = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Wire.M_ZS_Wire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	// (The case came with a dozen wires of its own, in the same colors, under the ones that count: a dark plate over them. Round 10.)
	UStaticMeshComponent* Plate = Put(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(2.0, 0.0, CasePanel + 1.0), FRotator::ZeroRotator, false);
	Plate->SetRelativeScale3D(FVector(0.185f, 0.40f, 0.05f));
	if (Mat) { if (UMaterialInstanceDynamic* M = Plate->CreateDynamicMaterialInstance(0, Mat)) { M->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.17f, 0.175f, 0.16f)); } }   // (grey: on a black one nobody could see the black wire)
	// (In the light of his lamp the bare plate was a grey box: worn paint, a lip round it and a screw in each corner.)
	if (UMaterialInterface* Worn = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS_Imported/Seal/Hosp/MI_hp_Frame.MI_hp_Frame"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Plate->SetMaterial(0, Worn); }
	auto Piece = [&](const TCHAR* Kind, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Hue)
	{
		UStaticMeshComponent* C = Put(Kind, At, FRotator(0.f, Yaw, 0.f), false);
		C->SetRelativeScale3D(Size * 0.01);
		if (Mat) { if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, Mat)) { M->SetVectorParameterValue(TEXT("Colour"), Hue); } }
	};
	const TCHAR* const Box = TEXT("/Engine/BasicShapes/Cube.Cube");
	const double Top = CasePanel + 3.5;
	for (const double Way : { -1.0, 1.0 })
	{
		Piece(Box, FVector(2.0 + Way * 9.0, 0.0, Top), 0.f, FVector(0.6, 40.0, 0.9), FLinearColor(0.05f, 0.05f, 0.05f));
		Piece(Box, FVector(2.0, Way * 19.7, Top), 0.f, FVector(18.5, 0.6, 0.9), FLinearColor(0.05f, 0.05f, 0.05f));
		for (const double Side : { -1.0, 1.0 })
		{
			const FVector At(2.0 + Way * 7.4, Side * 18.1, Top);
			Piece(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), At, 0.f, FVector(1.3, 1.3, 0.5), FLinearColor(0.42f, 0.40f, 0.36f));
			Piece(Box, At + FVector(0.0, 0.0, 0.24), 35.f + 60.f * float(Way + Side * 0.5), FVector(1.1, 0.2, 0.08), FLinearColor(0.02f, 0.02f, 0.02f));
		}
	}
	// (By the back strip: at the front its lower half hung off the edge of the picture, a red ball.)
	Lamp = Put(Ball, FVector(-10.0, 19.5, CasePanel + 2.0), FRotator::ZeroRotator, false);
	Lamp->SetRelativeScale3D(FVector(0.018f));
	if (Mat) { Lamp->CreateDynamicMaterialInstance(0, Mat); }
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(Lamp);
	Glow->SetUsingAbsoluteScale(true);
	Glow->SetAttenuationRadius(160.f);
	Glow->SetCastShadows(false);
	Glow->SetLightColor(FLinearColor(1.f, 0.10f, 0.03f));
	Glow->RegisterComponent();
	// (The lamp on his helmet, lit while he kneels: a black wire on a dark plate in a dark ward could not be made out.)
	Torch = NewObject<UPointLightComponent>(this);
	Torch->SetupAttachment(GetRootComponent());
	Torch->SetUsingAbsoluteScale(true);
	Torch->SetRelativeLocation(FVector(46.0, 8.0, CasePanel + 58.0));
	Torch->SetAttenuationRadius(260.f);
	Torch->SetSourceRadius(3.f);
	Torch->SetCastShadows(true);
	Torch->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Torch->SetIntensity(CVarHospTorch.GetValueOnGameThread());
	Torch->SetVisibility(false);
	Torch->RegisterComponent();
	const int32 N = P.Wires.Num();
	for (int32 i = 0; i < N; ++i)
	{
		FWire W;
		W.Colour = P.Wires[i];
		W.Y = (i - (N - 1) * 0.5f) * 5.7f;
		Wires.Add(W);
		for (int32 k = 0; k < WireParts; ++k)
		{
			UStaticMeshComponent* C = Put(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector::ZeroVector, FRotator::ZeroRotator, false);
			if (Mat) { if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, Mat)) { M->SetVectorParameterValue(TEXT("Colour"), FZSWirePuzzle::Colour(W.Colour)); } }
			Bits.Add(C);
		}
		Shape(i);
	}
}

void AZSHospDevice::Shape(int32 i)
{
	const FWire& W = Wires[i];
	// An arch from the brass strip at the back to the one in front; cut, the two ends spring apart and hang.
	auto At = [&W](float T)
	{
		const float Arch = FMath::Max(0.f, FMath::Sin(T * PI)), End = FMath::Abs(T - 0.5f) * 2.f;
		FVector P(FMath::Lerp(-9.f, 13.f, T), W.Y + 1.1f * FMath::Sin(T * 5.f + W.Y), CasePanel + 0.4f + (8.2f + 1.6f * W.Lift) * FMath::Pow(Arch, 0.75f));
		if (W.Drop > 0.f) { const float Free = W.Drop * (1.f - End); P.Z -= Free * 7.f; P.X += (T < 0.5f ? -1.f : 1.f) * Free * 3.4f; P.Y += Free * (T < 0.5f ? 2.2f : -1.8f);
			// (They lie on the plate. They fell through it, and what stood out of it hung in the air in pieces.)
			if (P.X > -7.25 && P.X < 11.25) { P.Z = FMath::Max<double>(P.Z, CasePanel + 3.5f + WireThick); } }
		return P;
	};
	for (int32 k = 0; k < WireParts; ++k)
	{
		UStaticMeshComponent* C = Bits[i * WireParts + k];
		const FVector A = At(float(k) / WireParts), B = At(float(k + 1) / WireParts);
		C->SetVisibility(!(W.bCut && (k == WireParts / 2 || k == WireParts / 2 - 1)));
		C->SetRelativeLocationAndRotation((A + B) * 0.5, FRotationMatrix::MakeFromZ(B - A).ToQuat());
		const float R = WireThick * (1.f + 0.18f * W.Lift) * 0.02f;
		C->SetRelativeScale3D(FVector(R, R, (B - A).Size() * 0.01 * 1.12));
	}
}

void AZSHospDevice::Cut(int32 i)
{
	if (Wires.IsValidIndex(i)) { Wires[i].bCut = true; }
}

void AZSHospDevice::Jolt() { Shake = 1.f; }

void AZSHospDevice::MakeSafe() { bSafe = true; }

FVector AZSHospDevice::WireAt(int32 i) const
{
	return Wires.IsValidIndex(i) ? GetActorTransform().TransformPosition(FVector(2.0, Wires[i].Y, CasePanel + 12.0)) : GetActorLocation();
}

void AZSHospDevice::Light(bool bOn) { if (Torch) { Torch->SetVisibility(bOn); } }

FTransform AZSHospDevice::GetView() const
{
	const FVector Eye(50.0, 2.0, CasePanel + 41.0), To(-2.0, 2.0, CasePanel + 6.0);
	return FTransform(GetActorRotation().Quaternion() * (To - Eye).Rotation().Quaternion(), GetActorTransform().TransformPosition(Eye));
}

void AZSHospDevice::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 i = 0; i < Wires.Num(); ++i)
	{
		FWire& W = Wires[i];
		const float Drop = W.bCut ? 1.f : 0.f, Lift = i == Pointed && !W.bCut ? 1.f : 0.f;
		if (W.Drop == Drop && W.Lift == Lift) { continue; }
		W.Drop = FMath::FInterpConstantTo(W.Drop, Drop, Dt, 7.f);
		W.Lift = FMath::FInterpConstantTo(W.Lift, Lift, Dt, 9.f);
		Shape(i);
	}
	Shake = FMath::Max(0.f, Shake - Dt * 1.6f);
	BlinkIn -= Dt;
	On = FMath::Max(0.f, On - Dt * 7.f);
	if (!bSafe && BlinkIn <= 0.f)
	{
		BlinkIn = Left < 15.f ? 0.25f : Left < 60.f ? 0.5f : 1.f;
		On = 1.f;
		if (OnBeep) { OnBeep(); }
	}
	const FLinearColor C = bSafe ? FLinearColor(0.05f, 1.f, 0.15f) : FLinearColor(1.f, 0.05f, 0.02f);
	const float V = bSafe ? 0.7f : FMath::Max(On, Shake);
	if (Lamp) { if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Lamp->GetMaterial(0))) { M->SetVectorParameterValue(TEXT("Colour"), C * 0.3f); M->SetScalarParameterValue(TEXT("Glow"), V * 40.f); } }
	if (Glow) { Glow->SetLightColor(C); Glow->SetIntensity(V * (Torch && Torch->IsVisible() ? 900.f : 70.f)); }      // (on his feet beside it: it lit his whole rifle green)
}
