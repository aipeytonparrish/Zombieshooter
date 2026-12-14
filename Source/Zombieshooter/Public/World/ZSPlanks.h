#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;

namespace ZSPlanks
{
	/**
	 * Turn a board component into a real wooden plank from the post-apocalyptic pack (weathered boards with proper UVs,
	 * not a stretched cube). The board is described the way the old cube boards were: Length across the opening
	 * (component Y), Height up (Z), Thickness out (X), centred on Loc with Rot. Leaves the component alone and returns
	 * false when the pack isn't installed, so the caller can fall back to a cube.
	 */
	ZOMBIESHOOTER_API bool MakePlank(UStaticMeshComponent* Board, float Length, float Height, float Thickness, const FVector& Loc, const FRotator& Rot, FRandomStream& Rand);

	/**
	 * Throw a copy of a board with physics: the copy rides on an invisible box body the size of the board (the plank
	 * meshes carry no collision of their own). It only hits the world - not pawns, the camera or bullets - and is
	 * destroyed after LifeSeconds. The original board is left as it is (hide it).
	 */
	ZOMBIESHOOTER_API void Fling(AActor* Owner, UStaticMeshComponent* Board, const FVector& Velocity, const FVector& AngularDegrees, float LifeSeconds);
}
