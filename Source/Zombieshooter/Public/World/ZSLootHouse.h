#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSLootHouse.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/**
 * A stash house in the expedition city: a one-storey concrete block you can walk into, two dark rooms behind a single
 * door (a front room, and a back room through an inner doorway), lit by a caged bulb and a red emergency lamp. Inside:
 * a military crate, a locker and a couple of good valuables - and a pack of infected lurking in the rooms, who turn up
 * as the player gets close. Built at run start from the owner's industrial kit (one instanced mesh per piece), facing
 * its forward (+X): the door is on that side.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSLootHouse : public AActor
{
	GENERATED_BODY()

public:
	AZSLootHouse();

	/** Builds it on the ground under its location and fills it (Deep 0..1: how far into the city, better loot). False
	 *  if the kit isn't in the project (nothing is built then). */
	bool Build(FRandomStream& Rand, float Deep);
	bool IsBuilt() const { return bBuilt; }
	/** The house's interior (front and back room) contains this point. */
	bool IsInside(const FVector& Point) const;
	/** True once the player has been inside (the map marks it as visited). */
	bool WasVisited() const { return bVisited; }
	/** Where the front door is (on the ground, just outside). */
	FVector GetDoor() const;
	/** A point inside at floor level (local X forward, Y right). */
	FVector InteriorPoint(float LocalX, float LocalY) const { return W(LocalX, LocalY, FloorZ); }

	/** Half the outside size: 8 m deep (X) by 12 m wide (Y). */
	static constexpr float HalfX = 400.f;
	static constexpr float HalfY = 600.f;

	/** True if a house this size would stand clear at Location facing Yaw (flat street, nothing in the way, room in
	 *  front of the door). */
	static bool SiteIsClear(UWorld* World, const FVector& Location, float Yaw);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Local XY (from the centre, X forward) at world height Z -> world. */
	FVector W(float LocalX, float LocalY, float Z) const;
	float GroundAt(float LocalX, float LocalY) const;
	/** One instance of a mesh (a kit piece name like SM_Wall_Concrete_2x3, or a full object path). */
	void Add(const FString& Piece, const FVector& WorldPos, const FRotator& Rot, const FVector& Scale, bool bShadow = true, bool bCollide = true);
	/** A run of wall tiles along a line, two-sided (a face outside, a face inside). Opening: the tile index that gets
	 *  OpenPiece (a door or a window) instead of plain wall (-1 = none). */
	void WallRun(float NormalYaw, const FVector2D& Normal, const FVector2D& Tangent, float Offset, int32 Tiles, int32 Opening, const TCHAR* OpenPiece, bool bTwoSided = true);
	/** The infected inside, once the player comes near. */
	void Populate();

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	float FloorZ = 0.f;
	float BaseZ = 0.f;
	float WallScale = 1.f;
	int32 DoorTile = 2;
	int32 InnerDoorTile = 4;
	bool bBuilt = false;
	bool bPopulated = false;
	int32 PopulateTries = 0;
	/** Path checks that failed in a row, each from a different spot (the house stands somewhere nobody can walk in). */
	int32 UnreachableChecks = 0;
	FVector LastFailFrom = FVector(1e9f);
	/** A path from the street to the door has been found (the house stays). */
	bool bReachable = false;
	/** Failed too often: goes as soon as nobody is looking at it. */
	bool bAbandonPending = false;
	/** The guard is placed one a frame (no hitch from four to six spawns at once). */
	int32 PopulateCount = 0;
	int32 PopulateIndex = 0;
	int32 PopulateSpawned = 0;
	int32 SpecialType = 0;
	void SpawnNextLurker();
	/** Groans and screams, loaded once with the house (never mid-fight). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class USoundBase>> Groans;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class USoundBase>> Screams;
	/** The infected placed inside (the house groans through its walls while any are still up). */
	TArray<TWeakObjectPtr<class AZSZombieBase>> Lurkers;
	float GroanTimer = 2.f;
	/** Muffled, through-the-wall sound for the groans. */
	UPROPERTY(Transient)
	TObjectPtr<class USoundAttenuation> Muffle;
	/** The player is near enough to see the lights flicker. */
	bool bNear = false;
	/** The crate, locker and valuables inside (removed with the house if it turns out unreachable). */
	TArray<TWeakObjectPtr<AActor>> LootActors;
	/** Can the player walk in? False after repeated failed paths from the door to the player. */
	bool CheckReachable(const APawn* Player);
	/** Takes the house and everything in it away (an unreachable site). */
	void Abandon();
	bool bVisited = false;
	float CheckTimer = 0.f;
	float FlickerTime = 0.f;
};
