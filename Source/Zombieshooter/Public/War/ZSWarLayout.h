#pragma once

#include "CoreMinimal.h"

/**
 * Where things are on 1947's first map (cm; +X is north, +Y is east): the old town of a German city, wrecked - one
 * long main street between rows of four- and five-storey houses, some standing, some gutted, some gone to rubble; a
 * market square half way up it; a broken cathedral at its north end. Built when the level starts by AZSWarTown from
 * the owner's KitBash3D World War 2 kit and the Post-Apocalyptic City pack. One place, so the terrain, the town, the
 * mission, the briefing map and the tests agree.
 *
 *   south                                                                                                   north
 *   drop zone (rubble field) -> checkpoint gate -> street -> cross street -> SQUARE (flak) -> cross street -> plaza (LZ) -> cathedral
 */
namespace ZSWarLayout
{
	/** The terrain is a square round the origin. */
	inline constexpr float MapHalfSize = 36000.f;
	/** The built-up area (level ground; rubble wasteland rising past it). */
	inline constexpr float CityHalfX = 21000.f;
	inline constexpr float CityHalfY = 16000.f;
	/** The main street runs south to north along Y = 0: facade to facade, 23 m. */
	inline constexpr float StreetHalfWidth = 1150.f;
	/** Where the rows of houses begin (just north of the checkpoint gate) and end (the cathedral plaza). */
	inline constexpr float RowsSouth = -8300.f;
	inline constexpr float RowsNorth = 11800.f;
	/** The two cross streets (east-west), and their half width. */
	inline constexpr float CrossSouthX = -4700.f;
	inline constexpr float CrossNorthX = 6700.f;
	inline constexpr float CrossHalfWidth = 650.f;
	/** The market square: the street opens out to either side between these. */
	inline constexpr float SquareSouthX = -1600.f;
	inline constexpr float SquareNorthX = 3000.f;
	inline constexpr float SquareHalfY = 3300.f;
	/** The cathedral plaza's half width, and the cathedral (its doors face south down the street). */
	inline constexpr float PlazaHalfY = 3200.f;
	inline constexpr float CathedralX = 17400.f;
	inline constexpr float CathedralScale = 1.35f;

	/** Where the squad drops in: the rubble field south of the gate, 60 m short of it. */
	inline const FVector2D DropZone(-15800.f, -400.f);
	/** The checkpoint gate across the street at the old town's south edge. */
	inline const FVector2D Checkpoint(-9900.f, 0.f);
	/** The two flak guns, either side of the street on the market square. */
	inline const FVector2D FlakA(600.f, -2500.f);
	inline const FVector2D FlakB(1700.f, 2600.f);
	/** Where the ship comes back for the squad: the cathedral plaza. */
	inline const FVector2D LandingZone(13700.f, 0.f);
	/** Where the other side's reinforcements come down from: behind the cathedral, and along the north cross street. */
	inline const FVector2D ReinforceNorth(16000.f, 6500.f);
	inline const FVector2D ReinforceEast(CrossNorthX, 9500.f);

	/** Round 4 (the owner: "a cutoff in the middle", "I get caught and stuck"): two more ways through the line of the gate,
	 *  either side of it, wide enough for a tank, rubble pushed back into ramps either side (zs.War.OpenMap). */
	inline const FVector2D WestCrossing(-9900.f, -6600.f);
	inline const FVector2D EastCrossing(-9900.f, 5400.f);
	inline constexpr float CrossingHalfWidth = 600.f;
	inline constexpr float CrossingHalfLength = 1500.f;   // (south to north through the line: the checkpoint's floor is 20 m deep)

	/** The main street's middle (Y) at a given X (it runs straight). */
	ZOMBIESHOOTER_API float RoadMid(float X);
	/** Distance (cm) from a point to the nearest street (the main street, a cross street) or open place (the square,
	 *  the plaza): 0 inside one. */
	ZOMBIESHOOTER_API float RoadDistance(float X, float Y);
	/** The cobbled ground: the old town's street, the square, the plaza. 0..1. */
	ZOMBIESHOOTER_API float Cobbles(float X, float Y);
	/** Broken ground: brick dust, gravel and rubble (the outskirts, along the house fronts, the wrecked lots). 0..1. */
	ZOMBIESHOOTER_API float Rubble(float X, float Y);
	/** Where water stands after the rain: the ruts down the street, the shell holes, the low corners. 0..1. */
	ZOMBIESHOOTER_API float Wet(float X, float Y);
	/** Kept clear of scattered rubble: the streets' middles, the square, the plaza, the drop zone. */
	ZOMBIESHOOTER_API bool IsKeptClear(float X, float Y);

	/** A shell hole: where, how wide (radius, cm), how deep (cm). */
	struct FCrater { float X, Y, Radius, Depth; };
	ZOMBIESHOOTER_API TArrayView<const FCrater> Craters();
}
