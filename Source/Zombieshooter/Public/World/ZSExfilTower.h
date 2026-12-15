#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSExfilTower.generated.h"

class UInstancedStaticMeshComponent;

/**
 * The exfil building at the LZ: a two-storey concrete block with a flat roof behind a waist-high parapet, reached by
 * two steel ramps up its sides. The ramps are the only ways up, so holding the roof for the exfil is a fight at two
 * choke points. Built at run start round its location from the owner's industrial kit (one instanced mesh per piece),
 * facing its forward (+X): the ramps start on that side, toward the city.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSExfilTower : public AActor
{
	GENERATED_BODY()

public:
	AZSExfilTower();

	/** Builds it on the ground under its location. False if the kit isn't in the project (nothing is built then). */
	bool Build();
	bool IsBuilt() const { return bBuilt; }
	float GetRoofZ() const { return RoofZ; }
	/** A spot on the roof, from its centre (local X forward, Y right), at roof level. */
	FVector RoofPoint(float LocalX, float LocalY) const;
	/** The bottom of a ramp (Side -1 = left, +1 = right), on the ground. */
	FVector RampFoot(int32 Side) const;
	/** On the roof or a ramp's top landing: where the exfil hold counts. Takes a pawn's (capsule centre) location. */
	bool IsInHoldZone(const FVector& PawnLocation) const;

	/** Half the building's width (12 x 12 m). */
	static constexpr float Half = 600.f;
	/** Each ramp's run along the wall, ground to roof. */
	static constexpr float RampRun = 1200.f;

	/** True if a tower this size would stand clear at Location (flat ground, nothing in the way). OutGroundZ: its ground. */
	static bool SiteIsClear(UWorld* World, const FVector& Location, float Yaw, float& OutGroundZ);

private:
	/** Local XY (from the centre, X forward) at world height Z -> world. */
	FVector W(float LocalX, float LocalY, float Z) const;
	float GroundAt(float LocalX, float LocalY) const;
	/** A ruin, wreck or prop round the building, if its spot is flat and free. */
	bool PlaceRuin(const FString& Path, float LocalX, float LocalY, float YawOffset);
	void BuildSurroundings();
	/** One instance of a mesh (a kit piece name like SM_Wall_Concrete_2x3, or a full object path). */
	void Add(const FString& Piece, const FVector& WorldPos, const FRotator& Rot, const FVector& Scale, bool bShadow = true, bool bCollide = true);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	float RoofZ = 0.f;
	float BaseZ = 0.f;
	float RampFootZ[2] = { 0.f, 0.f };
	bool bBuilt = false;
};
