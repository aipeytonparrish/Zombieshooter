#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInterface.h"
#include "HAL/IConsoleManager.h"
#include "AI/NavigationSystemBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarRaidSunPitch(TEXT("zs.Raid.SunPitch"), 2.5f,
	TEXT("Raid: how high the sun sits above the horizon (degrees). Dusk is 1-5; 8+ reads as afternoon."));
static TAutoConsoleVariable<float> CVarRaidSunYaw(TEXT("zs.Raid.SunYaw"), 58.f,
	TEXT("Raid: the direction the sunlight travels (degrees; 0 = toward north, 90 = toward east). 58 = a sun in the south-west."));
static TAutoConsoleVariable<float> CVarRaidSunLux(TEXT("zs.Raid.SunLux"), 7.f,
	TEXT("Raid: sun brightness (lux, before the air reddens and dims it)."));
static TAutoConsoleVariable<float> CVarRaidSkyLight(TEXT("zs.Raid.SkyLight"), 1.15f,
	TEXT("Raid: how much the sky fills the shadows."));
static TAutoConsoleVariable<float> CVarRaidHaze(TEXT("zs.Raid.Haze"), 0.011f,
	TEXT("Raid: dust haze density (0 = clear air)."));
static TAutoConsoleVariable<int32> CVarRaidClouds(TEXT("zs.Raid.Clouds"), 1,
	TEXT("Raid: 1 = clouds in the sky, 0 = none."));
static TAutoConsoleVariable<float> CVarRaidExposure(TEXT("zs.Raid.Exposure"), -0.5f,
	TEXT("Raid: exposure bias (stops; negative = darker)."));

namespace
{
	float DistToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1.f), 0.f, 1.f);
		return float(FVector2D::Distance(P, A + AB * T));
	}
}

AZSRaidTerrain::AZSRaidTerrain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Ground = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ground"));
	SetRootComponent(Ground);
	Ground->SetMobility(EComponentMobility::Movable);
	Ground->bUseAsyncCooking = false;   // the collision must exist before anyone is placed on it
	Ground->SetCollisionProfileName(TEXT("BlockAll"));
	Ground->SetCanEverAffectNavigation(true);
	Ground->SetCastShadow(true);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Ground);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetLightColor(FLinearColor(1.f, 0.9f, 0.78f));
	// Cascaded shadows only (virtual shadow maps are off in this project).
	Sun->DynamicShadowDistanceMovableLight = 14000.f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 3.2f;
	Sun->bCastCloudShadows = false;

	Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Ground);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Ground);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	// The ground is a procedural mesh, which Lumen's software tracing cannot see: light from below is a fixed sand
	// bounce instead of the sky showing through the floor.
	SkyLight->bLowerHemisphereIsBlack = true;
	SkyLight->LowerHemisphereColor = FLinearColor(0.16f, 0.11f, 0.07f);

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(Ground);
	Haze->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Haze->FogHeightFalloff = 0.045f;
	Haze->StartDistance = 1200.f;
	Haze->FogMaxOpacity = 0.9f;
	Haze->DirectionalInscatteringExponent = 6.f;
	Haze->DirectionalInscatteringStartDistance = 3000.f;
	Haze->DirectionalInscatteringLuminance = FLinearColor(1.0f, 0.52f, 0.22f);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Ground);

	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(Ground);
	Grade->bUnbound = true;
	Grade->Priority = 1.f;
	FPostProcessSettings& PP = Grade->Settings;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.5f;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(0.94f, 0.94f, 0.94f, 1.f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1.05f, 1.05f, 1.05f, 1.f);
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = 0.f;
}

float AZSRaidTerrain::TrackDistance(float X, float Y)
{
	using namespace ZSRaidLayout;
	const FVector2D P(X, Y);
	return FMath::Min(DistToSegment(P, TrackStart, TrackBend), DistToSegment(P, TrackBend, Gate));
}

float AZSRaidTerrain::HeightAt(float X, float Y)
{
	using namespace ZSRaidLayout;
	// Long, low dunes: the compound's pad is at 0, so most of the desert stands a little above it.
	float H = 260.f
		+ 300.f * FMath::Sin(X * 0.000205f + Y * 0.00011f + 1.3f)
		+ 190.f * FMath::Sin(Y * 0.00031f - X * 0.00009f + 0.4f)
		+ 85.f * FMath::Sin(X * 0.00071f + 2.1f) * FMath::Cos(Y * 0.00063f + 0.9f)
		+ 26.f * FMath::Sin(X * 0.0019f + Y * 0.0013f);

	// A ridge across the approach: the team gets out behind it and sees the compound only from its crest.
	const float RX = (X + 13500.f) / 2600.f;
	H += 430.f * FMath::Exp(-RX * RX) * (0.65f + 0.35f * FMath::Sin(Y * 0.0004f + 0.6f));

	// Hills round the edge close the view.
	const float R = float(FVector2D::Distance(FVector2D(X, Y), MapCentre));
	const float M = FMath::Max(0.f, (R - 44000.f) / 22000.f);
	if (M > 0.f)
	{
		const float Ang = FMath::Atan2(Y - MapCentre.Y, X - MapCentre.X);
		H += M * M * 5200.f * (0.72f + 0.28f * FMath::Sin(Ang * 7.f + 0.5f)) * (0.85f + 0.15f * FMath::Sin(R * 0.0006f));
	}

	// The track is worn nearly level (a saddle where it crosses the ridge).
	const float Track = 1.f - FMath::SmoothStep(380.f, 1700.f, TrackDistance(X, Y));
	H = FMath::Lerp(H, H * 0.22f, Track);

	// Level ground where the truck comes back.
	const float LZ = 1.f - FMath::SmoothStep(1600.f, 4200.f, float(FVector2D::Distance(FVector2D(X, Y), Extraction)));
	H = FMath::Lerp(H, 150.f, LZ);

	// The compound's pad: dead flat inside the walls and for 12 m round them.
	const float PadDist = FMath::Max(FMath::Abs(X) - CompoundHalfX, FMath::Abs(Y) - CompoundHalfY);
	const float Pad = 1.f - FMath::SmoothStep(1200.f, 5500.f, PadDist);
	return FMath::Lerp(H, 0.f, Pad);
}

void AZSRaidTerrain::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	using namespace ZSRaidLayout;

	const float Cell = 600.f;
	const int32 N = FMath::RoundToInt32(MapHalfSize * 2.f / Cell) + 1;
	const float X0 = MapCentre.X - MapHalfSize, Y0 = MapCentre.Y - MapHalfSize;

	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	Verts.Reserve(N * N);
	Normals.Reserve(N * N);
	UVs.Reserve(N * N);
	Colors.Reserve(N * N);
	Tangents.Reserve(N * N);
	const FLinearColor TrackTint(0.80f, 0.76f, 0.71f), PadTint(0.90f, 0.87f, 0.83f);
	for (int32 i = 0; i < N; ++i)
	{
		for (int32 j = 0; j < N; ++j)
		{
			const float X = X0 + i * Cell, Y = Y0 + j * Cell;
			Verts.Emplace(X, Y, HeightAt(X, Y));
			const float E = 120.f;
			const float DX = (HeightAt(X + E, Y) - HeightAt(X - E, Y)) / (2.f * E);
			const float DY = (HeightAt(X, Y + E) - HeightAt(X, Y - E)) / (2.f * E);
			Normals.Add(FVector(-DX, -DY, 1.f).GetSafeNormal());
			UVs.Emplace(X / 1000.f, Y / 1000.f);
			Tangents.Emplace(FVector(1.f, 0.f, DX).GetSafeNormal(), false);
			// Vertex colour multiplies the sand: the track is packed and darker, the pad trodden.
			const float TrackA = 1.f - FMath::SmoothStep(250.f, 1000.f, TrackDistance(X, Y));
			const float PadDist = FMath::Max(FMath::Abs(X) - CompoundHalfX, FMath::Abs(Y) - CompoundHalfY);
			const float PadA = 1.f - FMath::SmoothStep(300.f, 2400.f, PadDist);
			FLinearColor C = FMath::Lerp(FLinearColor::White, TrackTint, TrackA * 0.9f);
			C = FMath::Lerp(C, PadTint, PadA);
			Colors.Add(C);
		}
	}
	TArray<int32> Tris;
	UKismetProceduralMeshLibrary::CreateGridMeshTriangles(N, N, false, Tris);   // (this winding faces up)

	Ground->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, true, false);
	UMaterialInterface* Sand = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_RaidSand.M_ZS_RaidSand"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Sand)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid terrain: M_ZS_RaidSand is missing (run Tools/Import/create_raid_assets.py); using the default material."));
	}
	else
	{
		Ground->SetMaterial(0, Sand);
	}
	// The mesh was empty when the component registered: tell the navigation system it has geometry now.
	FNavigationSystem::UpdateComponentData(*Ground);
	UE_LOG(LogZS, Log, TEXT("Raid terrain: %d x %d vertices, %d triangles, pad at 0, drop-off ground %.0f, extraction ground %.0f."),
		N, N, Tris.Num() / 3, HeightAt(DropOff.X, DropOff.Y), HeightAt(Extraction.X, Extraction.Y));

	ApplyLight();
}

void AZSRaidTerrain::ApplyLight()
{
	const float Pitch = FMath::Clamp(CVarRaidSunPitch.GetValueOnGameThread(), 0.5f, 89.f);
	const float Yaw = CVarRaidSunYaw.GetValueOnGameThread();
	const float Lux = FMath::Max(0.f, CVarRaidSunLux.GetValueOnGameThread());
	const float SkyAmt = FMath::Max(0.f, CVarRaidSkyLight.GetValueOnGameThread());
	const float HazeAmt = FMath::Max(0.f, CVarRaidHaze.GetValueOnGameThread());
	const bool bClouds = CVarRaidClouds.GetValueOnGameThread() != 0;
	const float Exposure = CVarRaidExposure.GetValueOnGameThread();
	const float Now[7] = { Pitch, Yaw, Lux, SkyAmt, HazeAmt, bClouds ? 1.f : 0.f, Exposure };
	if (bLightApplied && FMemory::Memcmp(Now, Applied, sizeof(Now)) == 0)
	{
		return;
	}
	bLightApplied = true;
	FMemory::Memcpy(Applied, Now, sizeof(Now));
	Sun->SetWorldRotation(FRotator(-Pitch, Yaw, 0.f));
	Sun->SetIntensity(Lux);
	SkyLight->SetIntensity(SkyAmt);
	Haze->SetFogDensity(HazeAmt);
	Haze->SetVisibility(HazeAmt > 0.f);
	Clouds->SetVisibility(bClouds);
	Grade->Settings.AutoExposureBias = Exposure;
}

void AZSRaidTerrain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyLight();
}
