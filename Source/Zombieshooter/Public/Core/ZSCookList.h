#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ZSCookList.generated.h"

/** What goes into the packaged game besides the map: the code finds most of its assets by name, which the cooker cannot see.
 *  Tools/Package/make_cook_list.py fills one (/Game/ZS/Data/DA_ZS_SealGame) from what the game really loads. */
UCLASS(BlueprintType)
class ZOMBIESHOOTER_API UZSCookList : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS")
	TArray<FSoftObjectPath> Assets;
};
