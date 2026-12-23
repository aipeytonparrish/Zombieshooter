#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSWarTown.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;
class UMaterialInstanceDynamic;
class AZSWarSmoke;
class ACharacter;

/** What the town put where, seen from above (for the briefing map). Kind: 0 a house, 1 a gutted shell, 2 a heap. */
struct FZSTownPrint
{
	FBox2D Box;
	uint8 Kind = 0;
	FString Name;
};

/**
 * 1947's first map: the wrecked old town of a German city, built when the level starts (see ZSWarLayout for the plan).
 * The houses are the owner's KitBash3D World War 2 kit (spawned as they come, scaled up to the four- and five-storey
 * fronts of a city street); the gutted shells, the rubble and the broken towers on the skyline are the Post-Apocalyptic
 * City pack; the heaps of brick are the KitBash3D church's own debris. Packs are never changed. Fires burn in the
 * rubble and the wrecks (RealisticFireFX, Pyro VFX) with flickering light round them; AZSWarSmoke carries their smoke
 * up over the roofs. The mission (AZSGameMode_War) builds it.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarTown : public AActor
{
	GENERATED_BODY()

public:
	AZSWarTown();

	/** Added to the seeds of what is not fixed by the mission (which lots stand, the cars, the loose props, the debris, the
	 *  skyline): each territory its own town, the same each time. The streets, the square and the objectives stay put. */
	int32 Seed = 0;

	/** Puts the city in place. */
	void Build();

	/** The two flak guns (null if the kit is not on this PC). */
	AActor* GetFlak(int32 Index) const { return Flak.IsValidIndex(Index) ? Flak[Index].Get() : nullptr; }
	/** Where ammunition can be taken. */
	const TArray<FVector>& GetAmmoPoints() const { return AmmoPoints; }
	/** How many buildings and props were put down (0: the kit is missing). */
	int32 GetBuiltCount() const { return Built; }
	/** The plan of the last town built (empty before one is). */
	static const TArray<FZSTownPrint>& GetPrints();
	/** Round 6 (the test bot's "stuck at" lines): what stops a man walking along Dir - a man, a tank, the ground, something
	 *  he can see or something he cannot (an invisible wall) - logged as "Raid bot:   stuck against ...". */
	static void ExplainStuck(ACharacter* Who, const FVector& Dir);

	virtual void Tick(float DeltaSeconds) override;

	/** A flight of the US's fighters over the town now (test: ZSWar flyover); otherwise one comes every
	 *  zs.War.Flyovers seconds or so. */
	void FlyoverNow(float LeadCm = 70000.f);

private:
	/** A KitBash3D actor (buildings, props). */
	AActor* Place(const TCHAR* Name, float X, float Y, float Yaw, float Lift = 0.f, float Scale = 1.f);
	/** A single mesh with collision (ruins, heaps, wrecks, the skyline). Z is above the ground there. */
	UStaticMeshComponent* PlaceMesh(const TCHAR* Path, const FVector& At, const FRotator& Rot, float Scale, bool bCollide = true, bool bGroundRelative = true);
	/** Scattered small pieces (no collision), one instanced layer per mesh. */
	void Scatter(const TCHAR* Path, const FVector& At, const FRotator& Rot, float Scale);

	/** The rows of houses down both sides of the main street. */
	void BuildRows();
	/** One lot on a row: a house, a gutted shell or a heap. Returns how long it is along the street. */
	float BuildLot(float X, float Side, int32 Kind, float Room, FRandomStream& Rng);
	/** A collapsed house: heaps of brick spilling toward the street, a broken wall standing, often burning. */
	void Heap(const FVector2D& Centre, float Length, float Side, FRandomStream& Rng, bool bBurning);
	/** Round 4 (zs.War.SmoothHeaps): men and the navigation meet a smooth hidden cone under a heap of brick instead of
	 *  its bricks (they caught boots on every one); rounds, sight and the camera still meet the bricks. */
	void SmoothHeap(UStaticMeshComponent* HeapMesh);
	int32 SmoothedHeaps = 0;
	/** Round 6 (zs.War.SmoothHeaps 2): the same, a smooth shape read from the heap's own bricks instead of a cone fitted to its
	 *  box. False if the heap has no triangles to read. */
	bool FitHeap(UStaticMeshComponent* HeapMesh);
	int32 FittedHeaps = 0, FitPassed = 0;
	double FitSeconds = 0.0;
	/** Round 4 (zs.War.OpenMap): the gate's road cleared of the kit's dragon's teeth, barricades, guns and crates. */
	void OpenGateRoad(AActor* Gate);
	/** Round 4 (zs.War.OpenMap): the two ways through the gate's line either side of it (ZSWarLayout::WestCrossing,
	 *  EastCrossing) - whatever solid stands in them taken away, flat rubble and a few broken walls along their edges. */
	void OpenWays();
	void QuietClutter();
	/** Round 6 (zs.War.GhostFix, the owner: "I still keep getting hit by invisible barriers"): a moment after the town
	 *  is built, sweeps the player's capsule over it and finds every piece whose collision stops a man short of anything
	 *  he can see (a box or hull bigger than the mesh, a hidden blocker); those meshes collide with their own triangles
	 *  from then on (in memory; the assets are not touched), small ones let men through. Logged. */
	void FixGhosts();
	/** Round 6 (zs.War.LetOut): a player boxed in on every side - pushing for four seconds, no way out of 1.3 m round him,
	 *  not by a step nor a jump - is put back where he last walked freely (else on the nearest clear ground). Logged. */
	void TickBoxedIn(float DeltaSeconds);
	TArray<FVector> Trail;   // (where he walked, a point a metre, the last twelve)
	FVector BoxedAt = FVector::ZeroVector;
	float BoxedPush = 0.f;
	float GhostsIn = -1.f;
	/** Round 6: the Tiger knocked out in front of the drop zone (it never fought: a wreck since before you came) -
	 *  burnt black, its turret knocked askew, a track thrown, the hatch open, burning and smoking, a scorch under it. */
	void KnockedOutTank(const FVector2D& At, float Yaw, float Scale);
	/** Once the town is built: the sandbags, crates and scraps laid where the knocked-out Tiger stands taken away (they
	 *  showed through its hull). */
	void ClearUnderWreck();
	FTransform WreckXf;
	FBox WreckBox = FBox(ForceInit);
	void BuildSquareAndPlaza();
	void BuildCrossStreets();
	/** The blocks behind the street's front rows: a second row, and a ring further out, so the town goes on. */
	void BuildBackBlocks();
	void BuildOutskirts();
	void BuildSkyline();
	/** What closes the view: behind every heap on the street a gutted block (through the gap the eye met open ground),
	 *  and a ring of ruins round the whole town beyond the back blocks, so every sightline out of town ends in walls and
	 *  smoke (zs.War.FarRing). */
	void BuildFarRing();
	/** The ring's ruins (dev: ZSWar ring 0 hides them, to see what they cost). */
	TArray<TWeakObjectPtr<UStaticMeshComponent>> RingParts;
public:
	void ShowRing(bool bShow);
private:
	/** Heap lots on the street (middle X, side, length along the street), for BuildFarRing's backdrops. */
	TArray<FVector> HeapLots;
	void BuildDefences();
	void BuildStreetLife();
	/** 20 Dec: staggered cover up the street, on the square and across the open ground from the drop (a centre lane kept for the tanks). */
	void BuildStreetCover();
	AActor* PlaceCover(const TCHAR* Name, float X, float Y, float Yaw, float LaneHalf);
	int32 CoverPieces = 0, CoverNoRoom = 0, CoverInLane = 0;
	/** Crates, ammunition boxes and barrels standing loose (rigid bodies): blasts throw them about and break them. */
	void LooseProps();
	void Wires();
	void Water();
	void ScatterDebris();
	/** The open ground between the drop zone and the gate: flat rubble spreads, wire, a wagon, barrels and crates (a
	 *  review: 60% of the view was bare ground with evenly strewn blocks). zs.War.PlazaClutter. */
	void PlazaClutter();
	/** Round 6 (zs.War.GroundScars): blast scorches burnt into the main street, the square and the open ground before the gate
	 *  (decals; a flat spread of brick by some of the big ones - nothing to trip on or be stopped by). */
	void GroundScars();
	/** A fire: flames (Niagara), a flickering light, and (bSmoke) a column of smoke. Size 0.5 .. 3. */
	void Fire(const FVector& At, float Size, bool bSmoke, float SmokeHeight = 6000.f, const TCHAR* Effect = nullptr);
	/** Ash and embers in the air along the street, and sparks over the big fires (EasyAtmos). */
	void Air();
	/** Paths go round it: a box of no navigation, a man wider than Box (Box in Xf, turned by Yaw). */
	void PathsRound(const TCHAR* What, const FBox& Box, const FTransform& Xf, float Yaw);
	void Wreck(const TCHAR* Path, const FVector2D& At, float Yaw, float Scale, bool bBurning);
	/** The cars: civilian ones left at the kerbs (most abandoned, some burnt out, a few still burning), and the
	 *  military vehicles where the fighting left them - an armoured car on the south cross street, a half-track on the
	 *  square, a supply truck on the north cross street, a staff car by the cathedral, a jeep short of the gate. */
	void Vehicles();
	/** Searchlights beyond the roofs hunting the sky for aircraft: soft beams through the haze, sweeping slowly (zs.War.Searchlights).
	 *  Bright at night, faint at dusk and in the rain, none at dawn. */
	void BuildSearchlights();
	/** Puts the cleaned flag textures on every mesh in the world using the kit's flag materials (no German emblems):
	 *  when the town is built, and once more 3 s in for anything spawned after it. */
	void CleanFlags();
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> FlagFrom;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FlagTo;
	float FlagsLateIn = 3.f;
	void TickSearchlights(float DeltaSeconds);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LampBeams;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> LampMIDs;
	struct FLamp { FVector At; float Yaw0 = 0.f, Pitch0 = 60.f, Phase = 0.f, Rate = 0.1f; };
	TArray<FLamp> Lamps;
	float LampBright = 0.f;
	/** A civil-defence siren winding somewhere across the city, now and then at dusk and at night (zs.War.Sirens). */
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> Sirens;
	float NextSiren = 18.f;
	/** One car (Name: the Bionic 47 pack's, e.g. SedanFastback) at At turned Yaw; State 0 abandoned, 1 burnt out,
	 *  2 burning. False, and nothing placed, where something already stands or a shell hole is. */
	bool Car(const TCHAR* Name, const FVector2D& At, float Yaw, int32 State);

	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Flak;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Scattered;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> FireLights;
	UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Fires;
	UPROPERTY(Transient) TObjectPtr<AZSWarSmoke> Smoke;
	TArray<float> FireLightBase;
	TArray<FVector> AmmoPoints;
	int32 Built = 0;
	int32 Houses = 0, Shells = 0, Heaps = 0;
	bool bBuilt = false;
	float Flicker = 0.f;

	/** The flyovers: a few fighters crossing low over the town in a loose echelon, each roaring as it passes. */
	struct FPlane
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Velocity = FVector::ZeroVector;
		float Life = 0.f;
		float RoarIn = -1.f;   // (seconds until its roar starts; < 0 once started)
		float Loud = 1.f;
	};
	TArray<FPlane> Planes;
	float NextFlight = 30.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> PlaneMesh;
	void TickFlyovers(float DeltaSeconds);

	/** The distant guns: salvos bursting over the skyline beyond the ruins, their thunder coming a second or two later. */
	struct FBurst
	{
		float In = 0.f;
		FVector At = FVector::ZeroVector;
		float Scale = 1.f;
	};
	struct FRumble
	{
		float In = 0.f;
		float Volume = 0.f;
		float Pitch = 1.f;
	};
	TArray<FBurst> Bursts;
	TArray<FRumble> Rumbles;
	float NextSalvo = 6.f;
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> SalvoFX;
	UPROPERTY(Transient) TObjectPtr<USoundBase> RumbleSound;
	void TickDistantGuns(float DeltaSeconds);
	/** Anti-aircraft fire beyond the roofs: streams of tracer climbing into the sky 200 to 450 m off (zs.War.FarTracers). */
	void TickFarTracers(float DeltaSeconds);
	struct FFarRound { float In = 0.f; FVector From, To; float Thick = 20.f; };
	TArray<FFarRound> FarRounds;
	float NextFarBurst = 5.f;
};
