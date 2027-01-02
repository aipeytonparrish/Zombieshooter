#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "War/ZSWarLayout.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealDust.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "AI/NavigationSystemBase.h"
#include "Zombieshooter.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

// 1947's light: a grey European morning, the sun well up in the south-east behind thin cloud.
static TAutoConsoleVariable<float> CVarWarSunPitch(TEXT("zs.War.SunPitch"), 9.f, TEXT("1947: the sun's height (degrees): low, late in the day."));
static TAutoConsoleVariable<float> CVarWarSunYaw(TEXT("zs.War.SunYaw"), 200.f, TEXT("1947: the direction the sunlight travels (degrees; 0 = toward north). 200 = a sun in the north-north-east, at the street's far end over the cathedral: the street is seen against it."));
static TAutoConsoleVariable<float> CVarWarSunLux(TEXT("zs.War.SunLux"), 6.5f, TEXT("1947: the sun's strength (lux, before the smoke and haze dim it)."));
static TAutoConsoleVariable<float> CVarWarSkyLight(TEXT("zs.War.SkyLight"), 1.1f, TEXT("1947: the sky's light (smoke over the city: less than an open sky)."));
static TAutoConsoleVariable<float> CVarWarHaze(TEXT("zs.War.Haze"), 0.04f, TEXT("1947: the smoke haze's density over the city."));
static TAutoConsoleVariable<float> CVarWarExposure(TEXT("zs.War.Exposure"), 0.f, TEXT("1947: the exposure bias."));
static TAutoConsoleVariable<float> CVarWarGroundBright(TEXT("zs.War.GroundBright"), 1.f, TEXT("1947: the ground's brightness."));

static TAutoConsoleVariable<float> CVarWarRainWet(TEXT("zs.War.RainWet"), 1.f,
	TEXT("1947: how wet the street is in the rain - wider standing water and wet glossy stone round it (0 = as dry weather; read when the light is next applied)."));
static TAutoConsoleVariable<float> CVarWarPuddles(TEXT("zs.War.Puddles"), 0.2f,
	TEXT("1947, round 6: how much standing water lies in the streets in dry weather (0.2; 1 = round 5's: small hard-edged puddles all over the cobbles that caught the bright sky and read as scraps of white paper or snow; 0 = only the deepest hollows). The rain's own (zs.War.RainWet) is not changed. Live."));

/** The city ground's WaterLevel: the rain's (zs.War.RainWet) when it rains, zs.War.Puddles' when it does not. */
static float WarWaterLevel(int32 Weather)
{
	const float Rain = Weather == 1 ? FMath::Clamp(CVarWarRainWet.GetValueOnGameThread(), 0.f, 2.f) : 0.f;
	return Rain > 0.f ? 1.12f - 0.24f * Rain : 1.12f + 0.22f * (1.f - FMath::Clamp(CVarWarPuddles.GetValueOnGameThread(), 0.f, 1.f));
}

bool AZSRaidTerrain::bWarTheatre = false;
bool AZSRaidTerrain::bSealTheatre = false;
int32 AZSRaidTerrain::SealHour = 0;
bool AZSRaidTerrain::bPortrait = false;
bool AZSRaidTerrain::bNightVision = false;
static TAutoConsoleVariable<FString> CVarPortraitSun(TEXT("zs.FrontEnd.Sun"), TEXT("11:100:12.5:0.0025:0.7"), TEXT("SEAL front end: the sun over the operator: height, the way its light travels, strength, dust in the air, sky fill."));
static TAutoConsoleVariable<int32> CVarSealHour(TEXT("zs.Seal.Hour"), -1, TEXT("SEAL raid: the hour (-1 = as picked at the briefing, 0 = first light, 1 = the end of the day, 2 = before dawn, 3 = the afternoon wind)."));
static TAutoConsoleVariable<FString> CVarSealDust(TEXT("zs.Seal.Dust"), TEXT("44:28:5:2.2:0.05:0.1:0.3"), TEXT("SEAL raid, the afternoon wind: the sun's height, the way its light travels, its strength through the dust, sky fill, dust in the air, exposure, how far the eye opens indoors."));
static float DustN(int32 I, float D)
{
	TArray<FString> N;
	CVarSealDust.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : D;
}
static TAutoConsoleVariable<float> CVarSealLatePitch(TEXT("zs.Seal.LateSunPitch"), 11.f, TEXT("SEAL raid, the end of the day: the sun's height."));
static TAutoConsoleVariable<float> CVarSealLateYaw(TEXT("zs.Seal.LateSunYaw"), 52.f, TEXT("SEAL raid, the end of the day: the way the sunlight travels."));
static TAutoConsoleVariable<float> CVarSealLateLux(TEXT("zs.Seal.LateSunLux"), 11.f, TEXT("SEAL raid, the end of the day: the sun's strength."));
static TAutoConsoleVariable<float> CVarSealLateWarm(TEXT("zs.Seal.LateSunWarm"), 1.f, TEXT("SEAL raid, the end of the day: the yellow left in the sun."));
static TAutoConsoleVariable<float> CVarSealLateHaze(TEXT("zs.Seal.LateHaze"), 0.006f, TEXT("SEAL raid, the end of the day: the day's dust still in the air."));
static TAutoConsoleVariable<float> CVarSealLateSky(TEXT("zs.Seal.LateSkyLight"), 1.f, TEXT("SEAL raid, the end of the day: how much the sky fills the shade."));

float AZSRaidTerrain::SealGust()
{
	const double T = FPlatformTime::Seconds();
	return FMath::Clamp(0.5f + 0.30f * float(FMath::Sin(T * 0.37)) + 0.20f * float(FMath::Sin(T * 0.91 + 1.3)) + 0.10f * float(FMath::Sin(T * 2.3)), 0.f, 1.f);
}

int32 AZSRaidTerrain::GetSealHour()
{
	if (SealPlace == 3) { return 2; }
	if (SealPlace > 0) { return SealPlace == 4 ? 6 : 3 + SealPlace; }   // (the city, the rooftop and the hospital have their own hour: 4, 5 and 6)
	const int32 V = CVarSealHour.GetValueOnAnyThread();
	return FMath::Clamp(V >= 0 ? V : SealHour, 0, 3);
}

// The city under cloud, and the rooftop at dusk: the sun's height, the way its light travels, strength, the sky's share, haze, exposure push, the
// darkest the eye adapts to (EV100), and the sky's colour over what the air gives it (red, green, blue).
static TAutoConsoleVariable<FString> CVarCityLight(TEXT("zs.City.Light"), TEXT("36:318:4.0:2.15:0.009:0.6:0.5:2.6:2.5:2.4:2.5"), TEXT("PAPER KITE: the light of a cold morning, the sun through thin cloud (see ZSRaidTerrain.cpp)."));
static TAutoConsoleVariable<float> CVarCityContrast(TEXT("zs.City.Contrast"), 1.1f, TEXT("PAPER KITE: the film's contrast."));
static TAutoConsoleVariable<float> CVarCityLocalLow(TEXT("zs.City.LocalLow"), 0.5f, TEXT("PAPER KITE: how dark the dark parts stay (1 = as they are; at 0.75 a man under an awning was a black shape at noon)."));
static TAutoConsoleVariable<FString> CVarRoofLight(TEXT("zs.Roof.Light"), TEXT("3.5:250:7:1.5:0.005:0.5:-1:2.2:2.0:2.1:0.6"), TEXT("LONG DUSK: the light of the last of the day (see ZSRaidTerrain.cpp)."));
static TAutoConsoleVariable<FString> CVarHospLight(TEXT("zs.Hosp.Light"), TEXT("52:140:6:1.6:0.012:0.3:0.5:2.3:2.0:1.6:1.6"), TEXT("The hospital: the light of a desert noon under oil smoke (see ZSRaidTerrain.cpp)."));
static TAutoConsoleVariable<float> CVarSealSkyLeak(TEXT("zs.Seal.SkyLeak"), 0.06f, TEXT("SEAL raid, by day: the share of the sky's light that gets into every corner, so that a wall under an awning is dark and not black (0 = none)."));
static float PlaceN(int32 i)
{
	TArray<FString> N;
	(AZSRaidTerrain::SealPlace == 1 ? CVarCityLight : AZSRaidTerrain::SealPlace == 4 ? CVarHospLight : CVarRoofLight).GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	return N.IsValidIndex(i) ? FCString::Atof(*N[i]) : 1.f;
}

// Before dawn: the moon where the morning's sun will be higher. Height, the way its light travels, strength, the sky's
// share, haze, exposure push, the darkest the eye adapts to (EV100), how bright the sky is drawn.
static TAutoConsoleVariable<FString> CVarSealNight(TEXT("zs.Seal.Night"), TEXT("34:318:1.0:0.7:0.0016:0.2:-1.4:0.7"), TEXT("SEAL raid, before dawn: the moon's height, the way its light travels, its strength, the sky's share, haze, exposure push, the darkest the eye adapts to, the sky's own brightness."));
static TAutoConsoleVariable<FString> CVarSealNvg(TEXT("zs.Seal.Nvg"), TEXT("0.1:-7"), TEXT("SEAL raid: the night vision goggles: exposure push, the darkest they open up to (EV100)."));
static TAutoConsoleVariable<FString> CVarLakeNight(TEXT("zs.Lake.Night"), TEXT("38:60:0.7:0.55:0.006:0.2:-1.6:0.5"), TEXT("STILL WATER: the night by the lake, as zs.Seal.Night."));
static float NightN(int32 i, float D)
{
	TArray<FString> N;
	(AZSRaidTerrain::SealPlace == 3 ? CVarLakeNight : CVarSealNight).GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	return N.IsValidIndex(i) ? FCString::Atof(*N[i]) : D;
}

// The Afghan valley's light: a little after sunrise, the sun over the valley's east end, dust hanging in the air.
static TAutoConsoleVariable<float> CVarSealSunPitch(TEXT("zs.Seal.SunPitch"), 19.f, TEXT("SEAL raid: the sun's height (degrees)."));
static TAutoConsoleVariable<float> CVarSealSunYaw(TEXT("zs.Seal.SunYaw"), 305.f, TEXT("SEAL raid: the way the sunlight travels (degrees; 0 = north, 270 = west)."));
static TAutoConsoleVariable<float> CVarSealSunLux(TEXT("zs.Seal.SunLux"), 11.f, TEXT("SEAL raid: the sun's strength (lux, before the air dims it)."));
static TAutoConsoleVariable<float> CVarSealSkyLight(TEXT("zs.Seal.SkyLight"), 0.9f, TEXT("SEAL raid: how much the sky fills the shade."));
static TAutoConsoleVariable<float> CVarSealHaze(TEXT("zs.Seal.Haze"), 0.0035f, TEXT("SEAL raid: the dust haze."));
static TAutoConsoleVariable<float> CVarSealSkyUp(TEXT("zs.Seal.SkyUp"), 2.f, TEXT("SEAL raid: how bright the sky itself is drawn (1 = as the air gives it: darker than the ground under a low sun, a grey lid)."));
static TAutoConsoleVariable<float> CVarSealGrit(TEXT("zs.Seal.Grit"), 0.35f, TEXT("SEAL raid: the hard, grey film look (zs.Raid.Grit), here less of it: clear mountain air."));
static TAutoConsoleVariable<float> CVarSealWhite(TEXT("zs.Seal.WhiteTemp"), 6000.f, TEXT("SEAL raid: the white the camera is set to (K)."));
static TAutoConsoleVariable<float> CVarSealSat(TEXT("zs.Seal.Saturation"), 0.97f, TEXT("SEAL raid: colour."));
static TAutoConsoleVariable<float> CVarSealExposure(TEXT("zs.Seal.Exposure"), 0.4f, TEXT("SEAL raid: exposure bias (stops)."));
static TAutoConsoleVariable<float> CVarSealClarity(TEXT("zs.Seal.Clarity"), 1.25f, TEXT("SEAL raid: how strongly the small things in the picture stand out from what is round them (1 = as filmed; more is grittier)."));
static TAutoConsoleVariable<float> CVarSealSharpen(TEXT("zs.Seal.Sharpen"), 0.9f, TEXT("SEAL raid: the sharpening of the finished picture (zs.Raid.Sharpen elsewhere)."));
static TAutoConsoleVariable<float> CVarSealGrain(TEXT("zs.Seal.Grain"), 0.16f, TEXT("SEAL raid: the film grain."));
static TAutoConsoleVariable<float> CVarSealContrast(TEXT("zs.Seal.Contrast"), 1.2f, TEXT("SEAL raid: the film's contrast."));
static TAutoConsoleVariable<float> CVarSealLocalHigh(TEXT("zs.Seal.LocalHigh"), 0.35f, TEXT("SEAL raid: how much of its brightness a bright part of the picture keeps (1 = all: a yard seen through a door burns white; 0.6 = the yard is there)."));
static TAutoConsoleVariable<float> CVarHospLocalLow(TEXT("zs.Hosp.LocalLow"), 0.48f, TEXT("AMBER WARD: the same under the smoke (at 1 a house wall in the shade was a black sheet two metres from his face)."));
static TAutoConsoleVariable<float> CVarSealLocalLow(TEXT("zs.Seal.LocalLow"), 1.f, TEXT("SEAL raid: the same for the dark parts (1 = as dark as they are)."));
static TAutoConsoleVariable<float> CVarSealContact(TEXT("zs.Seal.Contact"), 0.03f, TEXT("SEAL raid: the sun's contact shadows, as a share of the screen (small stones, feet and window bars sit on the ground)."));
static TAutoConsoleVariable<float> CVarSealShadeCool(TEXT("zs.Seal.ShadeCool"), 0.3f, TEXT("SEAL raid: how much cooler the shade is than the sunlight (0-1)."));
static TAutoConsoleVariable<float> CVarSealSunWarm(TEXT("zs.Seal.SunWarm"), 0.75f, TEXT("SEAL raid: how much of the low sun's yellow is left in its light (1 = all the air gives it, 0 = made up for)."));
static TAutoConsoleVariable<float> CVarSealIndoorFloor(TEXT("zs.Seal.IndoorFloor"), -1.2f, TEXT("SEAL raid: the darkest the eye adapts to (EV100): rooms stay dimmer than the yard."));
int32 AZSRaidTerrain::WarWeather = 0;

static TAutoConsoleVariable<int32> CVarWarWeather(TEXT("zs.War.Weather"), -1,
	TEXT("1947: the hour and the weather of every mission - -1 = the territory's own (dusk in Alsace, rain on the coast and in the Low Countries, a misty dawn in Paris and the Ardennes, night in Berlin and the east); 0 dusk, 1 rain, 2 dawn, 3 night. Read when the map is built; the light follows it live."));

namespace
{
	// Each weather against the dusk the CVars describe: the sun's height and way (< 0: the CVar's), its strength, the
	// sky's light, the haze, an exposure push, and the colours of the sun and the haze.
	struct FWarWeather
	{
		// MinEV: the darkest the eye adapts to (EV100; below -50 = the CVar's; in 1947 the dusk street sits near +1.5, the moonlit one near -2). Night needs it: left free, the eye
		// opened right up and the moonlit street came out a clear blue day.
		float Pitch, Yaw, LuxMul, SkyMul, HazeMul, ExposureAdd, MinEV;
		FLinearColor Sun, Inscatter, Toward;
		float Shafts;
	};
	const FWarWeather GWarWeathers[4] = {
		// Dusk: as the CVars have it.
		{ -1.f, -1.f, 1.f, 1.f, 1.f, 0.f, -99.f, FLinearColor(1.f, 0.78f, 0.55f), FLinearColor(0.46f, 0.41f, 0.355f), FLinearColor(1.f, 0.6f, 0.32f), 1.f },
		// Rain: the sun high and lost behind cloud, a flat grey light from the whole sky, the haze thick and cold.
		{ 40.f, 150.f, 0.28f, 1.7f, 1.6f, 0.35f, -99.f, FLinearColor(0.86f, 0.9f, 1.f), FLinearColor(0.4f, 0.42f, 0.45f), FLinearColor(0.42f, 0.42f, 0.44f), 0.f },
		// Dawn: the sun just up in the south-east, behind you looking up the street (the dusk sun is ahead, in the north),
		// pink-gold, a white mist lying in the streets.
		{ 5.f, 330.f, 0.85f, 1.f, 1.6f, 0.45f, -99.f, FLinearColor(1.f, 0.68f, 0.52f), FLinearColor(0.5f, 0.46f, 0.49f), FLinearColor(1.f, 0.56f, 0.44f), 0.8f },
		// Night: a cold moon high in the south-west, the fires and the guns the brightest things in the city.
		// (The haze glows on its own - 0.08 lit the night street three times over the moon, and the eye adapted to it.)
		// (The haze warm, the fires' glow in the smoke low over the roofs, as bright as the cold blue it was; the moon a
		// little stronger: the street at your feet was lost in black.)
		{ 32.f, 40.f, 0.1f, 0.24f, 1.15f, 0.3f, -1.f, FLinearColor(0.56f, 0.66f, 1.f), FLinearColor(0.05f, 0.027f, 0.012f), FLinearColor(0.06f, 0.075f, 0.12f), 0.f },
	};
}

int32 AZSRaidTerrain::GetWarWeather()
{
	const int32 Force = CVarWarWeather.GetValueOnGameThread();
	return FMath::Clamp(Force >= 0 ? Force : WarWeather, 0, 3);
}

static TAutoConsoleVariable<float> CVarRaidGrit(TEXT("zs.Raid.Grit"), 1.f,
	TEXT("Raid: the grade's grit - film grain, contrast, a little less colour, warm highlights over cool shadows, sharper detail (0 = the plain grade it had, 1 = the default, 1.5 = heavy)."));
static TAutoConsoleVariable<float> CVarRaidGroundVariety(TEXT("zs.Raid.GroundVariety"), 1.f,
	TEXT("SEAL mission: how much the desert floor varies - grey gravel flats, pale crests, dark hollows (0 = one sand everywhere). Read when the mission loads."));
static TAutoConsoleVariable<float> CVarRaidMotionBlur(TEXT("zs.Raid.MotionBlur"), 0.3f,
	TEXT("Raid: motion blur (the engine's default is 0.5, which smeared every turn). Read when the grade is next applied."));
static TAutoConsoleVariable<float> CVarRaidWhiteTemp(TEXT("zs.Raid.WhiteTemp"), 5200.f,
	TEXT("Raid: the camera's white balance in kelvin (6500 = the engine's daylight, which left the low sun's desert maroon and the dunes pink; lower cools the whole picture)."));
static TAutoConsoleVariable<float> CVarRaidLensBoost(TEXT("zs.Raid.LensBoost"), 1.5f,
	TEXT("Raid: how much the anamorphic lens boosts the very brightest pixels before it spreads them (the engine's Boost Mult, 15 by default). At 15 a close muzzle flash was a white blob with a streak across half the screen; at 1.5 it is a thin streak."));
static TAutoConsoleVariable<float> CVarRaidAnamorphic(TEXT("zs.Raid.Anamorphic"), 1.f,
	TEXT("Raid: an anamorphic lens - bright lights (the sun, muzzle flashes, headlights, fire) throw a long thin horizontal streak, and lens flares. 0 = the standard bloom."));
static TAutoConsoleVariable<float> CVarRaidSharpen(TEXT("zs.Raid.Sharpen"), 0.65f,
	TEXT("Raid: the tonemapper's sharpening (r.Tonemapper.Sharpen) while the mission runs: crisper texture detail at a distance (the project's default is 0.4)."));
static TAutoConsoleVariable<float> CVarRaidSunShafts(TEXT("zs.Raid.SunShafts"), 1.f,
	TEXT("1947: rays of the low sun through the smoke and haze (screen-space light shafts: the haze shaded behind the ruins, the glare drawn out along the rays); 0 = none, 2 = twice as strong. Read when the map is built."));
static TAutoConsoleVariable<float> CVarRaidSunPitch(TEXT("zs.Raid.SunPitch"), 2.5f,
	TEXT("Raid: how high the sun sits above the horizon (degrees). Dusk is 1-5; 8+ reads as afternoon."));
static TAutoConsoleVariable<float> CVarRaidSunYaw(TEXT("zs.Raid.SunYaw"), 58.f,
	TEXT("Raid: the direction the sunlight travels (degrees; 0 = toward north, 90 = toward east). 58 = a sun in the south-west."));
static TAutoConsoleVariable<float> CVarRaidSunLux(TEXT("zs.Raid.SunLux"), 7.f,
	TEXT("Raid: sun brightness (lux, before the air reddens and dims it)."));
static TAutoConsoleVariable<float> CVarRaidSkyLight(TEXT("zs.Raid.SkyLight"), 1.7f,   // (1.15 left the open desert near black in the dunes' shade)
	TEXT("Raid: how much the sky fills the shadows."));
static TAutoConsoleVariable<float> CVarRaidHaze(TEXT("zs.Raid.Haze"), 0.011f,
	TEXT("Raid: dust haze density (0 = clear air)."));
static TAutoConsoleVariable<int32> CVarRaidVolumetricFog(TEXT("zs.Raid.VolumetricFog"), 1,
	TEXT("Raid: 1 = the haze is volumetric near the camera: the low sun throws shafts through it past the walls, and the compound's lamps glow in it. 0 = the flat haze. Read when the mission loads."));
static TAutoConsoleVariable<float> CVarRaidFogScatter(TEXT("zs.Raid.FogScatter"), 0.4f,
	TEXT("Raid: how strongly the volumetric haze throws light forward (0 = evenly every way, 0.9 = a bright glow only looking toward the light)."));
static TAutoConsoleVariable<float> CVarRaidFogThickness(TEXT("zs.Raid.FogThickness"), 0.5f,
	TEXT("Raid: how thick the volumetric haze is near you, against the distant haze (1 = the same; 0.5 = the default: a room is not filled with it)."));
static TAutoConsoleVariable<int32> CVarRaidClouds(TEXT("zs.Raid.Clouds"), 1,
	TEXT("Raid: 1 = clouds in the sky, 0 = none."));
static TAutoConsoleVariable<float> CVarRaidIndoorFloor(TEXT("zs.Raid.IndoorFloor"), -7.f,
	TEXT("SEAL mission: the lowest exposure (EV100) the camera adapts down to - indoors it stops opening up there, so rooms stay dimmer than the yard (-10 = no limit). The dusk yard sits near -4 to -2, the lamp-lit rooms near -6: -2 or above darkens the yard too. Live."));
static TAutoConsoleVariable<float> CVarRaidGroundBright(TEXT("zs.Raid.GroundBright"), 1.7f,   // (with zs.Raid.Exposure 0.2: the ground at the feet 41 -> 77 of 255, the sky about the same)
	TEXT("Raid: the desert ground's brightness (its sand tint, also shifted from red-brown toward khaki as it rises; 1 = the material as made). Live."));
static TAutoConsoleVariable<float> CVarRaidGroundKhaki(TEXT("zs.Raid.GroundKhaki"), 1.f,
	TEXT("Raid: how far the desert ground's colour is pulled from red-umber toward khaki (0 = the sand as made, 1 = most). A review: the open desert read as Mars at 81,55,45. Live."));
static TAutoConsoleVariable<float> CVarRaidExposure(TEXT("zs.Raid.Exposure"), 0.2f,   // (-0.5 until the night's last review: with the darker ground the open desert read near black)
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
	PrimaryActorTick.TickInterval = 0.f;   // (every frame for the sun glare's easing; the rest is throttled to 4 a second)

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
	// (Round 6: 0.5 each let a low sun behind a man draw his jacket's own folds on his back as torn black patches.)
	Sun->ShadowBias = 3.5f;
	Sun->ShadowSlopeBias = 1.f;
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
	if (CVarRaidVolumetricFog.GetValueOnGameThread() != 0)
	{
		Haze->bEnableVolumetricFog = true;
		Haze->VolumetricFogScatteringDistribution = FMath::Clamp(CVarRaidFogScatter.GetValueOnGameThread(), 0.f, 0.9f);
		Haze->VolumetricFogAlbedo = FColor(255, 238, 214);   // (warm dust, not white water)
		Haze->VolumetricFogStartDistance = 0.f;
		Haze->VolumetricFogDistance = 9000.f;
		Haze->VolumetricFogStaticLightingScatteringIntensity = 1.f;
		Haze->VolumetricFogExtinctionScale = FMath::Max(0.f, CVarRaidFogThickness.GetValueOnGameThread());
	}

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
	// (Bursts of fire close by pumped the exposure: the eye adapts to a bright moment at half the engine's speed, so a
	// flash no longer darkens the whole scene for a second after it.)
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.AutoExposureSpeedUp = 3.f;   // (1.5: out of the dark house into the low sun, LEDGER sat on a white frame for seconds)
	// (And from the bright roof into the Broker's room, five stops down, at the engine's one stop a second the kill and
	// the ledger played out over a black screen: the eye opens to the dark more than twice as fast.)
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedDown = 2.5f;
}

float AZSRaidTerrain::TrackDistance(float X, float Y)
{
	using namespace ZSRaidLayout;
	const FVector2D P(X, Y);
	return FMath::Min(DistToSegment(P, TrackStart, TrackBend), DistToSegment(P, TrackBend, Gate));
}

static TAutoConsoleVariable<int32> CVarRaidHDMaterials(TEXT("zs.Raid.HDMaterials"), 1,
	TEXT("Raid: the ground and the mud walls in their 4K versions (FC_CS_Nature's sand, rock and grain) when they have been made. 0 = the first, plainer ones. Read when the mission loads."));

static TAutoConsoleVariable<int32> CVarWarGroundHD(TEXT("zs.War.GroundHD"), 1,
	TEXT("1947: the city ground's sharper material (M_ZS_CityGroundHD, Tools/Import/create_city_ground_hd.py): the mud keeps its fine tile at every distance instead of fading into a magnified blur from 20 m, two soil layers against the repetition, broad light and dark patches, a detail layer at your feet. 0 = the first one (M_ZS_CityGround). Read when the mission loads."));
static TAutoConsoleVariable<float> CVarWarGroundMacro(TEXT("zs.War.GroundMacro"), 0.3f,
	TEXT("1947 (zs.War.GroundHD 1): how much the ground's broad patches vary in brightness (0 = one tone; 0.3 = darker by up to 30 %, lighter by up to 12 %). Live."));
static TAutoConsoleVariable<float> CVarWarGroundDetail(TEXT("zs.War.GroundDetail"), 0.6f,
	TEXT("1947 (zs.War.GroundHD 1): the fine soil detail at your feet (its bumps and crevices, gone by 18 m; 0 = none). Live."));
static TAutoConsoleVariable<float> CVarWarGroundLayerTone(TEXT("zs.War.GroundLayerTone"), 0.9f,
	TEXT("1947 (zs.War.GroundHD 1): the second mud layer's shade (the same soil turned a quarter, patches some metres across) against the first (0.9 = a little darker: damper patches; 1 = the same). Live."));

UMaterialInterface* AZSRaidTerrain::LoadSurface(bool bWalls)
{
	if (bWarTheatre && !bWalls && CVarWarGroundHD.GetValueOnGameThread() != 0)
	{
		if (UMaterialInterface* WarHD = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS_Imported/Materials/M_ZS_CityGroundHD.M_ZS_CityGroundHD"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return WarHD;
		}
	}
	if (bWarTheatre && !bWalls)
	{
		// (Tools/Import/create_city_materials.py: the wet city ground - mud, cobbles, brick dust, standing water.)
		if (UMaterialInterface* War = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_CityGround.M_ZS_CityGround"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return War;
		}
	}
	if (CVarRaidHDMaterials.GetValueOnGameThread() != 0)
	{
		if (UMaterialInterface* HD = LoadObject<UMaterialInterface>(nullptr, bWalls ? TEXT("/Game/ZS/Materials/M_ZS_RaidMudHD.M_ZS_RaidMudHD") : TEXT("/Game/ZS/Materials/M_ZS_RaidSandHD.M_ZS_RaidSandHD"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return HD;
		}
	}
	return LoadObject<UMaterialInterface>(nullptr, bWalls ? TEXT("/Game/ZS/Materials/M_ZS_RaidMud.M_ZS_RaidMud") : TEXT("/Game/ZS/Materials/M_ZS_RaidSand.M_ZS_RaidSand"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

float AZSRaidTerrain::WarHeightAt(float X, float Y)
{
	using namespace ZSWarLayout;
	// The city stands on level ground; a faint unevenness in the mud (none on the paving), and the shell holes.
	const float Paved = Cobbles(X, Y);
	float H = (1.f - Paved) * (6.f * FMath::Sin(X * 0.0031f + 0.4f) * FMath::Sin(Y * 0.0027f + 1.3f) + 4.f * FMath::Sin(X * 0.011f + Y * 0.009f));
	for (const FCrater& C : Craters())
	{
		const float D = FVector2D::Distance(FVector2D(X, Y), FVector2D(C.X, C.Y)) / C.Radius;
		if (D < 1.6f)
		{
			// A bowl, and a rim of thrown-up earth just outside it.
			H -= C.Depth * FMath::Square(FMath::Max(0.f, 1.f - D * D));
			H += C.Depth * 0.22f * FMath::Exp(-FMath::Square((D - 1.05f) / 0.22f));
		}
	}
	// Past the town: heaped rubble and broken ground, rising slowly to close the view.
	const float OutX = FMath::Max(0.f, FMath::Abs(X) - CityHalfX), OutY = FMath::Max(0.f, FMath::Abs(Y) - CityHalfY);
	const float Out = FMath::Sqrt(OutX * OutX + OutY * OutY);
	if (Out > 0.f)
	{
		// (Irregular heaps of brick a metre or two high, never the regular ripple of dunes; a slow rise of a few metres
		// to the map's edge, which the ruins and the smoke hide.)
		const float Lumps = 110.f * FMath::PerlinNoise2D(FVector2D(X / 2300.f + 7.3f, Y / 2300.f - 2.9f))
			+ 50.f * FMath::PerlinNoise2D(FVector2D(X / 760.f - 1.7f, Y / 760.f + 4.4f));
		H += FMath::SmoothStep(0.f, 2500.f, Out) * (70.f + Lumps) + FMath::Min(Out / 18000.f, 1.f) * 380.f;
	}
	return H;
}

float AZSRaidTerrain::HeightAt(float X, float Y)
{
	if (bSealTheatre)
	{
		return AZSSealMap::HeightAt(X, Y);
	}
	if (bWarTheatre)
	{
		return WarHeightAt(X, Y);
	}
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
	H = FMath::Lerp(H, 0.f, Pad);

	// The village: a level yard for its houses.
	const float HamletDist = float(FVector2D::Distance(FVector2D(X, Y), Hamlet));
	return FMath::Lerp(H, HamletZ, 1.f - FMath::SmoothStep(1900.f, 4200.f, HamletDist));
}

void AZSRaidTerrain::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	if (bSealTheatre)
	{
		SetUpSealLight();
		ApplyLight();
		return;   // (the ground is AZSSealMap's)
	}
	using namespace ZSRaidLayout;

	const bool bWar = bWarTheatre;
	const float Cell = bWar ? 360.f : 600.f;   // (1947's city: finer, for the shell holes and the masks)
	const float Half = bWar ? ZSWarLayout::MapHalfSize : MapHalfSize;
	const int32 N = FMath::RoundToInt32(Half * 2.f / Cell) + 1;
	const float X0 = bWar ? -Half : MapCentre.X - MapHalfSize, Y0 = bWar ? -Half : MapCentre.Y - MapHalfSize;
	if (bWar)
	{
		// A burning city late in the day: a low amber sun through smoke at the street's far end, brown-grey haze
		// thick with it, the wet street's cool bounce from below.
		// (Other hours and weathers by the territory: GWarWeathers.)
		const FWarWeather& W = GWarWeathers[GetWarWeather()];
		Sun->SetLightColor(W.Sun);
		Haze->DirectionalInscatteringLuminance = W.Toward;
		Haze->DirectionalInscatteringExponent = 5.f;
		Haze->DirectionalInscatteringStartDistance = 1500.f;
		Haze->VolumetricFogAlbedo = FColor(214, 204, 192);
		Haze->FogInscatteringLuminance = W.Inscatter;   // (dusk's smoke-brown: 0.42,0.4,0.38 left the views away from the sun a cold blue-grey against the gold toward it)
		Haze->FogHeightFalloff = 0.02f;
		Haze->StartDistance = 600.f;
		SkyLight->LowerHemisphereColor = FLinearColor(0.05f, 0.05f, 0.05f);
		// Sun shafts: the low sun breaking past the smoke columns, the gate and the ruins in rays through the haze -
		// the haze dimmed where they shade it, the glare round the sun blurred out along the rays. Screen-space (no
		// shadow maps): cheap, and only when the sun is in the picture.
		const float Shafts = FMath::Clamp(CVarRaidSunShafts.GetValueOnGameThread(), 0.f, 3.f) * W.Shafts;
		if (Shafts > 0.f)
		{
			Sun->bEnableLightShaftOcclusion = true;
			Sun->OcclusionMaskDarkness = FMath::Lerp(1.f, 0.55f, FMath::Min(Shafts, 1.f));   // (0.7: the ruins cut no beams a review could see)
			Sun->OcclusionDepthRange = 80000.f;
			Sun->bEnableLightShaftBloom = true;
			Sun->BloomScale = 0.1f * Shafts;
			Sun->BloomThreshold = 1.5f;
			Sun->BloomMaxBrightness = 5.f;
			Sun->BloomTint = FColor(255, 180, 120);   // (200,150 read yellow-green over the grade)
			Sun->MarkRenderStateDirty();
		}
	}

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
			if (bWar)
			{
				// 1947's masks for M_ZS_CityGround: R the cobbles, G brick dust and rubble, B where water stands.
				Colors.Add(FLinearColor(ZSWarLayout::Cobbles(X, Y), ZSWarLayout::Rubble(X, Y), ZSWarLayout::Wet(X, Y), 1.f));
				continue;
			}
			// Vertex colour multiplies the sand: the track is packed and darker, the pad trodden.
			const float TrackA = 1.f - FMath::SmoothStep(250.f, 1000.f, TrackDistance(X, Y));
			const float PadDist = FMath::Max(FMath::Abs(X) - CompoundHalfX, FMath::Abs(Y) - CompoundHalfY);
			const float PadA = 1.f - FMath::SmoothStep(300.f, 2400.f, PadDist);
			FLinearColor C = FMath::Lerp(FLinearColor::White, TrackTint, TrackA * 0.9f);
			C = FMath::Lerp(C, PadTint, PadA);
			// Broad variation (a review: one sand from the feet to the hills read computer-made): greyer gravel flats in
			// wide patches, paler wind-scoured crests, darker settled dust in the hollows, a faint mottle over it all.
			if (CVarRaidGroundVariety.GetValueOnGameThread() > 0.f)
			{
				const float Amount = CVarRaidGroundVariety.GetValueOnGameThread() * (1.f - 0.6f * PadA);
				const float Patches = FMath::PerlinNoise2D(FVector2D(X / 11000.f + 3.1f, Y / 11000.f - 7.4f)) + 0.35f * FMath::PerlinNoise2D(FVector2D(X / 3200.f + 0.7f, Y / 3200.f + 5.2f));
				const float Gravel = FMath::SmoothStep(0.12f, 0.55f, Patches);
				// (Only darkening: the mesh stores colour in 8 bits, so anything over 1 - a paler crest - was clipped away.
				// The crests are the sand as it is; the hollows and the gravel go darker.)
				const float R = 2500.f;
				const float Hollow = FMath::Clamp((HeightAt(X + R, Y) + HeightAt(X - R, Y) + HeightAt(X, Y + R) + HeightAt(X, Y - R) - 4.f * HeightAt(X, Y)) / 400.f, 0.f, 1.f);
				FLinearColor M = FMath::Lerp(FLinearColor::White, FLinearColor(0.8f, 0.78f, 0.75f), Gravel * 0.8f);
				const float Light = (1.f - 0.1f * Hollow) * (1.f - 0.05f * (0.5f + 0.5f * FMath::PerlinNoise2D(FVector2D(X / 1700.f + 11.f, Y / 1700.f - 2.f))));
				M = FLinearColor(M.R * Light, M.G * Light, M.B * Light, 1.f);
				M = FMath::Lerp(FLinearColor::White, M, FMath::Clamp(Amount, 0.f, 2.f));
				C = FLinearColor(C.R * M.R, C.G * M.G, C.B * M.B, 1.f);
			}
			Colors.Add(C);
		}
	}
	TArray<int32> Tris;
	UKismetProceduralMeshLibrary::CreateGridMeshTriangles(N, N, false, Tris);   // (this winding faces up)

	Ground->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, true, false);
	UMaterialInterface* Sand = LoadSurface(false);
	if (!Sand)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid terrain: M_ZS_RaidSand is missing (run Tools/Import/create_raid_assets.py); using the default material."));
	}
	else
	{
		GroundMID = UMaterialInstanceDynamic::Create(Sand, this);
		bLightApplied = false;   // (so the next ApplyLight tints the new instance, whatever it saw before)
		Ground->SetMaterial(0, GroundMID ? static_cast<UMaterialInterface*>(GroundMID) : Sand);
	}
	// The mesh was empty when the component registered: tell the navigation system it has geometry now.
	FNavigationSystem::UpdateComponentData(*Ground);
	UE_LOG(LogZS, Log, TEXT("Raid terrain (%s): %d x %d vertices, %d triangles, drop-off ground %.0f, extraction ground %.0f."), bWar ? TEXT("1947 city") : TEXT("desert"),
		N, N, Tris.Num() / 3, bWar ? HeightAt(ZSWarLayout::DropZone.X, ZSWarLayout::DropZone.Y) : HeightAt(DropOff.X, DropOff.Y),
		bWar ? HeightAt(ZSWarLayout::LandingZone.X, ZSWarLayout::LandingZone.Y) : HeightAt(Extraction.X, Extraction.Y));

	ApplyLight();
}

void AZSRaidTerrain::SetUpSealLight()
{
	Sun->SetLightColor(FLinearColor(1.f, 0.86f, 0.70f));
	Sun->SetIntensity(CVarSealSunLux.GetValueOnGameThread());
	Sun->DynamicShadowDistanceMovableLight = 22000.f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 3.4f;
	Sun->FarShadowCascadeCount = 2;        // (the ranges' own shadows across the valley)
	Sun->FarShadowDistance = 260000.f;
	Sun->LightSourceAngle = 0.6f;
	Sun->bCastCloudShadows = false;
	Sun->bEnableLightShaftBloom = true;
	Sun->BloomScale = 0.06f;
	Sun->BloomThreshold = 1.5f;
	Sun->BloomMaxBrightness = 4.f;
	Sun->BloomTint = FColor(255, 205, 150);
	Sun->MarkRenderStateDirty();
	Haze->FogHeightFalloff = 0.012f;
	Haze->SetRelativeLocation(FVector(0.f, 0.f, -800.f));
	Haze->StartDistance = 1500.f;
	Haze->FogMaxOpacity = 0.92f;
	Haze->FogInscatteringLuminance = FLinearColor(0.42f, 0.44f, 0.47f);
	Haze->DirectionalInscatteringExponent = 7.f;
	Haze->DirectionalInscatteringStartDistance = 4000.f;
	Haze->DirectionalInscatteringLuminance = FLinearColor(0.95f, 0.62f, 0.34f);
	Haze->VolumetricFogAlbedo = FColor(255, 240, 220);
	Haze->MarkRenderStateDirty();
	SkyLight->LowerHemisphereColor = FLinearColor(0.10f, 0.08f, 0.055f);
}

FVector AZSRaidTerrain::ToSunDir = FVector::ZeroVector;

void AZSRaidTerrain::ApplyLight()
{
	const bool bWar = bWarTheatre;
	float Pitch = FMath::Clamp(bWar ? CVarWarSunPitch.GetValueOnGameThread() : CVarRaidSunPitch.GetValueOnGameThread(), 0.5f, 89.f);
	float Yaw = bWar ? CVarWarSunYaw.GetValueOnGameThread() : CVarRaidSunYaw.GetValueOnGameThread();
	float Lux = FMath::Max(0.f, bWar ? CVarWarSunLux.GetValueOnGameThread() : CVarRaidSunLux.GetValueOnGameThread());
	float SkyAmt = FMath::Max(0.f, bWar ? CVarWarSkyLight.GetValueOnGameThread() : CVarRaidSkyLight.GetValueOnGameThread());
	float HazeAmt = FMath::Max(0.f, bWar ? CVarWarHaze.GetValueOnGameThread() : CVarRaidHaze.GetValueOnGameThread());
	const bool bClouds = CVarRaidClouds.GetValueOnGameThread() != 0;
	float Exposure = bWar ? CVarWarExposure.GetValueOnGameThread() : CVarRaidExposure.GetValueOnGameThread();
	float MinEV = CVarRaidIndoorFloor.GetValueOnGameThread();
	const float GroundBright = FMath::Clamp(bWar ? CVarWarGroundBright.GetValueOnGameThread() : CVarRaidGroundBright.GetValueOnGameThread(), 0.3f, 3.f);
	const float Khaki = bWar ? 0.f : FMath::Clamp(CVarRaidGroundKhaki.GetValueOnGameThread(), 0.f, 1.5f);
	const int32 WeatherNow = bWar ? GetWarWeather() : 0;
	if (bSealTheatre)
	{
		Pitch = FMath::Clamp(CVarSealSunPitch.GetValueOnGameThread(), 0.5f, 89.f);
		Yaw = CVarSealSunYaw.GetValueOnGameThread();
		Lux = FMath::Max(0.f, CVarSealSunLux.GetValueOnGameThread());
		SkyAmt = FMath::Max(0.f, CVarSealSkyLight.GetValueOnGameThread());
		HazeAmt = FMath::Max(0.f, CVarSealHaze.GetValueOnGameThread());
		Exposure = CVarSealExposure.GetValueOnGameThread();
		MinEV = CVarSealIndoorFloor.GetValueOnGameThread();
		if (GetSealHour() == 1)
		{
			Pitch = FMath::Clamp(CVarSealLatePitch.GetValueOnGameThread(), 0.5f, 89.f);
			Yaw = CVarSealLateYaw.GetValueOnGameThread();
			Lux = FMath::Max(0.f, CVarSealLateLux.GetValueOnGameThread());
			SkyAmt = FMath::Max(0.f, CVarSealLateSky.GetValueOnGameThread());
			HazeAmt = FMath::Max(0.f, CVarSealLateHaze.GetValueOnGameThread());
		}
		if (IsSealDust())
		{
			Pitch = FMath::Clamp(DustN(0, 44.f), 0.5f, 89.f); Yaw = DustN(1, 28.f); Lux = FMath::Max(0.f, DustN(2, 5.f)); SkyAmt = FMath::Max(0.f, DustN(3, 2.2f));
			HazeAmt = FMath::Max(0.f, DustN(4, 0.05f)); Exposure = DustN(5, 0.1f); MinEV = DustN(6, 0.3f);
		}
		if (IsSealNight())
		{
			Pitch = FMath::Clamp(NightN(0, 34.f), 0.5f, 89.f); Yaw = NightN(1, 318.f); Lux = FMath::Max(0.f, NightN(2, 0.4f)); SkyAmt = FMath::Max(0.f, NightN(3, 0.3f));
			HazeAmt = FMath::Max(0.f, NightN(4, 0.002f)); Exposure = NightN(5, 0.f); MinEV = NightN(6, -1.4f);
			if (NvgGain > 0.f)
			{
				float Push = 0.6f, Floor = -7.f;
				FString A, B;
				if (CVarSealNvg.GetValueOnGameThread().Split(TEXT(":"), &A, &B)) { Push = FCString::Atof(*A); Floor = FCString::Atof(*B); }
				Exposure = FMath::Lerp(Exposure, Push, NvgGain);
				MinEV = FMath::Lerp(MinEV, Floor, NvgGain);
			}
		}
		if (OwnLight())
		{
			Pitch = FMath::Clamp(PlaceN(0), 0.5f, 89.f); Yaw = PlaceN(1); Lux = FMath::Max(0.f, PlaceN(2)); SkyAmt = FMath::Max(0.f, PlaceN(3)); HazeAmt = FMath::Max(0.f, PlaceN(4)); Exposure = PlaceN(5); MinEV = PlaceN(6);
		}
		if (bPortrait)
		{
			TArray<FString> N;
			CVarPortraitSun.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
			auto V = [&N](int32 I, float D) { return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : D; };
			Pitch = FMath::Clamp(V(0, 13.f), 0.5f, 89.f); Yaw = V(1, 160.f); Lux = FMath::Max(0.f, V(2, 12.f)); HazeAmt = FMath::Max(0.f, V(3, 0.004f)); SkyAmt = FMath::Max(0.f, V(4, 0.8f));
		}
	}
	if (bWar)
	{
		// The territory's hour and weather over the dusk the CVars describe.
		const FWarWeather& W = GWarWeathers[WeatherNow];
		Pitch = W.Pitch > 0.f ? W.Pitch : Pitch;
		Yaw = W.Yaw > 0.f ? W.Yaw : Yaw;
		Lux *= W.LuxMul;
		SkyAmt *= W.SkyMul;
		HazeAmt *= W.HazeMul;
		Exposure += W.ExposureAdd;
		MinEV = W.MinEV > -50.f ? W.MinEV : MinEV;   // (night: the eye opens only so far - it stays night)
	}
	const float Now[11] = { Pitch, Yaw, Lux, SkyAmt, HazeAmt, bClouds ? 1.f : 0.f, Exposure, MinEV, GroundBright, Khaki, float(WeatherNow) };
	static float GSkyUpWas = -1.f;
	const bool bNight = IsSealNight();
	const bool bDust = IsSealDust();
	const float WarmNow = bNight ? 0.f : bDust ? 0.9f : GetSealHour() == 1 ? CVarSealLateWarm.GetValueOnGameThread() : CVarSealSunWarm.GetValueOnGameThread();
	const float SkyUpNow = (bNight ? NightN(7, 0.5f) : CVarSealSkyUp.GetValueOnGameThread()) + 100.f * WarmNow + (bNight ? 1000.f : bDust ? 2000.f : 0.f) + (SealPlace == 3 ? 9000.f : SealPlace > 0 ? 3000.f * SealPlace + PlaceN(7) + 10.f * PlaceN(8) + 100.f * PlaceN(9) + 7.f * PlaceN(10) : 0.f);
	const bool bSkyUp = bSealTheatre && GSkyUpWas != SkyUpNow;
	GSkyUpWas = SkyUpNow;
	if (bLightApplied && !bSkyUp && FMemory::Memcmp(Now, Applied, sizeof(Now)) == 0)
	{
		return;
	}
	bLightApplied = true;
	FMemory::Memcpy(Applied, Now, sizeof(Now));
	if (bWar)
	{
		// (Live, so zs.War.Weather can be tried in a running mission.)
		const FWarWeather& W = GWarWeathers[WeatherNow];
		Sun->SetLightColor(W.Sun);
		Haze->SetFogInscatteringColor(W.Inscatter);
		Haze->SetDirectionalInscatteringColor(W.Toward);
		// (A review: the night sky came out a saturated royal blue, a clear evening rather than a city burning under
		// smoke. Darker and greyer at night; as made otherwise.)
		Sky->SetSkyLuminanceFactor(WeatherNow == 3 ? FLinearColor(0.56f, 0.43f, 0.3f) : FLinearColor::White);   // (warmer again, 20 Dec 05:00: a review wanted the burning town's glow at the horizon)
	}
	if (GroundMID)
	{
		// (A review: the ground at One's feet sampled 29-41 out of 255 under a bright sky - Mars at night. Brighter, and
		// less red as it brightens: khaki sand, not rust.)
		const float Up = bWar ? 0.f : FMath::Max(GroundBright - 1.f, 0.f);
		if (bWar)
		{
			// (Cooler than the soil texture's own orange, which read as desert sand in the square: grey-brown mud and
			// ash, and grey wet stone.)
			GroundMID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.84f * GroundBright, 0.87f * GroundBright, 0.95f * GroundBright, 1.f));
			// (In the rain the street is wet through: the water stands wider and the fringe of wet, dark, glossy stone
			// round it spreads over most of the cobbles, and the puddles ripple. A review: matte cobbles in the rain.)
			const float Rain = WeatherNow == 1 ? FMath::Clamp(CVarWarRainWet.GetValueOnGameThread(), 0.f, 2.f) : 0.f;
			GroundMID->SetScalarParameterValue(TEXT("WaterLevel"), WarWaterLevel(WeatherNow));
			GroundMID->SetScalarParameterValue(TEXT("Ripple"), 0.18f + 0.22f * FMath::Min(Rain, 1.f));
		}
		else
		GroundMID->SetVectorParameterValue(TEXT("Tint"), FLinearColor((1.f - 0.08f * Khaki) * GroundBright, (0.95f + 0.05f * Up) * (1.f + 0.24f * Khaki) * GroundBright,
			(0.88f + 0.1f * Up) * (1.f + 0.12f * Khaki) * GroundBright, 1.f));
	}
	Sun->SetWorldRotation(FRotator(-Pitch, Yaw, 0.f));
	ToSunDir = -Sun->GetForwardVector();
	Sun->SetIntensity(Lux);
	SkyLight->SetIntensity(SkyAmt);
	if (bSealTheatre)
	{
		// (What the air takes out of the low sun's blue, given back in part: the whole valley was one mustard.)
		const float Warm = FMath::Clamp(WarmNow, 0.f, 1.f);
		Sun->SetLightColor(bNight ? FLinearColor(0.60f, 0.74f, 1.f) : FMath::Lerp(FLinearColor(0.86f, 0.95f, 1.2f), FLinearColor(1.f, 0.86f, 0.70f), Warm));
		// (The haze and the ground's bounce shine with a colour of their own, a day's: by night next to nothing.)
		const float Glow = bNight ? 0.012f : 1.f;
		Haze->SetFogInscatteringColor(bDust ? FLinearColor(0.60f, 0.46f, 0.31f) : FLinearColor(0.42f, 0.44f, 0.47f) * Glow);
		Haze->SetDirectionalInscatteringColor(bDust ? FLinearColor(0.55f, 0.40f, 0.24f) : FLinearColor(0.95f, 0.62f, 0.34f) * Glow);
		Haze->SetFogMaxOpacity(bDust ? 1.f : 0.92f);
		Haze->SetStartDistance(bDust ? 300.f : 1500.f);
		SkyLight->SetLowerHemisphereColor(FLinearColor(0.10f, 0.08f, 0.055f) * (bNight ? 0.02f : 1.f));
		// (Live, like the rest: zs.Seal.SkyUp.)
		static TWeakObjectPtr<USkyAtmosphereComponent> GSkySet;
		static float GSkySent = -1.f;
		const float Up = bNight ? FMath::Clamp(NightN(7, 0.5f), 0.01f, 5.f) : FMath::Clamp(CVarSealSkyUp.GetValueOnGameThread(), 0.2f, 5.f);
		if (GSkySet.Get() != Sky || GSkySent != (bDust ? -Up : Up))
		{
			GSkySet = Sky;
			GSkySent = bDust ? -Up : Up;
			Sky->SetSkyLuminanceFactor(bDust ? FLinearColor(0.98f * Up, 0.72f * Up, 0.46f * Up) : FLinearColor(0.96f * Up, Up, 1.05f * Up));   // (the wind's sky is the sand's own colour)
		}
	}
	if (bSealTheatre && OwnLight())
	{
		const bool bGrey = SealPlace == 1;
		Sun->SetLightColor(bGrey ? FLinearColor(1.f, 0.93f, 0.82f) : FLinearColor(1.f, 0.66f, 0.42f));
		Sun->SetLightSourceAngle(FMath::Clamp(PlaceN(10), 0.5f, 20.f));      // (how soft the shade: thin cloud 2-3, a grey day 12)
		Haze->SetFogInscatteringColor(bGrey ? FLinearColor(0.50f, 0.53f, 0.57f) : FLinearColor(0.30f, 0.27f, 0.32f));
		Haze->SetDirectionalInscatteringColor(bGrey ? FLinearColor(0.10f, 0.10f, 0.10f) : FLinearColor(1.f, 0.45f, 0.18f));
		SkyLight->SetLowerHemisphereColor(bGrey ? FLinearColor(0.10f, 0.10f, 0.10f) : FLinearColor(0.05f, 0.045f, 0.045f));
		Sky->SetSkyLuminanceFactor(FLinearColor(PlaceN(7), PlaceN(8), PlaceN(9)));
	}
	if (!IsSealDust() || GustLast < 0.f) { Haze->SetFogDensity(HazeAmt); }   // (in the wind it comes and goes: Tick)
	Haze->SetVisibility(HazeAmt > 0.f);
	Clouds->SetVisibility(bClouds);
	// (By day a wall under a shop's awning, two metres from a sunlit street, went as black as a cellar: no light got in there at
	// all. A little of the sky comes in everywhere. Round 10.)
	const float Leak = bSealTheatre && !bNight ? FMath::Clamp(CVarSealSkyLeak.GetValueOnGameThread(), 0.f, 1.f) : 0.f;
	Grade->Settings.bOverride_LumenSkylightLeaking = Leak > 0.f;
	Grade->Settings.LumenSkylightLeaking = Leak;
	Grade->Settings.AutoExposureBias = Exposure;
	// (How far the eye opens up in the dark. Fully, a lamp-lit room came out as bright as the yard and One's own grey
	// cloth burnt white against its walls; held back, a room stays a room, dimmer than the dusk outside.)
	Grade->Settings.bOverride_AutoExposureMinBrightness = MinEV > -10.f;
	Grade->Settings.AutoExposureMinBrightness = MinEV;
}

void AZSRaidTerrain::EndPlay(const EEndPlayReason::Type Reason)
{
	ToSunDir = FVector::ZeroVector;
	if (SharpenBefore >= 0.f)
	{
		if (IConsoleVariable* Sharpen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
		{
			Sharpen->Set(SharpenBefore, ECVF_SetByCode);
		}
		SharpenBefore = -1.f;
	}
	Super::EndPlay(Reason);
}

static TAutoConsoleVariable<float> CVarSealSunGlare(TEXT("zs.Seal.SunGlare"), -0.5f,
	TEXT("SEAL raid: as zs.Raid.SunGlare. Below 0 the eye opens instead: the sun alone took the whole way to the pickup down to dusk."));
static TAutoConsoleVariable<float> CVarRaidSunGlare(TEXT("zs.Raid.SunGlare"), 1.2f,
	TEXT("Raid: stops taken off the exposure while you look into the low sun (full within 20 degrees of it, none past 45), so the sky does not burn half the frame white. 0 = off."));

static TAutoConsoleVariable<float> CVarSealBlow(TEXT("zs.Seal.Blow"), 1.f, TEXT("SEAL raid, the afternoon wind: how many sheets of dust blow past (0 = none)."));

void AZSRaidTerrain::BlowDust(float Dt)
{
	const float Amount = CVarSealBlow.GetValueOnGameThread();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Amount <= 0.f || !Cam) { return; }
	if (!Blown)
	{
		Blown = NewObject<UZSSealDust>(this);
		Blown->RegisterComponent();
	}
	BlowIn -= Dt;
	if (BlowIn > 0.f) { return; }
	const float G = SealGust();
	BlowIn = FMath::Lerp(0.5f, 0.12f, G) / Amount;
	const FVector Eye = Cam->GetCameraLocation(), Along = FRotator(0.f, DustN(1, 28.f) + 96.f, 0.f).Vector(), Across(-Along.Y, Along.X, 0.f);
	// (Under a roof none starts near him: it would come through the wall.)
	FHitResult Hit;
	const bool bRoof = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0.f, 0.f, 900.f), ECC_Visibility);
	FVector At = Eye + Along * FMath::FRandRange(-4500.f, 1500.f) + Across * FMath::FRandRange(-5000.f, 5000.f);
	if (FVector::DistSquared2D(At, Eye) < FMath::Square(bRoof ? 2600.f : 700.f)) { return; }
	const float Size = FMath::FRandRange(500.f, 1100.f);
	At.Z = AZSSealMap::HeightAt(At.X, At.Y) + Size * 0.3f;
	if (At.Z > Eye.Z + 1500.f) { return; }
	Blown->Puff(At, Along * FMath::FRandRange(550.f, 1100.f) * (0.6f + 0.6f * G) + FVector(0.f, 0.f, FMath::FRandRange(-10.f, 40.f)), Size, Size * 1.7f, FMath::FRandRange(3.f, 6.f), FMath::FRandRange(0.10f, 0.28f) * (0.5f + 0.7f * G), true);
}

void AZSRaidTerrain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickNightVision(DeltaSeconds);
	if (IsSealDust())
	{
		// (Gusts: the wall of dust thins and closes over a quarter of a minute, so what you saw a moment ago may be gone.)
		BlowDust(DeltaSeconds);
		if (const float G = SealGust(); FMath::Abs(G - GustLast) > 0.004f)
		{
			GustLast = G;
			Haze->SetFogDensity(FMath::Max(0.f, DustN(4, 0.05f)) * (0.62f + 0.76f * G));
		}
	}
	LightCheckIn -= DeltaSeconds;
	if (LightCheckIn <= 0.f)
	{
		LightCheckIn = 0.25f;
		ApplyLight();
		ApplyGrade();
		if (bWarTheatre && GroundMID)
		{
			// (M_ZS_CityGroundHD's broad patches and detail layer; the first material has neither and ignores them.)
			static TWeakObjectPtr<UMaterialInstanceDynamic> GGroundSet;
			static float GGroundSent[4] = { -1.f, -1.f, -1.f, -1.f };
			const float Want[4] = { FMath::Clamp(CVarWarGroundMacro.GetValueOnGameThread(), 0.f, 0.9f), FMath::Clamp(CVarWarGroundDetail.GetValueOnGameThread(), 0.f, 2.f),
				FMath::Clamp(CVarWarGroundLayerTone.GetValueOnGameThread(), 0.5f, 1.5f), WarWaterLevel(GetWarWeather()) };
			if (GGroundSet.Get() != GroundMID || FMemory::Memcmp(Want, GGroundSent, sizeof(Want)) != 0)
			{
				GGroundSet = GroundMID;
				FMemory::Memcpy(GGroundSent, Want, sizeof(Want));
				GroundMID->SetScalarParameterValue(TEXT("MacroAmount"), Want[0]);
				GroundMID->SetScalarParameterValue(TEXT("DetailAmount"), Want[1]);
				GroundMID->SetScalarParameterValue(TEXT("LayerBTone"), Want[2]);
				GroundMID->SetScalarParameterValue(TEXT("WaterLevel"), Want[3]);   // (round 6: zs.War.Puddles, live)
			}
		}
	}
	// (Into the sun the sky burnt half the frame white over the LEDGER card - 52% of it clipped: a little less exposure
	// while the view faces it, eased in and out.)
	float Want = 0.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0); Cam && Sun)
	{
		const FVector ToSun = -Sun->GetForwardVector();
		const float Facing = FVector::DotProduct(Cam->GetCameraRotation().Vector(), ToSun);
		// (1947: less of it - looking up the street into the dusk sun left every wall and man in it black, and none
		// under rain or at night, where there is no sun to see.)
		const float GlareScale = !bWarTheatre ? 1.f : (GetWarWeather() == 1 || GetWarWeather() == 3) ? 0.f : 0.6f;
		Want = -GlareScale * (bSealTheatre ? CVarSealSunGlare.GetValueOnGameThread() : FMath::Max(0.f, CVarRaidSunGlare.GetValueOnGameThread())) * (FMath::GetMappedRangeValueClamped(FVector2D(0.707f, 0.94f), FVector2D(0.f, 1.f), Facing)
			+ 0.5f * FMath::GetMappedRangeValueClamped(FVector2D(0.94f, 0.985f), FVector2D(0.f, 1.f), Facing));   // (half again within 10 degrees of it)
		// (Only with the sky actually there: indoors, facing the sun's side, a dark room lost another 0.6 stops. Looked
		// at a few times a second.)
		SunCheckIn -= DeltaSeconds;
		if (Want != 0.f && SunCheckIn <= 0.f)
		{
			SunCheckIn = 0.2f;
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSunGlare), false, Cam->GetViewTarget());
			bSunBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Cam->GetCameraLocation(), Cam->GetCameraLocation() + ToSun * 6000.f, ECC_Visibility, Q);
		}
		if (bSunBlocked || IsSealNight())
		{
			Want = 0.f;
		}
	}
	SunGlareBias = FMath::FInterpTo(SunGlareBias, Want, DeltaSeconds, 2.f);
	if (Grade)
	{
		Grade->Settings.AutoExposureBias = Applied[6] + SunGlareBias;
	}
}

float AZSRaidTerrain::NightFloor()
{
	FString A, B;
	return !IsNightVision() ? NightN(6, -1.4f) : CVarSealNvg.GetValueOnGameThread().Split(TEXT(":"), &A, &B) ? FCString::Atof(*B) : -7.f;
}

void AZSRaidTerrain::TickNightVision(float DeltaSeconds)
{
	const float Want = IsNightVision() ? 1.f : 0.f;
	// (Round 11: fetched at the start of the night, not with the first picture through the goggles, which had half an effect on it.)
	if (!NvgView && IsSealNight()) { NvgView = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_SealNVG.M_ZS_SealNVG"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
	if (Want == NvgGain || !Grade) { return; }
	// (The tubes take a moment to come up; off is off.)
	NvgGain = Want > NvgGain ? FMath::Min(1.f, NvgGain + DeltaSeconds / 0.45f) : 0.f;
	if (!NvgView) { NvgView = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_SealNVG.M_ZS_SealNVG"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
	if (NvgView) { Grade->AddOrUpdateBlendable(NvgView, NvgGain > 0.f ? 1.f : 0.f); }
	LightCheckIn = 0.f;
}

UTexture2D* AZSRaidTerrain::MakeAnamorphicKernel()
{
	constexpr int32 N = 512;
	UTexture2D* T = UTexture2D::CreateTransient(N, N, PF_FloatRGBA, TEXT("ZS_AnamorphicBloomKernel"));
	if (!T || !T->GetPlatformData() || T->GetPlatformData()->Mips.Num() == 0)
	{
		return nullptr;
	}
	T->SRGB = false;
	T->Filter = TF_Bilinear;
	T->AddressX = T->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
	FFloat16Color* Px = static_cast<FFloat16Color*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	const float Half = N * 0.5f;
	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			// (-1..1 across the kernel; the kernel spans zs.Raid's BloomConvolutionSize share of the screen's width.)
			const float DX = (X + 0.5f - Half) / Half, DY = (Y + 0.5f - Half) / Half;
			const float R2 = DX * DX + DY * DY;
			const float Core = FMath::Exp(-R2 / (2.f * 0.0045f * 0.0045f));
			const float Glow = 0.012f * FMath::Exp(-R2 / (2.f * 0.05f * 0.05f)) + 0.0025f * FMath::Exp(-R2 / (2.f * 0.16f * 0.16f));
			// The anamorphic streak: very thin, long, fading out toward the sides; slightly blue as a real one is.
			// (A review of the frames: a shot from One's own rifle drew a streak across most of the frame. Less than half as
			// bright and a little over half as long, so a muzzle flash throws a short line and a lamp a faint one.)
			const float Streak = 0.022f * FMath::Exp(-(DY * DY) / (2.f * 0.0028f * 0.0028f)) * FMath::Exp(-FMath::Abs(DX) / 0.16f);
			const FLinearColor C = FLinearColor(1.f, 1.f, 1.f) * (Core + Glow) + FLinearColor(0.62f, 0.8f, 1.f) * Streak;
			Px[Y * N + X] = FFloat16Color(FLinearColor(C.R, C.G, C.B, 1.f));
		}
	}
	Mip.BulkData.Unlock();
	T->UpdateResource();
	return T;
}

void AZSRaidTerrain::ApplyGrade()
{
	float Now[5] = { FMath::Clamp(CVarRaidGrit.GetValueOnGameThread(), 0.f, 2.f), FMath::Clamp(CVarRaidAnamorphic.GetValueOnGameThread(), 0.f, 2.f),
		FMath::Clamp(CVarRaidSharpen.GetValueOnGameThread(), 0.f, 2.f), FMath::Clamp(CVarRaidLensBoost.GetValueOnGameThread(), 0.f, 30.f),
		FMath::Clamp(CVarRaidWhiteTemp.GetValueOnGameThread(), 1500.f, 15000.f) };
	if (bSealTheatre)
	{
		Now[0] = FMath::Clamp(CVarSealGrit.GetValueOnGameThread(), 0.f, 2.f);
		Now[2] = FMath::Clamp(CVarSealSharpen.GetValueOnGameThread(), 0.f, 2.f);
		Now[4] = FMath::Clamp(CVarSealWhite.GetValueOnGameThread(), 1500.f, 15000.f);
	}
	// (The raid's own, live as well.)
	const bool bGreyDay = SealPlace == 1;      // (under cloud the shade is soft: no black house fronts)
	const float SealNow[8] = { bGreyDay ? CVarCityContrast.GetValueOnGameThread() : CVarSealContrast.GetValueOnGameThread(), CVarSealLocalHigh.GetValueOnGameThread(), (bGreyDay ? CVarCityLocalLow : SealPlace == 4 ? CVarHospLocalLow : CVarSealLocalLow).GetValueOnGameThread(),
		CVarSealShadeCool.GetValueOnGameThread(), CVarSealSat.GetValueOnGameThread(), CVarSealContact.GetValueOnGameThread(),
		CVarSealClarity.GetValueOnGameThread(), CVarSealGrain.GetValueOnGameThread() };
	static float GSealSent[8] = { -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f };
	static TWeakObjectPtr<AZSRaidTerrain> GSealFor;
	const bool bSealChanged = bSealTheatre && (GSealFor.Get() != this || FMemory::Memcmp(SealNow, GSealSent, sizeof(SealNow)) != 0);
	if (!bSealChanged && FMemory::Memcmp(Now, GradeApplied, sizeof(Now)) == 0)
	{
		return;
	}
	GSealFor = this;
	FMemory::Memcpy(GSealSent, SealNow, sizeof(SealNow));
	FMemory::Memcpy(GradeApplied, Now, sizeof(Now));
	const float G = Now[0], A = Now[1];
	FPostProcessSettings& PP = Grade->Settings;
	// Grit: grain, a harder curve, a touch less colour; the sun's warmth in the highlights, the sky's cool in the shadows.
	PP.bOverride_WhiteTemp = true;
	PP.WhiteTemp = Now[4];
	PP.bOverride_FilmGrainIntensity = G > 0.f;
	PP.FilmGrainIntensity = 0.16f * G;
	// (A review of the frames measured half the picture under 8 % brightness with maroon shadows: the curve a touch
	// softer, the blacks lifted a hair and cooled, so the shade reads as shade and not as a hole.)
	PP.ColorContrast = FVector4(1.04f + 0.04f * G, 1.04f + 0.04f * G, 1.04f + 0.04f * G, 1.f);
	PP.ColorSaturation = FVector4(0.89f - 0.04f * G, 0.89f - 0.04f * G, 0.89f - 0.04f * G, 1.f);   // (the ground read as Mars)
	PP.bOverride_ColorOffsetShadows = true;
	// (Cooled toward teal rather than blue: on the reddish street the blue lift came out lilac - "a purple patch on the
	// ground" in the next review, wherever a deep shadow fell.)
	PP.ColorOffsetShadows = FVector4(0.002f * G, 0.006f * G, 0.008f * G, 0.f);
	PP.bOverride_ColorGainShadows = true;
	PP.ColorGainShadows = FVector4(1.f - 0.03f * G, 1.f + 0.01f * G, 1.f + 0.025f * G, 1.f);
	PP.bOverride_ColorGainHighlights = true;
	PP.ColorGainHighlights = FVector4(1.f + 0.04f * G, 1.f, 1.f - 0.05f * G, 1.f);
	// (A review of the frames: the corners went near black, and the fringe split colours well inside the picture.)
	PP.VignetteIntensity = bSealTheatre ? 0.22f : 0.36f + 0.04f * G;
	if (bSealTheatre)
	{
		const float S = CVarSealSat.GetValueOnGameThread();
		PP.ColorSaturation = FVector4(S, S, S, 1.f);
		const float C = FMath::Clamp(SealNow[0], 0.5f, 2.f), Cool = FMath::Clamp(SealNow[3], 0.f, 1.f);
		PP.ColorContrast = FVector4(C, C, C, 1.f);
		PP.ColorGainShadows = FVector4(1.f - 0.12f * Cool, 1.f - 0.01f * Cool, 1.f + 0.14f * Cool, 1.f);
		PP.ColorGainHighlights = FVector4(1.f, 1.f, 1.f, 1.f);
		PP.bOverride_LocalExposureMethod = true;
		PP.LocalExposureMethod = ELocalExposureMethod::Bilateral;
		PP.bOverride_LocalExposureHighlightContrastScale = true;
		PP.LocalExposureHighlightContrastScale = FMath::Clamp(SealNow[1], 0.2f, 1.f);
		PP.bOverride_LocalExposureShadowContrastScale = true;
		PP.LocalExposureShadowContrastScale = FMath::Clamp(SealNow[2], 0.2f, 1.f);
		// The grit: small things stand out from their surroundings (a stone, a seam, a crack), and the grain of a film, more of it in the
		// shade than in the light as film has it.
		PP.bOverride_LocalExposureDetailStrength = true;
		PP.LocalExposureDetailStrength = FMath::Clamp(SealNow[6], 0.5f, 2.f);
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = FMath::Clamp(SealNow[7], 0.f, 1.f);
		PP.bOverride_FilmGrainIntensityHighlights = true;
		PP.FilmGrainIntensityHighlights = 0.5f;
		if (Sun) { Sun->ContactShadowLength = FMath::Clamp(SealNow[5], 0.f, 0.2f); Sun->MarkRenderStateDirty(); }
	}
	PP.bOverride_SceneFringeIntensity = G > 0.f;
	PP.SceneFringeIntensity = 0.012f * G;   // (0.05 left rainbow edges on every hood and wall corner in a review's frames; 0.025 still split the buildings at the frame's edges for the next)
	// (Only toward the edges of the frame: it split One's hood and rifle, near the middle, into rainbows when he fired.)
	PP.bOverride_ChromaticAberrationStartOffset = G > 0.f;
	PP.ChromaticAberrationStartOffset = 0.55f;
	// Motion blur: the engine's default smeared every turn of the camera and ghosted One himself; a touch of it only.
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = FMath::Clamp(CVarRaidMotionBlur.GetValueOnGameThread(), 0.f, 1.f);
	PP.bOverride_MotionBlurMax = true;
	PP.MotionBlurMax = 0.6f;   // (1.5 smeared the whole frame on a quick turn; at 1 a tracer in the sky was a dotted patch on a quick first-person turn)
	PP.bOverride_MotionBlurTargetFPS = true;
	PP.MotionBlurTargetFPS = 60;
	// The lens: an anamorphic streak on bright lights (convolution bloom with a kernel drawn in code), and flares.
	if (A > 0.f && !BloomKernel)
	{
		BloomKernel = MakeAnamorphicKernel();
	}
	PP.bOverride_BloomMethod = true;
	PP.BloomMethod = A > 0.f && BloomKernel ? BM_FFT : BM_SOG;
	PP.bOverride_BloomConvolutionTexture = A > 0.f && BloomKernel;
	PP.BloomConvolutionTexture = BloomKernel;
	PP.bOverride_BloomConvolutionSize = true;
	PP.BloomConvolutionSize = 0.65f;
	PP.bOverride_BloomConvolutionPreFilterMult = true;
	PP.BloomConvolutionPreFilterMult = Now[3];
	PP.bOverride_BloomConvolutionScatterDispersion = true;
	PP.BloomConvolutionScatterDispersion = 0.5f * A;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = A > 0.f ? 0.9f : 0.675f;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = 0.f;   // (ghost flares read as a bloom demo; the anamorphic streak stays)
	PP.bOverride_LensFlareBokehSize = true;
	PP.LensFlareBokehSize = 2.5f;
	if (IConsoleVariable* Sharpen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
	{
		if (SharpenBefore < 0.f)
		{
			SharpenBefore = Sharpen->GetFloat();
		}
		Sharpen->Set(Now[2], ECVF_SetByCode);
	}
	UE_LOG(LogZS, Log, TEXT("Raid grade: grit %.2f, anamorphic %.2f (%s), sharpen %.2f, lens boost %.1f"), G, A, BloomKernel ? TEXT("kernel ready") : TEXT("no kernel"), Now[2], Now[3]);
}
