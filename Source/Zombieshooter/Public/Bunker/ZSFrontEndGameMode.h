#pragma once

#include "CoreMinimal.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "ZSFrontEndGameMode.generated.h"

class AZSRaidTerrain;
class AZSRaidCompound;
class APlayerStart;
class AZSStation;
class USkeletalMeshComponent;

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

	/** 1947: the operator in the locker is a posed soldier of that side and tier, holding that gun (respawned only
	 *  when one of them changes; the locker's own mannequin is hidden). */
	/** bHero: you (the campaign's one hero, on the US side) in your fitted gear, or Head / Chest tried on (market previews). */
	void ShowWarOperator(uint8 Side, int32 Tier, FName Gun, bool bHero = false, FName Head = NAME_None, FName Chest = NAME_None);
	/** The SEAL game: the operator in the middle of the shot, in what he has on (Wears empty) or is trying on (ZSSealKit::Text). */
	void ShowSealOperator(const FString& Wears, FName Gun, const TArray<FName>& Parts);
	/** The armoury: this gun alone, side on in the light, in the right half of the frame (the shot GUN; the man steps out of it). */
	void ShowBenchGun(FName Gun, const TArray<FName>& Parts);
	/** Where the menu camera goes: MAIN, or a slot of the wardrobe (HEAD, VEST, FEET...), or GUN. It eases there. */
	void SetShot(FName Name, bool bCut = false);
	/** Turns him on the spot (degrees added to the way he stands; eased). */
	void TurnOperator(float Degrees) { OperatorTurnTo += Degrees; }
	/** 1947: after a tier-up at the market, the posed man on the sand whose tier changed is put in his new body. */
	void RefreshWarSquad();

private:
	void DressStaging();
	void DressSealStaging();
	class AZSRaidSoldier* SpawnSquadMan(int32 Slot);
	AZSStation* SpawnStation(int32 Type, const FVector& Where, float Yaw);

	UPROPERTY(Transient) TObjectPtr<AZSRaidTerrain> Terrain;
	UPROPERTY(Transient) TObjectPtr<AZSRaidCompound> Compound;
	UPROPERTY(Transient) TObjectPtr<APlayerStart> Start;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Wind;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Score;
	bool bScoreOut = false;
	UPROPERTY(Transient) TObjectPtr<class AZSRaidSoldier> Operator;
	FString OperatorKey;
	UPROPERTY(Transient) TObjectPtr<class AZSSealHelo> Helo;
	/** The three posed men on the staging ground (by slot) and the tier each was dressed at. */
	UPROPERTY(Transient) TArray<TObjectPtr<class AZSRaidSoldier>> Posed;
	TArray<int32> PosedTier;
	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> OperatorGear;
	TWeakObjectPtr<AActor> DriftCamera;
	FTransform DriftBase;
	struct FShot { FVector At = FVector::ZeroVector; FRotator Look = FRotator::ZeroRotator; float Fov = 40.f, Focus = 380.f, Stop = 2.8f; };
	FShot ShotNow, ShotFrom, ShotTo;
	float ShotAlpha = 1.f, OperatorTurn = 0.f, OperatorTurnTo = 0.f, OperatorYaw = 0.f;
	FName ShotName;
	bool bShotSet = false;
	void PlaceLamps();
	FString LampsWere;
	UPROPERTY(Transient) TArray<TObjectPtr<class ARectLight>> Lamps;
	FShot MakeShot(FName Name) const;
	UPROPERTY(Transient) TObjectPtr<class AZSWeaponBase> Bench;
	FString BenchKey;
	FVector BenchMiddle = FVector::ZeroVector;      // the gun's middle, in its own space
	float BenchLong = 90.f;                          // ...and its length, cm
	bool bBench = false;
	void PlaceBench(float DeltaSeconds);
};
