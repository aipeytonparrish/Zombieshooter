#pragma once

#include "CoreMinimal.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ZSGameMode_Expedition.generated.h"

class AZSExfilPoint;
class UAudioComponent;

/**
 * Expedition: an open-world extraction run. The team's helicopter drops the player at the LZ on the edge of a dead
 * city. The operation's objective is to kill KillTarget infected (clear the district for the camp's scavengers) or
 * recover ValueTarget worth of valuables, then call the exfil at the LZ and hold it for ExfilHold seconds against the
 * horde. Extracting banks everything (gear, guns, cash, the haul); dying loses it all. Calling the exfil before the
 * objective is met is allowed: you keep what you carry but miss the completion bonus.
 *
 * Built on the survival mode: the round manager runs endless (bOpenWorld) with a threat level in place of rounds.
 * Use with "?game=Expedition" (DefaultEngine.ini alias) on /Game/ZS/Maps/L_Expedition.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Expedition : public AZSGameMode_Survival
{
	GENERATED_BODY()

public:
	AZSGameMode_Expedition();

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 KillTarget = 500;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 ValueTarget = 10000;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition", meta = (ForceUnits = "s")) float ExfilHold = 30.f;
	/** The hold counts down only while the player is this close to the LZ. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition", meta = (ForceUnits = "cm")) float ExfilRadius = 2200.f;
	/** The operation area (the valley floor); leaving it turns the player back. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") FVector2D OperationMin = FVector2D(-30000.f, -36000.f);
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") FVector2D OperationMax = FVector2D(42000.f, 34000.f);
	/** A margin in from the play area's edge (Want, or less on a small map). */
	float AreaInset(float Want) const;
	/** Wrecked cars and barriers in the streets, for a city that came without (Dead City has its own). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 WreckCount = 26;
	/** Bins, bags, barrels against the walls (maps without their own city fill). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 ClutterCount = 140;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 BarrierCount = 12;
	/** Valuables scattered through the city at the start of each run (random spots and items every time). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 ValuableCount = 170;
	/** Containers to search (supply boxes, military crates, lockers): the easy way to find valuables. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 CrateCount = 42;
	/** Paid on extraction when the objective was met (on top of the run's cash and XP). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 CompletionCash = 2500;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") int32 CompletionXP = 1500;

	bool IsInOperationArea(const FVector& Location) const;
	bool CanCallExfil() const;
	/** The LZ radio: start the hold. */
	void CallExfil(bool bForce = false);
	/** A valuable picked up: added to the carried haul (lost on death). */
	void AddValuable(const struct FZSValuable& Valuable, const FVector& At);
	const TArray<struct FZSValuable>& GetHaul() const { return Haul; }

	virtual void OnRoundStarted(int32 Round) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Aboard (extracting): quitting now still counts as extracted. */
	virtual void AbandonRun() override;
	virtual bool IsExpeditionMode() const override { return true; }
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Leaving the LZ this long during the hold aborts the exfil (it can be called again after ExfilCooldown). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition", meta = (ForceUnits = "s")) float ExfilAbortTime = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition", meta = (ForceUnits = "s")) float ExfilCooldown = 20.f;

protected:
	virtual void BeginPlay() override;
	virtual void FillRunStats(FZSRunStats& Stats) const override;

private:
	void BeginInsertion();
	void SpawnValuables();
	/** Ammo crates: one at the LZ and SupplyCount against walls round the city (paid, like a round map's crates). */
	void SpawnSupplyCaches(const FRotator& StartRotation);
	void SpawnLootCrates();
	/** Stash houses: enterable two-room blocks with a crate, a locker, good finds and lurkers inside. */
	void SpawnHouses();
	/** Burning wrecks (the city's own destroyed cars set alight, or debris fires) and big smoke columns on the skyline. */
	void SpawnWrecks();
	/** The way out shut: chain-link with wire (and concrete blocks) along the operation area's edge wherever a street
	 *  crosses it. Skipped on a map whose own city fill already fences it (an AZSKitInstances tagged ZSCityFill). */
	void SpawnEdgeFence();
	/** Street clutter against the walls (bins, bags, barrels, tyres) on a map without its own city fill. */
	void SpawnStreetClutter();
	/** The quarantine's fallen checkpoints: sandbag chicanes, barriers, hedgehogs and ammo boxes across a few streets
	 *  (both maps; a work lamp at night). */
	void SpawnCheckpoints();
	TArray<FVector> Checkpoints;
	TArray<float> CheckpointAxes;
	/** Abandoned traffic: queues of cars (plain, rusted, taxis, police) left in one lane of a few streets, the other
	 *  lane open, blood by some of the doors. Lurkers wait by them (AmbushSpots, used by the zombie field). */
	void SpawnTraffic();
	void SpawnStreetLitter();
	TArray<FVector> Jams;
	TArray<float> JamAxes;
	TArray<FVector> AmbushSpots;
	/** Street blood scenes (dev: ZSGoBlood): the spot, and the way out from its wall. */
	TArray<FVector> BloodScenes, BloodSceneOut;
	/** Rubble heaps against the buildings (dev: ZSGoBlood with a negative index, -1 = the first heap). */
	TArray<FVector> HeapSpots, HeapOut;
public:
	/** Dev: the checkpoints' centres and street directions (yaw). */
	const TArray<FVector>& GetCheckpoints() const { return Checkpoints; }
	const TArray<float>& GetCheckpointAxes() const { return CheckpointAxes; }
	/** Dev: the traffic jams' centres. The field puts some of its packs at the ambush spots beside them. */
	const TArray<FVector>& GetJams() const { return Jams; }
	const TArray<float>& GetJamAxes() const { return JamAxes; }
	const TArray<FVector>& GetAmbushSpots() const { return AmbushSpots; }
	const TArray<FVector>& GetBloodScenes() const { return BloodScenes; }
	const TArray<FVector>& GetBloodSceneOut() const { return BloodSceneOut; }
	const TArray<FVector>& GetHeapSpots() const { return HeapSpots; }
	const TArray<FVector>& GetHeapOut() const { return HeapOut; }
protected:
	void SpawnFires();
public:
	/** A flat street-level spot, snapped against the nearest wall within 6 m (OutWallDir points at it; zero = in the
	 *  open, allowed for OpenChance of the tries). Also where the field's zombies stand. */
	bool FindStreetSpot(FRandomStream& Rand, float OpenChance, FVector& OutSpot, FVector& OutWallDir) const;
	/** Number of street ammo caches (plus one at the LZ). */
	UPROPERTY(EditAnywhere, Category = "ZS|Expedition")
	int32 SupplyCount = 24;
	/** Fires burning round the city (each a flickering light and a smoke column). */
	UPROPERTY(EditAnywhere, Category = "ZS|Expedition")
	int32 FireCount = 10;
	/** Stash houses round the city (enterable, loot and lurkers inside). */
	UPROPERTY(EditAnywhere, Category = "ZS|Expedition")
	int32 HouseCount = 8;
	const TArray<TWeakObjectPtr<class AZSLootHouse>>& GetHouses() const { return Houses; }
	/** The ammo caches (the HUD marks them on the compass and nearby). */
	const TArray<TWeakObjectPtr<AActor>>& GetSupplyCaches() const { return SupplyCaches; }
	/** The top-down map of the operation area (captured at run start; null until then). */
	UTextureRenderTarget2D* GetMapTexture() const { return MapTexture; }
	/** World XY -> 0..1 UV on the map texture (north = +X = up, east = +Y = right). */
	FVector2D WorldToMapUV(const FVector& World) const
	{
		return FVector2D(0.5f + (World.Y - MapCenter.Y) / MapWidth, 0.5f - (World.X - MapCenter.X) / MapWidth);
	}
	FVector MapUVToWorld(const FVector2D& UV) const
	{
		return FVector(MapCenter.X - (UV.Y - 0.5f) * MapWidth, MapCenter.Y + (UV.X - 0.5f) * MapWidth, 0.f);
	}
	/** The part of the map texture the full map shows: the operation area plus 20 m round it, square. */
	FBox2D GetMapViewUV() const
	{
		const float Half = MapWidth > 0.f ? (FMath::Max(OperationMax.X - OperationMin.X, OperationMax.Y - OperationMin.Y) * 0.5f + 2000.f) / MapWidth : 0.5f;
		return FBox2D(FVector2D(0.5f - Half), FVector2D(0.5f + Half));
	}
protected:
	/** Renders the operation area from straight above into MapTexture (once the streamed city is in, and again a few
	 *  seconds later once its textures have streamed). */
	void CaptureMap();
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> MapTexture;
	UPROPERTY(Transient) TObjectPtr<class ASceneCapture2D> MapCapture;
	FVector2D MapCenter = FVector2D::ZeroVector;
	float MapWidth = 1.f;
	int32 MapCaptures = 0;
	FTimerHandle MapTimer;
	TArray<TWeakObjectPtr<AActor>> SupplyCaches;
	TArray<TWeakObjectPtr<class AZSLootHouse>> Houses;
	/** Per cache: -1 = reachable, else failed checks so far. */
	TMap<TWeakObjectPtr<AActor>, int32> CacheReach;
	void CheckObjective();
	void TickExfil(float DeltaSeconds);
	void Extract();

	UPROPERTY(Transient) TObjectPtr<AZSExfilPoint> ExfilPoint;
	/** The exfil building (null without the industrial kit: then the radio stands in the field). */
	UPROPERTY(Transient) TObjectPtr<class AZSExfilTower> Tower;
	/** Finds a clear, flat site behind the drop point and builds the exfil building there. */
	void BuildTower(const FVector& Start, const FRotator& StartRotation);
public:
	AZSExfilPoint* GetExfilPoint() const { return ExfilPoint; }
	class AZSExfilTower* GetTower() const { return Tower; }
	/** Seconds until the exfil can be called again after an abort (0 = ready). */
	float GetExfilReadyIn() const { return FMath::Max(0.f, ExfilReadyTime - GetWorld()->GetTimeSeconds()); }
protected:
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RotorSound;
	UPROPERTY(Transient) TArray<struct FZSValuable> Haul;
	FVector LZ = FVector::ZeroVector;
	bool bObjectiveDone = false;
	/** Dev (ZSExfil): call the exfil before the objective is done. */
	bool bDevForceExfil = false;
	void AbortExfil();
	void StopRotor(float FadeTime);
	bool bRotorReleased = false;
	/** Removes loot the player can't walk to (fenced yards, roofs), once their NavMesh covers it. */
	void VerifyNearbyLoot();
	float LootCheckTimer = 0.f;
	int32 LootChecks = 0, LootChecksRun = 0;
	float AshAcc = 0.f;
	float AshRoofCheckAt = -10.f;
	bool bAshCovered = false;

	float ExtractTimer = -1.f;
	float LastOutsideWarn = -100.f;
	float OutsideTime = 0.f;
	float ExfilReadyTime = 0.f;
};
