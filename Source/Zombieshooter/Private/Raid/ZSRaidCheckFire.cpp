// Bystanders in a fight: whose round was meant for whom, and who gets down. (The owner, 2 January 2027: "I'm hitting civilians way too
// easy ... I don't know how to get around not hitting the civilians while trying to kill the bad guys." Both of his games in Kuwait had
// ended with one stray round in one of a street full of people.) The rule stays: whoever goes on shooting into them has lost.

#include "Raid/ZSGameMode_Raid.h"
#include "Core/ZSCost.h"
#include "Core/ZSGameUserSettings.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSStreetLife.h"
#include "Zombieshooter.h"
#include "Weapons/ZSWeaponTypes.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarRaidNearMiss(TEXT("zs.Raid.NearMiss"), 1,
	TEXT("Raid: 1 = a round meant for an armed man goes past a bystander behind or beside him, who throws himself down. 0 = it strikes him."));
static TAutoConsoleVariable<int32> CVarRaidFireLanes(TEXT("zs.Raid.FireLanes"), 1,
	TEXT("Raid: 1 = people between you and the men you fight, or just behind those, get down. 0 = they run where they like."));

static TAutoConsoleVariable<int32> CVarRaidStrayTest(TEXT("zs.Raid.StrayTest"), 0,
	TEXT("Tests: so many rounds on paper, seven times a second, at every armed man the player can see within 120 m, each a degree or so off as a person's are: how many would strike a bystander (in the log at the end of each ten seconds)."));

namespace
{
	int32 GStray[4] = { 0, 0, 0, 0 };      // (rounds, on him, a bystander struck, a bystander spared)
	double GStrayAt = 0.0;
}

bool AZSGameMode_Raid::IsHardcoreNow()
{
	static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore"));
	const int32 K = V ? V->GetInt() : -1;
	return K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K > 0;
}

int32 AZSGameMode_Raid::CheckFiresAllowed()
{
	static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.CheckFires"));
	const int32 N = V ? V->GetInt() : -1;
	return N >= 0 ? N : IsHardcoreNow() ? 2 : 3;
}

bool AZSGameMode_Raid::MayStillWarn() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return GS && (GS->CivilianHitsByYou < CheckFiresAllowed() || GetWorld()->GetTimeSeconds() - LastCivilianHitByYou < 1.0);
}

bool AZSGameMode_Raid::RoundGoesBy(const FVector& From, const FVector& Dir, float ToBystander) const
{
	if (CVarRaidNearMiss.GetValueOnGameThread() == 0) { return false; }
	const double Now = GetWorld()->GetTimeSeconds();
	auto MeantFor = [&](const FVector& Chest)
	{
		const double Along = (Chest - From) | Dir;
		// (A man who stands in front of the gunman is in the way of it; one at his shoulder, or anywhere behind him, is not what was shot at.)
		if (Along < 50.0 || Along > ToBystander + 160.0) { return false; }
		return FVector::DistSquared(From + Dir * Along, Chest) < FMath::Square(120.0 + 0.012 * Along);
	};
	bool bBy = false;
	for (const AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(GetWorld()))
	{
		if (S->Team != EZSRaidTeam::Hostile || !(S->IsFit() || (!S->IsAlive() && Now - S->GetDeathTime() < 1.5))) { continue; }
		// (Just killed, he lies where he stood a moment ago.)
		if (MeantFor(S->IsFit() ? S->GetChestLocation() : S->GetActorLocation() + FVector(0.0, 0.0, 30.0))) { bBy = true; break; }
	}
	if (const AZSGameState_Raid* State = GetGameState<AZSGameState_Raid>(); !bBy && State)
	{
		if (const AActor* Named = State->OpsNamed.Get(); Named && MeantFor(Named->GetActorLocation() + FVector(0.0, 0.0, 35.0))) { bBy = true; }
	}
	if (AZSGameState_Raid* State = GetGameState<AZSGameState_Raid>(); bBy && State)
	{
		++State->NearMisses;
		if (CVarRaidStrayTest.GetValueOnGameThread() == 0) { UE_LOG(LogZS, Log, TEXT("Raid: a round of yours goes past a bystander at %.0f m."), ToBystander / 100.f); }
	}
	return bBy;
}

void AZSGameMode_Raid::TickFireLanes(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("lanes"));
	LaneCheck -= DeltaSeconds;
	if (LaneCheck > 0.f) { return; }
	LaneCheck = 0.15f;
#if !UE_BUILD_SHIPPING
	if (CVarRaidFireLanes.GetValueOnGameThread() == 0) { StrayTest(); }
#endif
	if (CVarRaidFireLanes.GetValueOnGameThread() == 0) { return; }
	AZSStreetLife* Street = AZSStreetLife::Get(GetWorld());
	if ((!Street && Civilians.IsEmpty()) || IsMissionOver()) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me) { return; }
	const FVector2D Eye(Me->GetActorLocation());
	TArray<TPair<double, FVector2D>, TInlineAllocator<32>> Foes;
	for (const AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(GetWorld()))
	{
		if (S->Team != EZSRaidTeam::Hostile || !S->IsFit() || S->GetState() != EZSRaidState::Combat) { continue; }
		const FVector2D At(S->GetActorLocation());
		const double D = FVector2D::DistSquared(At, Eye);
		if (D < FMath::Square(16000.0)) { Foes.Emplace(D, At); }
	}
	Foes.Sort([](const TPair<double, FVector2D>& A, const TPair<double, FVector2D>& B) { return A.Key < B.Key; });
	TArray<AZSStreetLife::FLane> Lanes;
	for (int32 i = 0; i < FMath::Min(10, Foes.Num()); ++i)
	{
		const FVector2D Way = (Foes[i].Value - Eye).GetSafeNormal();
		Lanes.Add({ Eye, Foes[i].Value + Way * 1500.0 });
	}
	for (AZSRaidCivilian* C : Civilians)
	{
		if (!C || !C->IsAlive() || C->bCaptive || IsQuarry(C)) { continue; }
		const FVector2D P(C->GetActorLocation());
		for (const AZSStreetLife::FLane& L : Lanes)
		{
			const FVector2D AB = L.B - L.A;
			const double T = FMath::Clamp(((P - L.A) | AB) / FMath::Max(1.0, AB.SizeSquared()), 0.0, 1.0);
			if (FVector2D::DistSquared(P, L.A + AB * T) < FMath::Square(190.0)) { C->GetLow(); break; }
		}
	}
	if (Street) { Street->SetLanes(MoveTemp(Lanes)); }
#if !UE_BUILD_SHIPPING
	StrayTest();
#endif
}

#if !UE_BUILD_SHIPPING
void AZSGameMode_Raid::StrayTest()
{
	const int32 N = CVarRaidStrayTest.GetValueOnGameThread();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AZSStreetLife* Street = AZSStreetLife::Get(GetWorld());
	if (N <= 0 || !Street || !PC || !PC->PlayerCameraManager || !PC->GetPawn()) { return; }
	const FVector Eye = PC->GetPawn()->GetPawnViewLocation();
	for (const AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(GetWorld()))
	{
		if (S->Team != EZSRaidTeam::Hostile || !S->IsFit() || S->GetState() != EZSRaidState::Combat) { continue; }
		const FVector At = S->GetChestLocation();
		if (FVector::DistSquared(At, Eye) > FMath::Square(12000.0)) { continue; }
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSStrayTest), false, PC->GetPawn());
		FHitResult Wall;
		if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, At, ECC_Visibility, Q) && Wall.GetActor() != S) { continue; }
		for (int32 i = 0; i < N; ++i)
		{
			// (Two in three within a degree of his chest.)
			const float Off = 1.f * FMath::Sqrt(-2.f * FMath::Loge(FMath::Max(1.e-6f, FMath::FRand()))) * 0.7f;
			const FVector Dir = FMath::VRandCone((At - Eye).GetSafeNormal(), 0.0001f).RotateAngleAxis(Off, FVector::CrossProduct(At - Eye, FMath::VRand()).GetSafeNormal());
			FHitResult Hit, Passer;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 30000.0, ZS_TRACE_WEAPON, Q);
			++GStray[0];
			int32 Who = INDEX_NONE;
			if (Street->TraceBody(Eye, Dir, bHit ? Hit.Distance : 30000.f, Passer, Who)) { ++GStray[RoundGoesBy(Eye, Dir, Passer.Distance) ? 3 : 2]; }
			else if (bHit && Cast<AZSRaidCivilian>(Hit.GetActor())) { ++GStray[RoundGoesBy(Eye, Dir, Hit.Distance) ? 3 : 2]; }
			else if (bHit && Hit.GetActor() == S) { ++GStray[1]; }
		}
	}
	if (const double Now = GetWorld()->GetTimeSeconds(); Now > GStrayAt + 10.0 || Now < GStrayAt - 20.0)
	{
		GStrayAt = Now;
		UE_LOG(LogZS, Log, TEXT("STRAY: %d rounds on paper so far: %d on the man, %d in a bystander (%.1f in a hundred), %d would have been and went by."), GStray[0], GStray[1], GStray[2], GStray[2] * 100.0 / FMath::Max(1, GStray[0]), GStray[3]);
	}
}
#endif
