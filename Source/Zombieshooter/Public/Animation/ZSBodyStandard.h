// The one place that says what a body is, and the watcher that sees to it that every person in the game keeps to it.
// Docs/BodyStandard.md is the rule in words; Tools/Body/ is the same rule for the files, before they come into the game.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSBodyStandard.generated.h"

class ACharacter;
class USkeletalMesh;
class USkeletalMeshComponent;

namespace ZSBody
{
	/** What is wrong with this body's bones ("" when it is right): `root` first, on the ground, unturned, unscaled; `pelvis` under it; every
	 *  bone the code and the clips use, each under its right parent. */
	ZOMBIESHOOTER_API FString Judge(const USkeletalMesh* Mesh);
	/** The body's own first bone is the root, so a clip's travel can be taken off it. (Never pin a body that has none: that pins the hips.) */
	ZOMBIESHOOTER_API bool HasRoot(const FReferenceSkeleton& Bones);
	/** How high this bone stands over the ground on the body at rest, cm. */
	ZOMBIESHOOTER_API float RestHeight(const USkeletalMesh* Mesh, FName Bone);
}

/**
 * Looks at every person near the camera, all the time, in every test run (and with zs.Body.Watch 1 in any other): is something of him
 * on the ground, do his hips move when he walks, are his hands on the gun, his finger on the trigger when he aims, do his planted feet stay where they are, is his back
 * straight. Says "BODY WRONG" with the man, the clip and the number the moment one is not, and "BODY CHECK PASS" or "FAIL" at the end.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSBodyWatch : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UZSBodyWatch, STATGROUP_Tickables); }
	virtual void Deinitialize() override;

private:
	struct FPerson
	{
		FString Doing;              // (what the window was opened on: standing, walking, ...: a change starts a new one)
		float Time = 0.f, LowFoot = 1e6f, LowAny = 1e6f, HighFoot = -1e6f, HipsLow = 1e6f, HipsHigh = -1e6f, Slide = 0.f, SlideTime = 0.f, HandR = 0.f, HandL = 0.f, Finger = 0.f, Lean = 0.f, Speed = 0.f;
		float TipLow = 1e6f, TipHigh = -1e6f, ClipLow = 1e6f, ClipHigh = -1e6f, Fold = 0.f, SpeedLow = 1e6f, SpeedHigh = 0.f, FaceWas = 0.f, Turned = 0.f;   // (his hips: how far they tip, how much more he folds at the belt than his clip)
		FName On;   // (what his foot is over)
		int32 Looks = 0;
		FVector Foot[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bFoot = false;
	};
	TMap<TWeakObjectPtr<const ACharacter>, FPerson> People;
	TMap<FString, int32> Wrong;     // (fault and state -> how often)
	TMap<FString, FVector2f> Slides;  // (state -> cm slid, seconds planted)
	TSet<TWeakObjectPtr<const USkeletalMesh>> Judged;
	int32 Windows = 0, Faults = 0, BadBodies = 0, Told = 0;
	double NextSum = 60.0;
	float Pace = 0.f;
	FName Floor;

	void Close(const ACharacter* Who, const USkeletalMeshComponent* Body, FPerson& P);
	void Fault(const ACharacter* Who, const USkeletalMeshComponent* Body, const FString& Doing, const TCHAR* What, float Number);
	void Sum(bool bEnd);
};
