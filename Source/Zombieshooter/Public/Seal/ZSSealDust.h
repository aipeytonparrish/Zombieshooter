#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ZSSealDust.generated.h"

/** Rolling dust: soft cards that face the camera, thrown out, slowed, swelling and thinning. One draw for all of it. */
UCLASS()
class ZOMBIESHOOTER_API UZSSealDust : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()
public:
	UZSSealDust();
	virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	/** Size in cm across at the start and the end; Thick 0..1. bWind: carried along, not thrown: it keeps its speed and its height. */
	void Puff(const FVector& At, const FVector& Velocity, float SizeFrom, float SizeTo, float Life, float Thick, bool bWind = false);

private:
	struct FPuff { FVector P, V; float From, To, Age, Life, Thick, Roll, Turn, Light; int32 Cell; bool bWind; };
	TArray<FPuff> Puffs;
	static constexpr int32 Most = 170;
};
