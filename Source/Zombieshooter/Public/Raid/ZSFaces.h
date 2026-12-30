// Faces that move: everybody near the camera whose body has the three face shapes (Tools/Seal/faces.py) blinks, talks when he
// has a line, screws his face up when he is hit, and goes slack when he is dead.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSFaces.generated.h"

class ACharacter;

UCLASS()
class ZOMBIESHOOTER_API UZSFaces : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** He says something this long (seconds). */
	static void Speak(const AActor* Who, float Seconds);
	/** He was hit. */
	static void Hurt(const AActor* Who);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FFace
	{
		TWeakObjectPtr<ACharacter> Who;
		bool bShapes = false;
		double SpeakTill = 0.0, HurtTill = 0.0, BlinkAt = 0.0;
		float Talk = 0.f, Blink = 0.f, Brow = 0.f, Seed = 0.f;
	};
	FFace& Of(ACharacter* Who);
	TMap<TWeakObjectPtr<ACharacter>, FFace> Faces;
	double NextLook = 0.0;
	TArray<TWeakObjectPtr<ACharacter>> Near;
};
