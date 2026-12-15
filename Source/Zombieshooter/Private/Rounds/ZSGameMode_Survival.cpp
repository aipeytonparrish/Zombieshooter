#include "Rounds/ZSGameMode_Survival.h"
#include "Rounds/ZSRoundManagerComponent.h"
#include "Rounds/ZSRunTaskComponent.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombies/ZSZombieBase.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Core/ZSLevelCatalog.h"
#include "Misc/PackageName.h"
#include "EngineUtils.h"
#include "World/ZSBarricade.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Zombieshooter.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"

AZSGameMode_Survival::AZSGameMode_Survival()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	GameStateClass = AZSGameState_Survival::StaticClass();
	RoundManager = CreateDefaultSubobject<UZSRoundManagerComponent>(TEXT("RoundManager"));
	Tasks = CreateDefaultSubobject<UZSRunTaskComponent>(TEXT("Tasks"));
}

void AZSGameMode_Survival::BeginPlay()
{
	Super::BeginPlay();
	EnsureDeployed();

	static const TCHAR* Lines[] = { TEXT("DoubleKill"), TEXT("TripleKill"), TEXT("QuadKill"), TEXT("Rampage"), TEXT("Massacre"), TEXT("Carnage"),
		TEXT("Excommunicated"), TEXT("OnFire"), TEXT("Unstoppable"), TEXT("Untouchable"), TEXT("Legendary"), TEXT("Headshot"), TEXT("HereTheyCome"),
		TEXT("RoundSurvived"), TEXT("BossIncoming"), TEXT("Horde"), TEXT("Exotic"), TEXT("MaxAmmo") };
	for (const TCHAR* Line : Lines)
	{
		const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/Announcer/SW_Announcer_%s.SW_Announcer_%s"), Line, Line);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			AnnouncerLines.Add(FName(Line), Sound);
		}
	}
	if (AnnouncerLines.Num() > 0)
	{
		AnnouncerVoice = UGameplayStatics::CreateSound2D(this, AnnouncerLines.CreateConstIterator().Value(), 1.4f, 1.f, 0.f, nullptr, true, false);
	}

	if (AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>())
	{
		FZSRunResult Previous;
		if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this); Profile && Profile->ConsumeForceQuitNotice(Previous))
		{
			FString Lost;
			for (const FText& T : Previous.LostItems)
			{
				Lost += (Lost.IsEmpty() ? TEXT("") : TEXT(", ")) + T.ToString();
			}
			GS->Notice = FText::Format(NSLOCTEXT("ZS", "ForceQuitNotice", "Your last run was quit mid-match and counts as a loss{0}"),
				Lost.IsEmpty() ? FText::GetEmpty() : FText::FromString(FString::Printf(TEXT(" - lost: %s"), *Lost)));
		}
	}
}

void AZSGameMode_Survival::EnsureDeployed()
{
	if (bDeployed)
	{
		return;
	}
	bDeployed = true;
	if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		Deployed = Profile->BeginRun(IsExpeditionMode());
		if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this)) { Missions->BeginRun(); }
		if (AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>())
		{
			GS->AtRisk = Profile->GetAtRiskNames();
		}
	}
}

TArray<FZSInventoryWeapon> AZSGameMode_Survival::GetDeployedWeapons()
{
	EnsureDeployed();
	return Deployed;
}

// ---- Economy --------------------------------------------------------------------------------

void AZSGameMode_Survival::AddReward(int32 XP, int32 Cash, const FText& Label, bool bBig)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS || bRunEnded)
	{
		return;
	}
	if (GS->IsPowerUpActive(EZSPowerUp::Payday))
	{
		XP *= 2;
		Cash *= 2;
	}
	GS->RunXP += XP;
	GS->RunCash += Cash;
	const FText Line = Label.IsEmpty()
		? FText::Format(NSLOCTEXT("ZS", "RewardLine", "+{0} XP   ${1}"), FText::AsNumber(XP), FText::AsNumber(Cash))
		: FText::Format(NSLOCTEXT("ZS", "RewardLineLabel", "{0}  +{1} XP   ${2}"), Label, FText::AsNumber(XP), FText::AsNumber(Cash));
	GS->AddPopup(Line, bBig);
}

void AZSGameMode_Survival::RewardHit(AZSZombieBase* Zombie)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS || bRunEnded || !Zombie || Zombie->PaidHits >= MaxPaidHits)
	{
		return;
	}
	++Zombie->PaidHits;
	const int32 Cash = HitCash * (GS->IsPowerUpActive(EZSPowerUp::Payday) ? 2 : 1);
	GS->RunCash += Cash;
	GS->AddCashTick(Cash, GetWorld()->GetTimeSeconds());
}

void AZSGameMode_Survival::RewardKill(AZSZombieBase* Zombie, bool bHeadshot)
{
	const float Now = GetWorld()->GetTimeSeconds();
	KillStreak = (Now - LastKillTime <= MultiKillWindow) ? KillStreak + 1 : 1;
	LastKillTime = Now;

	const bool bRunner = Zombie && Zombie->ZombieType == EZSZombieType::Runner;
	const bool bSpecial = Zombie && Zombie->IsSpecial();
	const bool bBrute = Zombie && Zombie->ZombieType == EZSZombieType::Brute;
	if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this))
	{
		Missions->Record(EZSMissionStat::Kills);
		if (bHeadshot) { Missions->Record(EZSMissionStat::Headshots); }
		if (bRunner) { Missions->Record(EZSMissionStat::RunnerKills); }
		if (KillStreak >= 2) { Missions->Record(EZSMissionStat::MultiKills); }
		if (Zombie && Zombie->IsAlpha()) { Missions->Record(EZSMissionStat::AlphaKills); }
	}
	Tasks->OnZombieKilled();
	if (AZSGameState_Survival* KGS = GetGameState<AZSGameState_Survival>())
	{
		KGS->NoteKill(Zombie && Zombie->IsAlpha());
	}
	const bool bAlpha = Zombie && Zombie->IsAlpha();
	const int32 SpecialBonus = bBrute ? 150 : (bAlpha ? 120 : (bSpecial ? 20 : 0));
	int32 XP = KillXP + (bRunner ? RunnerBonus : 0) + (bHeadshot ? HeadshotBonus : 0) + SpecialBonus;
	const bool bKnife = Zombie && Zombie->bMeleeHit;
	const int32 Cash = KillCash + (bRunner ? RunnerBonus : 0) + (bHeadshot ? HeadshotBonus : 0) + SpecialBonus + (bKnife ? MeleeKillBonus : 0);
	FText Label;
	if (bAlpha)
	{
		Label = NSLOCTEXT("ZS", "AlphaKilled", "ALPHA KILLED");
	}
	else if (bKnife && !bSpecial)
	{
		Label = NSLOCTEXT("ZS", "KnifeKill", "KNIFE KILL");
	}
	else if (bSpecial)
	{
		Label = FText::Format(NSLOCTEXT("ZS", "SpecialKilled", "{0} KILLED"), AZSZombieBase::TypeName(Zombie->ZombieType));
	}
	else if (bHeadshot)
	{
		Label = NSLOCTEXT("ZS", "Headshot", "HEADSHOT");
	}
	// Combo meter: every kill inside the window adds to it (a mass wipe counts once). The multiplier scales this kill's
	// XP, and its cash by half as much, before multi-kill XP and Payday.
	float ComboMul = 1.f;
	if (AZSGameState_Survival* CGS = GetGameState<AZSGameState_Survival>())
	{
		if (!bSuppressCallouts || !bComboCountedThisWipe)
		{
			CGS->Combo = (Now <= CGS->ComboExpires) ? CGS->Combo + 1 : 1;
			bComboCountedThisWipe = bSuppressCallouts;
			// Milestones: a call-out and a little armor back.
			if (CGS->Combo == 10 || CGS->Combo == 25 || CGS->Combo == 50)
			{
				const TCHAR* Line = CGS->Combo == 10 ? TEXT("OnFire") : CGS->Combo == 25 ? TEXT("Unstoppable") : TEXT("Legendary");
				Announce(Line, FText::Format(NSLOCTEXT("ZS", "AnnCombo", "COMBO x{0}"), FText::AsNumber(CGS->Combo)), CGS->Combo >= 25 ? 5 : 4,
					NSLOCTEXT("ZS", "AnnComboSub", "+25 ARMOR"));
				if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
				{
					if (UZSHealthComponent* H = P->FindComponentByClass<UZSHealthComponent>()) { H->AddArmor(25.f); }
				}
			}
		}
		CGS->ComboExpires = Now + CGS->ComboWindow;
		ComboMul = CGS->GetComboMultiplier();
	}
	XP = FMath::RoundToInt(XP * ComboMul);
	const int32 ComboCash = FMath::RoundToInt(Cash * (1.f + (ComboMul - 1.f) * 0.5f));
	if (KillStreak >= 2)
	{
		XP += MultiKillXP * (KillStreak - 1);
	}

	// Arcade call-outs: multi-kills (within MultiKillWindow of each other), then clean streaks (kills without being hit).
	struct FTierLine { const TCHAR* Line; FText Text; };
	static const FTierLine Multi[] = {
		{ TEXT("DoubleKill"), NSLOCTEXT("ZS", "Ann_Double", "DOUBLE KILL") },
		{ TEXT("TripleKill"), NSLOCTEXT("ZS", "Ann_Triple", "TRIPLE KILL") },
		{ TEXT("QuadKill"), NSLOCTEXT("ZS", "Ann_Quad", "QUAD KILL") },
		{ TEXT("Rampage"), NSLOCTEXT("ZS", "Ann_Rampage", "RAMPAGE") },
		{ TEXT("Massacre"), NSLOCTEXT("ZS", "Ann_Massacre", "MASSACRE") },
		{ TEXT("Carnage"), NSLOCTEXT("ZS", "Ann_Carnage", "CARNAGE") },
		{ TEXT("Excommunicated"), NSLOCTEXT("ZS", "Ann_Excommunicated", "EXCOMMUNICATED") },
	};
	bool bCalled = bSuppressCallouts;
	if (KillStreak >= 2 && !bSuppressCallouts)
	{
		const int32 Idx = FMath::Min(KillStreak - 2, (int32)UE_ARRAY_COUNT(Multi) - 1);
		// Past the last tier, keep calling it every 2 extra kills with the running count.
		if (KillStreak - 2 < (int32)UE_ARRAY_COUNT(Multi) || (KillStreak % 2) == 0)
		{
			Announce(Multi[Idx].Line, Multi[Idx].Text, FMath::Min(1 + Idx, 6),
				FText::Format(NSLOCTEXT("ZS", "Ann_MultiSub2", "+{1} XP"), FText::AsNumber(KillStreak), FText::AsNumber(MultiKillXP * (KillStreak - 1))));
			bCalled = true;
		}
	}
	if (AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>())
	{
		const AZSPlayerCharacter* Player = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		const float Hurt = Player ? Player->GetLastDamageTime() : -1.f;
		if (Hurt != StreakSince)
		{
			StreakSince = Hurt;
			GS->CleanStreak = 0;
		}
		++GS->CleanStreak;
		struct FStreak { int32 Kills; const TCHAR* Line; FText Text; int32 Tier; int32 Bonus; };
		static const FStreak Streaks[] = {
			{ 15, TEXT("OnFire"), NSLOCTEXT("ZS", "Ann_OnFire", "ON FIRE"), 3, 100 },
			{ 30, TEXT("Unstoppable"), NSLOCTEXT("ZS", "Ann_Unstoppable", "UNSTOPPABLE"), 4, 250 },
			{ 50, TEXT("Untouchable"), NSLOCTEXT("ZS", "Ann_Untouchable", "UNTOUCHABLE"), 5, 500 },
			{ 80, TEXT("Legendary"), NSLOCTEXT("ZS", "Ann_Legendary", "LEGENDARY"), 6, 1000 },
		};
		for (const FStreak& S : Streaks)
		{
			if (GS->CleanStreak == S.Kills)
			{
				Announce(S.Line, S.Text, S.Tier, FText::Format(NSLOCTEXT("ZS", "Ann_StreakSub2", "{0} UNHURT  +{1} XP"), FText::AsNumber(S.Kills), FText::AsNumber(S.Bonus)));
				XP += S.Bonus;
				bCalled = true;
			}
		}
		const float Now2 = GetWorld()->GetTimeSeconds();
		if (!bCalled && bHeadshot && Now2 - LastHeadshotLine > 9.f)
		{
			LastHeadshotLine = Now2;
			Announce(TEXT("Headshot"), NSLOCTEXT("ZS", "Ann_Headshot", "HEADSHOT"), 1);
		}
		// Cash pops out of the body, arcade style.
		if (Zombie && !bSuppressCallouts)
		{
			const FLinearColor Green(0.35f, 1.f, 0.3f, 1.f);
			GS->AddWorldPopup(Zombie->GetActorLocation() + FVector(0.f, 0.f, 70.f), FText::Format(NSLOCTEXT("ZS", "CashPop", "+${0}"), FText::AsNumber(ComboCash * (GS->IsPowerUpActive(EZSPowerUp::Payday) ? 2 : 1))), Green, bHeadshot ? 1.25f : 1.f);
		}
	}
	AddReward(XP, ComboCash, Label);
}

void AZSGameMode_Survival::Announce(const TCHAR* Line, const FText& Text, int32 Tier, const FText& SubText)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	static const TSet<FName> KillLines = { TEXT("DoubleKill"), TEXT("TripleKill"), TEXT("QuadKill"), TEXT("Rampage"), TEXT("Massacre"),
		TEXT("Carnage"), TEXT("Excommunicated"), TEXT("OnFire"), TEXT("Unstoppable"), TEXT("Untouchable"), TEXT("Legendary"), TEXT("Headshot") };
	const FName LineName(Line);
	// An event or loot banner on screen (horde, blackout, threat, exfil, exotic drop) is not wiped by an everyday kill
	// call-out: a kill line of the same or a lower tier (and its voice) is skipped while the banner is up (the HUD shows
	// those for 3 s). Bigger ones still land (SCORCHED EARTH and BOSS DOWN borrow kill lines at tier 6).
	const bool bEventUp = GS->Announcement.Style != 1 && !GS->Announcement.Text.IsEmpty() && Now - GS->Announcement.Time < 2.8f;
	if (bEventUp && KillLines.Contains(LineName) && Tier <= GS->Announcement.Tier)
	{
		return;
	}
	// A warning (horde, blackout, exfil...) always replaces a loot brag (EXOTIC DROP) - the warning matters more.
	const bool bIncomingEvent = !KillLines.Contains(LineName) && LineName != TEXT("Exotic");
	const bool bLootUp = GS->Announcement.Style == 2;
	if (Tier < GS->Announcement.Tier && Now - GS->Announcement.Time < (bEventUp ? 2.8f : 1.4f) && !(bIncomingEvent && bLootUp))
	{
		return;   // a bigger call-out is still on screen (an event banner holds for its whole life)
	}
	if (!Text.IsEmpty())   // empty text = voice only
	{
		GS->Announcement.Text = Text;
		GS->Announcement.SubText = SubText;
		GS->Announcement.Time = Now;
		GS->Announcement.Tier = Tier;
		GS->Announcement.Style = LineName == TEXT("Exotic") ? 2 : (KillLines.Contains(LineName) ? 1 : 0);
	}
	const TObjectPtr<USoundBase>* Sound = AnnouncerLines.Find(FName(Line));
	if (Sound && *Sound && AnnouncerVoice)
	{
		AnnouncerVoice->Stop();
		AnnouncerVoice->SetSound(*Sound);
		AnnouncerVoice->Play();
	}
}

void AZSGameMode_Survival::OnRoundStarted(int32 Round)
{
	Tasks->OnRoundStarted(Round);
	if (Round > 1)
	{
		if (AZSPlayerCharacter* PC = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0))) { PC->AddGrenades(2); }
	}
	const AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (GS && GS->bBlitzRound)
	{
		Announce(TEXT("Horde"), NSLOCTEXT("ZS", "Ann_Horde", "HORDE INCOMING"), 4, FText::Format(NSLOCTEXT("ZS", "Ann_RoundSub", "ROUND {0}"), FText::AsNumber(Round)));
	}
	else if (Round > 1)
	{
		Announce(TEXT("HereTheyCome"), NSLOCTEXT("ZS", "Ann_HereTheyCome", "HERE THEY COME"), 0, FText::Format(NSLOCTEXT("ZS", "Ann_RoundSub", "ROUND {0}"), FText::AsNumber(Round)));
	}
}

void AZSGameMode_Survival::OnRoundCleared(int32 Round)
{
	if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this))
	{
		Missions->Record(EZSMissionStat::RoundsSurvived);
		Missions->Record(EZSMissionStat::ReachRound, Round);
	}
	AddReward(RoundXPBase + RoundXPPerRound * Round, RoundCashPerRound * Round,
		FText::Format(NSLOCTEXT("ZS", "RoundBonus", "ROUND {0} SURVIVED"), FText::AsNumber(Round)), true);
	Announce(TEXT("RoundSurvived"), FText::GetEmpty(), 0);   // the round bonus popup already says it

	const AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (GS && Round >= GS->WinRound)
	{
		EndRun(EZSRunOutcome::Won);
	}
}

// ---- Run end --------------------------------------------------------------------------------

bool AZSGameMode_Survival::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	EndRun(EZSRunOutcome::Died);
	return true;   // no sandbox respawn
}

void AZSGameMode_Survival::AbandonRun()
{
	EndRun(EZSRunOutcome::Abandoned);
	if (AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Char->DisableInput(UGameplayStatics::GetPlayerController(this, 0));
	}
}

void AZSGameMode_Survival::EndRun(EZSRunOutcome Outcome)
{
	if (bRunEnded)
	{
		return;
	}
	bRunEnded = true;
	RoundManager->EndRun();

	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	if (GS && Profile)
	{
		FZSRunStats Stats;
		Stats.RoundReached = GS->Round;
		Stats.Kills = GS->Kills;
		Stats.Headshots = GS->Headshots;
		Stats.RunTime = GS->RunTime;
		Stats.XPEarned = GS->RunXP;
		Stats.CashEarned = GS->RunCash;
		Stats.TasksCompleted = GS->TasksCompleted;
		Stats.Loot = GS->RunLoot;
		FillRunStats(Stats);
		Tasks->EndRun();
		GS->Result = Profile->EndRun(Outcome, Stats);
		if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this))
		{
			if (Outcome == EZSRunOutcome::Won && GS->HaulValue > 0)
			{
				Missions->Record(EZSMissionStat::ValueExtracted, GS->HaulValue);   // the haul made it out
			}
			GS->Result.Unlocks.Append(Missions->EndRun(Outcome == EZSRunOutcome::Won));
		}
		GS->ProfileCash = Profile->GetCash();
		GS->bShowResults = true;
		GS->Phase = EZSRoundPhase::GameOver;
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetPause(false);
	}
	ResultsTimer = ResultsAutoContinue;
}

void AZSGameMode_Survival::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ResultsTimer > 0.f)
	{
		ResultsTimer -= DeltaSeconds;
		if (AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>())
		{
			GS->RestartIn = FMath::Max(0.f, ResultsTimer);
		}
		if (ResultsTimer <= 0.f)
		{
			RestartRun();
		}
	}
}

void AZSGameMode_Survival::RestartRun()
{
	ResultsTimer = -1.f;
	const FString Bunker = ZSLevelCatalog::BunkerURL();
	if (FPackageName::DoesPackageExist(Bunker))
	{
		UGameplayStatics::OpenLevel(this, FName(*Bunker));
		return;
	}
	GetWorld()->ServerTravel(TEXT("?Restart"), false);
}

void AZSGameMode_Survival::ActivatePowerUp(EZSPowerUp PowerUp)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS || bRunEnded)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	float Duration = 0.f;
	switch (PowerUp)
	{
	case EZSPowerUp::Overkill: Duration = 20.f; break;
	case EZSPowerUp::OneShot:  Duration = 15.f; break;
	case EZSPowerUp::Payday:   Duration = 30.f; break;
	case EZSPowerUp::Clearance: Duration = 30.f; break;
	case EZSPowerUp::Fortify:
	{
		int32 Fixed = 0;
		for (TActorIterator<AZSBarricade> It(GetWorld()); It; ++It) { Fixed += It->RestoreAllBoards(); }
		AddReward(0, 200, NSLOCTEXT("ZS", "FortifyReward", "FORTIFY"), true);
		UE_LOG(LogZS, Log, TEXT("Fortify put back %d boards."), Fixed);
		break;
	}
	case EZSPowerUp::Resupply:
		if (const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			if (UZSWeaponComponent* WC = P->FindComponentByClass<UZSWeaponComponent>()) { WC->RefillAllReserves(); }   // spare ammo, like a max-ammo drop
			if (AZSPlayerCharacter* PC = const_cast<AZSPlayerCharacter*>(Cast<AZSPlayerCharacter>(P))) { PC->AddGrenades(4); }
		}
		Announce(TEXT("MaxAmmo"), NSLOCTEXT("ZS", "Ann_Resupply", "RESUPPLY"), 4, NSLOCTEXT("ZS", "Ann_ResupplySub", "RESERVE AMMO FULL"));
		break;
	case EZSPowerUp::ScorchedEarth:
	{
		// Everything on the map dies, credited to the player (normal kill rewards apply).
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		int32 Killed = 0;
		bSuppressCallouts = true;
		bComboCountedThisWipe = false;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead())
			{
				It->GetHealth()->Kill(PC, PC ? PC->GetPawn() : nullptr);
				++Killed;
			}
		}
		bSuppressCallouts = false;
		if (Killed >= 2)
		{
			Announce(TEXT("Massacre"), NSLOCTEXT("ZS", "Ann_Scorched", "SCORCHED EARTH"), 6,
				FText::Format(NSLOCTEXT("ZS", "Ann_ScorchedSub", "{0} KILLS"), FText::AsNumber(Killed)));
		}
		UE_LOG(LogZS, Log, TEXT("Scorched Earth killed %d zombies."), Killed);
		break;
	}
	default: break;
	}
	GS->PowerUpEnd[(int32)PowerUp] = Now + Duration;
	GS->PowerUpDuration[(int32)PowerUp] = Duration;
	GS->AddPopup(AZSGameState_Survival::PowerUpName(PowerUp), true);
	GS->Notice = FText::GetEmpty();
	GS->PowerUpFlash = AZSGameState_Survival::PowerUpName(PowerUp);
	GS->PowerUpFlashTime = Now;
}

void AZSGameMode_Survival::OnBossKilled()
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS || bRunEnded)
	{
		return;
	}
	GS->BossDeathTime = GetWorld()->GetTimeSeconds();
	GS->bBossActive = false;
	AddReward(2000, 1000, NSLOCTEXT("ZS", "BossKilled", "THE ABOMINATION IS DEAD"), true);
	RoundManager->EndRun();   // stop spawning

	// The rest of the horde drops with it.
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	bSuppressCallouts = true;
	bComboCountedThisWipe = false;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && !It->IsBoss()) { It->GetHealth()->Kill(PC, nullptr); }
	}
	bSuppressCallouts = false;
	Announce(TEXT("Legendary"), NSLOCTEXT("ZS", "Ann_BossDown", "BOSS DOWN"), 6, NSLOCTEXT("ZS", "BossKilled", "THE ABOMINATION IS DEAD"));

	// Slow motion for a moment, then the results (won).
	UGameplayStatics::SetGlobalTimeDilation(this, 0.25f);
	FTimerHandle Restore, Finish;
	GetWorldTimerManager().SetTimer(Restore, FTimerDelegate::CreateWeakLambda(this, [this]() { UGameplayStatics::SetGlobalTimeDilation(this, 1.f); }), 0.5f, false);   // 2 s real time
	GetWorldTimerManager().SetTimer(Finish, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (AZSGameState_Survival* State = GetGameState<AZSGameState_Survival>())
		{
			OnRoundCleared(State->WinRound);   // round >= WinRound -> EndRun(Won)
		}
	}), 1.5f, false);
}
