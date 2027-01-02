#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSHospDevice.generated.h"

class UStaticMeshComponent;

/**
 * The puzzle in the case: coloured wires, and notes that say in what order they come out. Made up for this game and drawn anew every time: an
 * order, one wire that must be left alone, and just enough true sentences about them that only one order fits all of them.
 */
struct FZSWirePuzzle
{
	static const TCHAR* ColourName(int32 C);
	static FLinearColor Colour(int32 C);
	struct FClue { int32 Kind = 0, A = 0, B = 0; FString Text() const; bool Fits(const TArray<int32>& Order, int32 Dud) const; };
	/** How they lie, left to right: which colour each one has. */
	TArray<int32> Wires;
	/** The colours in the order they are cut, and the one that is not. */
	TArray<int32> Order;
	int32 Dud = -1;
	/** All that is needed; Where: 0 on the case itself, 1.. on a page somebody has to find. */
	struct FNote { FClue Clue; int32 Where = 0; };
	TArray<FNote> Notes;
	void Draw(int32 Count, int32 OnCase, int32 Pages);
	/** How many orders fit the notes found so far (bits of Where). */
	int32 StillPossible(uint32 Found, TArray<int32>* Next = nullptr) const;
};

/** The case on its trolley, its lid up, the wires over it. */
UCLASS()
class ZOMBIESHOOTER_API AZSHospDevice : public AActor
{
	GENERATED_BODY()

public:
	AZSHospDevice();
	void Set(const FZSWirePuzzle& P);
	virtual void Tick(float DeltaSeconds) override;
	/** The wire his hand is on (-1 none). */
	void Point(int32 Wire) { Pointed = Wire; }
	void Cut(int32 Wire);
	/** A mistake: it jumps and the lamp goes red. */
	void Jolt();
	void MakeSafe();
	/** Where the eyes go while he works on it, and the wire's middle. */
	FTransform GetView() const;
	/** The lamp on his helmet, while he kneels at it. */
	void Light(bool bOn);
	FVector WireAt(int32 Wire) const;
	/** Seconds left: the lamp blinks by it. */
	float Left = 600.f;
	TFunction<void()> OnBeep;

private:
	void Shape(int32 Wire);
	struct FWire { int32 Colour = 0; float Y = 0.f; bool bCut = false; float Drop = 0.f, Lift = 0.f; };
	TArray<FWire> Wires;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Bits;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Case;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lamp;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Glow;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Torch;
	int32 Pointed = -1;
	float BlinkIn = 0.f, On = 0.f, Shake = 0.f;
	bool bSafe = false;
};
