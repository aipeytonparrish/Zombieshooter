#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ZSCrowdBake.generated.h"

class UAnimSequence;
class USkeletalMesh;

/** Editor only (Tools/City/import_city.py): a clip written out again as one body wears it, for the crowd the graphics card moves by itself.
 *  There nothing keeps a body's own bone lengths, as ZSBodyProportions::Keep does for everybody else, so the clip has to have them in it. */
UCLASS()
class ZOMBIESHOOTER_API UZSCrowdBake : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "ZS|Tools")
	static bool BakeClip(USkeletalMesh* Body, UAnimSequence* From, UAnimSequence* Into, int32 Fps = 20, float ArmsOut = 0.f);
};
