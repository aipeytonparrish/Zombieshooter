#pragma once

#include "CoreMinimal.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "ZSFrontEndGameMode.generated.h"

class AZSRaidTerrain;
class AZSRaidCompound;
class APlayerStart;
class AZSStation;

/**
 * The military front end: the main menu over a staging area in the SEAL mission's desert at dusk - the team's
 * operator in the middle of the frame, Mako, Brick and Doc behind him by the truck, ammunition and a work light,
 * the target compound on the horizon. Everything is built in code on L_Raid (the mission's own terrain, sky and
 * compound), as the mission builds its world. The menus are the bunker's (ZSBunkerMenus); the locker and the
 * gunsmith bench are stations standing in the sand with their furniture hidden.
 *
 * "L_Raid?game=FrontEnd" opens it (the alias in DefaultEngine.ini); a game launched with no map opens it too
 * (GameDefaultMap and LocalMapOptions); "?game=Raid" is still the mission.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSFrontEndGameMode : public AZSBunkerGameMode
{
	GENERATED_BODY()

public:
	AZSFrontEndGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	/** The menu camera's slow handheld drift. */
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** The middle of the staging area (on the sand), and the way the menu camera looks across it. */
	static FVector StagingSpot();
	static float CameraYaw();
	/** A point given in the staging area's own frame (X away from the camera, Y to its right), on the sand. */
	static FVector Staging(float Forward, float Right, float Up = 0.f);

private:
	void DressStaging();
	AZSStation* SpawnStation(int32 Type, const FVector& Where, float Yaw);

	UPROPERTY(Transient) TObjectPtr<AZSRaidTerrain> Terrain;
	UPROPERTY(Transient) TObjectPtr<AZSRaidCompound> Compound;
	UPROPERTY(Transient) TObjectPtr<APlayerStart> Start;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Wind;
	TWeakObjectPtr<AActor> DriftCamera;
	FTransform DriftBase;
};
