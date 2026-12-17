#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Profile/ZSProfileSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Components/CapsuleComponent.h"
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
	if (DevTurnLeft != 0.f)
	{
		// "ZSRaid turn": swing the first player's view.
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const float Step = FMath::Sign(DevTurnLeft) * FMath::Min(FMath::Abs(DevTurnLeft), FMath::Abs(DevTurnRate) * DeltaSeconds);
		DevTurnLeft = PC ? DevTurnLeft - Step : 0.f;
		if (PC)
		{
			PC->SetControlRotation(PC->GetControlRotation() + FRotator(0.f, Step, 0.f));
		}
	}
#endif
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

void AZSGameMode_Raid::DevCommand(AZSPlayerController* PC, const FString& What, float A, float B, float C)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Char = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!Char)
	{
		return;
	}
	if (What == TEXT("where"))
	{
		// Where the player stands, how far above the ground function, and how fast (tests: fell through? moving?).
		const FVector L = Char->GetActorLocation();
		const UZSMovementComponent* Move = Char->GetZSMovement();
		UE_LOG(LogZS, Log, TEXT("Raid where: %s feet %.0f above ground, speed %.0f, jog %.0f sprint %.0f crouch %.0f accel %.0f"), *L.ToCompactString(),
			L.Z - Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - AZSRaidTerrain::HeightAt(L.X, L.Y), Char->GetVelocity().Size2D(),
			Move ? Move->JogSpeed : 0.f, Move ? Move->SprintSpeed : 0.f, Move ? Move->CrouchSpeed : 0.f, Move ? Move->GetMaxAcceleration() : 0.f);
	}
	else if (What == TEXT("cam"))
	{
		// The camera as drawn against the plain aim: how far the body cam has the frame off the control rotation.
		const UZSCameraComponent* Cam = Char->GetFirstPersonCamera();
		FVector ViewLoc;
		FRotator ViewRot;
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
		const FRotator Off = (ViewRot - PC->GetControlRotation()).GetNormalized();
		UE_LOG(LogZS, Log, TEXT("Raid cam: bodycam %.2f, view off aim pitch %.2f yaw %.2f roll %.2f, %.0f cm from the head, fov %.1f"),
			Cam->GetBodyCamAmount(), Off.Pitch, Off.Yaw, Off.Roll,
			FVector::Dist(ViewLoc, Char->GetMesh()->GetSocketLocation(TEXT("head"))), PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 0.f);
	}
	else if (What == TEXT("turn"))
	{
		// Swing the view A degrees over B seconds (0.5 when not given): a test of the body cam's roll into turns.
		// (Advanced in Tick.)
		DevTurnLeft = A;
		DevTurnRate = A / (B > 0.f ? FMath::Max(B, 0.05f) : 0.5f);
	}
	else
	{
		UE_LOG(LogZS, Warning, TEXT("ZSRaid: unknown command '%s'"), *What);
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
