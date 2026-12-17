#include "Bunker/ZSBunkerGameMode.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Engine/World.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Player/ZSPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Core/ZSLevelCatalog.h"
#include "Zombieshooter.h"

AZSBunkerGameMode::AZSBunkerGameMode()
{
}

void AZSBunkerGameMode::BeginPlay()
{
	Super::BeginPlay();
	// The SEAL game's front end is out in the desert: the zombie game's rooftop (the startup map) sends you there
	// before anything happens here. (zs.MilitaryFrontEnd 0, or -ZSWalkHub, keeps the rooftop.)
	if (!IsA<AZSFrontEndGameMode>() && ZSBunkerMenus::IsMilitary() && !FParse::Param(FCommandLine::Get(), TEXT("ZSWalkHub")))
	{
		UE_LOG(LogZS, Log, TEXT("Front end: the SEAL game's front end is in the desert - going there."));
		FTimerHandle Go;
		GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/ZS/Maps/L_Raid")), true, TEXT("game=FrontEnd"));
		}), 0.05f, false);
		return;
	}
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
	else if (const UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this); P && P->GetStash().Num() > 0 && !ZSBunkerMenus::IsMilitary())
	{
		// Back from the city with a haul: the camp is buying.
		Notice = FText::Format(NSLOCTEXT("ZS", "StashNotice", "{0} valuables worth ${1} in your stash - the camp buys them at the MARKET"),
			FText::AsNumber(P->GetStash().Num()), FText::AsNumber(P->GetStashValue()));
		NoticeTime = 8.f;
	}
	// The safe house is a front-end now: straight into the main menu over a shot of the survivor (no walking about).
	bFrontEnd = bFrontEnd && !FParse::Param(FCommandLine::Get(), TEXT("ZSWalkHub"));
	if (bFrontEnd)
	{
		FTimerHandle Open;
		GetWorldTimerManager().SetTimer(Open, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (AZSPlayerController* PC = Cast<AZSPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
			{
				ZSBunkerMenus::OpenFrontEnd(PC);
			}
		}), 0.15f, false);
	}
}
