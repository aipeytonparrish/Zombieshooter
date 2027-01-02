#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSLakeLamps.generated.h"

class ULocalLightComponent;
class UStaticMeshComponent;
class USphereComponent;

/**
 * Every lamp of the compound by the lake (lake.json, "lamps"): poles, bulbs in the rooms, the searchlights on the towers, fires in barrels.
 * A round puts one out for good; the power cut puts out all but the fires. How much light falls on a place is asked here, and that is what
 * the guards' eyes go by.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSLakeLamps : public AActor
{
	GENERATED_BODY()

public:
	AZSLakeLamps();
	void Begin();
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer) override;

	/** 0 (the dark) to 1 (right under a lamp). */
	float LightAt(const FVector& P, const AActor* Not = nullptr) const;
	void SetPower(bool bOn) { bPower = bOn; }
	bool HasPower() const { return bPower; }
	/** The alarm: the searchlights stop idling round, and follow whoever this is while they can see him. */
	/** Ground the searchlights keep off for a while. */
	FVector Spare = FVector::ZeroVector;
	double SpareUntil = -1.0;
	void SetAlarm(AActor* Who) { Chase = Who; }
	int32 CountBroken() const { return Broken; }
	int32 Num() const { return Lamps.Num(); }
	FVector Where(int32 i) const { return Lamps.IsValidIndex(i) ? Lamps[i].At : FVector::ZeroVector; }
	/** Called with the place of a lamp that has just been shot out. */
	TFunction<void(const FVector&)> OnBroken;

private:
	enum EKind { Pole, Bulb, Search, Fire };
	struct FLamp { FVector At = FVector::ZeroVector; float Yaw = 0.f, Pitch = 0.f, Face = 0.f, Now = 0.f, Full = 0.f; int32 Kind = 0; bool bBroken = false, bNear = false; };
	bool IsLit(const FLamp& L) const { return !L.bBroken && (bPower || L.Kind == Fire); }
	void Break(int32 i);
	TArray<FLamp> Lamps;
	UPROPERTY(Transient) TArray<TObjectPtr<ULocalLightComponent>> Lights;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Glows;
	UPROPERTY(Transient) TArray<TObjectPtr<USphereComponent>> Glass;
	TWeakObjectPtr<AActor> Chase;
	bool bPower = true;
	int32 Broken = 0;
	float SortIn = 0.f;
};
