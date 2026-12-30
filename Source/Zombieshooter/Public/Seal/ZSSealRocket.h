#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSSealRocket.generated.h"

class AZSRaidSoldier;
class UZSSealDust;

/** Smoke that stays where it was made: the wake of a rocket, or a marker canister burning on the ground. */
UCLASS()
class ZOMBIESHOOTER_API AZSSealSmoke : public AActor
{
	GENERATED_BODY()
public:
	AZSSealSmoke();
	virtual void Tick(float DeltaSeconds) override;
	/** A canister of that colour, burning for so long. */
	static AZSSealSmoke* Marker(UWorld* World, const FVector& At, const FLinearColor& Colour, float Seconds);
	void SetColour(const FLinearColor& Colour);
	UZSSealDust* GetCloud() const { return Cloud; }
	/** No more smoke is coming: gone once what there is has thinned out. */
	void Finish(float After) { SetLifeSpan(After); BurnUntil = -1.0; }

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UZSSealDust> Cloud;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Can;
	double BurnUntil = -1.0;
	float Timer = 0.f;
};

/** An RPG round on its way: slow enough to be seen coming, a grey wake behind it, and the blast of a shell where it strikes. */
UCLASS()
class ZOMBIESHOOTER_API AZSSealRocket : public AActor
{
	GENERATED_BODY()
public:
	AZSSealRocket();
	virtual void Tick(float DeltaSeconds) override;
	static AZSSealRocket* Launch(AZSRaidSoldier* By, const FVector& From, const FVector& At);

private:
	void Burst(const FVector& At);
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UPointLightComponent> Glow;
	UPROPERTY(Transient) TObjectPtr<AZSSealSmoke> Wake;
	TWeakObjectPtr<AZSRaidSoldier> Shooter;
	FVector Velocity = FVector::ZeroVector;
	FVector LastPuff = FVector::ZeroVector;
	float Flown = 0.f;
	bool bBurst = false;
};
