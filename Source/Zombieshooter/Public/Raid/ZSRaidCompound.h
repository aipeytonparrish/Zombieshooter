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

/** One of the village's houses (world X/Y): where its door is, and a room inside to hide in. */
struct FZSRaidHouse
{
	FVector2D Centre = FVector2D::ZeroVector;
	FVector2D Size = FVector2D(600.f, 600.f);
	/** Just outside the door, and the middle of the room. */
	FVector2D Door = FVector2D::ZeroVector;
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
	/** One of the owner's EasyAtmos pack actors (dust, smoke, sparks...), set up by its type and preset; null if the
	 *  pack is not on this PC. Shared with 1947's city (AZSWarTown). */
	static AActor* SpawnEasyAtmos(UWorld* World, AActor* Owner, const FVector& Where, const TCHAR* Type, const TCHAR* Preset,
		std::initializer_list<TPair<const TCHAR*, float>> Overrides = {});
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
	/** The village's houses (the same numbers as BuildHamlet). */
	static const TArray<FZSRaidHouse>& HamletHouses();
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
	/** The village outside the south-west corner: its houses, a fire in the yard, a truck, barrels. */
	void BuildHamlet();
	/** Furniture in the main house and the two outbuildings (the owner's Cold War bunker pack): lived in, not boxes. */
	void Furnish();
	/** Dust hanging in the rooms and the yard (the owner's EasyAtmos pack). */
	void HangDust();
	/** One of the EasyAtmos pack's actors, its type ("Dust", "Smoke", "Local Fog"...) and preset set before it builds. */
	AActor* SpawnAtmos(const FVector& Where, const TCHAR* Type, const TCHAR* Preset, std::initializer_list<TPair<const TCHAR*, float>> Overrides = {});
	/** Life in the village beside the approach: cooking smoke off two roofs, insects round the fire (zs.Raid.VillageLife). */
	void LiveVillage();
	/** Stones, ground rocks, dead branches and a few dry poplars over the desert (the owner's countryside pack),
	 *  clear of the track, the compound, the village and the landing zone. zs.Raid.Scatter. */
	void ScatterDesert();
	void Prop(const TCHAR* MeshPath, const FVector2D& Where, float Yaw, float Scale = 1.f, float Lift = 0.f);
	/** A pack mesh with the middle of its bottom at Where (world), turned by Yaw: on a roof, or hung on a wall. Returns its
	 *  size after the scale (zero if the pack is missing). */
	FVector PropAt(const TCHAR* MeshPath, const FVector& Where, float Yaw, float Scale = 1.f, bool bCollide = true);
	/** Something hung flat on the outside of a building's wall (side as FZSRaidOpening), its back to the wall. */
	void WallProp(const TCHAR* MeshPath, const FVector2D& Centre, float SizeX, float SizeY, int32 Side, float At, float Z, float Scale = 1.f);
	/** Trim on a Building(): lintels, sills, bars and shutters, awnings over doors, an air conditioner, a lamp, a meter box. */
	void DressBuilding(const FVector2D& Centre, float SizeX, float SizeY, float Z0, float Height, TArrayView<const FZSRaidOpening> Openings);
	/** A wooden pole carrying the power line, and the sagging wires from the last one to it. */
	void PowerPole(const FVector2D& Where, float Yaw);
	/** A sagging line of thin boxes from A to B (cables, a washing line). */
	void Sag(UInstancedStaticMeshComponent* Into, const FVector& A, const FVector& B, float Drop, float Thick);
	void Lamp(const FVector& Where, float Candelas = 14.f, float Radius = 1100.f, bool bShaded = false);   // (shaded: a shade over the bulb, light thrown down)

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	/** Mud plaster, three tints: the walls, the paler main house, dark wood / shadowed trim. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Mud;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Pale;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Dark;
	/** The darker, mud-splashed foot of every wall. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Grime;
	/** Cloth: awnings over doors, washing on a line, in three faded colours. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ClothA;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ClothB;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> ClothC;
	/** Cables: no collision, too thin to stop anything. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Cable;
	/** Inside the main house: the lime-washed ceilings, and the faded paint on the lower walls (it read as a cave before). */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Wash;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Band;
	bool bBuilt = false;
	/** The power line: where the last pole's wires hang from (none yet = empty). */
	TArray<FVector> LastPoleWires;
	int32 Detailed = 0;
};
