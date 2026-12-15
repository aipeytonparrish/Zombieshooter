#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Profile/ZSProfileTypes.h"
#include "Engine/World.h"
#include "ZSGameState_Survival.generated.h"

UENUM(BlueprintType)
enum class EZSRoundPhase : uint8
{
	PreGame,   // first seconds after spawning
	Active,    // zombies spawning / alive
	Break,     // between rounds
	GameOver   // run ended; results screen
};

/** Perk machines (AZSPerkMachine): bought with run cash once the power is on, kept for the rest of the run. */
UENUM(BlueprintType)
enum class EZSPerk : uint8
{
	IronHide,     // double health
	QuickHands,   // faster reloads and weapon swaps
	RapidFire,    // a third faster fire rate
	FleetFoot,    // faster running and aiming
	SecondWind,   // the next killing blow is shrugged off with a shockwave (then it's gone)
	MAX UMETA(Hidden)
};

/** A "+15 XP  $15" popup on the HUD. */
/** Timed / instant power-ups dropped by zombies (Milestone 11). */
UENUM(BlueprintType)
enum class EZSPowerUp : uint8
{
	None,
	Overkill,       // double damage
	OneShot,        // every hit kills
	ScorchedEarth,  // kills every zombie on the map (instant)
	Payday,         // double run XP and cash
	Fortify,        // every barricade boarded back up, +$200 (instant)
	Clearance,      // the mystery box costs $10
	Resupply,       // every gun's spare ammo full, and pipe charges (instant)
	MAX UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct FZSRewardPopup
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run") FText Text;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float Time = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Run") bool bBig = false;
};

/** A big arcade call-out in the middle of the screen ("TRIPLE KILL", "UNSTOPPABLE"), voiced by the announcer. */
USTRUCT(BlueprintType)
struct FZSAnnouncement
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run") FText Text;
	UPROPERTY(BlueprintReadOnly, Category = "Run") FText SubText;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float Time = -100.f;
	/** 0 = info (white), 1-6 = rising heat (gold, orange, red, crimson, purple, exotic). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Tier = 0;
	/** How it's drawn: 0 = an event banner (horde, exfil, threat), 1 = a kill call-out (multi-kills, streaks,
	 *  headshot), 2 = a loot call-out (epic / exotic drop). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") uint8 Style = 0;
};

/** Text that pops out of the world at a spot (cash from a kill, "HEADSHOT"), drawn over that spot. */
USTRUCT(BlueprintType)
struct FZSWorldPopup
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run") FVector Location = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Run") FText Text;
	UPROPERTY(BlueprintReadOnly, Category = "Run") FLinearColor Color = FLinearColor::White;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float Time = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float Scale = 1.f;
};

/** What the HUD and the results screen need to know about the run. Written by the survival game mode / round manager. */
UCLASS()
class ZOMBIESHOOTER_API AZSGameState_Survival : public AGameStateBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 Round = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") EZSRoundPhase Phase = EZSRoundPhase::PreGame;
	/** Seconds left in the current pre-game / break. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float PhaseTimeLeft = 0.f;
	/** Zombies still to kill this round (alive + not yet spawned). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 ZombiesRemaining = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 Headshots = 0;
	/** Seconds since the run started. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float RunTime = 0.f;
	/** World time the current round began (HUD banner). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float RoundStartTime = -100.f;
	/** Round whose clear wins the run (the boss replaces this in Milestone 12). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 WinRound = 20;

	// ---- Economy (at risk until the run is won) ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 RunXP = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 RunCash = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") TArray<FZSRewardPopup> Popups;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") TArray<FZSWorldPopup> WorldPopups;
	/** Guns looted this run: banked into the inventory only if the run is survived. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") TArray<FZSInventoryWeapon> RunLoot;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FZSAnnouncement Announcement;
	/** Kills since the player last took damage (the announcer's streaks). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 CleanStreak = 0;

	/** Combo meter: kills chained within ComboWindow of each other. Multiplies kill cash and XP. */
	/** The run's story for the debrief: kills per 30 s of run time, and when hordes hit and alphas fell (run time, s). */
	TArray<int32> KillTimeline;
	TArray<float> HordeMarks;
	TArray<float> AlphaMarks;
	float BlackoutFrom = -1.f, BlackoutTo = -1.f;   // run time the dark began and ended
	void NoteKill(bool bAlpha)
	{
		const int32 B = FMath::Clamp(FMath::FloorToInt(RunTime / 30.f), 0, 400);
		if (KillTimeline.Num() <= B) { KillTimeline.SetNumZeroed(B + 1); }
		++KillTimeline[B];
		if (bAlpha) { AlphaMarks.Add(RunTime); }
	}

	/** Hit cash ticking up beside the cash readout ("+25"), reset once it has faded. */
	int32 CashTick = 0;
	float CashTickAt = -100.f;
	void AddCashTick(int32 Cash, float Now) { CashTick = (Now - CashTickAt > 1.4f ? 0 : CashTick) + Cash; CashTickAt = Now; }

	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 Combo = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float ComboExpires = 0.f;   // world time
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float ComboWindow = 3.f;
	float GetComboMultiplier() const { return 1.f + 0.05f * FMath::Min(Combo, 20); }   // up to x2

	/** The horde director's read on how hard the player is being pushed (0 calm .. 1 overwhelmed), and its phase
	 *  (0 build-up, 1 horde, 2 relief). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float Intensity = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") uint8 DirectorPhase = 0;
	/** Deployed gear a fail would cost (shown at deploy). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") TArray<FText> AtRisk;
	/** One-off message shown during the pre-game (e.g. "last run was abandoned"). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText Notice;

	// ---- Results ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bShowResults = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FZSRunResult Result;
	/** Profile cash after the run (results screen). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int64 ProfileCash = 0;
	/** Seconds until the results screen continues on its own. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float RestartIn = 0.f;

	// ---- Timed task (UZSRunTaskComponent) ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 TasksCompleted = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bTaskActive = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText TaskTitle;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText TaskStatus;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float TaskTimeLeft = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float TaskProgress = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bTaskHasMarker = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FVector TaskMarker = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float TaskStartTime = -100.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText TaskResult;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float TaskResultTime = -100.f;

	// ---- Boss (round 20) ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bBossActive = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float BossHealthPct = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 BossPhase = 1;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bBossExposed = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText BossName;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText BossCallout;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float BossCalloutTime = -100.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float BossDeathTime = -100.f;

	void BossSay(const FText& Text)
	{
		BossCallout = Text;
		BossCalloutTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	}

	// ---- Power and perks (AZSPowerSwitch, AZSPerkMachine) ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bBlitzRound = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") bool bPowerOn = false;

	// ---- Expedition (open-world extraction, AZSGameMode_Expedition) ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") bool bExpedition = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") FText OperationName;
	/** Where it is (the map's title line), e.g. "ASHFORD". */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") FText OperationRegion;
	/** This operation's tuning (from the level catalog): valuables worth this much more; the threat it starts at. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float LootScale = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 StartThreat = 1;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") FName LootRegion;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 KillTarget = 1000;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 ValueTarget = 10000;
	/** Value and count of the valuables carried: lost on death, brought to the camp on exfil. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 HaulValue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 HaulItems = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") bool bObjectiveDone = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") FVector LZ = FVector::ZeroVector;
	/** The LZ is the exfil building's roof (LZ is its centre, at roof height). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") bool bLZOnRoof = false;
	/** Where the exfil radio stands (its marker floats over it). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") FVector ExfilRadio = FVector::ZeroVector;
	/** Open-world hordes: 0 none (next in NextHordeIn), 1 inbound (HordeEta), 2 on you (HordeLeft of HordeSize). */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") uint8 HordeState = 0;
	/** World yaw from the player towards where the horde comes from. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float HordeYaw = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float HordeEta = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 HordeLeft = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") int32 HordeSize = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float NextHordeIn = 0.f;
	/** The once-a-run blackout: 0 not yet, 1 power failing (BlackoutLeft = seconds to dark), 2 dark (BlackoutLeft =
	 *  seconds of dark left; loot is worth double), 3 over. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") uint8 BlackoutState = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float BlackoutLeft = 0.f;
	/** 0 not called, 1 holding the LZ, 2 extracting. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") uint8 ExfilState = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float ExfilTimeLeft = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float ExfilHold = 30.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") bool bOutsideLZ = false;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float InsertionTime = -100.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Expedition") float ThreatTime = -100.f;   // when the threat level last rose
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float PowerOnTime = -100.f;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") int32 PerkMask = 0;
	bool HasPerk(EZSPerk P) const { return (PerkMask & (1 << (int32)P)) != 0; }
	void SetPerk(EZSPerk P, bool bHave) { PerkMask = bHave ? (PerkMask | (1 << (int32)P)) : (PerkMask & ~(1 << (int32)P)); }
	static bool HasPerkIn(const UWorld* World, EZSPerk P)
	{
		const AZSGameState_Survival* GS = World ? World->GetGameState<AZSGameState_Survival>() : nullptr;
		return GS && GS->HasPerk(P);
	}
	static FText PerkName(EZSPerk P)
	{
		switch (P)
		{
		case EZSPerk::IronHide:   return NSLOCTEXT("ZS", "Perk_IronHide", "IRON HIDE");
		case EZSPerk::QuickHands: return NSLOCTEXT("ZS", "Perk_QuickHands", "QUICK HANDS");
		case EZSPerk::RapidFire:  return NSLOCTEXT("ZS", "Perk_RapidFire", "RAPID FIRE");
		case EZSPerk::FleetFoot:  return NSLOCTEXT("ZS", "Perk_FleetFoot", "FLEET FOOT");
		case EZSPerk::SecondWind: return NSLOCTEXT("ZS", "Perk_SecondWind", "SECOND WIND");
		default:                  return FText::GetEmpty();
		}
	}
	static FText PerkBlurb(EZSPerk P)
	{
		switch (P)
		{
		case EZSPerk::IronHide:   return NSLOCTEXT("ZS", "PerkB_IronHide", "Double health");
		case EZSPerk::QuickHands: return NSLOCTEXT("ZS", "PerkB_QuickHands", "Reload and swap 40% faster");
		case EZSPerk::RapidFire:  return NSLOCTEXT("ZS", "PerkB_RapidFire", "Fire a third faster");
		case EZSPerk::FleetFoot:  return NSLOCTEXT("ZS", "PerkB_FleetFoot", "Run faster, aim faster");
		case EZSPerk::SecondWind: return NSLOCTEXT("ZS", "PerkB_SecondWind", "Survive one killing blow");
		default:                  return FText::GetEmpty();
		}
	}
	static FLinearColor PerkColor(EZSPerk P)
	{
		switch (P)
		{
		case EZSPerk::IronHide:   return FLinearColor(0.95f, 0.15f, 0.1f);
		case EZSPerk::QuickHands: return FLinearColor(0.15f, 0.9f, 0.35f);
		case EZSPerk::RapidFire:  return FLinearColor(1.f, 0.65f, 0.05f);
		case EZSPerk::FleetFoot:  return FLinearColor(0.2f, 0.65f, 1.f);
		case EZSPerk::SecondWind: return FLinearColor(0.85f, 0.4f, 1.f);
		default:                  return FLinearColor::White;
		}
	}

	// ---- Power-ups ----
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") FText PowerUpFlash;
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Survival") float PowerUpFlashTime = -100.f;
	float PowerUpEnd[(int32)EZSPowerUp::MAX] = {};
	float PowerUpDuration[(int32)EZSPowerUp::MAX] = {};

	bool IsPowerUpActive(EZSPowerUp P) const
	{
		return GetWorld() && GetWorld()->GetTimeSeconds() < PowerUpEnd[(int32)P];
	}
	float PowerUpTimeLeft(EZSPowerUp P) const
	{
		return GetWorld() ? FMath::Max(0.f, PowerUpEnd[(int32)P] - GetWorld()->GetTimeSeconds()) : 0.f;
	}
	static FText PowerUpName(EZSPowerUp P)
	{
		switch (P)
		{
		case EZSPowerUp::Overkill:      return NSLOCTEXT("ZS", "PU_Overkill", "OVERKILL");
		case EZSPowerUp::OneShot:       return NSLOCTEXT("ZS", "PU_OneShot", "ONE SHOT");
		case EZSPowerUp::ScorchedEarth: return NSLOCTEXT("ZS", "PU_Scorched", "SCORCHED EARTH");
		case EZSPowerUp::Payday:        return NSLOCTEXT("ZS", "PU_Payday", "PAYDAY");
		case EZSPowerUp::Fortify:       return NSLOCTEXT("ZS", "PU_Fortify", "FORTIFY");
		case EZSPowerUp::Clearance:     return NSLOCTEXT("ZS", "PU_Clearance", "CLEARANCE");
		case EZSPowerUp::Resupply:      return NSLOCTEXT("ZS", "PU_Resupply", "RESUPPLY");
		default:                        return FText::GetEmpty();
		}
	}
	static FLinearColor PowerUpColor(EZSPowerUp P)
	{
		switch (P)
		{
		case EZSPowerUp::Overkill:      return FLinearColor(1.f, 0.15f, 0.1f);
		case EZSPowerUp::OneShot:       return FLinearColor(0.85f, 0.85f, 1.f);
		case EZSPowerUp::ScorchedEarth: return FLinearColor(1.f, 0.55f, 0.05f);
		case EZSPowerUp::Payday:        return FLinearColor(0.3f, 1.f, 0.35f);
		case EZSPowerUp::Fortify:       return FLinearColor(0.75f, 0.5f, 0.25f);
		case EZSPowerUp::Clearance:     return FLinearColor(0.25f, 0.8f, 1.f);
		case EZSPowerUp::Resupply:      return FLinearColor(1.f, 0.9f, 0.2f);
		default:                        return FLinearColor::White;
		}
	}

	void AddWorldPopup(const FVector& Location, const FText& Text, const FLinearColor& Color, float Scale = 1.f)
	{
		FZSWorldPopup& P = WorldPopups.AddDefaulted_GetRef();
		P.Location = Location;
		P.Text = Text;
		P.Color = Color;
		P.Scale = Scale;
		P.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		if (WorldPopups.Num() > 24)
		{
			WorldPopups.RemoveAt(0);
		}
	}

	void AddPopup(const FText& Text, bool bBig = false)
	{
		FZSRewardPopup& P = Popups.AddDefaulted_GetRef();
		P.Text = Text;
		P.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		P.bBig = bBig;
		if (Popups.Num() > 6)
		{
			Popups.RemoveAt(0);
		}
	}
};
