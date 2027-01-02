#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSSealAnimal.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** An animal's moves, eased from one into the next. */
UCLASS(Transient)
class ZOMBIESHOOTER_API UZSSealAnimalAnim : public UZSLayeredAnimInstance
{
	GENERATED_BODY()
public:
	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;
};

/**
 * The village's living animals (Tools/Seal/animals.py): goats that graze round their pen, a donkey, the dogs. They stray a
 * few metres, get out of a man's way, and bolt when somebody shoots. Nothing in the raid hangs on them, and men go by them,
 * so none is ever in anybody's way in a lane. A round of the player's brings one down: it used to go through like air.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSSealAnimal : public AActor
{
	GENERATED_BODY()
public:
	AZSSealAnimal();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	enum EMove { Stand, Graze, Walk, Run, MoveNum };
	/** goat, donkey, dog. */
	FName Kind;
	FVector2D Place = FVector2D::ZeroVector;
	float Stray = 600.f;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Clips[4];
	float Weights[MoveNum] = { 1.f, 0.f, 0.f, 0.f };
	float Times[MoveNum] = {};

	/** A round has met it: it goes down on its side, away from the shot, and stays. */
	void Struck(const FVector& Dir);
	bool IsDown() const { return DownFor >= 0.f; }

private:
	void Fall(float DeltaSeconds);
	/** What a round meets: no man and no eye ever does. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UCapsuleComponent> Bulk;
	float DownFor = -1.f, DownSide = 1.f;
	FVector Stood = FVector::ZeroVector;
	bool GoTo(const FVector& Where, bool bRun);
	void Bolt(const FVector& From);
	void Settle(bool bCalm);
	void Stick(float DeltaSeconds);
	void Voice(float DeltaSeconds);
	void Sound(const TCHAR* Which, int32 Num, float Volume, float PitchTo);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	TArray<FVector> Way;
	int32 Next = 0;
	EMove Move = Stand;
	float Speed = 0.f, WantYaw = 0.f, Timer = 1.f, LookIn = 0.f, Afraid = 0.f, Pitch = 0.f;
	double HeardAt = -1.0;
	bool bWatches = false;
	float WatchYaw = 0.f;
	UPROPERTY(Transient) TObjectPtr<class USoundAttenuation> Carry;
	bool bBell = false;
	float Note = 1.f, BellIn = 0.f, CallIn = 0.f;
};

/** Vultures on the warm air over the hills: wings held out, round and round, a few hundred feet up. Seen, never met. */
UCLASS()
class ZOMBIESHOOTER_API AZSSealBirds : public AActor
{
	GENERATED_BODY()
public:
	AZSSealBirds();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FBird { TObjectPtr<UStaticMeshComponent> Mesh; FVector Mid = FVector::ZeroVector; float Round = 5000.f, Speed = 1050.f, At = 0.f, Way = 1.f, Phase = 0.f; };
	TArray<FBird> Birds;   // (their meshes are kept by the actor's own component list)
};
