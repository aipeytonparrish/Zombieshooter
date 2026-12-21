#include "War/ZSWarSmoke.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Raid/ZSRaidTerrain.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarWarSmoke(TEXT("zs.War.Smoke"), 1.f,
	TEXT("1947: how thick the smoke columns over the city are (0 = none; read when the map is built, except the opacity, which is live)."));
static TAutoConsoleVariable<float> CVarWarSmokeLit(TEXT("zs.War.SmokeLit"), 1.f,
	TEXT("1947: how bright the smoke is where the sun catches it (1 = as made). Live."));
static TAutoConsoleVariable<float> CVarWarNightSmokeSize(TEXT("zs.War.NightSmokeSize"), 2.f,   // (compared at 1, 1.7 and 2.5: 2.5 made bright clouds close by)
	TEXT("1947, at night: the smoke puffs this much larger, so they run together into columns (1 = the day size; a review saw separate puffs, popcorn). Live."));
static TAutoConsoleVariable<float> CVarWarWindYaw(TEXT("zs.War.WindYaw"), 235.f,
	TEXT("1947: where the wind blows the smoke (degrees; 0 = toward north). Live."));
static TAutoConsoleVariable<float> CVarWarWindLean(TEXT("zs.War.WindLean"), 0.85f,
	TEXT("1947: how far a smoke column leans over by the time it has spread out, against its height. Live."));

AZSWarSmoke::AZSWarSmoke()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // (after the camera has moved: the cards face where it is now)
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AZSWarSmoke::BeginPlay()
{
	Super::BeginPlay();
	EnsureCards();
}

void AZSWarSmoke::EnsureCards()
{
	if (Cards)
	{
		return;
	}
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_SmokePuff.M_ZS_SmokePuff"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Plane || !Mat)
	{
		UE_LOG(LogZS, Warning, TEXT("War smoke: M_ZS_SmokePuff is missing (run Tools/Import/create_city_materials.py); no smoke."));
		return;
	}
	Cards = NewObject<UInstancedStaticMeshComponent>(this, TEXT("SmokeCards"));
	Cards->SetStaticMesh(Plane);
	PuffMID = UMaterialInstanceDynamic::Create(Mat, this);
	Cards->SetMaterial(0, PuffMID);
	Cards->NumCustomDataFloats = 4;
	Cards->SetMobility(EComponentMobility::Movable);
	Cards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cards->SetCanEverAffectNavigation(false);
	Cards->SetCastShadow(false);
	Cards->bAffectDistanceFieldLighting = false;
	Cards->SetupAttachment(GetRootComponent());
	Cards->RegisterComponent();
	// (The cards are moved by hand every frame, all over the sky: the bounds are the whole city.)
	Cards->SetBoundsScale(1.f);
}

void AZSWarSmoke::AddPlume(const FVector& Base, float Height, float Width, float Darkness, bool bFire, int32 Count)
{
	const float Amount = FMath::Clamp(CVarWarSmoke.GetValueOnGameThread(), 0.f, 3.f);
	if (Amount <= 0.f)
	{
		return;
	}
	EnsureCards();
	if (!Cards)
	{
		return;
	}
	FPlume P;
	P.Base = Base;
	P.Height = Height;
	P.Width = Width;
	P.Darkness = FMath::Clamp(Darkness, 0.f, 1.f);
	P.bFire = bFire;
	// (Slow: a big column takes a minute and more to climb; a small one half that.)
	P.Life = FMath::Clamp(Height / 160.f, 22.f, 95.f) * Rng.FRandRange(0.85f, 1.15f);
	// (Each its own: in the review every column was the same string of puffs leaning the same way.)
	P.LeanK = Rng.FRandRange(0.45f, 1.5f);   // (0.65 to 1.35, and 18 degrees: a review saw the columns as parallel stripes, all at one angle)
	P.WindTurn = FMath::DegreesToRadians(Rng.FRandRange(-30.f, 30.f));
	P.Billow = Rng.FRandRange(0.8f, 1.25f);
	const int32 Index = Plumes.Add(P);
	const int32 N = FMath::Max(4, FMath::RoundToInt32(Count * FMath::Clamp(Amount, 0.3f, 2.f)));
	for (int32 i = 0; i < N; ++i)
	{
		FPuff Puff;
		Puff.Plume = Index;
		Puff.Phase = (i + Rng.FRandRange(-0.35f, 0.35f)) / N;
		Puff.Spin = Rng.FRandRange(0.f, UE_TWO_PI);
		Puff.SpinRate = Rng.FRandRange(-0.05f, 0.05f);
		Puff.Wobble = Rng.FRandRange(0.f, UE_TWO_PI);
		Puff.Light = Rng.FRandRange(-0.12f, 0.12f);
		Puff.Frame = Rng.FRandRange(0.f, 12.f);
		Puff.SizeK = Rng.FRandRange(0.7f, 1.35f);
		Puff.Off = FVector2D(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f)) * 0.35f;
		Puffs.Add(Puff);
		Cards->AddInstance(FTransform(FRotator::ZeroRotator, Base, FVector(0.01f)), true);
	}
}

void AZSWarSmoke::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Cards || Puffs.Num() == 0)
	{
		return;
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam)
	{
		return;
	}
	Clock += DeltaSeconds;
	const FVector CamAt = Cam->GetCameraLocation();
	const FRotator CamRot = Cam->GetCameraRotation();
	const FVector CamRight = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Y);
	const FVector CamUp = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
	const float WindYaw = FMath::DegreesToRadians(CVarWarWindYaw.GetValueOnGameThread());
	const FVector Wind(FMath::Cos(WindYaw), FMath::Sin(WindYaw), 0.f);
	const float Lean = FMath::Clamp(CVarWarWindLean.GetValueOnGameThread(), 0.f, 3.f);
	const float Opacity = FMath::Clamp(CVarWarSmoke.GetValueOnGameThread(), 0.f, 2.f);
	// The sun's side of a column is lighter (the low sun at the street's far end).
	const FVector ToSun = AZSRaidTerrain::ToSunDir.IsNearlyZero() ? FVector(0.f, 0.f, 1.f) : AZSRaidTerrain::ToSunDir;
	// At night there is no sun on the smoke: only the fires under it, so it is darker and warmer (it read as daylight
	// cloud on a night sky). In the rain a little greyer.
	const int32 Weather = AZSRaidTerrain::GetWarWeather();
	const float Lit = FMath::Clamp(CVarWarSmokeLit.GetValueOnGameThread(), 0.f, 4.f) * (Weather == 3 ? 0.28f : (Weather == 1 ? 0.85f : 1.f));
	const float NightSize = FMath::Clamp(CVarWarNightSmokeSize.GetValueOnGameThread(), 0.5f, 4.f);
	if (PuffMID && !FMath::IsNearlyEqual(Lit, AppliedLit))
	{
		AppliedLit = Lit;
		const FLinearColor Tint = Weather == 3 ? FLinearColor(0.5f, 0.38f, 0.3f) : FLinearColor(0.55f, 0.48f, 0.41f);   // (night: 0.62 0.42 0.30 read as peach)
		PuffMID->SetVectorParameterValue(TEXT("Lit"), FLinearColor(Tint.R * Lit, Tint.G * Lit, Tint.B * Lit, 1.f));
		// (The shadowed side too: the puffs are unlit, and the night's exposure lifted their dark colour to a pale
		// cream - a review saw "cream popcorn puffs equally bright at the top".)
		const float Dark = Weather == 3 ? 0.3f : 1.f;
		PuffMID->SetVectorParameterValue(TEXT("Shadow"), FLinearColor(0.05f * Dark, 0.046f * Dark, 0.043f * Dark, 1.f));
	}

	Scratch.SetNum(Puffs.Num(), EAllowShrinking::No);
	for (int32 i = 0; i < Puffs.Num(); ++i)
	{
		FPuff& Puff = Puffs[i];
		const FPlume& P = Plumes[Puff.Plume];
		const float T = FMath::Frac(Puff.Phase + Clock / P.Life);
		// Up fast at first, then slowing as it spreads; leaning over more and more the higher it goes.
		const float Rise = P.Height * FMath::Pow(T, 0.8f);
		// (Its own wind: turned a little off the town's, and sheared - higher up it turns further.)
		const float Turn = P.WindTurn * (0.4f + 0.6f * T);
		const FVector PWind(Wind.X * FMath::Cos(Turn) - Wind.Y * FMath::Sin(Turn), Wind.X * FMath::Sin(Turn) + Wind.Y * FMath::Cos(Turn), 0.f);
		const FVector Drift = PWind * (P.Height * Lean * P.LeanK * FMath::Pow(T, 1.7f));
		const float Sway = P.Width * 0.22f * T * P.Billow;
		const FVector Side(FMath::Sin(Puff.Wobble + T * 5.f) * Sway, FMath::Cos(Puff.Wobble * 1.3f + T * 4.f) * Sway, 0.f);
		const float Spread = P.Width * (0.3f + 1.4f * T) * P.Billow;
		const FVector At = P.Base + FVector(Puff.Off.X * Spread, Puff.Off.Y * Spread, Rise + P.Width * 0.15f) + Drift + Side;
		// (At night larger, so they run together: a review still saw separate same-sized puffs with gaps, "popcorn".)
		const float Size = FMath::Lerp(P.Width * 0.6f, P.Width * 3.6f * P.Billow, FMath::Pow(T, 0.65f)) * Puff.SizeK * (Weather == 3 ? NightSize : 1.f);
		// In fast, out slowly near the top (the pall thins into the haze). At night out sooner, and each a little
		// thinner where they overlap.
		float Alpha = FMath::SmoothStep(0.f, 0.07f, T) * (1.f - FMath::SmoothStep(0.55f, 1.f, T)) * FMath::Lerp(0.55f, 0.85f, P.Darkness) * Opacity;
		if (Weather == 3)
		{
			Alpha = FMath::SmoothStep(0.f, 0.07f, T) * (1.f - FMath::SmoothStep(0.35f, 0.85f, T)) * FMath::Lerp(0.45f, 0.7f, P.Darkness) * Opacity;
		}
		// Dark low down in its own shadow, lighter up where the sun reaches it, lighter on the sun's side.
		const FVector Out = (At - (P.Base + FVector(0.f, 0.f, Rise))).GetSafeNormal2D();
		const float SunSide = 0.5f + 0.5f * FVector::DotProduct(Out, ToSun.GetSafeNormal2D());
		float Light = FMath::Clamp((0.2f + 0.65f * FMath::Pow(T, 0.6f)) * (0.75f + 0.35f * SunSide) * (1.f - 0.6f * P.Darkness) + Puff.Light, 0.f, 1.f);
		float Glow = P.bFire ? 0.9f * (1.f - FMath::SmoothStep(0.f, 0.14f, T)) : 0.f;
		if (Weather == 3)
		{
			// At night nothing lights a column from above: it takes the fires' glow from below and fades up into the
			// dark (a review: pale puffs evenly lit, like cut-outs pasted on the sky).
			// (Two-thirds of that again, 05:45: a review still saw near-white cream cores, the brightest things in the
			// frame, stacked like steam.)
			// (Two-thirds again, 06:05: a review still saw peach puffs, the brightest things in the frame. The fire's
			// orange only on the lowest few.)
			Light = FMath::Clamp((0.18f - 0.15f * FMath::Pow(T, 0.7f)) * (1.f - 0.4f * P.Darkness) + Puff.Light * 0.4f, 0.f, 1.f);
			Glow = P.bFire ? 0.42f * (1.f - FMath::SmoothStep(0.f, 0.12f, T)) : 0.05f * (1.f - FMath::SmoothStep(0.f, 0.12f, T));   // (0.95 to 0.38: whole columns glowed like lit steam)
		}
		const float Frame = FMath::Clamp(Puff.Frame + T * 46.f, 0.f, 63.f);
		// Facing the camera, turning slowly about the line of sight.
		const FVector ToCam = (CamAt - At).GetSafeNormal();
		const float S = Puff.Spin + Puff.SpinRate * Clock;
		const FVector InPlane = CamRight * FMath::Cos(S) + CamUp * FMath::Sin(S);
		const FRotator Rot = FRotationMatrix::MakeFromZX(ToCam, InPlane).Rotator();
		FCard& C = Scratch[i];
		C.Xf = FTransform(Rot, At, FVector(Size / 100.f, Size / 100.f, 1.f));
		C.Data[0] = Alpha;
		C.Data[1] = Light;
		C.Data[2] = Glow;
		C.Data[3] = Frame;
		C.Dist = FVector::DistSquared(CamAt, At);
	}
	// Far to near, so the near ones are drawn over the far ones.
	Scratch.Sort([](const FCard& A, const FCard& B) { return A.Dist > B.Dist; });
	XfScratch.SetNum(Scratch.Num(), EAllowShrinking::No);
	for (int32 i = 0; i < Scratch.Num(); ++i)
	{
		XfScratch[i] = Scratch[i].Xf;
		Cards->SetCustomData(i, TArrayView<const float>(Scratch[i].Data, 4), false);
	}
	Cards->BatchUpdateInstancesTransforms(0, XfScratch, true, true, true);
}
