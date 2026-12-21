#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSBlast.generated.h"

class UPointLightComponent;
class USphereComponent;
class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;

/**
 * What an explosion looks like and what it knocks about - not whom it hurts (the game mode's own rules do that:
 * AZSGameMode_Raid::GrenadeBlast). A fireball and its smoke, dirt thrown up, a flash that lights the street for a
 * moment, a scorch left on the ground, stones flung out that bounce and roll, loose crates and barrels shoved or
 * smashed, and the camera rocked for whoever is near.
 */
namespace ZSBlast
{
	enum class EKind : uint8
	{
		Grenade,   // a hand grenade
		Shell,     // a tank's shell
		Heavy,     // a tank or a gun going up, a demolition charge
	};
	ZOMBIESHOOTER_API void Explode(UObject* WorldContext, const FVector& At, EKind Kind, const FVector& Normal = FVector::UpVector);
	/** Stones (or, bWood, splinters) flung out from At along Normal: Count of them, Speed cm/s, sized MinSize..MaxSize cm. */
	ZOMBIESHOOTER_API void Chunks(UWorld* World, const FVector& At, const FVector& Normal, int32 Count, float Speed, float MinSize, float MaxSize, bool bWood = false);
	/** A shell or a heavy blast against a house front: the wall breaks where it struck - a blackened breach, slabs of it
	 *  dropping into the street, a curtain of dust sliding down the front, and a heap of it left at the wall's foot
	 *  that stays. Power 1 = a tank's shell. */
	ZOMBIESHOOTER_API void BreakWall(UWorld* World, const FVector& At, const FVector& Normal, float Power = 1.f);
	/** The Post-Apocalyptic pack's loose stone wears its own building atlas, which on a lone lump reads as smooth pale
	 *  plaster (the "mint boulders"): this dresses it in the WWII kit's brick rubble instead (zs.War.RubbleMat). Anything
	 *  else is left alone. */
	ZOMBIESHOOTER_API void KitRubble(class UMeshComponent* Mesh);
	/** Loads every effect, stone, heap and material a blast or a breach uses into Out (keep it alive), so the first
	 *  grenade or shell of a fight is not a hitch while they load (and, in the editor, compile). */
	ZOMBIESHOOTER_API void Preload(TArray<TObjectPtr<UObject>>& Out);
}

/** The flash of a blast: a bright warm light that dies away in a fraction of a second. */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSBlastLight : public AActor
{
	GENERATED_BODY()

public:
	AZSBlastLight();
	void Flash(float Intensity, float Radius, float Duration, const FLinearColor& Colour);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Light;
	float Peak = 0.f;
	float Life = 0.4f;
	float Age = 0.f;
};

/** What a blast leaves burning: a patch of flame on the ground with its own flickering light, that burns down and
 *  goes out after half a minute or so. */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSBlastFire : public AActor
{
	GENERATED_BODY()

public:
	AZSBlastFire();
	void Light(float Size, float Burn);
	virtual void Tick(float DeltaSeconds) override;
	static int32 Alive;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY()
	TObjectPtr<class UNiagaraComponent> Flame;
	float Peak = 0.f;
	float Life = 30.f;
	float Age = 0.f;
	float Seed = 0.f;
	bool bOut = false;
};

/** A stone or a splinter thrown by a blast: a small rigid body that bounces and rolls, and goes after a while. */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSDebrisChunk : public AActor
{
	GENERATED_BODY()

public:
	AZSDebrisChunk();
	void Setup(UStaticMesh* Mesh, float Size, const FVector& Velocity, const FVector& Spin);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Body;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;
	FVector BaseScale = FVector::OneVector;
};

/**
 * A crate, an ammunition box or a barrel standing loose in the street: a rigid body. Blasts shove it, rounds knock it
 * about, and a wooden one close to a blast, or shot to pieces, breaks into splinters.
 */
UCLASS(NotPlaceable)
class ZOMBIESHOOTER_API AZSLooseProp : public AActor
{
	GENERATED_BODY()

public:
	AZSLooseProp();
	/** bWood: it can be broken. Scale: of the mesh. */
	void Setup(UStaticMesh* InMesh, float Scale, bool bInWood);
	/** A blast at From whose reach is Reach: pushed away from it, broken if close and wooden. */
	void Blast(const FVector& From, float Reach, float Power);
	virtual float TakeDamage(float Damage, const struct FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	bool IsWood() const { return bWood; }

private:
	void Break(const FVector& From);
	/** Standing still it is in the navmesh (men walk round it); moving, it is out of it (one rebuild as it starts and
	 *  one as it settles, not one for every frame it slides). */
	UFUNCTION()
	void OnBoxWake(UPrimitiveComponent* WakingComponent, FName BoneName);
	UFUNCTION()
	void OnBoxSleep(UPrimitiveComponent* SleepingComponent, FName BoneName);
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;
	bool bWood = true;
	bool bBroken = false;
	float Health = 90.f;
};
