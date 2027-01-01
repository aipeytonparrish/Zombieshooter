#pragma once

#include "CoreMinimal.h"
#include "Raid/ZSRaidCivilian.h"
#include "ZSCityMan.generated.h"

/**
 * A man with a telephone in a crowded street: one of a dozen, and one of the dozen is the one they are after. He walks the pavements like
 * everybody else, stops to look at the screen, and now and then puts it to his ear. What he wears and carries is what Anchor described -
 * or nearly (AZSGameMode_City).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSCityMan : public AZSRaidCivilian
{
	GENERATED_BODY()

public:
	AZSCityMan();
	/** The one. */
	bool bHim = false;
	/** What he carries on his back, and its colour (AZSCityMan::BagWord). */
	int32 Bag = 0;
	/** What they know him by, as Anchor says it. */
	static const TCHAR* ClothesWord(int32 Look);
	static const TCHAR* BagWord(int32 Bag);
	static constexpr int32 Bags = 4;
	/** The three bodies that are men (AZSRaidCivilian::Look). */
	static constexpr int32 MenLooks[3] = { 0, 2, 4 };

	/** He knows they are there: he runs, with his thumb on it. */
	void Bolt(const FVector& From);
	bool IsBolting() const { return bBolting; }
	/** On the telephone this moment. */
	bool IsCalling() const { return Calling; }
	/** When he made the last call (world seconds). */
	double LastCall = -100.0;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	FVector GetPhoneLocation() const;

private:
	void NextLeg();
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Phone;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pack;
	int32 Node = -1, Before = -1;
	double PauseUntil = 0.0, NextCall = 0.0, CallUntil = 0.0, LookUntil = 0.0, LegSince = 0.0;
	FVector BoltFrom = FVector::ZeroVector;
	bool bBolting = false;
	bool Calling = false;
};
