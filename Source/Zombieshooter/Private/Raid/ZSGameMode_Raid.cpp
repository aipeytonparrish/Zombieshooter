#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Profile/ZSProfileSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Zombieshooter.h"

AZSGameMode_Raid::AZSGameMode_Raid()
{
	GameStateClass = AZSGameState_Raid::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void AZSGameMode_Raid::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The ground first: it has to be there (with collision) before the player is placed on it.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();
	}
	// The drop-off: behind the ridge, facing north toward the compound.
	const FVector Start = AZSRaidTerrain::OnGround(ZSRaidLayout::DropOff, 110.f);
	RaidStart = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Start, FRotator::ZeroRotator, Params);
	UE_LOG(LogZS, Log, TEXT("Raid: Operation Ember Tide. Start at %s."), *Start.ToCompactString());
}

AActor* AZSGameMode_Raid::ChoosePlayerStart_Implementation(AController* Player)
{
	if (RaidStart)
	{
		return RaidStart;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void AZSGameMode_Raid::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->MissionTime += DeltaSeconds;
	}
#if !UE_BUILD_SHIPPING
	// Once, when the NavMesh has finished building (or after 45 s): say whether it reached the ground (the tests read
	// this line).
	UNavigationSystemV1* Nav = bNavChecked ? nullptr : FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const float Time = GetWorld()->GetTimeSeconds();
	if (!bNavChecked && Time > 3.f && (Time > 45.f || !Nav || !Nav->IsNavigationBuildInProgress()))
	{
		bNavChecked = true;
		int32 Found = 0;
		const FVector2D Probes[] = { ZSRaidLayout::DropOff, ZSRaidLayout::Extraction, FVector2D(-5200.f, 0.f), FVector2D(-13500.f, 600.f) };
		if (Nav)
		{
			for (const FVector2D& P : Probes)
			{
				FNavLocation Loc;
				Found += Nav->ProjectPointToNavigation(AZSRaidTerrain::OnGround(P), Loc, FVector(300.f, 300.f, 400.f)) ? 1 : 0;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid: NavMesh under %d of %d probe points (%.1f s in)."), Found, int32(UE_ARRAY_COUNT(Probes)), Time);
	}
#endif
}

TArray<FZSInventoryWeapon> AZSGameMode_Raid::GetLoadoutWeapons() const
{
	TArray<FZSInventoryWeapon> Out;
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		const FZSLoadout Loadout = Profile->GetLoadout(Profile->GetActiveLoadoutIndex());
		for (const FGuid& Id : { Loadout.Primary, Loadout.Secondary })
		{
			if (const FZSInventoryWeapon* W = Id.IsValid() ? Profile->FindWeapon(Id) : nullptr)
			{
				Out.Add(*W);
			}
		}
	}
	return Out;
}
