#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSWarSmoke.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * 1947's burning city: the columns of smoke over it. Each plume is a ring of big soft cards (one instanced mesh for the
 * whole city, M_ZS_SmokePuff with Easy Atmos's smoke flipbook) that rise from a fire, swell, lean over in the wind and
 * spread into a brown pall high over the roofs, then thin away - and start again at the bottom. Cards face the camera
 * and are drawn far to near. Dark and fire-lit low down, catching the low sun up high.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarSmoke : public AActor
{
	GENERATED_BODY()

public:
	AZSWarSmoke();

	/**
	 * A column of smoke. Base: where it comes out (the fire). Height: how high it climbs before it has spread out (cm).
	 * Width: how wide it is at the bottom (it grows several times that). Darkness: 0 grey .. 1 black (oil, rubber).
	 * bFire: lit orange from below. Puffs: how many cards (more = denser).
	 */
	void AddPlume(const FVector& Base, float Height, float Width, float Darkness, bool bFire, int32 Puffs = 26);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FPlume
	{
		FVector Base;
		float Height = 0.f, Width = 0.f, Darkness = 0.f, Life = 60.f;
		/** Its own lean and wind (the columns all leaned the same way by the same amount) and how it billows. */
		float LeanK = 1.f, WindTurn = 0.f, Billow = 1.f;
		bool bFire = false;
	};
	struct FPuff
	{
		int32 Plume = 0;
		float Phase = 0.f, Spin = 0.f, SpinRate = 0.f, Wobble = 0.f, Light = 0.f, Frame = 0.f;
		/** Its own size and its place off the column's line (a string of equal beads otherwise). */
		float SizeK = 1.f;
		FVector2D Off = FVector2D::ZeroVector;
	};
	struct FCard
	{
		FTransform Xf;
		float Data[4];
		float Dist = 0.f;
	};

	void EnsureCards();

	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Cards;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PuffMID;
	TArray<FPlume> Plumes;
	TArray<FPuff> Puffs;
	TArray<FCard> Scratch;
	TArray<FTransform> XfScratch;
	FRandomStream Rng = FRandomStream(1945);
	float Clock = 0.f;
	float AppliedLit = -1.f;
};
