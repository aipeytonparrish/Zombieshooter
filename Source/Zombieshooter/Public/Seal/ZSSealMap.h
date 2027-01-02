#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSSealMap.generated.h"

class UInstancedStaticMeshComponent;

/** One man of the garrison, as the layout has him. */
struct FZSSealPost
{
	FVector At = FVector::ZeroVector;
	float Yaw = 0.f;
	/** h holds his post, r a roof or tower, l a lookout, b the reserve, g the gate, i the commander's own. */
	FString Kind;
	FString Gun;
	int32 Body = 0;
	bool Is(TCHAR C) const { int32 At_ = 0; return Kind.FindChar(C, At_); }
};
struct FZSSealPatrol { TArray<FVector> Points; int32 Men = 2; };
struct FZSSealCivilian { FVector2D Home, Shelter; float Yaw = 0.f; bool bStays = false; int32 Look = 0; };
struct FZSSealBeast { FString Kind; FVector At = FVector::ZeroVector; float Yaw = 0.f, Size = 1.f, Stray = 600.f; FVector2D Place = FVector2D::ZeroVector; };
struct FZSSealLoot { FVector At = FVector::ZeroVector; FString Kind; };
struct FZSSealWave { FVector At = FVector::ZeroVector; int32 Men = 4; };

/** Content/ZS/Seal/valley.json, written by Tools/Seal/layout.py. */
struct FZSSealLayout
{
	TMap<FString, TArray<double>> Points;
	TArray<FZSSealPost> Posts;
	TArray<FZSSealPatrol> Patrols;
	TArray<FZSSealCivilian> Civilians;
	TArray<FZSSealBeast> Animals;
	TArray<FVector> Ammo;
	TArray<FZSSealLoot> Loot;
	TArray<FZSSealWave> Waves;
	/** The cities: pavements and the like, x0 y0 x1 y1 and how high (cm); everything else is level at 0. */
	TArray<TArray<double>> Slabs;
	/** The part men walk in (cm); not valid: the valley's own. */
	FBox2D Area = FBox2D(ForceInit);
	/** The file itself, for whoever reads more out of it (AZSStreetLife). */
	TSharedPtr<class FJsonObject> Json;
	FVector Point(const TCHAR* Name) const;
	float PointYaw(const TCHAR* Name) const;
};

/**
 * The Afghan valley the SEAL raid is fought in: the ground (its height field from valley.hgt, its meshes from
 * /Game/ZS_Imported/Seal/Valley), and everything standing on it, from the one layout file the tools write. Change the
 * layout and start the level again: no build needed.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSSealMap : public AActor
{
	GENERATED_BODY()

public:
	AZSSealMap();
	/** Which ground: 0 the valley (valley.json), 1 the city of PAPER KITE (city.json), 2 the city of LONG DUSK (roof.json), both from
	 *  Tools/City/plan.py. Set by the game mode before anything asks. */
	static void SetPlace(int32 Which);
	static int32 GetPlaceNow();
	static constexpr int32 Places = 5;      // (3 the lake, lake.json and lake.hgt from Tools/World/lake.py; 4 the hospital)
	static int32 GetPlace() { return Place; }
	/** Ground height (cm) at a world X, Y: a 1 m grid round the village, 24 m over the ranges. */
	static float HeightAt(float X, float Y);
	/** ...or the lake's water, where that lies over it. */
	static float SurfaceAt(float X, float Y) { const float Z = HeightAt(X, Y); return GetPlaceNow() == 3 ? FMath::Max(Z, 0.f) : Z; }
	/** The layout (read off the disk the first time). */
	static const FZSSealLayout& Layout();
	/** The part of the valley men walk in (the NavMesh). */
	static FBox PlayArea();

	void Build();
	int32 GetMissing() const { return Missing; }

	virtual void Tick(float DeltaSeconds) override;

private:
	static int32 Place;
	static void LoadHeights();
	/** The cities: nobody walks out of the part that is built. */
	void Fence();
	UInstancedStaticMeshComponent* AddGroup(class UStaticMesh* Mesh, bool bSolid, bool bShadow, int32 Cull);
public:
	/** Takes the pieces of this mesh that stand within Within of Near out of the place (blown up, or about to fall); where they stood, and the mesh. */
	TArray<FTransform> TakeOut(const TCHAR* MeshName, const FVector& Near, float Within, class UStaticMesh** OutMesh = nullptr);
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Groups;
	UPROPERTY(Transient) TArray<TObjectPtr<class ULocalLightComponent>> Lamps;
	TArray<float> LampPower, LampNow;
	TArray<int32> LampsOn;
	float LampCheckIn = 0.f;
	int32 Missing = 0;
	bool bBuilt = false;
};
