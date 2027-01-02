#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSRaidTerrain.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;
class UPostProcessComponent;

/**
 * The raid's desert and its dusk: a height field built in code when the level starts (dunes, a low ridge between the
 * drop-off and the compound, a flat pad for the compound, a track in from the south, a ring of hills to close the
 * view), plus the sun low in the south-west, the sky, the haze and the grade.
 *
 * The height is one analytic function (HeightAt), so anything can be placed on the ground without tracing (the mesh
 * is a 6 m grid, so between its points the drawn surface can sit a few centimetres off the function on a slope).
 * Spawned by AZSGameMode_Raid before the player exists; tune the light with the zs.Raid.* console variables.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidTerrain : public AActor
{
	GENERATED_BODY()

public:
	AZSRaidTerrain();

	/** Ground height (cm) at a world X, Y. */
	static float HeightAt(float X, float Y);
	/** 1947's farmland and village (ZSWarLayout) instead of the desert: set before the terrain is spawned, by the war's
	 *  game modes (the mission and the front end), and put back when the terrain goes. */
	static void SetWarTheatre(bool bWar) { bWarTheatre = bWar; }
	static bool IsWarTheatre() { return bWarTheatre; }
	/** The SEAL raid's Afghan valley (AZSSealMap: real meshes, not this actor's): this actor is then only the light. Put back when it goes. */
	static void SetSealTheatre(bool bSeal) { bSealTheatre = bSeal; }
	static bool IsSealTheatre() { return bSealTheatre; }
	/** The hour the SEALs fly in at, picked at the briefing: 0 = first light, 1 = the end of the day, 2 = before dawn, 3 = the afternoon wind full of dust. */
	static void SetSealHour(int32 Hour) { SealHour = Hour; }
	/** The menu's portrait has its own sun (zs.FrontEnd.Sun): low, over his shoulder. */
	static void SetPortrait(bool bOn) { bPortrait = bOn; }
	static int32 GetSealHour();
	/** 1 the city under cloud, 2 the rooftop at dusk, 0 the valley (AZSSealMap::SetPlace). */
	static inline int32 SealPlace = 0;
	/** Its light is its own (the lake's is the night's, with its own numbers). */
	static bool OwnLight() { return SealPlace > 0 && SealPlace != 3; }
	/** Its first minute on the ground, in seconds after midnight. */
	static int32 SealClock() { const int32 H = GetSealHour(); return SealPlace == 3 ? 3600 + 50 * 60 : H == 6 ? 11 * 3600 + 30 * 60 : H == 5 ? 18 * 3600 + 52 * 60 : H == 4 ? 10 * 3600 + 40 * 60 : H == 3 ? 15 * 3600 + 8 * 60 : H == 2 ? 4 * 3600 + 20 * 60 : H == 1 ? 17 * 3600 + 26 * 60 : 5 * 3600 + 54 * 60; }
	static const TCHAR* SealClockText() { const int32 H = GetSealHour(); return SealPlace == 3 ? TEXT("01:50") : H == 6 ? TEXT("11:30") : H == 5 ? TEXT("18:52") : H == 4 ? TEXT("10:40") : H == 3 ? TEXT("15:08") : H == 2 ? TEXT("04:20") : H == 1 ? TEXT("17:26") : TEXT("05:54"); }
	/** The wind that carries half the valley with it: nobody sees far, on either side. */
	static bool IsSealDust() { return bSealTheatre && GetSealHour() == 3 && !bPortrait; }
	/** The valley in the dark. */
	static bool IsSealNight() { return bSealTheatre && GetSealHour() == 2 && !bPortrait; }
	/** His goggles, down over his eyes (only in the dark: by day there is nothing to see through them but white). */
	static void SetNightVision(bool bOn) { bNightVision = bOn; }
	/** How far the eye opens by night, goggles down or up (for cameras with a floor of their own). */
	static float NightFloor();
	static bool IsNightVision() { return bNightVision && IsSealNight(); }
	/** 1947: the hour and the weather the mission is fought in - 0 dusk (the low amber sun), 1 rain under a grey sky,
	 *  2 a misty dawn, 3 night - set from the territory by the war's game mode before the terrain is spawned
	 *  (zs.War.Weather overrides it). */
	static void SetWarWeather(int32 Weather) { WarWeather = Weather; }
	static int32 GetWarWeather();
	/** Toward the sun (zero when there is no mission terrain), for whatever needs to know if it is in shade. */
	static FVector ToSunDir;
	/** The ground's material (bWalls: the mud plaster's): the 4K versions made by Tools/Import/create_raid_hd_materials.py
	 *  when they are there (zs.Raid.HDMaterials), else the first ones (create_raid_assets.py). Null if neither is. */
	static UMaterialInterface* LoadSurface(bool bWalls);
	/** The point on the ground at X, Y, lifted by Lift. */
	static FVector OnGround(float X, float Y, float Lift = 0.f) { return FVector(X, Y, HeightAt(X, Y) + Lift); }
	static FVector OnGround(const FVector2D& P, float Lift = 0.f) { return OnGround(P.X, P.Y, Lift); }
	/** Distance (cm) from a point to the middle of the vehicle track. */
	static float TrackDistance(float X, float Y);

	/** Builds the ground mesh and its collision now (the game mode calls this before the player is placed). */
	void Build();

	virtual void Tick(float DeltaSeconds) override;
	/** Puts the engine's sharpening back the way it was (it is a global setting, and the zombie modes have their own). */
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	static bool bWarTheatre;
	static bool bSealTheatre;
	/** The afternoon wind, 0 a lull to 1 a gust: the dust in the air and the sound of it go together. */
public:
	static float SealGust();
private:
	float GustLast = -1.f;
	/** Sheets of dust that blow past him in the afternoon wind. */
	void BlowDust(float Dt);
	UPROPERTY(Transient) TObjectPtr<class UZSSealDust> Blown;
	float BlowIn = 0.f;
	static int32 SealHour;
	static bool bPortrait;
	static bool bNightVision;
	void TickNightVision(float DeltaSeconds);
	/** 0 = his own eyes, 1 = the tubes at full gain. */
	float NvgGain = 0.f;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> NvgView;
	/** The valley's early morning: the sun over its east end, dust in the air. */
	void SetUpSealLight();
	static int32 WarWeather;
	static float WarHeightAt(float X, float Y);
	void ApplyLight();
	/** The cinematic grade (zs.Raid.Grit, zs.Raid.Anamorphic, zs.Raid.Sharpen): contrast, grain, warm highlights over
	 *  cool shadows, and an anamorphic lens's horizontal streak on bright lights (a convolution bloom whose kernel is
	 *  drawn here, in code). Re-applied when one of them changes. */
	void ApplyGrade();
	/** The anamorphic bloom kernel: a bright point, a soft glow and a long thin horizontal streak, a little blue. */
	class UTexture2D* MakeAnamorphicKernel();
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> BloomKernel;
	float GradeApplied[5] = { -1.f, -1.f, -1.f, -1.f, -1.f };

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Sky;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Grade;

	bool bBuilt = false;
	/** The cvar values last applied (so the light is only touched when one changes). */
	float Applied[11] = {};
	/** Exposure taken off while the view faces the low sun (zs.Raid.SunGlare), eased. */
	float SunGlareBias = 0.f;
	float SunCheckIn = 0.f;
	bool bSunBlocked = false;
	float LightCheckIn = 0.f;
	/** The ground's own material instance, so its tint (zs.Raid.GroundBright) can be set live. */
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> GroundMID;
	bool bLightApplied = false;
	/** r.Tonemapper.Sharpen before the mission changed it (-1 = not changed). */
	float SharpenBefore = -1.f;
};
