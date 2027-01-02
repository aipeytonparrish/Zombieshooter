#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InstancedStaticMesh/ISMInstanceDataManager.h"
#include "ZSStreetLife.generated.h"

class UInstancedSkinnedMeshComponent;
class UAnimSequenceTransformProviderDataInstance;
class UStaticMeshComponent;
class UCapsuleComponent;
class UAudioComponent;
class USoundBase;

/** What one of the street's people is doing. */
enum class EZSStreet : uint8
{
	/** Going somewhere along the pavements. */
	Walk,
	/** Waiting at a kerb for the cars to stop, or for somebody to get out of the way. */
	Wait,
	/** Standing about, talking, selling. */
	Stand,
	/** There is shooting: away from it. */
	Flee,
	/** Too near to run: down, arms over the head. */
	Cower,
	Gone,
};

/** One of the street's people. No actor: a place, a pace and a track of animation. */
struct FZSPasser
{
	FVector2D At = FVector2D::ZeroVector;
	FVector2D Goal = FVector2D::ZeroVector;
	float Z = 0.f;
	float Yaw = 0.f;
	float Pace = 130.f;
	float Speed = 0.f;
	float HomeYaw = 0.f;
	int32 From = -1;
	int32 To = -1;
	int32 Edge = -1;
	uint8 Body = 0;
	uint8 Job = 0;
	EZSStreet State = EZSStreet::Walk;
	double Until = 0.0;
	int32 Track = -1;
	int32 Clip = -1;
	float Rate = 1.f;
	FPrimitiveInstanceId Id;
	bool bStill = false;      // (his instance is where he is: nothing to send)
	bool bDash = false;       // (across the open to the next thing that hides him)
};

struct FZSStreetCar
{
	int32 Loop = 0;
	float S = 0.f;
	float V = 0.f;
	float Want = 700.f;
	float Half = 225.f;
	double StoppedSince = 0.0;
	double PushUntil = -1.0;
	double ScaredUntil = -1.0;
	FVector2D At = FVector2D::ZeroVector;
	FVector2D Fwd = FVector2D(1.0, 0.0);
	float Gap = 1.e6f;
	bool bGone = false;
};

/**
 * The people and the traffic of a city: several hundred walkers on the plan's graph of pavements and a few dozen cars on its loops, with
 * signals, crossings and a crowd that runs when there is shooting. The people are drawn as instanced skinned meshes, one animation track
 * each, worked out on the graphics card: no actors, no bones on the game's side. A round that meets one of them swaps him for a real
 * civilian (AZSRaidCivilian), who falls, and the rules of engagement do the rest.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSStreetLife : public AActor
{
	GENERATED_BODY()

public:
	AZSStreetLife();
	static AZSStreetLife* Get(const UWorld* World);
	/** Reads AZSSealMap's plan and brings everybody in. */
	void Begin(int32 People, int32 Cars);
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Does a round from here meet one of them? Who, and where. */
	bool TraceBody(const FVector& From, const FVector& Direction, float Distance, FHitResult& OutHit, int32& OutWho, const TArray<int32>* Skip = nullptr) const;
	/** A round went by him: flat on the ground where he is. */
	void GetLow(int32 Who, float Seconds);
	/** Where rounds go (from, and to past the man they are meant for): who stands or runs there gets down, and nobody is put there. */
	struct FLane { FVector2D A, B; };
	void SetLanes(TArray<FLane>&& Now_) { Lanes = MoveTemp(Now_); bLanes = true; }
	bool InLane(const FVector2D& P, float Margin) const;
	/** ...he falls: a civilian in his place, and the damage is his. */
	void Strike(int32 Who, const FVector& Direction, class AController* By, AActor* With);
	/** A grenade among them: everybody within Radius whom no wall covers. */
	void Burst(const FVector& At, float Radius, class AController* By, AActor* With);
	/** Shooting, or a blast: whoever is within Reach of it runs, or gets down. */
	void Scare(const FVector& From, float Reach);
	/** The word goes round: nobody walks or drives into this place any more, and whoever is in it is gone when nobody is looking. */
	void Empty(const FVector& Round, float People, float Traffic);
	/** How many people are still inside it. */
	int32 CountInside() const;
	/** Somebody in the line from here to there. */
	bool InLine(const FVector& From, const FVector& To, float Margin) const;
	/** Anywhere along the pavements, as people stand about there; Min from Away at least. */
	bool RandomSpot(FVector& Out, float& OutYaw, const FVector& Away, float Min, float Max) const;
	/** The next place for somebody walking the pavements who is no instance (the man himself): nearest node, and its neighbours. */
	int32 NearestNode(const FVector& P) const;
	/** The nearest one with no wall between; none: -1. */
	int32 NearestOpenNode(const FVector& Feet) const;
	int32 NextNode(int32 Node, int32 Before, const FVector* Away = nullptr) const;
	FVector NodeAt(int32 Node) const;
	/** May one cross along this edge now? */
	bool MayCross(int32 A, int32 B) const;
	int32 CountPeople() const { return Passers.Num(); }
	/** Tests: the Kth nearest person to a place: where he stands, which way he goes, and his numbers in the log. */
	bool Someone(const FVector& From, int32 K, FVector& At, float& Yaw) const;
	int32 CountCars() const { return Cars.Num(); }
	double GetCost() const { return CostMs; }
	/** One car of the traffic is Car: it starts RunUp cm before the kerb nearest to Near and stops there. Where that is comes back (false: no road). */
	bool Hire(AActor* Car, float Half, const FVector& Near, float RunUp, float Pace, FVector& OutStop, float& OutYaw);
	/** How far it has still to go (cm), and how fast it goes. */
	float HiredLeft() const;
	/** Where the cars drive, half a car's width to either side of their line. */
	bool InRoad(const FVector& P, float Margin = 0.f) const;
	float HiredSpeed() const { return Cars.IsValidIndex(Hired) ? Cars[Hired].V : 0.f; }
	/** On to its stop at once, or (bGo) on its way again. */
	void HiredJump();
	void HiredGo() { HiredStop = -1.f; }
	/** A place on its road, so far before the stop: for a camera. */
	bool HiredRoad(float Before, FVector& OutAt, FVector& OutFwd) const;
	/** The crowd keeps round here instead of round the player. */
	void KeepRound(const FVector& Where_) { Middle = FVector2D(Where_); bMiddle = true; }
	/** How many of them are within this far of him, cm. */
	void SetLine(const FVector& From, const FVector& To) { LineFrom = FVector2D(From); LineTo = FVector2D(To); bLineFill = true; }
	int32 CountNear(const FVector& Of, float Far) const;
	/** So many with nothing between them and his eyes, whichever way he looks (tests). */
	int32 CountOpen(const FVector& Eye, float Far) const;

private:
	struct FEdge { int32 A = 0, B = 0, Sig = -1; };
	struct FLoop { TArray<FVector2D> P; TArray<float> At; TArray<TPair<float, int32>> Stops; float Len = 0.f; float Pace = 700.f; };
	void Place(FZSPasser& P, int32 EdgeIndex, float T);
	void Choose(FZSPasser& P, const FVector2D* Away);
	void Play(FZSPasser& P, int32 Clip, float Rate, float Blend = 0.25f);
	void Send(FZSPasser& P, float DeltaSeconds);
	void TickPeople(float DeltaSeconds);
	void Gather();
	/** In a fight (Kuwait): those far off lie low along the walls near him, or run by at the end of the street. */
	void Shelter();
	/** The street he fights his way along (Kuwait): people against its shop fronts and behind its cars, from before the first shot. */
	void Line();
	FVector2D LineFrom = FVector2D::ZeroVector, LineTo = FVector2D::ZeroVector;
	double LineNext = 0.0;
	int32 LineAt = 0, LineRuns = 0, LineTries = 0;
	bool bLineFill = false;      // (before he has his eyes open: the whole length of it, in his sight or not)
	double ShelterCount = 0.0;
	TArray<FLane> Lanes;
	bool bLanes = false;      // (new since the last look at the people)
	int32 Down = 0, Running = 0;
	void TickEmpty();
	bool SeenByHim(const FVector2D& At, float Z, float Far) const;
	void TickCars(float DeltaSeconds);
	void TickBodies();
	void TickSound(float DeltaSeconds);
	UAudioComponent* Voice(USoundBase* Sound, bool bPlaced, float Near, float Far);
	void Where(const FLoop& L, float S, FVector2D& Out, FVector2D& Fwd) const;
	bool Green(int32 Sig, float Left = 0.f) const;
	bool MayWalk(int32 Sig) const;
	FIntPoint CellOf(const FVector2D& P) const { return FIntPoint(FMath::FloorToInt32(P.X / 200.0), FMath::FloorToInt32(P.Y / 200.0)); }

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedSkinnedMeshComponent>> Bodies;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequenceTransformProviderDataInstance>> Movers;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CarMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<class UInstancedStaticMeshComponent>> Parked;
	/** What stops a man walking through the nearest of them. */
	UPROPERTY(Transient) TArray<TObjectPtr<UCapsuleComponent>> Solid;
	TArray<FZSPasser> Passers;
	TArray<FZSStreetCar> Cars;
	TArray<FVector> Nodes;      // (x, y, how far round it they pass)
	TArray<FEdge> Edges;
	TArray<TArray<int32>> Out;
	TArray<FLoop> Loops;
	TMultiMap<FIntPoint, int32> Grid;
	/** What the street sounds like: the crowd's murmur, the same crowd crying out, the traffic beyond, and the engines of the nearest cars. */
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Murmur;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Panic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Beyond;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Horn;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Engines;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> Horns;
	TArray<int32> EngineOf;
	float SoundIn = 0.f, MurmurAt = 0.f, PanicAt = 0.f;
	double NextHorn = 0.0;
	double CostMs = 0.0;
	double LastScare = -100.0, LastReach = 0.0;
	double LastQuiet = -100.0;
	FVector2D LastScareAt = FVector2D::ZeroVector;
	bool bFought = false;      // (there has been shooting: a way marked -2 in the plan is no way any more)
	int32 Hired = -1, GreenSig = -1;
	float HiredStop = -1.f;
	TWeakObjectPtr<AActor> HiredCar;
	void ShowCar(int32 i);
	void PullIn(struct FZSStreetCar& C, const FLoop& L) const;
	FVector2D Middle = FVector2D::ZeroVector;
	bool bMiddle = false;
	int32 GatherAt = 0;
	FVector2D EmptyAt = FVector2D::ZeroVector;
	float EmptyPeople = 0.f, EmptyCars = 0.f;
	int32 EmptyNext = 0;
	float SolidIn = 0.f;
	/** Whom the player leans on, since when; whom he may pass through, until when; the soldiers the crowd does not stop. */
	int32 LeanOn = INDEX_NONE, PastMan = INDEX_NONE;
	double LeanSince = 0.0, PastUntil = 0.0, FreeIn = 0.0;
	TSet<TWeakObjectPtr<class AZSRaidSoldier>> Freed;
};
