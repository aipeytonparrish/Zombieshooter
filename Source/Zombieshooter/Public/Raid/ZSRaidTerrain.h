#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSRaidTerrain.generated.h"

class UProceduralMeshComponent;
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
	/** The point on the ground at X, Y, lifted by Lift. */
	static FVector OnGround(float X, float Y, float Lift = 0.f) { return FVector(X, Y, HeightAt(X, Y) + Lift); }
	static FVector OnGround(const FVector2D& P, float Lift = 0.f) { return OnGround(P.X, P.Y, Lift); }
	/** Distance (cm) from a point to the middle of the vehicle track. */
	static float TrackDistance(float X, float Y);

	/** Builds the ground mesh and its collision now (the game mode calls this before the player is placed). */
	void Build();

	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyLight();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Sky;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Grade;

	bool bBuilt = false;
	/** The cvar values last applied (so the light is only touched when one changes). */
	float Applied[7] = {};
	bool bLightApplied = false;
};
