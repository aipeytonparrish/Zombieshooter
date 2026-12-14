#pragma once

#include "CoreMinimal.h"
#include "NavigationSystem.h"
#include "ZSOpenWorldNavigationSystem.generated.h"

/**
 * Navigation for the open map: the NavMesh is built only around navigation invokers (the player carries one), so a
 * square kilometre of city never has to be generated at load. Set per level in World Settings > Navigation System
 * Config > Navigation System Class (create_expedition_map.py does it); every other map keeps the default system.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSOpenWorldNavigationSystem : public UNavigationSystemV1
{
	GENERATED_BODY()

public:
	UZSOpenWorldNavigationSystem(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
