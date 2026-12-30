// "ZSRaid pinch R": is there anywhere within R metres of the player that he can get into and not get out of again? Every 20 cm,
// on every surface a man's capsule fits on (floors, desks, sacks, wall tops), which neighbours he can step, drop or jump to;
// what can be reached from where he stands, but not left, is a trap. Tests only.
#include "Raid/ZSGameMode_Raid.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Movement/ZSMovementComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Zombieshooter.h"

#if !UE_BUILD_SHIPPING

void AZSGameMode_Raid::TestPinch(AZSPlayerCharacter* Char, float Metres)
{
	const UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
	if (!Move) { return; }
	UWorld* W = GetWorld();
	constexpr float Cell = 20.f;
	const float R = Char->GetCapsuleComponent()->GetScaledCapsuleRadius(), Tall = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Low = FMath::Max(R, Move->GetCrouchedHalfHeight());
	const float Leap = Move->GetMaxJumpHeight() * 0.92f, StepUp = Move->MaxStepHeight;
	const FCollisionShape Stood = FCollisionShape::MakeCapsule(R - 2.f, Tall - 2.f), Bent = FCollisionShape::MakeCapsule(R - 2.f, Low - 2.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidPinch), false, Char);
	for (const AZSRaidSoldier* S : Soldiers) { if (S) { Q.AddIgnoredActor(S); } }
	const FVector Mid = Char->GetActorLocation();
	const int32 N = FMath::Clamp(FMath::CeilToInt(Metres * 100.f / Cell), 2, 150), Side = 2 * N + 1;
	struct FSpot { FVector P; bool bTall; };
	TArray<FSpot> Spots;
	TArray<TArray<int32>> At;
	At.SetNum(Side * Side);
	for (int32 y = 0; y < Side; ++y)
	{
		for (int32 x = 0; x < Side; ++x)
		{
			const FVector2D P(Mid.X + (x - N) * Cell, Mid.Y + (y - N) * Cell);
			const float Ground = AZSRaidTerrain::HeightAt(P.X, P.Y);
			float Z = Ground + 1000.f, Last = 1.e9f;
			for (int32 k = 0; k < 24 && Z > Ground - 40.f; ++k)
			{
				// (A little ball, not a line: his feet do not fall into a gap between two sacks.)
				FHitResult Hit;
				if (!W->SweepSingleByChannel(Hit, FVector(P, Z), FVector(P, Ground - 60.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(9.f), Q)) { break; }
				if (Hit.bStartPenetrating) { Z -= 12.f; continue; }
				const float On = Hit.Location.Z - 9.f;
				Z = On - 14.f;
				if (Hit.ImpactNormal.Z < 0.6f || Last - On < 12.f) { continue; }
				if (W->OverlapBlockingTestByChannel(FVector(P, On + Low + 4.f), FQuat::Identity, ECC_Pawn, Bent, Q)) { continue; }
				Last = On;
				const bool bTall = !W->OverlapBlockingTestByChannel(FVector(P, On + Tall + 4.f), FQuat::Identity, ECC_Pawn, Stood, Q);
				At[y * Side + x].Add(Spots.Add({ FVector(P, On), bTall }));
			}
		}
	}
	TArray<TArray<int32>> To, From;
	To.SetNum(Spots.Num());
	From.SetNum(Spots.Num());
	auto Clear = [&](const FVector& A, const FVector& B, float Half, const FCollisionShape& Shape)
	{
		FHitResult Hit;
		return !W->SweepSingleByChannel(Hit, A + FVector(0.f, 0.f, Half), B + FVector(0.f, 0.f, Half), FQuat::Identity, ECC_Pawn, Shape, Q);
	};
	for (int32 y = 0; y < Side; ++y)
	{
		for (int32 x = 0; x < Side; ++x)
		{
			for (const int32 i : At[y * Side + x])
			{
				for (int32 d = 0; d < 8; ++d)
				{
					static const int32 DX[] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[] = { 0, 0, 1, -1, 1, -1, 1, -1 };
					const int32 X2 = x + DX[d], Y2 = y + DY[d];
					if (X2 < 0 || Y2 < 0 || X2 >= Side || Y2 >= Side) { continue; }
					for (const int32 j : At[Y2 * Side + X2])
					{
						const FVector A = Spots[i].P, B = Spots[j].P;
						const float Up = B.Z - A.Z;
						const bool bJump = Up > StepUp;
						if (Up > Leap || (bJump && !Spots[i].bTall)) { continue; }
						const float Z = FMath::Max(A.Z, B.Z) + 5.f;
						if (bJump && !Clear(FVector(A.X, A.Y, A.Z + 5.f), FVector(A.X, A.Y, Z), Low, Bent)) { continue; }
						if (!Clear(FVector(A.X, A.Y, Z), FVector(B.X, B.Y, Z), Low, Bent) || (Up < -StepUp && !Clear(FVector(B.X, B.Y, Z), FVector(B.X, B.Y, B.Z + 5.f), Low, Bent))) { continue; }
						To[i].Add(j);
						From[j].Add(i);
					}
				}
			}
		}
	}
	int32 Start = INDEX_NONE;
	float Best = 1.e9f;
	const FVector Feet = Mid - FVector(0.f, 0.f, Tall);
	for (int32 i = 0; i < Spots.Num(); ++i) { const float D = FVector::Dist(Spots[i].P, Feet); if (D < Best) { Best = D; Start = i; } }
	if (Start == INDEX_NONE) { return; }
	auto Flood = [&](const TArray<TArray<int32>>& Ways)
	{
		TBitArray<> Seen(false, Spots.Num());
		TArray<int32> Open = { Start };
		Seen[Start] = true;
		while (Open.Num())
		{
			const int32 i = Open.Pop();
			for (const int32 j : Ways[i]) { if (!Seen[j]) { Seen[j] = true; Open.Add(j); } }
		}
		return Seen;
	};
	const TBitArray<> In = Flood(To), Out = Flood(From);
	int32 Reached = 0, Traps = 0;
	TArray<FVector> Told;
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		Reached += In[i] ? 1 : 0;
		if (!In[i] || Out[i]) { continue; }
		++Traps;
		if (Told.ContainsByPredicate([&](const FVector& T) { return FVector::Dist(T, Spots[i].P) < 100.f; })) { continue; }
		Told.Add(Spots[i].P);
		UE_LOG(LogZS, Log, TEXT("Raid pinch: TRAP at %s (%s)."), *Spots[i].P.ToCompactString(), Spots[i].bTall ? TEXT("he can stand") : TEXT("only bent"));
	}
	UE_LOG(LogZS, Log, TEXT("Raid pinch: %.0f m round %s: %d places to stand, %d within reach, %d in %d traps (jump %.0f cm, step %.0f cm)."), Metres, *Feet.ToCompactString(), Spots.Num(), Reached, Traps, Told.Num(), Leap, StepUp);
}

#endif
