#include "Bunker/ZSBunkerGameMode.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Engine/World.h"

AZSBunkerGameMode::AZSBunkerGameMode()
{
}

void AZSBunkerGameMode::BeginPlay()
{
	Super::BeginPlay();
	FZSRunResult Previous;
	if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this); Profile && Profile->ConsumeForceQuitNotice(Previous))
	{
		FString Lost;
		for (const FText& T : Previous.LostItems)
		{
			Lost += (Lost.IsEmpty() ? TEXT("") : TEXT(", ")) + T.ToString();
		}
		Notice = FText::Format(NSLOCTEXT("ZS", "ForceQuitNotice", "Your last run was quit mid-match and counts as a loss{0}"),
			Lost.IsEmpty() ? FText::GetEmpty() : FText::FromString(FString::Printf(TEXT(" - lost: %s"), *Lost)));
		NoticeTime = 10.f;
	}
	else if (const UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this); P && P->GetStash().Num() > 0)
	{
		// Back from the city with a haul: the camp is buying.
		Notice = FText::Format(NSLOCTEXT("ZS", "StashNotice", "{0} valuables worth ${1} in your stash - the camp buys them at the MARKET"),
			FText::AsNumber(P->GetStash().Num()), FText::AsNumber(P->GetStashValue()));
		NoticeTime = 8.f;
	}
}
