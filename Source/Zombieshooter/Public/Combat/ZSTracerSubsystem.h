#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSTracerSubsystem.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Visible bullet tracers: a thin glowing streak that flies from the muzzle to where the shot landed at bullet-ish speed
 * (the shot itself is still an instant trace, as in the classic round-based shooters). Pooled mesh components on one
 * transient actor, so a full-auto spray costs no spawning.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSTracerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** A streak from Start to End. Speed in cm/s; Length of the streak in cm; bHot = upgraded / special round colour. */
	void Fire(const FVector& Start, const FVector& End, bool bHot = false, float Speed = 32000.f, float Length = 260.f,
		FLinearColor Tint = FLinearColor::Transparent,   // Tint: a camo's tracer colour (alpha 0 = standard; forged rounds keep theirs)
		float MinThick = 0.f);   // cm: at least this thick (distant fire, hundreds of metres off, is otherwise thinner than a pixel)

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UZSTracerSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickableInEditor() const override { return false; }

private:
	struct FTracer
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;   // owned (and kept alive) by the holder actor
		FVector Start = FVector::ZeroVector;
		FVector Dir = FVector::ForwardVector;
		float Total = 0.f;
		float Travelled = 0.f;
		float Speed = 0.f;
		float Length = 0.f;
		float MinThick = 0.f;
		bool bActive = false;
	};
	TArray<FTracer> Pool;
	TWeakObjectPtr<AActor> Holder;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Warm;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Hot;
	/** One material per camo tracer colour, made on first use. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Tinted;
	TArray<FLinearColor> TintedColours;
	UMaterialInterface* TintedMaterial(const FLinearColor& Tint);
	bool bTriedSetup = false;
	bool Setup();
};
