#include "Core/ZSOpenWorldNavigationSystem.h"

UZSOpenWorldNavigationSystem::UZSOpenWorldNavigationSystem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bGenerateNavigationOnlyAroundNavigationInvokers = true;   // also set in DefaultEngine.ini (it's a config property)
}
