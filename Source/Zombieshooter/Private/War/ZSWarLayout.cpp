#include "War/ZSWarLayout.h"

namespace ZSWarLayout
{
	namespace
	{
		const FCrater GCraters[] = {
			// The rubble field round the drop zone and the road up to the gate: the bombing's worst.
			{ -17600.f, 1600.f, 620.f, 150.f }, { -14200.f, -2600.f, 540.f, 130.f }, { -12800.f, 1300.f, 700.f, 170.f },
			{ -18600.f, -2300.f, 820.f, 190.f }, { -13300.f, 3600.f, 480.f, 110.f }, { -11500.f, -1200.f, 430.f, 100.f },
			{ -16400.f, 4300.f, 900.f, 200.f }, { -20500.f, 500.f, 760.f, 160.f }, { -15200.f, -5200.f, 640.f, 140.f },
			// In the street, and the square, and the plaza (shallow: the cobbles took it).
			{ -6400.f, 380.f, 420.f, 90.f }, { -2600.f, -350.f, 330.f, 70.f }, { 1100.f, 300.f, 520.f, 110.f },
			{ -400.f, 2400.f, 380.f, 80.f }, { 2300.f, -1900.f, 360.f, 80.f }, { 4900.f, -300.f, 400.f, 85.f },
			{ 9200.f, 450.f, 450.f, 95.f }, { 12500.f, -1700.f, 520.f, 100.f }, { 14600.f, 1900.f, 430.f, 90.f },
		};
	}

	TArrayView<const FCrater> Craters()
	{
		return GCraters;
	}

	float RoadMid(float X)
	{
		(void)X;
		return 0.f;
	}

	float RoadDistance(float X, float Y)
	{
		const float AY = FMath::Abs(Y);
		// The main street, from the rubble field in the south up to the cathedral's steps.
		float D = (X < CathedralX - 1300.f) ? FMath::Max(0.f, AY - StreetHalfWidth) : 1.e6f;
		// The cross streets (out to the edge of the town).
		if (AY < CityHalfY)
		{
			D = FMath::Min(D, FMath::Max(0.f, FMath::Min(FMath::Abs(X - CrossSouthX), FMath::Abs(X - CrossNorthX)) - CrossHalfWidth));
		}
		// The square and the plaza.
		const float SqX = FMath::Max(0.f, FMath::Max(SquareSouthX - X, X - SquareNorthX));
		D = FMath::Min(D, FMath::Max(SqX, FMath::Max(0.f, AY - SquareHalfY)));
		const float PlX = FMath::Max(0.f, FMath::Max(RowsNorth - X, X - (CathedralX - 1300.f)));
		D = FMath::Min(D, FMath::Max(PlX, FMath::Max(0.f, AY - PlazaHalfY)));
		return D;
	}

	/** The old road out from the gate across the bombed ground south of the town, to the drop zone and past it: paved,
	 *  broken up in patches (a review: the approach read as a flat dirt parade ground, no road, no kerb). 0 .. 1. */
	static float OldRoad(float X, float Y)
	{
		if (X < float(DropZone.X) - 3500.f || X > float(Checkpoint.X) + 300.f)
		{
			return 0.f;
		}
		const float Ends = FMath::SmoothStep(float(DropZone.X) - 3500.f, float(DropZone.X) - 2000.f, X);
		const float Across = 1.f - FMath::SmoothStep(360.f, 560.f, FMath::Abs(Y + 150.f));
		const float Broken = FMath::SmoothStep(-0.2f, 0.25f, FMath::PerlinNoise2D(FVector2D(X / 850.f + 2.7f, Y / 850.f + 8.1f)));
		return Ends * Across * (0.3f + 0.7f * Broken);
	}

	float Cobbles(float X, float Y)
	{
		// The old town's paving: the street from the gate north, the square, the plaza. The cross streets too, near
		// the main street. Mud has been trodden over all of it (the material breaks it up).
		const float InTown = FMath::SmoothStep(float(Checkpoint.X) - 1200.f, float(Checkpoint.X) + 600.f, X);
		const float Street = (1.f - FMath::SmoothStep(StreetHalfWidth - 350.f, StreetHalfWidth + 50.f, FMath::Abs(Y))) * InTown;
		const float AY = FMath::Abs(Y);
		const float Square = (X > SquareSouthX - 200.f && X < SquareNorthX + 200.f) ? 1.f - FMath::SmoothStep(SquareHalfY - 500.f, SquareHalfY, AY) : 0.f;
		const float Plaza = (X > RowsNorth - 300.f && X < CathedralX) ? 1.f - FMath::SmoothStep(PlazaHalfY - 500.f, PlazaHalfY, AY) : 0.f;
		const float CrossD = FMath::Min(FMath::Abs(X - CrossSouthX), FMath::Abs(X - CrossNorthX));
		const float Cross = (1.f - FMath::SmoothStep(CrossHalfWidth - 250.f, CrossHalfWidth, CrossD)) * (1.f - FMath::SmoothStep(4000.f, 6000.f, AY));
		return FMath::Clamp(FMath::Max(FMath::Max(FMath::Max(Street, Square), FMath::Max(Plaza, Cross)), OldRoad(X, Y)), 0.f, 1.f);
	}

	float Rubble(float X, float Y)
	{
		// Brick dust and broken stone: thick along the house fronts (what fell off them), over the outskirts south of
		// the gate, and in a broad patchy mottle everywhere else.
		const float AY = FMath::Abs(Y);
		const bool bRowX = X > RowsSouth && X < RowsNorth;
		const float Fronts = bRowX ? FMath::SmoothStep(StreetHalfWidth - 600.f, StreetHalfWidth - 50.f, AY) * (1.f - FMath::SmoothStep(StreetHalfWidth + 2500.f, StreetHalfWidth + 4500.f, AY)) : 0.f;
		const float Outskirts = 1.f - FMath::SmoothStep(float(Checkpoint.X) - 1500.f, float(Checkpoint.X) + 500.f, X);
		const float Patch = FMath::SmoothStep(0.05f, 0.5f, FMath::PerlinNoise2D(FVector2D(X / 2600.f + 4.1f, Y / 2600.f - 1.3f)));
		float R = FMath::Max(Fronts * 0.85f, Outskirts * (0.45f + 0.5f * Patch));
		R = FMath::Max(R, Patch * 0.4f);
		// Past the town's edge: nothing but rubble.
		const float OutX = FMath::Max(0.f, FMath::Abs(X) - CityHalfX), OutY = FMath::Max(0.f, FMath::Abs(Y) - CityHalfY);
		R = FMath::Max(R, 0.85f * FMath::SmoothStep(0.f, 3000.f, FMath::Max(OutX, OutY)));
		// (Thinner on the old road: it has been driven over since.)
		R *= 1.f - 0.55f * OldRoad(X, Y);
		// Crater rims are thrown-up rubble.
		for (const FCrater& C : GCraters)
		{
			const float D = FVector2D::Distance(FVector2D(X, Y), FVector2D(C.X, C.Y));
			R = FMath::Max(R, 0.9f * (1.f - FMath::SmoothStep(C.Radius * 0.6f, C.Radius * 1.6f, D)));
		}
		return FMath::Clamp(R, 0.f, 1.f);
	}

	float Wet(float X, float Y)
	{
		// Water stands in the wheel and track ruts either side of the street's crown, in the shell holes, and in
		// scattered low patches over the mud (the material's own mask decides the puddles' shapes inside this).
		const float AY = FMath::Abs(Y);
		const bool bStreet = X < CathedralX - 1300.f;
		const float Ruts = bStreet ? (1.f - FMath::SmoothStep(120.f, 380.f, FMath::Abs(AY - 520.f))) * 0.85f : 0.f;
		const float Gutters = bStreet && X > Checkpoint.X ? (1.f - FMath::SmoothStep(80.f, 300.f, FMath::Abs(AY - (StreetHalfWidth - 250.f)))) * 0.6f : 0.f;
		float W = FMath::Max(Ruts, Gutters);
		W = FMath::Max(W, 0.35f + 0.25f * FMath::PerlinNoise2D(FVector2D(X / 1800.f - 6.2f, Y / 1800.f + 2.7f)));
		for (const FCrater& C : GCraters)
		{
			const float D = FVector2D::Distance(FVector2D(X, Y), FVector2D(C.X, C.Y));
			W = FMath::Max(W, 1.f - FMath::SmoothStep(C.Radius * 0.25f, C.Radius * 0.7f, D));
		}
		// The square's low south-west corner floods.
		W = FMath::Max(W, 0.9f * (1.f - FMath::SmoothStep(400.f, 1400.f, float(FVector2D::Distance(FVector2D(X, Y), FVector2D(-700.f, -2600.f))))));
		return FMath::Clamp(W, 0.f, 1.f);
	}

	bool IsKeptClear(float X, float Y)
	{
		const float AY = FMath::Abs(Y);
		if (FVector2D::Distance(FVector2D(X, Y), DropZone) < 1800.f || FVector2D::Distance(FVector2D(X, Y), LandingZone) < 1500.f)
		{
			return true;
		}
		// The street's middle 9 m, the cross streets' middles, the middle of the square and the plaza.
		if (X < CathedralX - 1300.f && AY < 450.f)
		{
			return true;
		}
		if (FMath::Min(FMath::Abs(X - CrossSouthX), FMath::Abs(X - CrossNorthX)) < 300.f && AY < 6000.f)
		{
			return true;
		}
		return FVector2D::Distance(FVector2D(X, Y), FVector2D(700.f, 0.f)) < 900.f;
	}
}
