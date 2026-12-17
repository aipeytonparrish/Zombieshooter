#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSRaidCompound.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/** A hole in a wall: a doorway (Sill 0) or a window. Distances are along the wall from its first end. */
struct FZSRaidGap
{
	float From = 0.f;
	float To = 0.f;
	/** Height of the bottom of the hole above the wall's base (0 = a doorway). */
	float Sill = 0.f;
	/** Height of the top of the hole above the wall's base (>= the wall's height = open to the sky). */
	float Head = 100000.f;
};

/** A door or window of a building, by side. */
struct FZSRaidOpening
{
	/** 0 = south (-X), 1 = north (+X), 2 = west (-Y), 3 = east (+Y). */
	int32 Side = 0;
	/** Offset of its centre from the middle of that wall. */
	float At = 0.f;
	float Width = 110.f;
	float Sill = 0.f;
	float Head = 215.f;
};

/** Somewhere a guard stands. */
/** A building as the briefing's map draws it (world X/Y; Kind 1 building, 2 the main house, 3 a tower). */
struct FZSRaidMapShape
{
	FVector2D Min = FVector2D::ZeroVector;
	FVector2D Max = FVector2D::ZeroVector;
	int32 Kind = 1;
	FString Label;
};

struct FZSRaidPost
{
	FVector Where = FVector::ZeroVector;
	float Yaw = 0.f;
	/** On a roof or a tower: he stays up there (no way down on the NavMesh, or none worth taking). */
	bool bHigh = false;
	/** A tower lookout. */
	bool bTower = false;
	/** One of the two at the gate (they fall back behind the yard wall in a lockdown). */
	bool bGate = false;
	/** Resting at the barracks: sent to the trouble when the alarm goes. */
	bool bReserve = false;
	/** Walks this patrol route (index into PatrolRoutes), starting at this point of it; -1: stands at his post. */
	int32 Route = -1;
	int32 RouteStart = 0;
	/** Inside the main house: the Broker's own men. */
	bool bInner = false;
};

/**
 * The Sarab Network's compound, built in code when the mission starts (no level editing): a mud-brick wall round a
 * yard, a gatehouse, a barracks, a garage, two outbuildings, the two-storey main house where the Broker lives (outside
 * stair to a roof terrace and his upper room), two watchtowers, low walls and crates for cover, lamps.
 *
 * Everything structural is the engine cube under our own mud-plaster material, drawn as instanced meshes (three
 * tints), so a few hundred boxes cost three draw calls and collide and feed the NavMesh like any static mesh.
 * Dressing (sandbags, trucks, barrels) comes from packs already in the project and is skipped quietly if a pack is
 * not on this PC. The layout (walls, doors, posts, patrol routes) is one table of numbers in the .cpp.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidCompound : public AActor
{
	GENERATED_BODY()

public:
	AZSRaidCompound();

	void Build();

	// ---- The layout, for the mission (usable without the actor) ----
	/** Where the 35 guards stand at the start (outside men first, the Broker's inner guard last). */
	static const TArray<FZSRaidPost>& GuardPosts();
	/** Walked loops (each at least two points). */
	static const TArray<TArray<FVector>>& PatrolRoutes();
	/** The garrison's own ammunition: two open boxes on crate stacks (the west yard, and in front of the main house). */
	static const TArray<FVector>& AmmoPoints();
	/** The Broker's upper room: where he is found. */
	static FVector BrokerSpot();
	/** The compound's buildings from above, for the briefing's map. (Kept beside the code that builds them.) */
	static const TArray<FZSRaidMapShape>& MapShapes();
	/** Points worth testing for a way in (tests): name -> place. */
	static const TArray<TPair<FString, FVector>>& NavProbes();

private:
	void Box(UInstancedStaticMeshComponent* Into, const FVector& Min, const FVector& Max);
	void BoxTurned(UInstancedStaticMeshComponent* Into, const FVector& Centre, const FVector& Size, const FRotator& Rot);
	/** An axis-aligned wall from A to B (its centre line), Z0 up to Z1, with holes. */
	void Wall(UInstancedStaticMeshComponent* Into, const FVector2D& A, const FVector2D& B, float Z0, float Z1, float Thick, TArrayView<const FZSRaidGap> Gaps = TArrayView<const FZSRaidGap>());
	/** Four walls, a roof and a parapet. */
	void Building(const FVector2D& Centre, float SizeX, float SizeY, float Z0, float Height, TArrayView<const FZSRaidOpening> Openings, bool bParapet = true);
	void Tower(const FVector2D& Centre);
	void Prop(const TCHAR* MeshPath, const FVector2D& Where, float Yaw, float Scale = 1.f, float Lift = 0.f);
	void Lamp(const FVector& Where, float Candelas = 14.f, float Radius = 1100.f);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	/** Mud plaster, three tints: the walls, the paler main house, dark wood / shadowed trim. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Mud;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Pale;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Dark;
	bool bBuilt = false;
};
