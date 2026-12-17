// Before the team's boots hit the sand: the commander's briefing, then the ride in. (Part of AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidLayout.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "UI/ZSHUD.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Zombieshooter.h"

namespace
{
	/** "Go again" from the end screen goes straight in: the man has heard the briefing. (Lives across the restart.) */
	bool GRaidSkipIntroOnce = false;
}

void AZSGameMode_Raid::SkipIntroNextTime()
{
	GRaidSkipIntroOnce = true;
}

bool AZSGameMode_Raid::IsBriefing() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return GS && GS->Phase == EZSRaidPhase::Briefing;
}

bool AZSGameMode_Raid::TickIntro(float DeltaSeconds)
{
	// True while the intro has the game (the mission has not begun).
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || IntroStage >= 3)
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (IntroStage == 0)
	{
		if (Now < 0.3f)
		{
			return true;
		}
		bool bIntro = !GRaidSkipIntroOnce;
		GRaidSkipIntroOnce = false;
#if !UE_BUILD_SHIPPING
		// Automated runs go straight to the mission unless they ask for the intro.
		// (-ZSAutoShot=T and its kin carry a value, so they are looked for as text.)
		if ((FCString::Stristr(FCommandLine::Get(), TEXT("-ZSAuto")) && !FParse::Param(FCommandLine::Get(), TEXT("ZSRaidIntro"))) || FParse::Param(FCommandLine::Get(), TEXT("ZSRaidNoIntro")))
		{
			bIntro = false;
		}
#endif
		if (!bIntro)
		{
			IntroStage = 3;
			return false;
		}
		IntroStage = 1;
		GS->Phase = EZSRaidPhase::Briefing;
		GS->BriefingPage = 0;
		GS->BriefingPageTime = Now;
		GS->BriefingPageReadTime = AZSHUD::RaidBriefingPageLength(0);
		Me->DisableInput(PC);
		UE_LOG(LogZS, Log, TEXT("Raid phase: briefing"));
		return true;
	}
	if (IntroStage == 1)
	{
		return true;   // (the pages turn on ENTER / A: AdvanceBriefing)
	}
	// Stage 2: the ride in.
	if (Now - GS->InsertionTime > 1.6f)
	{
		IntroStage = 3;
		Me->EnableInput(PC);
		return false;
	}
	return true;
}

void AZSGameMode_Raid::AdvanceBriefing(bool bAll)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IntroStage != 1)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// A first press finishes the page that is still being read out; the next one turns it.
	if (!bAll && Now - GS->BriefingPageTime < GS->BriefingPageReadTime)
	{
		GS->BriefingPageTime = Now - 1000.f;
		return;
	}
	if (!bAll && GS->BriefingPage + 1 < AZSGameState_Raid::BriefingPages)
	{
		++GS->BriefingPage;
		GS->BriefingPageTime = Now;
		GS->BriefingPageReadTime = AZSHUD::RaidBriefingPageLength(GS->BriefingPage);
		return;
	}
	IntroStage = 2;
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = Now;
	UE_LOG(LogZS, Log, TEXT("Raid phase: insertion"));
}
