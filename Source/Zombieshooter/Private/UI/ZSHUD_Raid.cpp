// The SEAL mission's own part of the HUD: what the team is doing, what was said on the radio, and how it ended.

#include "UI/ZSHUD.h"
#include "Kismet/GameplayStatics.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidLayout.h"
#include "War/ZSWar.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCivilian.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSCoverComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Combat/ZSHealthComponent.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "EngineUtils.h"
#include "War/ZSWarTank.h"
#include "War/ZSGameMode_War.h"
#include "War/ZSWarMarket.h"

static TAutoConsoleVariable<int32> CVarRaidBodyCamOverlay(TEXT("zs.Raid.BodyCamOverlay"), 1,
	TEXT("Raid: the small body-camera stamp top right (REC, call sign, clock). 0 = off."));
static TAutoConsoleVariable<int32> CVarRaidTankBars(TEXT("zs.Raid.TankBars"), 1,
	TEXT("1947: 1 = a bar over each tank in sight - its name, its armour, \"ABOUT TO BLOW\" when it is nearly done - and \"glancing\" or \"engine deck\" under the crosshair when your round strikes one; 0 = none."));
static TAutoConsoleVariable<float> CVarRaidTankCritical(TEXT("zs.Raid.TankCritical"), 0.3f,
	TEXT("1947: below this share of its armour a tank's bar turns red and flashes, and says it is about to blow."));
static TAutoConsoleVariable<float> CVarRaidTankBarRange(TEXT("zs.Raid.TankBarRange"), 150.f,
	TEXT("1947: metres out to which a tank's bar shows over it (full to two thirds of this, fading out to it)."));
static TAutoConsoleVariable<int32> CVarRaidTankFocusBar(TEXT("zs.Raid.TankFocusBar"), 1,
	TEXT("1947: 1 = a big bar at the top of the screen for an enemy tank you aim at (zs.Raid.TankFocusRange) or struck in the last zs.Raid.TankFocusHold seconds: its name, armour in per cent, its state; never for ours, hidden with the eye down the sights or in a scope. 0 = none."));
static TAutoConsoleVariable<float> CVarRaidTankFocusRange(TEXT("zs.Raid.TankFocusRange"), 120.f,
	TEXT("1947: metres within which an enemy tank under the crosshair gets the big bar at the top."));
static TAutoConsoleVariable<float> CVarRaidTankFocusHold(TEXT("zs.Raid.TankFocusHold"), 6.f,
	TEXT("1947: seconds an enemy tank you struck keeps the big bar at the top when the crosshair is off it."));
static TAutoConsoleVariable<int32> CVarRaidAwareness(TEXT("zs.Raid.Awareness"), 1,
	TEXT("Raid: a marker over a guard who is starting to notice someone, filling as he grows sure (round the sight when he is off screen). 0 = off."));
static TAutoConsoleVariable<int32> CVarRaidSquadTags(TEXT("zs.Raid.SquadTags"), 1,
	TEXT("Raid: call signs over your partners' heads when they are near. 0 = off."));

void AZSHUD::DrawRaid(const AZSGameState_Raid* GS, const AZSPlayerCharacter* Char, float Scale)
{
	if (!GS || !Canvas)
	{
		return;
	}
	if (const AZSPlayerController* MenuPC = Cast<AZSPlayerController>(PlayerOwner); MenuPC && MenuPC->IsMenuOpen())
	{
		return;
	}
	if (GS->bIntroPending)
	{
		return;   // (black: see AZSHUD::DrawHUD)
	}
	if (GS->Phase == EZSRaidPhase::Briefing)
	{
		DrawRaidBriefing(GS, Scale);
		return;
	}
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bOutro = GS->OutroTime > 0.f && GS->Phase == EZSRaidPhase::Exfil;
	if (GS->Phase == EZSRaidPhase::Insertion || bOutro)
	{
		// The ride in (and the ride out): a picture, not a game. Bars, where and when, what is said on the radio.
		const float T = bOutro ? 100.f : Now - GS->InsertionTime;
		const FLinearColor Amber(FColor(232, 176, 82));
		const FLinearColor Bone(FColor(226, 221, 208));
		const float Out = !bOutro && GS->InsertionOutTime > 0.f ? FMath::Clamp((Now - GS->InsertionOutTime) / 1.1f, 0.f, 1.f) : 0.f;
		const float Bar = H * 0.115f * (1.f - Out) * (bOutro ? FMath::Clamp((Now - GS->OutroTime) / 0.5f, 0.f, 1.f) : 1.f);
		DrawRect(FLinearColor::Black, 0.f, 0.f, W, Bar);
		DrawRect(FLinearColor::Black, 0.f, H - Bar, W, Bar);
		UFont* Display = ZSFonts::Display();
		UFont* Cond = ZSFonts::Condensed();
		UFont* Body = ZSFonts::Body();
		const float TitleA = FMath::Clamp((T - 1.2f) / 0.8f, 0.f, 1.f) * FMath::Clamp((5.6f - T) / 0.6f, 0.f, 1.f);
		if (TitleA > 0.f)
		{
			DrawText(GS->InsertionPlace, FLinearColor(Bone.R, Bone.G, Bone.B, TitleA), W * 0.07f, H * 0.70f, Display, 1.7f * Scale);
			DrawText(GS->InsertionClock + TEXT("     ") + GS->OperationName, FLinearColor(Amber.R, Amber.G, Amber.B, TitleA), W * 0.07f, H * 0.70f + 58.f * Scale, Cond, 1.1f * Scale);
		}
		const float SinceLine = Now - GS->RadioTime;
		if (SinceLine >= 0.f && SinceLine < 4.6f && !GS->RadioLine.IsEmpty() && Out <= 0.f && GS->RadioTime >= (bOutro ? GS->OutroTime : GS->InsertionTime))
		{
			const float A = FMath::Clamp(SinceLine / 0.25f, 0.f, 1.f) * FMath::Clamp((4.6f - SinceLine) / 0.6f, 0.f, 1.f);
			const FString Who = GS->RadioWho + TEXT(":  ");
			float WW, WH, LW, LH;
			GetTextSize(Who, WW, WH, Cond, 1.15f * Scale);
			GetTextSize(GS->RadioLine, LW, LH, Body, 1.15f * Scale);
			const float RX = W * 0.5f - (WW + LW) * 0.5f, RY = H - Bar * 0.5f - FMath::Max(WH, LH) * 0.5f;
			DrawText(Who, FLinearColor(Amber.R, Amber.G, Amber.B, A), RX, RY, Cond, 1.15f * Scale);
			DrawText(GS->RadioLine, FLinearColor(Bone.R, Bone.G, Bone.B, A), RX + WW, RY, Body, 1.15f * Scale);
		}
		if (bOutro)
		{
			// The word that it is over.
			const float SinceWord = Now - GS->CodeWordTime;
			if (SinceWord >= 0.f && SinceWord < 5.f && !GS->CodeWord.IsEmpty())
			{
				FString Spaced;
				for (int32 i = 0; i < GS->CodeWord.Len(); ++i)
				{
					Spaced.AppendChar(GS->CodeWord[i]);
					if (i + 1 < GS->CodeWord.Len()) { Spaced.AppendChar(TEXT(' ')); }
				}
				const float A = FMath::Clamp(SinceWord / 0.3f, 0.f, 1.f) * FMath::Clamp((5.f - SinceWord) / 1.f, 0.f, 1.f);
				DrawText(Spaced, FLinearColor(Amber.R, Amber.G, Amber.B, A), W * 0.07f, H * 0.70f, Display, 2.0f * Scale);
				DrawText(GS->CodeWordMeaning.ToUpper(), FLinearColor(Bone.R, Bone.G, Bone.B, A * 0.9f), W * 0.07f, H * 0.70f + 64.f * Scale, Cond, 1.1f * Scale);
			}
		}
		else if (Out <= 0.f && T > 2.f && !GS->bDismounted)
		{
			float SW, SH;
			GetTextSize(TEXT("ENTER / A   skip"), SW, SH, Cond, 0.85f * Scale);
			DrawText(TEXT("ENTER / A   skip"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.35f), W * 0.93f - SW, Bar * 0.5f - SH * 0.5f, Cond, 0.85f * Scale);
		}
		// Up from black at the start.
		DrawRect(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(1.f - (T - 0.3f) / 1.1f, 0.f, 1.f)), 0.f, 0.f, W, H);
		return;
	}
	const FLinearColor Amber(FColor(232, 176, 82));
	const FLinearColor Bone(FColor(226, 221, 208));
	const FLinearColor Dim(0.72f, 0.70f, 0.66f, 0.9f);
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.65f);
	UFont* Display = ZSFonts::Display();
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	auto Text = [&](const FString& S, float X, float Y, UFont* Font, float Size, const FLinearColor& Colour)
	{
		DrawText(S, Shadow * FLinearColor(1.f, 1.f, 1.f, Colour.A), X + 2.f, Y + 2.f, Font, Size);
		DrawText(S, Colour, X, Y, Font, Size);
	};

	// ---- Down, with a checkpoint to go back to: the camera rises off him, black, and back in it ----
	if (GS->IsRetrying(Now) && GS->Phase != EZSRaidPhase::Success && GS->Phase != EZSRaidPhase::Failed)
	{
		const float T = Now - GS->RetryDeathTime;
		const float Back = AZSGameState_Raid::RetryAt;
		const FLinearColor Blood(FColor(196, 62, 48));
		const float Black = T < Back - 0.8f ? 0.f : (T < Back ? (T - (Back - 0.8f)) / 0.8f : (T < Back + 0.8f ? 1.f : FMath::Clamp(1.f - (T - Back - 0.8f) / 0.8f, 0.f, 1.f)));
		if (T < Back)
		{
			const float DA = FMath::Clamp((T - 0.4f) / 0.8f, 0.f, 1.f) * (1.f - Black);
			DrawRect(FLinearColor(0.35f, 0.02f, 0.01f, 0.28f * FMath::Clamp(T / 0.5f, 0.f, 1.f)), 0.f, 0.f, W, H);
			if (DA > 0.f)
			{
				Text(GS->LeaderName + TEXT(" IS DOWN"), W * 0.07f, H * 0.72f, Display, 1.6f * Scale, FLinearColor(Blood.R, Blood.G, Blood.B, DA));
				Text(GS->RadioLine, W * 0.07f, H * 0.72f + 56.f * Scale, Body, 1.05f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, DA * 0.85f));
			}
		}
		DrawRect(FLinearColor(0.f, 0.f, 0.f, Black), 0.f, 0.f, W, H);
		const float CA = FMath::Clamp((T - (Back - 0.5f)) / 0.4f, 0.f, 1.f) * FMath::Clamp((Back + 1.3f - T) / 0.4f, 0.f, 1.f);
		if (CA > 0.f)
		{
			if (GS->bWar)
			{
				// 1947: the next man comes down beside the squad.
				DrawCentered(TEXT("R E I N F O R C E M E N T S"), H * 0.46f, Cond, 1.25f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, CA));
				DrawCentered(GS->WarReinforcements > 0 ? FString::Printf(TEXT("Dropping in beside the squad.  %d more after you."), GS->WarReinforcements)
					: FString(TEXT("Dropping in beside the squad.  You are the last.")), H * 0.46f + 40.f * Scale, Body, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.75f));
			}
			else
			{
				DrawCentered(TEXT("C H E C K P O I N T"), H * 0.46f, Cond, 1.25f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, CA));
				DrawCentered(FString(TEXT("Back in it, One.")), H * 0.46f + 40.f * Scale, Body, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.75f));
			}
		}
		return;
	}
	// A checkpoint taken: a word under the squad's panel for a couple of seconds.
	if (GS->CheckpointTime > 0.f && Now - GS->CheckpointTime < 2.6f && GS->Phase != EZSRaidPhase::Success && GS->Phase != EZSRaidPhase::Failed)
	{
		const float K = Now - GS->CheckpointTime;
		const float CA = FMath::Clamp(K / 0.25f, 0.f, 1.f) * FMath::Clamp((2.6f - K) / 0.6f, 0.f, 1.f);
		DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f * CA), W * 0.033f, H * 0.247f, 7.f * Scale, 7.f * Scale);
		DrawText(TEXT("CHECKPOINT REACHED"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.85f * CA), W * 0.033f + 14.f * Scale, H * 0.247f - 5.f * Scale, Cond, 0.85f * Scale);
	}

	// ---- The end: one plain screen ----
	if (GS->Phase == EZSRaidPhase::Success || GS->Phase == EZSRaidPhase::Failed)
	{
		const bool bWon = GS->Phase == EZSRaidPhase::Success;
		const float A = FMath::Clamp((Now - GS->EndTime - 0.6f) / 1.2f, 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.78f * A), 0.f, 0.f, W, H);
		if (!bWon && GS->bRulesBroken && Now < GS->EndTime + 1.8f)
		{
			// Called off: what he did, in plain words, before the debrief comes up over it.
			const FLinearColor Blood(FColor(196, 62, 48));
			const float DA = FMath::Clamp((Now - (GS->EndTime - 3.f)) / 0.4f, 0.f, 1.f) * (1.f - A);
			if (DA > 0.f)
			{
				DrawCentered(TEXT("CEASE FIRE"), H * 0.30f, Display, 2.4f * Scale, FLinearColor(Blood.R, Blood.G, Blood.B, DA));
				DrawCentered(GS->bCivilianKilled ? TEXT("C I V I L I A N   K I L L E D") : TEXT("F I R I N G   O N   C I V I L I A N S"), H * 0.30f + 74.f * Scale, Cond, 1.2f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, DA * 0.9f));
			}
		}
		else if (!bWon && GS->DeathCamTime > 0.f && Now < GS->EndTime + 1.8f)
		{
			// Down: the camera rising off him, a red edge, and the words, before the debrief comes up over it.
			const FLinearColor Blood(FColor(196, 62, 48));
			const float T = Now - GS->DeathCamTime;
			const float DA = FMath::Clamp((T - 0.4f) / 0.8f, 0.f, 1.f) * (1.f - A);
			DrawRect(FLinearColor(0.35f, 0.02f, 0.01f, 0.28f * FMath::Clamp(T / 0.5f, 0.f, 1.f) * (1.f - A)), 0.f, 0.f, W, H);
			if (DA > 0.f)
			{
				Text(GS->LeaderName + TEXT(" IS DOWN"), W * 0.07f, H * 0.72f, Display, 1.6f * Scale, FLinearColor(Blood.R, Blood.G, Blood.B, DA));
				Text(GS->RadioLine, W * 0.07f, H * 0.72f + 56.f * Scale, Body, 1.05f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, DA * 0.85f));
			}
		}
		if (A <= 0.f)
		{
			return;
		}
		const FLinearColor Head = bWon ? Amber : FLinearColor(FColor(196, 62, 48));
		// Bionic 47: the winged banner - blue and brass when the United States has the day, red and steel when the Reich has
		// it - with the operation and the word on its plate.
		UTexture2D* const EndBanner = (GS->bWar && IsB47Hud())
			? B47((bWon == (EZSWarSide(GS->WarSide) != EZSWarSide::Reich)) ? TEXT("T_B47_Banner_Victory_Allies") : TEXT("T_B47_Banner_Defeat_Axis")) : nullptr;
		if (EndBanner)
		{
			const float BH = H * 0.27f, BW = BH * 1600.f / 590.f, BX = (W - BW) * 0.5f, BY = H * 0.02f;
			DrawTexture(EndBanner, BX, BY, BW, BH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
			const float PX = BX + BW * 300.f / 1600.f, PW = BW * 1000.f / 1600.f, PY = BY + BH * 240.f / 590.f, PH = BH * 250.f / 590.f;
			FString Spaced;
			for (int32 i = 0; i < GS->OperationName.Len(); ++i)
			{
				Spaced.AppendChar(GS->OperationName[i]);
				if (i + 1 < GS->OperationName.Len()) { Spaced.AppendChar(TEXT(' ')); }
			}
			const FLinearColor Cream(FColor(232, 214, 170)), CreamHi(FColor(255, 243, 212));
			DrawCentered(Spaced, PY + PH * 0.1f, Cond, 0.85f * Scale, FLinearColor(Cream.R, Cream.G, Cream.B, 0.85f * A));
			const FString Word = bWon ? TEXT("MISSION COMPLETE") : TEXT("MISSION FAILED");
			float TS = 2.6f * Scale, TW, TH;
			GetTextSize(Word, TW, TH, Display, TS);
			if (TW > PW * 0.88f) { TS *= PW * 0.88f / TW; GetTextSize(Word, TW, TH, Display, TS); }
			DrawText(Word, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), (W - TW) * 0.5f + 3.f, PY + PH * 0.6f - TH * 0.5f + 3.f, Display, TS);
			DrawText(Word, FLinearColor(CreamHi.R, CreamHi.G, CreamHi.B, A), (W - TW) * 0.5f, PY + PH * 0.6f - TH * 0.5f, Display, TS);
		}
		else
		{
		DrawRect(FLinearColor(Head.R, Head.G, Head.B, A), W * 0.5f - 220.f * Scale, H * 0.165f, 440.f * Scale, 3.f * Scale);
		{
			FString Spaced;
			for (int32 i = 0; i < GS->OperationName.Len(); ++i)
			{
				Spaced.AppendChar(GS->OperationName[i]);
				if (i + 1 < GS->OperationName.Len()) { Spaced.AppendChar(TEXT(' ')); }
			}
			DrawCentered(Spaced, H * 0.11f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
		}
		DrawCentered(bWon ? TEXT("MISSION COMPLETE") : TEXT("MISSION FAILED"), H * 0.18f, Display, 3.0f * Scale, FLinearColor(Head.R, Head.G, Head.B, A));
		}
		DrawCentered(GS->EndReason.ToString(), H * 0.305f, Body, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
		if (GS->bRulesBroken)
		{
			DrawCentered(TEXT("RULES OF ENGAGEMENT VIOLATED        BADGE REVOKED"), H * 0.345f, Cond, 1.05f * Scale, FLinearColor(Head.R, Head.G, Head.B, A));
		}

		// The debrief: what happened to the mission on the left, what happened to the team on the right.
		const FZSRaidTally& Ty = GS->Tally;
		auto Clock = [](float Seconds)
		{
			const int32 S = FMath::Max(FMath::RoundToInt32(Seconds), 0);
			return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
		};
		TArray<TPair<FString, FString>> Left, Right;
		Left.Emplace(TEXT("TIME ON THE GROUND"), Clock(GS->MissionTime));
		if (GS->bWar)
		{
			for (const TPair<FString, bool>& Line : GS->WarChecklist)
			{
				Left.Emplace(Line.Key.ToUpper(), Line.Value ? FString(TEXT("DONE")) : FString(TEXT("-")));
			}
			// (All of them, then whose: under "SOLDIERS DOWN 60 / 60", "39 / 34" read as a miscount - a review, 07:00.)
			Left.Emplace(TEXT("DOWN IN ALL  (YOU / THE SQUAD)"), FString::Printf(TEXT("%d  (%d / %d)"), GS->KillsByYou + GS->KillsBySquad, GS->KillsByYou, GS->KillsBySquad));
			Left.Emplace(TEXT("THE WAR"), GS->WarOutcome.IsEmpty() ? FString(TEXT("-")) : GS->WarOutcome);
			// (20 Dec: one life, levels.) What the loss cost elsewhere, and what the soldier and his gun earned.
			const AZSGameMode_War* WarGM = GetWorld() ? GetWorld()->GetAuthGameMode<AZSGameMode_War>() : nullptr;
			if (WarGM && !WarGM->GetStrikeLine().IsEmpty())
			{
				Left.Emplace(TEXT("THEY HIT BACK"), WarGM->GetStrikeLine());
			}
			Right.Emplace(GS->LeaderName, !bWon ? FString(TEXT("DOWN")) : (Ty.HitsTaken == 0 ? FString(TEXT("OUT, NOT A SCRATCH"))
				: FString::Printf(TEXT("OUT, HIT %d TIME%s"), Ty.HitsTaken, Ty.HitsTaken == 1 ? TEXT("") : TEXT("S"))));
			if (GS->WarReinforcementsUsed + GS->WarReinforcements > 0)
			{
				Right.Emplace(TEXT("REINFORCEMENTS USED"), FString::Printf(TEXT("%d OF %d"), GS->WarReinforcementsUsed, GS->WarReinforcementsUsed + GS->WarReinforcements));
			}
			if (WarGM && WarGM->HasResult())
			{
				Right.Emplace(TEXT("LOOT"), WarGM->GetLootLine());
				Right.Emplace(TEXT("CONTRACT PAY"), WarGM->GetPayLine());
				Right.Emplace(TEXT("EXPERIENCE"), WarGM->GetXPLine());
				if (!WarGM->GetGunXPLine().IsEmpty())
				{
					Right.Emplace(TEXT("YOUR GUN"), WarGM->GetGunXPLine());
				}
			}
			for (const FZSRaidMate& Mate : GS->Mates)
			{
				Right.Emplace(Mate.Name.ToUpper(), Mate.Status == FZSRaidMate::Lost ? FString(TEXT("LOST")) : (Mate.Status == FZSRaidMate::Down ? FString(bWon ? TEXT("DOWN, CARRIED OUT") : TEXT("DOWN"))
					: FString(bWon ? TEXT("OUT") : TEXT("STILL UP"))));
			}
			// (Not in Paris: the defence asks for no orbs, and "0  (5 ASKED)" read as a failure. QA round 5. Kind 1 = defend.)
			if (!WarGM || WarGM->GetKind() != 1)
			{
				Right.Emplace(TEXT("CODEX ORBS BROUGHT OUT"), bWon ? FString::Printf(TEXT("%d  (%d ASKED)"), GS->WarOrbs, GS->WarOrbsWanted) : FString::Printf(TEXT("%d LOST"), GS->WarOrbs));   // (the checklist stops at the number asked: "5 / 5" beside "6" read as a miscount)
			}
			Right.Emplace(TEXT("ROUNDS FIRED"), Ty.Rounds > 0 ? FString::Printf(TEXT("%d,  %d%% ON TARGET"), Ty.Rounds, FMath::RoundToInt32(100.f * Ty.RoundsOnTarget / float(Ty.Rounds))) : FString(TEXT("NONE")));
		}
		else
		{
		Left.Emplace(TEXT("INSIDE THE WALL"), Ty.GateTime >= 0.f ? TEXT("AT ") + Clock(Ty.GateTime) : FString(TEXT("NEVER")));
		Left.Emplace(TEXT("THE BROKER"), GS->bConfirmed ? (Ty.JackpotTime >= 0.f ? TEXT("CONFIRMED AT ") + Clock(Ty.JackpotTime) : FString(TEXT("CONFIRMED DOWN")))
			: FString(GS->bBrokerDown ? TEXT("DOWN, NOT CONFIRMED") : TEXT("ALIVE")));
		Left.Emplace(TEXT("HIS GARRISON"), FString::Printf(TEXT("%d OF %d DOWN"), GS->GuardsDown, GS->GuardsTotal));
		if (Ty.PatrolTotal > 0)
		{
			Left.Emplace(TEXT("THE PATROL OFF THE DESERT"), FString::Printf(TEXT("%d OF %d DOWN"), Ty.PatrolDown, Ty.PatrolTotal));
		}
		Left.Emplace(TEXT("THE ALARM"), Ty.AlarmAt >= 0.f ? TEXT("RAISED AT ") + Clock(Ty.AlarmAt) : FString(TEXT("NEVER RAISED")));
		Left.Emplace(TEXT("DOWN TO YOU  /  TO THE TEAM"), FString::Printf(TEXT("%d  /  %d"), GS->KillsByYou, GS->KillsBySquad));
		Left.Emplace(TEXT("CIVILIANS"), GS->CiviliansKilled + GS->CiviliansHurt == 0 ? FString(TEXT("NONE HURT"))
			: FString::Printf(TEXT("%d KILLED,  %d WOUNDED"), GS->CiviliansKilled, GS->CiviliansHurt));

		Right.Emplace(TEXT("KESTREL ONE"), !bWon ? FString(TEXT("DOWN")) : (Ty.HitsTaken == 0 ? FString(TEXT("HOME, NOT A SCRATCH"))
			: FString::Printf(TEXT("HOME, HIT %d TIME%s"), Ty.HitsTaken, Ty.HitsTaken == 1 ? TEXT("") : TEXT("S"))));
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			const TCHAR* Fine = bWon ? TEXT("HOME") : TEXT("STILL UP");
			Right.Emplace(Mate.Name, Mate.Status == FZSRaidMate::Lost ? FString(TEXT("LOST")) : (Mate.Status == FZSRaidMate::Down ? FString(bWon ? TEXT("DOWN, CARRIED OUT") : TEXT("DOWN"))
				: (Mate.TimesDown == 0 ? FString(Fine) : FString::Printf(TEXT("%s, SHOT DOWN %s"), Fine, Mate.TimesDown == 1 ? TEXT("ONCE") : TEXT("TWICE")))));
		}
		if (GS->Retries > 0)
		{
			Right.Emplace(TEXT("BACK TO A CHECKPOINT"), FString::Printf(TEXT("%d TIME%s"), GS->Retries, GS->Retries == 1 ? TEXT("") : TEXT("S")));
		}
		Right.Emplace(TEXT("ROUNDS FIRED"), Ty.Rounds > 0 ? FString::Printf(TEXT("%d,  %d%% ON TARGET"), Ty.Rounds, FMath::RoundToInt32(100.f * Ty.RoundsOnTarget / float(Ty.Rounds))) : FString(TEXT("NONE")));
		if (Ty.HelpedByYou + Ty.HelpedByTeam > 0)
		{
			Right.Emplace(TEXT("MEN HELPED UP"), FString::Printf(TEXT("%d,  %d BY YOU"), Ty.HelpedByYou + Ty.HelpedByTeam, Ty.HelpedByYou));
		}
		if (Ty.YourGrenades + Ty.TheirGrenades > 0)
		{
			Right.Emplace(TEXT("GRENADES"), FString::Printf(TEXT("YOURS %d,  THEIRS %d"), Ty.YourGrenades, Ty.TheirGrenades));
		}
		if (Ty.OwnFire > 0)
		{
			Right.Emplace(TEXT("YOUR FIRE INTO YOUR OWN MEN"), FString::Printf(TEXT("%d HIT%s"), Ty.OwnFire, Ty.OwnFire == 1 ? TEXT("") : TEXT("S")));
		}
		}
		const float ColW = FMath::Min(W * 0.36f, 620.f * Scale), Gap = 70.f * Scale, RowH = 41.f * Scale, Top = H * 0.385f;
		auto Column = [&](const FString& Heading, const TArray<TPair<FString, FString>>& Rows, float X)
		{
			DrawText(Heading, FLinearColor(Head.R, Head.G, Head.B, A), X, Top, Cond, 1.1f * Scale);
			DrawRect(FLinearColor(Dim.R, Dim.G, Dim.B, 0.35f * A), X, Top + 30.f * Scale, ColW, 1.f);
			float Y = Top + 44.f * Scale;
			for (const TPair<FString, FString>& Row : Rows)
			{
				// (A long value - "NORMANDY HIT 34%: 66% > 32%. THE PRESIDENT IS IN DANGER" - shrinks to the room its label leaves
				// instead of running over it. A QA review, 20 Dec.)
				float KW, KH, VW, VH;
				GetTextSize(Row.Key, KW, KH, Cond, 1.15f * Scale);
				float VS = 1.35f * Scale;
				GetTextSize(Row.Value, VW, VH, Cond, VS);
				const float Room = FMath::Max(ColW - KW - 18.f * Scale, ColW * 0.35f);
				if (VW > Room && VW > 1.f)
				{
					VS *= FMath::Max(0.55f, Room / VW);
					GetTextSize(Row.Value, VW, VH, Cond, VS);
				}
				DrawText(Row.Key, FLinearColor(Dim.R, Dim.G, Dim.B, A * 0.9f), X, Y, Cond, 1.15f * Scale);
				DrawText(Row.Value, FLinearColor(Bone.R, Bone.G, Bone.B, A), X + ColW - VW, Y - 3.f * Scale + (1.35f * Scale - VS) * 9.f, Cond, VS);
				Y += RowH;
			}
		};
		Column(TEXT("THE MISSION"), Left, W * 0.5f - Gap * 0.5f - ColW);
		Column(GS->TeamName, Right, W * 0.5f + Gap * 0.5f);
		if (!GS->Verdict.IsEmpty())
		{
			const float VY = Top + 44.f * Scale + FMath::Max(Left.Num(), Right.Num()) * RowH + 26.f * Scale;
			float WW, WH, LW, LH;
			const FString HQTag = GS->HQName + TEXT(":  ");
			GetTextSize(HQTag, WW, WH, Cond, 1.3f * Scale);
			GetTextSize(GS->Verdict, LW, LH, Body, 1.3f * Scale);
			// (One line, made smaller if the screen is narrow: never off the edges.)
			const float Fit = FMath::Min(1.f, W * 0.94f / FMath::Max(WW + LW, 1.f));
			WW *= Fit;
			LW *= Fit;
			const float VA = A * FMath::Clamp((Now - GS->EndTime - 2.2f) / 0.8f, 0.f, 1.f);
			DrawText(HQTag, FLinearColor(Amber.R, Amber.G, Amber.B, VA), W * 0.5f - (WW + LW) * 0.5f, VY, Cond, 1.3f * Scale * Fit);
			DrawText(GS->Verdict, FLinearColor(Bone.R, Bone.G, Bone.B, VA), W * 0.5f - (WW + LW) * 0.5f + WW, VY, Body, 1.3f * Scale * Fit);
		}
		if (Now - GS->EndTime > 2.5f)
		{
			DrawCentered(GS->bWar ? TEXT("ENTER / A   back to the war map          R / Y   go again") : TEXT("ENTER / A   back to base          R / Y   go again"), H * 0.9f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
		}
		return;
	}
	if (GS->Objective.IsEmpty())
	{
		return;   // (the empty test desert)
	}
	if (Char && Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead())
	{
		return;
	}

	// (Over the Broker the camera goes to a film shot with bars: the HUD along the top steps aside for it - the bars cut
	// the compass and the objective line in half - and the bars come only when the camera really goes over, not every
	// time the bar fills while he aims at the door.)
	const bool bCine = Char && Char->GetConfirmCam() > 0.2f;
	// (1947: the glass panels and the visor's frame, in our side's colour.)
	const bool bHolo = IsWarHud();
	const bool bB47Hud = bHolo && IsB47Hud();   // (the Bionic 47 look: brass, plates, CRT green)
	const FLinearColor SideTint = GS->bWar ? ZSWar::SideColor(EZSWarSide(GS->WarSide)) : Amber;
	const FLinearColor HoloAccent(FMath::Lerp(SideTint.R, 1.f, 0.25f), FMath::Lerp(SideTint.G, 1.f, 0.25f), FMath::Lerp(SideTint.B, 1.f, 0.25f), 1.f);
	if (bHolo && !bCine)
	{
		DrawVisorFrame(GS, Scale);
	}

	// ---- The objective: a line top left (on a dark band, so it reads against the sky), and a marker in the world ----
	const float X0 = 48.f * Scale;
	float Y = 44.f * Scale;
	const float SinceObjective = Now - GS->ObjectiveTime;
	if (!bCine)
	{
		float OW, OH;
		GetTextSize(GS->Objective.ToString().ToUpper(), OW, OH, Cond, 1.4f * Scale);
		// (Mule's timer sits after the line, inside the band.)
		if (GS->Phase == EZSRaidPhase::Exfil && (GS->bMuleWaiting || GS->MuleEta > 0.f))
		{
			float MW, MH;
			GetTextSize(TEXT("MULE IS WAITING"), MW, MH, Cond, 1.0f * Scale);
			OW += 16.f * Scale + MW;
		}
		// (A new one glows for a few seconds.)
		const float Glow = FMath::Clamp(1.f - (SinceObjective - 3.5f) / 1.5f, 0.f, 1.f) * (SinceObjective >= 0.f ? 1.f : 0.f);
		if (bHolo)
		{
			DrawHolo(X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale, Amber, 1.f, Scale);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.38f), X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale);
		}
		DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, 0.18f * Glow), X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale);
		DrawRect(Amber, X0, Y + 2.f * Scale, 3.f * Scale, 50.f * Scale);
	}
	if (!bCine)
	{
		Text(TEXT("O B J E C T I V E"), X0 + 14.f * Scale, Y, Cond, 0.8f * Scale, Dim);
		Text(GS->Objective.ToString().ToUpper(), X0 + 14.f * Scale, Y + 20.f * Scale, Cond, 1.4f * Scale, Bone);
	}
	// A new objective is announced across the screen for a few seconds (the step before it ticked off first) - while it
	// is quiet. Once the compound is alerted a banner in the middle of the fight hides the men shooting at you: the
	// line top left glows instead.
	if (SinceObjective >= 0.f && SinceObjective < 4.6f && !GS->bAlarm)
	{
		const float BY = H * 0.345f;   // (under the code word, which sits at a fifth of the height)
		if (!GS->PrevObjective.IsEmpty() && SinceObjective < 2.2f)
		{
			const float PA = FMath::Clamp(SinceObjective / 0.2f, 0.f, 1.f) * FMath::Clamp((2.2f - SinceObjective) / 0.5f, 0.f, 1.f);
			DrawCentered(FString::Printf(TEXT("%s   -   DONE"), *GS->PrevObjective.ToString().ToUpper()), BY - 46.f * Scale, Cond, 1.0f * Scale,
				FLinearColor(0.55f, 0.85f, 0.5f, 0.9f * PA));
		}
		const float NA = FMath::Clamp((SinceObjective - 0.35f) / 0.3f, 0.f, 1.f) * FMath::Clamp((4.6f - SinceObjective) / 0.7f, 0.f, 1.f);
		if (NA > 0.f)
		{
			float NW, NH;
			GetTextSize(GS->Objective.ToString().ToUpper(), NW, NH, Display, 1.25f * Scale);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f * NA), W * 0.5f - NW * 0.5f - 40.f * Scale, BY - 10.f * Scale, NW + 80.f * Scale, NH + 46.f * Scale);
			DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, NA), W * 0.5f - NW * 0.5f - 40.f * Scale, BY - 10.f * Scale, NW + 80.f * Scale, 2.f * Scale);
			DrawCentered(TEXT("N E W   O B J E C T I V E"), BY, Cond, 0.85f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, NA));
			DrawCentered(GS->Objective.ToString().ToUpper(), BY + 22.f * Scale, Display, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, NA));
		}
	}
	if (GS->Phase == EZSRaidPhase::Exfil && (GS->bMuleWaiting || GS->MuleEta > 0.f))
	{
		// (Where the truck is: on its way, or waiting.)
		float OW, OH;
		GetTextSize(GS->Objective.ToString().ToUpper(), OW, OH, Cond, 1.4f * Scale);   // (as the line is drawn: at 1.3 it ran over the last word)
		Text(GS->bMuleWaiting ? FString(TEXT("MULE IS WAITING")) : FString::Printf(TEXT("MULE %d S OUT"), FMath::CeilToInt32(GS->MuleEta / 5.f) * 5), X0 + 30.f * Scale + OW, Y + 25.f * Scale, Cond, 1.0f * Scale, Amber);
	}
	// (Not while aiming, and not when he is standing on it: the study's "hidden under 4 m or in ADS".)
	const bool bAimingNow = Char && Char->GetAimAlpha() > 0.5f;
	const bool bOnMarker = Char && GS->bObjectivePoint && FVector::Dist2D(Char->GetActorLocation(), GS->ObjectivePoint) < 400.f
		&& FMath::Abs(Char->GetActorLocation().Z - GS->ObjectivePoint.Z) < 500.f;   // (Mule's marker rides over its roof: at 300 it still read "MULE 3 m" beside it)
	FVector2D ObjectiveOnScreen(-1.e4f, -1.e4f);
	if (GS->bObjectivePoint && Canvas)
	{
		const FVector S = Canvas->Project(GS->ObjectivePoint);
		const float M = 56.f * Scale;
		if (S.Z > 0.f && S.X > M && S.X < W - M && S.Y > M && S.Y < H - M)
		{
			ObjectiveOnScreen = FVector2D(S.X, S.Y);
		}
		else if (const APlayerController* MarkPC = GetOwningPlayerController(); MarkPC && MarkPC->PlayerCameraManager)
		{
			// (Where DrawWorldMarker pins it: on a circle round the middle, on the side to turn to.)
			const FVector Local = MarkPC->PlayerCameraManager->GetCameraRotation().UnrotateVector(GS->ObjectivePoint - MarkPC->PlayerCameraManager->GetCameraLocation());
			const FVector2D Dir = FVector2D(Local.Y, -Local.Z).GetSafeNormal();
			ObjectiveOnScreen = FVector2D(W * 0.5f, H * 0.5f) + Dir * FMath::Min(W * 0.5f - M, H * 0.5f - M);
		}
	}
	if (GS->bObjectivePoint && !bAimingNow && !bOnMarker)
	{
		// (Up or down a floor: said on the marker, so a man standing under it knows to find the stairs.)
		FString Label = GS->ObjectiveLabel.ToString();
		if (Char)
		{
			// (Floors only inside the compound's walls, as the radio says them: from a dune the gate is not "below".)
			const float Rise = GS->ObjectivePoint.Z - Char->GetActorLocation().Z;
			const bool bInside = FMath::Abs(GS->ObjectivePoint.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(GS->ObjectivePoint.Y) < ZSRaidLayout::CompoundHalfY;
			Label += !bInside ? TEXT("") : (Rise > 230.f ? TEXT("  /  UPSTAIRS") : (Rise < -280.f ? TEXT("  /  BELOW") : TEXT("")));
		}
		DrawWorldMarker(GS->ObjectivePoint, Label, Amber, Scale, true);
	}

	// ---- The squad: its standing order, each man, and a marker where they were sent ----
	const FLinearColor Red(FColor(206, 70, 54));
	const APlayerController* CamPC = GetOwningPlayerController();
	const FVector CamAt = CamPC && CamPC->PlayerCameraManager ? CamPC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FRotator CamRot = CamPC && CamPC->PlayerCameraManager ? CamPC->PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;

	// ---- 1947: the tanks' armour - a bar over each one in sight, red and shaking when it is about to blow ----
	if (GS->bWar && CamPC && CVarRaidTankBars.GetValueOnGameThread() != 0 && !bCine)
	{
		DrawTankBars(GS, CamAt, Scale);
	}

	// ---- Guards starting to notice someone: a chevron over him that fills as he grows sure ----
	if (CamPC && CVarRaidAwareness.GetValueOnGameThread() != 0)
	{
		const FVector2D Mid(W * 0.5f, H * 0.5f);
		for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
		{
			const AZSRaidSoldier* G = *It;
			const float N = G->GetNotice();
			if (G->Team != EZSRaidTeam::Hostile || !G->IsFit() || G->IsAlerted() || N < 0.06f)
			{
				continue;
			}
			// White when he has only glimpsed something, amber, then red as he is about to call it.
			const FLinearColor C = N < 0.5f ? FMath::Lerp(Bone, Amber, N * 2.f) : FMath::Lerp(Amber, Red, (N - 0.5f) * 2.f);
			const float A = FMath::Clamp(N * 4.f, 0.f, 1.f) * 0.95f;
			const FVector Over = G->GetActorLocation() + FVector(0.f, 0.f, 125.f);
			const FVector Local = CamRot.UnrotateVector(Over - CamAt);
			FVector2D P = FVector2D::ZeroVector;
			const bool bOnScreen = Local.X > 10.f && CamPC->ProjectWorldLocationToScreen(Over, P, false)
				&& P.X > 30.f && P.X < W - 30.f && P.Y > 30.f && P.Y < H - 30.f;
			if (bOnScreen)
			{
				const float S = 11.f * Scale;
				const FVector2D Tip(P.X, P.Y);
				DrawTri(Tip + FVector2D(-S, -S * 1.6f), Tip + FVector2D(S, -S * 1.6f), Tip, FLinearColor(0.f, 0.f, 0.f, 0.45f * A));
				const float F = FMath::Clamp(N, 0.f, 1.f);
				DrawTri(Tip + FVector2D(-S * F, -S * 1.6f * F), Tip + FVector2D(S * F, -S * 1.6f * F), Tip, FLinearColor(C.R, C.G, C.B, A));
			}
			else
			{
				// Off screen or behind: a wedge round the sight, pointing his way.
				const float Ang = FMath::Atan2(Local.Y, Local.X);
				const FVector2D Dir(FMath::Sin(Ang), -FMath::Cos(Ang));
				const FVector2D Side(-Dir.Y, Dir.X);
				const FVector2D At = Mid + Dir * (H * 0.2f);
				const float S = 12.f * Scale;
				DrawTri(At + Dir * S * 1.3f, At - Side * S, At + Side * S, FLinearColor(C.R, C.G, C.B, A * 0.9f));
			}
		}
	}

	// ---- The breach's flashbang: whoever was facing it sees white for a moment ----
	if (CamPC && Now - GS->FlashTime < 2.6f)
	{
		const FVector To = GS->FlashWhere - CamAt;
		const float D = To.Size();
		FHitResult Wall;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidFlashSeen), false, CamPC->GetPawn());
		const bool bSeen = !GetWorld()->LineTraceSingleByChannel(Wall, CamAt, GS->FlashWhere + FVector(0.f, 0.f, 40.f), ECC_Visibility, Q) || Cast<APawn>(Wall.GetActor());
		const float Facing = D > 1.f ? FMath::Clamp(FVector::DotProduct(To / D, CamRot.Vector()), 0.f, 1.f) : 1.f;
		const float Peak = (0.25f + 0.75f * Facing * Facing) * FMath::Clamp(1.f - (D - 300.f) / 1600.f, 0.f, 1.f) * (bSeen ? 1.f : 0.15f) * GS->FlashGlare;
		const float T = Now - GS->FlashTime;
		// (It fades at the eye's pace, not the world's: in the breach's slow motion it would hang on for twice as long.)
		const float Rate = 1.8f / FMath::Max(UGameplayStatics::GetGlobalTimeDilation(this), 0.2f);
		const float FA = Peak * (T < 0.04f ? T / 0.04f : FMath::Exp(-(T - 0.04f) * Rate));
		if (FA > 0.01f)
		{
			DrawRect(FLinearColor(1.f, 0.99f, 0.96f, FMath::Min(FA, 0.97f)), 0.f, 0.f, W, H);
		}
	}
	if (GS->SquadTotal > 0 && !bCine)
	{
		float SY = Y + 62.f * Scale;
		// (The orders' key list only while it is being learnt - the first minute - and for a few seconds after an order.)
		const bool bOrderHints = GS->SquadUp > 0 && (GS->MissionTime < 60.f || Now - GS->OrderTime < 4.f);
		// (A dark backing: against the bright sky the list washed out.)
		static const TCHAR* OrderKeys = TEXT("1 FOLLOW    2 HOLD    3 MOVE UP    4 BREACH");
		float KeysW = 0.f, KeysH = 0.f;
		GetTextSize(OrderKeys, KeysW, KeysH, Cond, 0.9f * Scale);
		// (Quiet when nothing is happening to the team - a review counted the panel among nine things on screen walking
		// through empty desert: it fades back after eight seconds with no order, no man's status changing and nobody
		// hurt, and comes straight back up when any of that changes.)
		// (Not every flicker of a man's status - in a fight they change every second or two, and a review saw the panel
		// never fade: an order, a man going down or getting up, or one badly hurt.)
		float LastChange = GS->OrderTime;
		bool bAnyHurt = false;
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			if (const TPair<int32, float>* Seen = MateStatusSeen.Find(Mate.Name); Seen && (Seen->Key == FZSRaidMate::Down || Seen->Key == FZSRaidMate::Lost))
			{
				LastChange = FMath::Max(LastChange, Seen->Value);
			}
			// (Down, or up and badly hurt: a man lost for good kept the panel up for the rest of the night.)
			bAnyHurt |= Mate.Status == FZSRaidMate::Down || (Mate.bUp && Mate.Health < 0.4f);
		}
		const bool bQuiet = !bOrderHints && !bAnyHurt && Now - LastChange > 8.f;
		const float PanelDt = SquadPanelLastTime < 0.f ? 0.f : FMath::Clamp(Now - SquadPanelLastTime, 0.f, 0.25f);
		SquadPanelLastTime = Now;
		SquadPanelAlpha = FMath::FInterpConstantTo(SquadPanelAlpha, bQuiet ? 0.7f : 1.f, PanelDt, bQuiet ? 0.7f : 4.f);   // (0.3, then 0.55, left the names unreadable over a bright sky)
		const float PA = SquadPanelAlpha;
		auto Fade = [PA](const FLinearColor& C) { return FLinearColor(C.R, C.G, C.B, C.A * PA); };
		const float BackW = FMath::Max(300.f * Scale, bOrderHints ? KeysW + 28.f * Scale : 0.f);
		const float BackH = (36.f + 25.f * GS->Mates.Num()) * Scale + (bOrderHints ? KeysH + 14.f * Scale : 0.f);
		if (bHolo)
		{
			// (The glass stays dark while the words fade back: faded with them, a bright sky washed the panel out.)
			DrawHolo(X0 - 8.f * Scale, SY - 6.f * Scale, BackW + 8.f * Scale, BackH, HoloAccent, FMath::Max(PA, 0.9f), Scale);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.32f * PA), X0, SY - 6.f * Scale, BackW, BackH);
		}
		bool bAnyLeft = GS->SquadUp > 0;
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			bAnyLeft |= Mate.Status == FZSRaidMate::Down;   // (lying wounded: he can still be helped up)
		}
		if (bAnyLeft)
		{
			const TCHAR* OrderName = GS->SquadOrder == EZSRaidOrder::Follow ? TEXT("ON YOU") : (GS->SquadOrder == EZSRaidOrder::Hold ? TEXT("HOLDING")
				: (GS->SquadOrder == EZSRaidOrder::MoveUp ? TEXT("MOVING UP") : TEXT("BREACHING")));
			const bool bFresh = Now - GS->OrderTime < 2.5f;
			// (The squad's own name, letter-spaced: KESTREL in the SEAL mission, the war squad's call sign in 1947.)
			const FString TeamWord = GS->TeamName.IsEmpty() ? FString(TEXT("KESTREL")) : GS->TeamName.ToUpper();
			FString TeamSpaced;
			for (int32 c = 0; c < TeamWord.Len(); ++c) { TeamSpaced.AppendChar(TeamWord[c]); if (c + 1 < TeamWord.Len()) { TeamSpaced.AppendChar(TEXT(' ')); } }
			Text(*TeamSpaced, X0 + 14.f * Scale, SY + 2.f * Scale, Cond, 0.9f * Scale, Fade(Dim));
			Text(OrderName, X0 + 132.f * Scale, SY - 2.f * Scale, Cond, 1.15f * Scale, Fade(bFresh ? Amber : Bone));
		}
		else
		{
			const FString TeamWord = GS->TeamName.IsEmpty() ? FString(TEXT("KESTREL")) : GS->TeamName.ToUpper();
			FString TeamSpaced;
			for (int32 c = 0; c < TeamWord.Len(); ++c) { TeamSpaced.AppendChar(TeamWord[c]); if (c + 1 < TeamWord.Len()) { TeamSpaced.AppendChar(TEXT(' ')); } }
			Text(*(TeamSpaced + TEXT("   -   NOBODY LEFT")), X0 + 14.f * Scale, SY, Cond, 0.95f * Scale, Red);
		}
		SY += 30.f * Scale;
		static const TCHAR* StatusNames[] = { TEXT("ON YOU"), TEXT("HOLDING"), TEXT("MOVING"), TEXT("IN CONTACT"), TEXT("IN COVER"), TEXT("RELOADING"), TEXT("DOWN"), TEXT("LOST") };
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			const bool bHot = Mate.Status == FZSRaidMate::Contact || Mate.Status == FZSRaidMate::InCover || Mate.Status == FZSRaidMate::Reloading;
			const FLinearColor Pip = !Mate.bUp ? Red : (bHot ? Amber : Bone);
			DrawRect(Fade(Pip), X0 + 14.f * Scale, SY + 8.f * Scale, 7.f * Scale, 7.f * Scale);
			Text(Mate.Name, X0 + 30.f * Scale, SY, Cond, 1.1f * Scale, Fade(Mate.bUp ? Bone : FLinearColor(Red.R, Red.G, Red.B, 0.9f)));
			// (How hurt he is: a short bar that empties.)
			const float BX = X0 + 100.f * Scale, BW = 64.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * PA), BX, SY + 9.f * Scale, BW, 5.f * Scale);
			DrawRect(Fade(Mate.Health < 0.4f ? Red : Bone), BX, SY + 9.f * Scale, BW * Mate.Health, 5.f * Scale);
			const FString StatusText = Mate.Status == FZSRaidMate::Down ? FString::Printf(TEXT("DOWN  %d S"), FMath::CeilToInt32(Mate.BleedLeft)) : FString(StatusNames[FMath::Min<int32>(Mate.Status, FZSRaidMate::Lost)]);
			// (Loud for four seconds after it changes, then quiet: "IN CONTACT" three times over, all fight long, was noise.)
			TPair<int32, float>& Seen = MateStatusSeen.FindOrAdd(Mate.Name, TPair<int32, float>(-1, 0.f));
			if (Seen.Key != int32(Mate.Status))
			{
				Seen = TPair<int32, float>(int32(Mate.Status), Now);
			}
			const float Loud = !Mate.bUp ? 1.f : FMath::GetMappedRangeValueClamped(FVector2D(4.f, 5.f), FVector2D(1.f, 0.45f), Now - Seen.Value);
			const FLinearColor StatusColour = !Mate.bUp ? Red : (bHot ? Amber : Dim);
			Text(StatusText, BX + BW + 12.f * Scale, SY + 1.f * Scale, Cond, 0.95f * Scale, FLinearColor(StatusColour.R, StatusColour.G, StatusColour.B, StatusColour.A * Loud * PA));
			SY += 25.f * Scale;

			// Over his head, when he is near: who that is. Down: where he lies.
			if (CamPC && CVarRaidSquadTags.GetValueOnGameThread() != 0)
			{
				// (Where he is this frame: the squad's own record is only refreshed five times a second.)
				const FVector MateAt = Mate.bUp && Mate.Man.IsValid() ? Mate.Man->GetActorLocation() : Mate.Where;
				const float Dist = FVector::Dist(CamAt, MateAt);
				FVector2D P = FVector2D::ZeroVector;
				if (!Mate.bUp)
				{
					if (Mate.Status == FZSRaidMate::Down)
					{
						// (Flashing in his last twenty seconds.)
						const float Flash = Mate.BleedLeft < 20.f ? 0.55f + 0.45f * FMath::Abs(FMath::Sin(Now * 5.f)) : 1.f;
						DrawWorldMarker(MateAt, FString::Printf(TEXT("%s DOWN  %d s"), *Mate.Name, FMath::CeilToInt32(Mate.BleedLeft)), FLinearColor(Red.R, Red.G, Red.B, Flash), Scale * 0.9f, false);
					}
				}
				else if (Dist > 250.f && Dist < 4500.f && FVector::DotProduct(MateAt - CamAt, CamRot.Vector()) > 0.f
					&& CamPC->ProjectWorldLocationToScreen(MateAt + FVector(0.f, 0.f, 118.f), P, false))
				{
					// (Not over a man a few steps away in plain view - a review saw the tag over partners 3 m off, cluttering the
					// fight: it comes in from 6 m.)
					float A = FMath::Clamp((4500.f - Dist) / 1500.f, 0.f, 1.f) * FMath::Clamp((Dist - 600.f) / 400.f, 0.f, 1.f) * 0.8f;
					// (Behind a dune or a wall: faint - a review saw "BRICK" hanging over an empty hill.)
					FHitResult Block;
					FCollisionQueryParams BQ(SCENE_QUERY_STAT(ZSHudMateTag), false, CamPC->GetPawn());
					if (Mate.Man.IsValid())
					{
						BQ.AddIgnoredActor(Mate.Man.Get());
					}
					if (GetWorld()->LineTraceSingleByObjectType(Block, CamAt, MateAt + FVector(0.f, 0.f, 60.f), FCollisionObjectQueryParams(ECC_WorldStatic), BQ))
					{
						A *= 0.3f;
					}
					float TW, TH;
					GetTextSize(Mate.Name, TW, TH, Cond, 0.95f * Scale);
					if (GS->bWar)
					{
						// (Not under the war's panel, top right: the names showed through it. Its box, as it is drawn below.)
						const float PanelL = W - 48.f * Scale - 400.f * Scale - 14.f * Scale - 12.f * Scale;
						const float PanelB = 36.f * Scale + (78.f + 27.f * GS->WarChecklist.Num() + 62.f) * Scale + 12.f * Scale;
						if (P.X + TW * 0.5f > PanelL && P.Y - TH - 8.f * Scale < PanelB)
						{
							A = 0.f;
						}
						// (Nor under the objective and team panel at the top left, or the compass at the top: a review saw
						// "REYES" over the objective.)
						const float TagTop = P.Y - TH - 8.f * Scale;
						if ((P.X - TW * 0.5f < 330.f * Scale && TagTop < 200.f * Scale)
							|| (FMath::Abs(P.X - W * 0.5f) < 260.f * Scale + TW * 0.5f && TagTop < 105.f * Scale))
						{
							A = 0.f;
						}
					}
					Text(Mate.Name, P.X - TW * 0.5f, P.Y - TH - 8.f * Scale, Cond, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
					DrawTri(FVector2D(P.X - 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X + 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X, P.Y), FLinearColor(Bone.R, Bone.G, Bone.B, A));
				}
			}
		}
		if (GS->SquadUp > 0)
		{
			if (bOrderHints)
			{
				Text(OrderKeys, X0 + 14.f * Scale, SY + 8.f * Scale, Cond, 0.9f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			}
			if (GS->SquadOrder == EZSRaidOrder::MoveUp || GS->SquadOrder == EZSRaidOrder::Breach)
			{
				DrawWorldMarker(GS->OrderPoint + FVector(0.f, 0.f, 60.f), GS->SquadOrder == EZSRaidOrder::Breach ? TEXT("BREACH") : TEXT("MOVE"), Bone, Scale * 0.8f, false);
			}
		}
	}

	// ---- The compass: a tape across the top, with the objective and the squad's order on it ----
	// (Round 5: not over a sight's glass - the scope's field reaches the top of the screen, and the tape and its "ALERTED"
	// showed through the glass. While a sight's glass or window is up under it (SightHoloRect, set by the sight drawn last
	// frame) the compass steps aside: zs.Hud.GlassClear.)
	static IConsoleVariable* const GlassClearVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Hud.GlassClear"));
	const bool bCompassUnderGlass = (!GlassClearVar || GlassClearVar->GetInt() != 0) && GFrameCounter - SightHoloFrame <= 2 && SightHoloRect.bIsValid
		&& SightHoloRect.Intersect(FBox2D(FVector2D(W * 0.5f - 330.f * Scale, 0.f), FVector2D(W * 0.5f + 330.f * Scale, 110.f * Scale)));
	if (CamPC && !bCine && !bCompassUnderGlass)
	{
		float CX = W * 0.5f, CY = 30.f * Scale, Half = 290.f * Scale;
		const float Span = 70.f;   // (70 degrees each side)
		const float Heading = FRotator::NormalizeAxis(CamRot.Yaw);   // world yaw 0 is north (+X), 90 east (+Y)
		float CompassFoot = CY + 40.f * Scale;   // (where the word under it goes)
		UTexture2D* const Housing = bB47Hud ? B47(TEXT("T_B47_Compass_Housing")) : nullptr;
		UTexture2D* const Tape = bB47Hud ? B47(TEXT("T_B47_Compass_Tape_360")) : nullptr;
		if (Housing && Tape)
		{
			// Bionic 47: the brass housing, the pack's tape running behind its window (north at the tape's left edge,
			// 360 degrees across it), and the heading in the plaque under it.
			const float HW = 600.f * Scale, HSc = HW / 2048.f, HH = 415.f * HSc;
			const float HX = CX - HW * 0.5f, HY = 4.f * Scale;
			const float WX = HX + 185.f * HSc, WY = HY + 62.f * HSc, WW = (1865.f - 185.f) * HSc, WH = (195.f - 62.f) * HSc;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), WX, WY, WW, WH);
			const float USpan = 2.f * Span / 360.f;
			DrawTexture(Tape, WX, WY + WH * 0.06f, WW, WH * 0.88f, Heading / 360.f - USpan * 0.5f, 0.f, USpan, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.95f), BLEND_Translucent);
			DrawTexture(Housing, HX, HY, HW, HH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
			const FString Deg = FString::Printf(TEXT("%03d"), FMath::RoundToInt32(FMath::Fmod(Heading + 360.f, 360.f)) % 360);
			float DW, DH;
			GetTextSize(Deg, DW, DH, Cond, 1.15f * Scale);
			Text(Deg, HX + 1030.f * HSc - DW * 0.5f, HY + 355.f * HSc - DH * 0.5f, Cond, 1.15f * Scale, FLinearColor(0.43f, 1.f, 0.47f, 1.f));
			CX = WX + WW * 0.5f; CY = WY + 3.f * Scale; Half = WW * 0.5f;
			CompassFoot = HY + HH + 6.f * Scale;
		}
		else if (bHolo)
		{
			DrawHolo(CX - Half - 12.f * Scale, CY - 6.f * Scale, Half * 2.f + 24.f * Scale, 38.f * Scale, HoloAccent, 0.85f, Scale);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.28f), CX - Half - 12.f * Scale, CY - 6.f * Scale, Half * 2.f + 24.f * Scale, 38.f * Scale);
		}
		static const TCHAR* Points[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		for (int32 Deg = 0; Deg < 360 && !(Housing && Tape); Deg += 15)
		{
			const float Off = FMath::FindDeltaAngleDegrees(Heading, static_cast<float>(Deg));
			if (FMath::Abs(Off) > Span)
			{
				continue;
			}
			const float X = CX + Off / Span * Half;
			const float A = 1.f - FMath::Square(FMath::Abs(Off) / Span);
			const bool bPoint = Deg % 45 == 0;
			DrawRect(FLinearColor(Bone.R, Bone.G, Bone.B, A * (bPoint ? 0.9f : 0.5f)), X - 1.f, CY, 2.f, (bPoint ? 9.f : 5.f) * Scale);
			if (bPoint)
			{
				const FString Label = Points[Deg / 45];
				float TW, TH;
				GetTextSize(Label, TW, TH, Cond, 1.05f * Scale);
				Text(Label, X - TW * 0.5f, CY + 9.f * Scale, Cond, 1.05f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
			}
		}
		// Where he is facing, as a number, and a caret.
		if (!(Housing && Tape))
		{
			DrawTri(FVector2D(CX - 5.f * Scale, CY - 7.f * Scale), FVector2D(CX + 5.f * Scale, CY - 7.f * Scale), FVector2D(CX, CY - 1.f * Scale), Amber);
		}
		// The objective and the order, as marks on the tape (held at its ends when they are off to one side).
		auto Mark = [&](const FVector& World, const FLinearColor& Colour)
		{
			const float Off = FMath::Clamp(FMath::FindDeltaAngleDegrees(Heading, (World - CamAt).Rotation().Yaw), -Span, Span);
			const float X = CX + Off / Span * Half, D = 6.f * Scale;
			DrawQuad(FVector2D(X, CY - D), FVector2D(X + D, CY), FVector2D(X, CY + D), FVector2D(X - D, CY), Colour);
		};
		if (GS->bObjectivePoint)
		{
			Mark(GS->ObjectivePoint, Amber);
		}
		if (GS->SquadUp > 0 && GS->SquadOrder != EZSRaidOrder::Follow)
		{
			Mark(GS->OrderPoint, Bone);
		}
		// Does the compound know? (A word under the tape; loud for a few seconds when the alarm goes up.)
		const float SinceAlarm = Now - GS->AlarmTime;
		if (GS->bAlarm)
		{
			const bool bLock = GS->AlarmStage >= 4;
			const float Flash = SinceAlarm < 5.f ? 0.6f + 0.4f * FMath::Abs(FMath::Sin(SinceAlarm * 5.f)) : 0.75f;
			DrawCentered(SinceAlarm < 5.f ? TEXT("C O M P O U N D   A L E R T E D") : (bLock ? TEXT("L O C K D O W N") : TEXT("A L E R T E D")), CompassFoot, Cond, (SinceAlarm < 5.f ? 1.2f : 0.95f) * Scale, FLinearColor(Red.R, Red.G, Red.B, Flash));
		}
		else if (GS->bSpotted)
		{
			DrawCentered(TEXT("S P O T T E D"), CompassFoot, Cond, 0.95f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f));
		}
		else if (GS->AlarmStage == 1)
		{
			DrawCentered(TEXT("S U S P I C I O U S"), CompassFoot, Cond, 0.95f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.85f));
		}
		else if (GS->Phase == EZSRaidPhase::Approach)
		{
			DrawCentered(TEXT("U N D E T E C T E D"), CompassFoot, Cond, 0.95f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.8f));
		}
	}

	// ---- 1947: the war's panel, top right: the other side's hold on the territory, and the mission's list ----
	if (GS->bWar && !bCine)
	{
		const EZSWarSide Mine = EZSWarSide(GS->WarSide);
		const EZSWarSide Theirs = ZSWar::Enemy(Mine);
		const float PW = 400.f * Scale, PX = W - 48.f * Scale - PW;
		float PY = 44.f * Scale;
		if (bHolo)
		{
			DrawHolo(PX - 14.f * Scale, PY - 8.f * Scale, PW + 28.f * Scale, (78.f + 27.f * GS->WarChecklist.Num() + 62.f) * Scale, HoloAccent, 1.f, Scale);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.38f), PX - 14.f * Scale, PY - 8.f * Scale, PW + 28.f * Scale, (78.f + 27.f * GS->WarChecklist.Num() + 62.f) * Scale);
		}
		const FLinearColor TheirColour = ZSWar::SideColor(Theirs);
		Text(FString::Printf(TEXT("%s  IN  %s"), *ZSWar::SideName(Theirs), *GS->WarTerritoryName.ToUpper()), PX, PY, Cond, 0.85f * Scale, Dim);
		const FString Pct = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(GS->WarStrength));
		float TW, TH;
		GetTextSize(Pct, TW, TH, Display, 0.95f * Scale);
		Text(Pct, PX + PW - TW, PY - 6.f * Scale, Display, 0.95f * Scale, TheirColour);
		PY += 30.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), PX, PY, PW, 8.f * Scale);
		DrawRect(FLinearColor(TheirColour.R, TheirColour.G, TheirColour.B, 0.95f), PX, PY, PW * FMath::Clamp(GS->WarStrength / 100.f, 0.f, 1.f), 8.f * Scale);
		// (What this mission has taken off so far, lighter, where the bar used to end.)
		const float Before = FMath::Clamp(GS->WarStrengthStart / 100.f, 0.f, 1.f), NowS = FMath::Clamp(GS->WarStrength / 100.f, 0.f, 1.f);
		DrawRect(FLinearColor(TheirColour.R, TheirColour.G, TheirColour.B, 0.3f), PX + PW * NowS, PY, PW * (Before - NowS), 8.f * Scale);
		PY += 24.f * Scale;
		bool bCurrent = false;
		for (const TPair<FString, bool>& Line : GS->WarChecklist)
		{
			const bool bNext = !Line.Value && !bCurrent;
			bCurrent = bCurrent || bNext;
			const FLinearColor C = Line.Value ? FLinearColor(0.55f, 0.85f, 0.5f, 0.95f) : (bNext ? Bone : FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			DrawRect(FLinearColor(C.R, C.G, C.B, 0.85f), PX, PY + 7.f * Scale, 11.f * Scale, 11.f * Scale);
			if (!Line.Value)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), PX + 2.f * Scale, PY + 9.f * Scale, 7.f * Scale, 7.f * Scale);
			}
			Text(Line.Key.ToUpper(), PX + 22.f * Scale, PY, Cond, 0.95f * Scale, C);
			PY += 27.f * Scale;
		}
		const FLinearColor MineColour = ZSWar::SideColor(Mine);
		const bool bOneLife = GS->WarReinforcements + GS->WarReinforcementsUsed == 0;   // (20 Dec: the campaign's rule)
		Text(bOneLife ? FString(TEXT("ONE LIFE")) : FString::Printf(TEXT("REINFORCEMENTS  %d"), GS->WarReinforcements), PX, PY + 4.f * Scale, Cond, 0.9f * Scale,
			bOneLife || GS->WarReinforcements > 0 ? FLinearColor(MineColour.R, MineColour.G, MineColour.B, 0.95f) : FLinearColor(0.93f, 0.36f, 0.3f, 0.95f));
		// (The market, 20 Dec evening: what he carries - his only if he gets out.)
		if (const AZSGameMode_War* LootGM = GetWorld() ? GetWorld()->GetAuthGameMode<AZSGameMode_War>() : nullptr)
		{
			const int32 N = LootGM->GetCarriedLoot().Num();
			const FLinearColor Gold(1.f, 0.72f, 0.2f, 0.95f);
			Text(FString::Printf(TEXT("LOOT  %d"), N), PX, PY + 34.f * Scale, Cond, 0.9f * Scale, N > 0 ? Gold : FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			const FString Val = ZSWarMarket::Money(LootGM->GetCarriedValue());
			float VW, VH;
			GetTextSize(Val, VW, VH, Cond, 0.9f * Scale);
			Text(Val, PX + PW - VW, PY + 34.f * Scale, Cond, 0.9f * Scale, N > 0 ? Gold : FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			// Pick-ups, under the crosshair's right: "+ FIELD RADIO  $290" in its rarity's colour, fading over 3.5 s.
			const double NowT = GetWorld()->GetTimeSeconds();
			float NY = H * 0.6f;
			for (int32 i = LootGM->GetLootNotes().Num() - 1; i >= 0; --i)
			{
				const AZSGameMode_War::FLootNote& Note = LootGM->GetLootNotes()[i];
				const float Age = float(NowT - Note.At);
				if (Age > 3.5f || Age < 0.f) { continue; }
				const float A = FMath::Clamp((3.5f - Age) / 0.8f, 0.f, 1.f) * FMath::Clamp(Age / 0.12f, 0.f, 1.f);
				float NW, NH;
				GetTextSize(Note.Text, NW, NH, Cond, 1.2f * Scale);
				const float NX = W * 0.5f + 120.f * Scale;
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f * A), NX - 10.f * Scale, NY - 3.f * Scale, NW + 20.f * Scale, NH + 6.f * Scale);
				DrawRect(FLinearColor(Note.Color.R, Note.Color.G, Note.Color.B, 0.95f * A), NX - 10.f * Scale, NY - 3.f * Scale, 4.f * Scale, NH + 6.f * Scale);
				Text(Note.Text, NX, NY, Cond, 1.2f * Scale, FLinearColor(Note.Color.R, Note.Color.G, Note.Color.B, A));
				NY += NH + 10.f * Scale;
			}
		}
		// The campaign's bars, top middle: the Dread Commander's plate (red), the President's life (his side's colour).
		auto Bar = [&](const FString& Name, float Frac, const FLinearColor& Col, float Y)
		{
			const float BW = 620.f * Scale, BX = (W - BW) * 0.5f;
			float NW, NH;
			GetTextSize(Name, NW, NH, Cond, 0.95f * Scale);
			Text(Name, (W - NW) * 0.5f, Y, Cond, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.95f));
			const float BY = Y + 28.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX - 3.f * Scale, BY - 3.f * Scale, BW + 6.f * Scale, 14.f * Scale + 6.f * Scale);
			DrawRect(FLinearColor(Col.R * 0.25f, Col.G * 0.25f, Col.B * 0.25f, 0.8f), BX, BY, BW, 14.f * Scale);
			DrawRect(FLinearColor(Col.R, Col.G, Col.B, 0.95f), BX, BY, BW * FMath::Clamp(Frac, 0.f, 1.f), 14.f * Scale);
			// (Quarter marks, so "half his plate gone" can be seen at a glance.)
			for (int32 q = 1; q < 4; ++q)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), BX + BW * q * 0.25f - 1.f * Scale, BY, 2.f * Scale, 14.f * Scale);
			}
		};
		float BarY = (bB47Hud ? 150.f : 112.f) * Scale;
		if (GS->WarBossHealth >= 0.f)
		{
			Bar(GS->WarBossName, GS->WarBossHealth, FLinearColor(0.92f, 0.16f, 0.1f), BarY);
			BarY += 58.f * Scale;
		}
		if (GS->WarVipHealth >= 0.f)
		{
			Bar(GS->WarVipName, GS->WarVipHealth, ZSWar::SideColor(Mine), BarY);
		}
	}
	// ---- The body camera's stamp, top right ----
	if (CVarRaidBodyCamOverlay.GetValueOnGameThread() != 0 && !bCine && !GS->bWar)
	{
		// (The team went in at 18:40 local; the clock runs with the mission.)
		const int32 Clock = 18 * 3600 + 40 * 60 + FMath::FloorToInt32(GS->MissionTime);
		const FString Stamp = FString::Printf(TEXT("KESTREL 1   CAM 04   %02d:%02d:%02d L"), (Clock / 3600) % 24, (Clock / 60) % 60, Clock % 60);
		float TW, TH;
		GetTextSize(Stamp, TW, TH, Cond, 1.0f * Scale);
		const float RX = W - 48.f * Scale - TW, RY = 44.f * Scale;
		Text(Stamp, RX, RY, Cond, 1.0f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f));
		const bool bDot = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.2f) < 0.8f;
		if (bDot)
		{
			DrawRect(FLinearColor(Red.R, Red.G, Red.B, 0.9f), RX - 74.f * Scale, RY + 7.f * Scale, 9.f * Scale, 9.f * Scale);
		}
		Text(TEXT("REC"), RX - 58.f * Scale, RY, Cond, 1.0f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f));
	}

	// ---- Standing over the Broker ----
	if (AActor* Frag = GS->LiveGrenade.Get(); Frag && FVector::DistSquared(Frag->GetActorLocation(), CamAt) < FMath::Square(1600.f))
	{
		DrawWorldMarker(Frag->GetActorLocation() + FVector(0.f, 0.f, 30.f), TEXT("GRENADE"), FLinearColor(Red.R, Red.G, Red.B, 0.6f + 0.4f * FMath::Abs(FMath::Sin(Now * 9.f))), Scale, false);
	}
	if (GS->bAmmoWanted)
	{
		for (const FVector& Tin : GS->AmmoPoints)
		{
			// (Near, small and quiet: at 45 m it sat on top of the objective's marker for most of the fight.)
			if (FVector::DistSquared(Tin, CamAt) < FMath::Square(2500.f) && !bAimingNow && GS->Phase != EZSRaidPhase::Confirm)
			{
				const FVector S = Canvas ? Canvas->Project(Tin + FVector(0.f, 0.f, 60.f)) : FVector::ZeroVector;
				if (S.Z > 0.f && (FMath::Abs(S.X - ObjectiveOnScreen.X) > 190.f * Scale || FMath::Abs(S.Y - ObjectiveOnScreen.Y) > 60.f * Scale))
				{
					DrawWorldMarker(Tin + FVector(0.f, 0.f, 60.f), TEXT("AMMO"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.5f), Scale * 0.85f, false);
				}
			}
		}
	}
	{
		// A beat of film over the Broker and his ledger: bars come in with the camera and go with it. 2.3:1 (EMBER's
		// weight; 2:1 and 2.2:1 read as thin strips beside it), not 2.39:1. (From the camera alone: drawn with the progress
		// bar, they vanished the instant the confirm completed while the camera was still easing back.)
		const float Bars = Char ? FMath::Clamp((Char->GetConfirmCam() - 0.05f) / 0.5f, 0.f, 1.f) : 0.f;
		if (Bars > 0.f)
		{
			const float BarH = FMath::Max(0.f, H - W / 2.3f) * 0.5f * Bars;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.92f), 0.f, 0.f, W, BarH);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.92f), 0.f, H - BarH, W, BarH);
		}
	}
	if (GS->HelpProgress > 0.f)
	{
		const float BW = 320.f * Scale, BH = 8.f * Scale, BX = W * 0.5f - BW * 0.5f, BY = H * 0.62f;
		DrawCentered(GS->HelpLabel, BY - 30.f * Scale, Cond, 1.1f * Scale, Bone);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY, BW, BH);
		DrawRect(Amber, BX, BY, BW * GS->HelpProgress, BH);
	}
	else if ((GS->Phase == EZSRaidPhase::Confirm || GS->Phase == EZSRaidPhase::Exfil || GS->bWar) && GS->ConfirmProgress > 0.f)
	{
		// (In the set shot, down in the bottom bar: in the middle it sat across the picture.)
		const bool bShot = Char && Char->IsInConfirmShot() && Char->GetConfirmCam() > 0.55f;   // (once the bars are in)
		const float BW = 320.f * Scale, BH = (bShot ? 4.f : 8.f) * Scale, BX = W * 0.5f - BW * 0.5f;
		const float BY = bShot ? FMath::Min(H - 24.f * Scale, H * 0.5f + W / 2.3f * 0.5f + 34.f * Scale) : H * 0.62f;
		DrawCentered(GS->ProgressLabel.IsEmpty() ? FString(TEXT("CONFIRMING TARGET")) : GS->ProgressLabel, BY - 30.f * Scale, Cond, 1.1f * Scale, Bone);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY, BW, BH);
		DrawRect(Amber, BX, BY, BW * GS->ConfirmProgress, BH);
	}

	// ---- Cover: a wall in reach says so; settled in cover, what the buttons do ----
	{
		FString Want;
		if (const UZSCoverComponent* CoverComp = Char ? Char->GetCover() : nullptr; CoverComp && GS->Phase != EZSRaidPhase::Success && GS->Phase != EZSRaidPhase::Failed)
		{
			const ULocalPlayer* LP = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
			const UCommonInputSubsystem* InputSub = LP ? LP->GetSubsystem<UCommonInputSubsystem>() : nullptr;
			const bool bPad = InputSub && InputSub->GetCurrentInputType() == ECommonInputType::Gamepad;
			if (CoverComp->IsSettled() && !CoverComp->IsPoppedOut())
			{
				Want = bPad ? (CoverComp->IsLowCover() ? TEXT("LT  AIM OVER       A  VAULT       B  LEAVE") : TEXT("LT  STEP OUT AND AIM       B  LEAVE"))
					: (CoverComp->IsLowCover() ? TEXT("RMB  AIM OVER       SPACE  VAULT       C  LEAVE") : TEXT("RMB  STEP OUT AND AIM       C  LEAVE"));
			}
			// (Offered in a fight, outdoors, with nothing else on the screen to read: indoors every wall is "in reach",
			// and it sat under the bar while he stood over the Broker.)
			else if (!CoverComp->IsInCover() && CoverComp->IsCoverInReach() && GS->bAlarm && GS->ConfirmProgress <= 0.f && GS->HelpProgress <= 0.f
				&& !IsUnderRoof(Char))
			{
				Want = bPad ? TEXT("B   TAKE COVER") : TEXT("C   TAKE COVER");
			}
		}
		if (!Want.IsEmpty())
		{
			CoverPromptText = Want;
		}
		CoverPromptAlpha = FMath::FInterpTo(CoverPromptAlpha, Want.IsEmpty() ? 0.f : 1.f, GetWorld()->GetDeltaSeconds(), Want.IsEmpty() ? 6.f : 10.f);
		if (CoverPromptAlpha > 0.02f && !CoverPromptText.IsEmpty())
		{
			float PW, PH;
			GetTextSize(CoverPromptText, PW, PH, Cond, 0.95f * Scale);
			const float PY = H * 0.715f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * CoverPromptAlpha), W * 0.5f - PW * 0.5f - 18.f * Scale, PY - 6.f * Scale, PW + 36.f * Scale, PH + 12.f * Scale);
			DrawCentered(CoverPromptText, PY, Cond, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.9f * CoverPromptAlpha));
		}
		if (const UZSCoverComponent* MarkCover = Char ? Char->GetCover() : nullptr) { MarkCover->DrawCoverToCoverMarker(Canvas, Scale); }   // (round 5, motion-r5: the cover-to-cover marker)
	}

	// ---- Rules of engagement: who is under the sights, and "check your fire" when a round went into a civilian ----
	{
		const FLinearColor CivBlue(0.55f, 0.78f, 1.f);
		const float Since = Now - GS->CheckFireTime;
		if (Since >= 0.f && Since < 3.2f)
		{
			const float CA = FMath::Clamp(Since / 0.15f, 0.f, 1.f) * FMath::Clamp((3.2f - Since) / 0.6f, 0.f, 1.f) * (0.75f + 0.25f * FMath::Sin(Since * 18.f));
			DrawCentered(TEXT("CHECK YOUR FIRE"), H * 0.29f, Display, 1.5f * Scale, FLinearColor(0.85f, 0.25f, 0.18f, CA));
			static IConsoleVariable* ChecksVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.CheckFires"));
			const int32 Left = (ChecksVar ? ChecksVar->GetInt() : 1) - GS->CivilianHitsByYou + 1;
			const FString Warn = Left <= 1 ? FString(TEXT("CIVILIAN HIT.  ONE MORE AND THE OPERATION IS OVER."))
				: FString::Printf(TEXT("CIVILIAN HIT.  %d MORE AND THE OPERATION IS OVER."), Left);
			DrawCentered(Warn, H * 0.29f + 48.f * Scale, Cond, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.9f));
		}
		// (One short trace down the sights each frame: a civilian there is named under the crosshair.)
		bool bCivilian = false;
		if (PlayerOwner && PlayerOwner->PlayerCameraManager && Char && GS->Phase != EZSRaidPhase::Success && GS->Phase != EZSRaidPhase::Failed)
		{
			const FVector Eye = PlayerOwner->PlayerCameraManager->GetCameraLocation();
			const FVector Look = PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSHudCivilian), false, Char);
			TArray<AActor*> Held;
			Char->GetAttachedActors(Held, true, true);
			Q.AddIgnoredActors(Held);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look * 7000.f, ZS_TRACE_WEAPON, Q))
			{
				const AZSRaidCivilian* Civ = Cast<AZSRaidCivilian>(Hit.GetActor());
				bCivilian = Civ && Civ->IsAlive();
			}
		}
		CivilianTagAlpha = FMath::FInterpTo(CivilianTagAlpha, bCivilian ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), bCivilian ? 14.f : 5.f);
		if (CivilianTagAlpha > 0.02f)
		{
			DrawCentered(TEXT("CIVILIAN"), H * 0.5f + 30.f * Scale, Cond, 1.05f * Scale, FLinearColor(CivBlue.R, CivBlue.G, CivBlue.B, 0.95f * CivilianTagAlpha));
			DrawCentered(TEXT("HOLD FIRE"), H * 0.5f + 54.f * Scale, Cond, 0.8f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.7f * CivilianTagAlpha));
		}
	}

	// ---- The radio: subtitles, bottom middle, the speaker's name coloured by side (the team green, command blue,
	//      the enemy red, anyone else amber) ----
	const float SinceRadio = Now - GS->RadioTime;
	if (SinceRadio >= 0.f && SinceRadio < 7.f && !GS->RadioLine.IsEmpty())
	{
		const float A = FMath::Clamp(SinceRadio / 0.2f, 0.f, 1.f) * FMath::Clamp((7.f - SinceRadio) / 0.8f, 0.f, 1.f);
		const FString Who = GS->RadioWho + TEXT(":  ");
		const FString Up = GS->RadioWho.ToUpper();
		bool bOurs = Up == TEXT("KESTREL ONE") || Up == TEXT("MAKO") || Up == TEXT("BRICK") || Up == TEXT("DOC") || Up == GS->LeaderName.ToUpper();
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			bOurs = bOurs || Up == Mate.Name.ToUpper();
		}
		const FLinearColor WhoColour = Up == TEXT("ANCHOR") || Up == TEXT("MULE") || Up == GS->HQName.ToUpper() ? FLinearColor(0.56f, 0.78f, 0.98f)
			: (bOurs ? FLinearColor(0.52f, 0.86f, 0.46f)
			: (Up.Contains(TEXT("BROKER")) || Up.Contains(TEXT("GUARD")) || Up.Contains(TEXT("SARAB")) ? FLinearColor(0.93f, 0.36f, 0.3f) : Amber));
		float WW, WH, LW, LH;
		GetTextSize(Who, WW, WH, Cond, 1.1f * Scale);
		GetTextSize(GS->RadioLine, LW, LH, Body, 1.1f * Scale);
		// (One line, made smaller if the screen is narrow: never off the edges.)
		const float Fit = FMath::Min(1.f, W * 0.8f / FMath::Max(WW + LW, 1.f));
		const float RX = W * 0.5f - (WW + LW) * Fit * 0.5f, RY = H * 0.845f;
		if (bHolo)
		{
			DrawHolo(RX - 16.f * Scale, RY - 8.f * Scale, (WW + LW) * Fit + 32.f * Scale, FMath::Max(WH, LH) * Fit + 16.f * Scale, WhoColour, A, Scale);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * A), RX - 16.f * Scale, RY - 8.f * Scale, (WW + LW) * Fit + 32.f * Scale, FMath::Max(WH, LH) * Fit + 16.f * Scale);
		}
		Text(Who, RX, RY, Cond, 1.1f * Scale * Fit, FLinearColor(WhoColour.R, WhoColour.G, WhoColour.B, A));
		Text(GS->RadioLine, RX + WW * Fit, RY, Body, 1.1f * Scale * Fit, FLinearColor(Bone.R, Bone.G, Bone.B, A));
	}

	// ---- A guard's shout near by: in translation, just above the radio, his words in his side's red ----
	const float SinceShout = Now - GS->ShoutTime;
	// (Not over the set shot: a stale "Too much fire!" hung behind Mako's line as the camera stood over the Broker.)
	if (SinceShout >= 0.f && SinceShout < 3.2f && !GS->ShoutLine.IsEmpty() && !(Char && Char->GetConfirmCam() > 0.2f))
	{
		const float A = FMath::Clamp(SinceShout / 0.12f, 0.f, 1.f) * FMath::Clamp((3.2f - SinceShout) / 0.6f, 0.f, 1.f);
		const FString Tag = !GS->bWar ? TEXT("[PASHTO]  ") : (EZSWarSide(GS->WarSide) == EZSWarSide::US ? TEXT("[GERMAN]  ") : TEXT(""));
		float TW, TH, LW, LH;
		GetTextSize(Tag, TW, TH, Cond, 0.9f * Scale);
		GetTextSize(GS->ShoutLine, LW, LH, Body, 1.0f * Scale);
		const float SX = W * 0.5f - (TW + LW) * 0.5f, SY = H * 0.795f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * A), SX - 12.f * Scale, SY - 6.f * Scale, TW + LW + 24.f * Scale, FMath::Max(TH, LH) + 12.f * Scale);
		Text(Tag, SX, SY + 2.f * Scale, Cond, 0.9f * Scale, FLinearColor(0.93f, 0.36f, 0.3f, A * 0.9f));
		Text(GS->ShoutLine, SX + TW, SY, Body, 1.0f * Scale, FLinearColor(0.93f, 0.86f, 0.8f, A * 0.92f));
	}

	// ---- A code word passed: big, briefly ----
	const float SinceWord = Now - GS->CodeWordTime;
	if (SinceWord >= 0.f && SinceWord < 4.f && !GS->CodeWord.IsEmpty())
	{
		const float A = FMath::Clamp(SinceWord / 0.2f, 0.f, 1.f) * FMath::Clamp((4.f - SinceWord) / 1.f, 0.f, 1.f);
		FString Spaced;
		for (int32 i = 0; i < GS->CodeWord.Len(); ++i)
		{
			Spaced.AppendChar(GS->CodeWord[i]);
			if (i + 1 < GS->CodeWord.Len()) { Spaced.AppendChar(TEXT(' ')); }
		}
		// (On a dark band, fading out at the ends: over the low sun LEDGER sat on 90% white and could not be read.)
		{
			// (Smooth, from vertex colours: drawn as strips of stepped darkness it read as a striped grey box.)
			const float BandY = H * 0.2f - 18.f * Scale, BandH = 114.f * Scale, BandW = 760.f * Scale;
			const float L = W * 0.5f - BandW * 0.5f, R = W * 0.5f + BandW * 0.5f, In = BandW * 0.3f;
			const FLinearColor Dark(0.f, 0.f, 0.f, 0.66f * A), Clear(0.f, 0.f, 0.f, 0.f);   // (0.5 went mid-grey on a white sky)
			auto Quad = [&](float X0, float X1, const FLinearColor& C0, const FLinearColor& C1)
			{
				FCanvasUVTri T1, T2;
				T1.V0_Pos = FVector2D(X0, BandY); T1.V1_Pos = FVector2D(X1, BandY); T1.V2_Pos = FVector2D(X1, BandY + BandH);
				T1.V0_Color = C0; T1.V1_Color = C1; T1.V2_Color = C1;
				T2.V0_Pos = FVector2D(X0, BandY); T2.V1_Pos = FVector2D(X1, BandY + BandH); T2.V2_Pos = FVector2D(X0, BandY + BandH);
				T2.V0_Color = C0; T2.V1_Color = C1; T2.V2_Color = C0;
				FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
				Item.TriangleList = { T1, T2 };
				Item.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Item);
			};
			Quad(L, L + In, Clear, Dark);
			Quad(L + In, R - In, Dark, Dark);
			Quad(R - In, R, Dark, Clear);
		}
		DrawCentered(Spaced, H * 0.2f, Display, 2.2f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, A));
		DrawCentered(GS->CodeWordMeaning.ToUpper(), H * 0.2f + 74.f * Scale, Cond, 1.0f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A * 0.9f));
	}
}

void AZSHUD::DrawTankBars(const AZSGameState_Raid* GS, const FVector& CamAt, float Scale)
{
	// 1947 (round 4): a bar over every tank in range and in sight - its side's colour, what it is and its call sign, its
	// armour with the wear stages marked (two thirds: smoking, a third: burning), fading with distance and kept on the
	// screen; and a big bar at the top of the screen for the tank you aim at (else the nearest of theirs close by).
	const AZSGameMode_War* GM = GetWorld()->GetAuthGameMode<AZSGameMode_War>();
	APlayerController* PC = GetOwningPlayerController();
	if (!GM || !PC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Dt = GetWorld()->GetDeltaSeconds();
	const EZSWarSide Mine = EZSWarSide(GS->WarSide) == EZSWarSide::Reich ? EZSWarSide::Reich : EZSWarSide::US;
	const EZSWarSide Them = Mine == EZSWarSide::Reich ? EZSWarSide::US : EZSWarSide::Reich;
	UFont* Cond = ZSFonts::Condensed();
	UFont* Display = ZSFonts::Display();
	const bool bB47 = IsB47Hud();
	UTexture2D* const TankIcon = bB47 ? B47(TEXT("T_B47_Icon_Tank")) : nullptr;
	const float Critical = FMath::Clamp(CVarRaidTankCritical.GetValueOnGameThread(), 0.f, 1.f);
	const float Range = FMath::Max(20.f, CVarRaidTankBarRange.GetValueOnGameThread()) * 100.f;
	const FVector CamFwd = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	// Each bar's own fade (in and out, not popping as a house comes between); the focus bar's tank and fade.
	static TMap<TWeakObjectPtr<const AActor>, float> Shown;
	static TWeakObjectPtr<const AZSWarTank> Focus;
	static float FocusFade = 0.f;
	static double FocusSeen = -10.0;
	const AZSWarTank* LastStruck = nullptr;
	const AZSWarTank* Aimed = nullptr;
	const AZSWarTank* Struck = nullptr;
	double StruckAt = -1.0;
	float AimedD = 1.e9f;
	const float FocusRange = FMath::Max(10.f, CVarRaidTankFocusRange.GetValueOnGameThread()) * 100.f;
	const float FocusHold = FMath::Max(0.f, CVarRaidTankFocusHold.GetValueOnGameThread());
	// (Not over the sight picture: with the eye down the sights or in a scope the big bar is hidden.)
	const AZSPlayerCharacter* MeChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const UZSWeaponComponent* MyGun = MeChar ? MeChar->GetWeaponComponent() : nullptr;
	const bool bOnSights = MyGun && (MyGun->GetSightAlpha() > 0.2f || (MyGun->GetCurrentWeapon() && MyGun->GetCurrentWeapon()->IsScopedView()));

	// What a tank's state reads as, and its colour.
	auto StageText = [&](const AZSWarTank* T, float HP, FLinearColor& Col) -> FString
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 12.f);
		if (!T->IsAlive())
		{
			Col = FLinearColor(1.f, 0.42f, 0.16f, 1.f);
			return TEXT("DESTROYED");
		}
		if (HP < Critical)
		{
			Col = FMath::Lerp(FLinearColor(1.f, 0.3f, 0.1f, 1.f), FLinearColor(1.f, 0.85f, 0.35f, 1.f), Pulse);
			return TEXT("ABOUT TO BLOW");
		}
		if (T->GetWearStage() >= 2)
		{
			Col = FLinearColor(1.f, 0.55f, 0.2f, 1.f);
			return TEXT("BURNING");
		}
		if (T->GetWearStage() == 1)
		{
			Col = FLinearColor(0.82f, 0.8f, 0.74f, 1.f);
			return TEXT("SMOKING");
		}
		Col = FLinearColor(0.7f, 0.7f, 0.66f, 1.f);
		return FString();
	};
	// "TIGER 2", "SHERMAN  BULLDOG": what it is, then its call sign if that does not say it already.
	auto Title = [](const AZSWarTank* T)
	{
		const FString Kind = T->GetKindName(), Call = T->GetTankName().ToString().ToUpper();
		return Call.StartsWith(Kind) ? Call : FString::Printf(TEXT("%s  %s"), *Kind, *Call);
	};
	// A bar: dark plate, the armour just lost in white, what is left in its side's colour (red and flashing when nearly
	// done), notches where its wear stages begin.
	auto Bar = [&](float X, float Y, float BW, float BH, float K, float HP, float Ghost, const FLinearColor& SideCol, float Hurt, float A)
	{
		const bool bCrit = HP > 0.f && HP < Critical;
		const float Pulse = bCrit ? 0.5f + 0.5f * FMath::Sin(Now * 12.f) : 0.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f * A), X - 3.f * K, Y - 3.f * K, BW + 6.f * K, BH + 6.f * K);
		if (bB47)
		{
			const FLinearColor Edge(0.72f, 0.55f, 0.25f, 0.75f * A);
			DrawRect(Edge, X - 3.f * K, Y - 3.f * K, BW + 6.f * K, 1.f * K);
			DrawRect(Edge, X - 3.f * K, Y + BH + 2.f * K, BW + 6.f * K, 1.f * K);
			DrawRect(Edge, X - 3.f * K, Y - 3.f * K, 1.f * K, BH + 6.f * K);
			DrawRect(Edge, X + BW + 2.f * K, Y - 3.f * K, 1.f * K, BH + 6.f * K);
		}
		DrawRect(FLinearColor(SideCol.R * 0.22f, SideCol.G * 0.22f, SideCol.B * 0.22f, 0.85f * A), X, Y, BW, BH);
		DrawRect(FLinearColor(1.f, 0.96f, 0.88f, 0.75f * A), X, Y, BW * Ghost, BH);
		FLinearColor Fill = bCrit ? FMath::Lerp(FLinearColor(0.95f, 0.18f, 0.06f, 1.f), FLinearColor(1.f, 0.7f, 0.25f, 1.f), Pulse) : FLinearColor(SideCol.R, SideCol.G, SideCol.B, 1.f);
		Fill = FMath::Lerp(Fill, FLinearColor::White, Hurt * 0.55f);
		Fill.A = A;
		DrawRect(Fill, X, Y, BW * HP, BH);
		// (A sheen along its top: it reads as a bar from across the square.)
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.16f * A), X, Y, BW * HP, FMath::Max(1.f, BH * 0.3f));
		for (const float Q : { 1.f / 3.f, 2.f / 3.f })
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f * A), X + BW * Q - 1.f * K, Y - 1.f * K, 2.f * K, BH + 2.f * K);
		}
	};

	for (const AZSWarTank* T : GM->GetTanks())
	{
		if (!T)
		{
			continue;
		}
		const float HP = T->GetHealth01();
		float& Ghost = TankGhost.FindOrAdd(TWeakObjectPtr<const AActor>(T), HP);
		Ghost = Ghost > HP ? FMath::Max(HP, Ghost - Dt * 0.35f) : HP;   // (what a hit took drains away behind the bar)
		if (T->PlayerHitAt >= 0.0 && Now - T->PlayerHitAt < 0.7 && (!LastStruck || T->PlayerHitAt > LastStruck->PlayerHitAt))
		{
			LastStruck = T;
		}
		const double SinceDied = T->IsAlive() ? -1.0 : Now - T->GetDiedAt();
		const bool bJustDied = !T->IsAlive() && SinceDied < 3.0;
		float& Fade = Shown.FindOrAdd(TWeakObjectPtr<const AActor>(T), 0.f);
		if (!T->IsAlive() && !bJustDied)
		{
			Fade = 0.f;
			continue;
		}
		// The focus (theirs only, living): the one whose middle is nearest the line you aim along (within its own size)
		// and within zs.Raid.TankFocusRange; else the one you struck last, in the last zs.Raid.TankFocusHold seconds.
		const bool bTheirsT = T->Team == EZSRaidTeam::Hostile;
		const FVector Mid = T->GetCentre() + FVector(0.f, 0.f, 80.f);
		const FVector ToMid = Mid - CamAt;
		const float D = ToMid.Size();
		if (bTheirsT && T->IsAlive() && D < FocusRange && FVector::DotProduct(ToMid, CamFwd) > 0.f)
		{
			const float Off = FVector::CrossProduct(CamFwd, ToMid).Size();
			if (Off < 380.f + 0.015f * D && D < AimedD)
			{
				Aimed = T;
				AimedD = D;
			}
		}
		if (bTheirsT && T->IsAlive() && T->PlayerHitAt >= 0.0 && Now - T->PlayerHitAt < FocusHold && T->PlayerHitAt > StruckAt)
		{
			Struck = T;
			StruckAt = T->PlayerHitAt;
		}
		// The bar over it: in range, on (or just off) the screen, not behind a house. Ours only when hurt or within
		// 60 m (a friendly bar at full over every Sherman down the street was clutter).
		const FVector Top = T->GetCentre() + FVector(0.f, 0.f, 330.f);
		const float Dist = FVector::Dist(CamAt, Top);
		const bool bQuiet = !bTheirsT && T->IsAlive() && HP >= 0.999f && Dist > 6000.f;
		FVector2D S = FVector2D::ZeroVector;
		const bool bProjected = Dist < Range * 1.05f && FVector::DotProduct(Top - CamAt, CamFwd) > 0.f && PC->ProjectWorldLocationToScreen(Top, S, false)
			&& S.X > -0.2f * W && S.X < 1.2f * W && S.Y > -0.2f * H && S.Y < 1.2f * H;
		bool bInSight = bProjected && !bQuiet;
		if (bInSight)
		{
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSHudTankBar), false, GetOwningPawn());
			Q.AddIgnoredActor(T);
			bInSight = !(GetWorld()->LineTraceSingleByChannel(Hit, CamAt, T->GetCentre() + FVector(0.f, 0.f, 140.f), ECC_Visibility, Q) && !Cast<APawn>(Hit.GetActor()));
		}
		// (Full to two thirds of the range, gone at its end; a killed one's bar says so for a moment, then goes.)
		const float WantFade = bInSight ? FMath::Clamp((Range - Dist) / (Range * 0.33f), 0.f, 1.f) * (bJustDied ? FMath::Clamp(float(3.0 - SinceDied) / 0.8f, 0.f, 1.f) : 1.f) : 0.f;
		Fade = FMath::FInterpConstantTo(Fade, WantFade, Dt, WantFade > Fade ? 5.f : 3.f);
		if (!bProjected || Fade <= 0.01f)
		{
			continue;
		}
		const float A = Fade;
		const float K = Scale * FMath::Lerp(1.f, 0.7f, FMath::Clamp((Dist - 2000.f) / 10000.f, 0.f, 1.f));
		const float BW = 170.f * K, BH = 9.f * K;
		// Kept on the screen, its name and all.
		float X = FMath::Clamp(S.X - BW * 0.5f, 10.f * Scale, W - BW - 10.f * Scale);
		float Y = FMath::Clamp(S.Y, 34.f * K, H - BH - 12.f * Scale);
		// (Pushed off the top at the middle: not over the compass, nor over the big bar while it shows - a Sherman beside
		// you, its bar above the screen, sat on top of the Tiger's.)
		if (X + BW > (W - 640.f * Scale) * 0.5f && X < (W + 640.f * Scale) * 0.5f)
		{
			Y = FMath::Max(Y, (FocusFade > 0.05f ? 266.f : 176.f) * Scale + 28.f * K);
		}
		// (Not in the holographic sight's glass over the reticle: above its hood instead, still readable.)
		if (GFrameCounter - SightHoloFrame <= 2 && SightHoloRect.bIsValid
			&& SightHoloRect.Intersect(FBox2D(FVector2D(X, Y - 24.f * K), FVector2D(X + BW, Y + BH + 18.f * K))))
		{
			Y = SightHoloRect.Min.Y - BH - 8.f * K;
		}
		const bool bTheirs = T->Team == EZSRaidTeam::Hostile;
		const FLinearColor SideCol = ZSWar::SideColor(bTheirs ? Them : Mine);
		const float Hurt = T->HurtAt >= 0.0 ? FMath::Clamp(1.f - float(Now - T->HurtAt) / 0.3f, 0.f, 1.f) : 0.f;
		// Its name over the bar (in its side's colour, lightened); its state at the bar's right end.
		const FString Name = Title(T);
		const FLinearColor NameCol = FMath::Lerp(FLinearColor(0.93f, 0.9f, 0.82f, 1.f), FLinearColor(SideCol.R, SideCol.G, SideCol.B, 1.f), 0.35f);
		DrawText(Name, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + 2.f, Y - 28.f * K + 2.f, Cond, 1.1f * K);
		DrawText(Name, FLinearColor(NameCol.R, NameCol.G, NameCol.B, 0.95f * A), X, Y - 28.f * K, Cond, 1.1f * K);
		FLinearColor StateCol;
		const FString State = StageText(T, HP, StateCol);
		if (!State.IsEmpty())
		{
			float SW, SH;
			GetTextSize(State, SW, SH, Cond, 0.95f * K);
			DrawText(State, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + BW - SW + 2.f, Y - 26.f * K + 2.f, Cond, 0.95f * K);
			DrawText(State, FLinearColor(StateCol.R, StateCol.G, StateCol.B, A), X + BW - SW, Y - 26.f * K, Cond, 0.95f * K);
		}
		Bar(X, Y, BW, BH, K, HP, Ghost, SideCol, Hurt, A);
		if (TankIcon)
		{
			const float IW = 24.f * K;
			DrawTexture(TankIcon, X - IW - 7.f * K, Y + BH * 0.5f - IW * 0.5f, IW, IW, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.95f * A), BLEND_Translucent);
		}
	}

	// ---- The big bar at the top: theirs you aim at within 120 m, else theirs you struck in the last 6 s (held a moment
	// after you look away); never ours, and not while your eye is down the sights or in a scope ----
	if (CVarRaidTankFocusBar.GetValueOnGameThread() != 0)
	{
		const AZSWarTank* Want = Aimed ? Aimed : Struck;
		if (Want)
		{
			if (Focus.Get() != Want && FocusFade > 0.05f && Now - FocusSeen < 0.15)
			{
				// (Another one: the old bar out first, quickly, then the new one in.)
				FocusFade = FMath::Max(0.f, FocusFade - Dt * 8.f);
			}
			else
			{
				Focus = Want;
				FocusSeen = Now;
			}
		}
		const AZSWarTank* F = Focus.Get();
		const bool bHeld = F && !bOnSights && (Now - FocusSeen < 1.5) && (F->IsAlive() || Now - F->GetDiedAt() < 3.0);
		FocusFade = FMath::FInterpConstantTo(FocusFade, bHeld ? 1.f : 0.f, Dt, bHeld ? 6.f : (bOnSights ? 10.f : 2.5f));
		if (F && FocusFade > 0.01f)
		{
			const float A = FocusFade;
			const float K = Scale;
			const float BW = 600.f * K, BH = 15.f * K;
			const float X = (W - BW) * 0.5f;
			const float Y = 204.f * K;   // (under the compass and its heading)
			const float HP = F->GetHealth01();
			const float* GhostP = TankGhost.Find(TWeakObjectPtr<const AActor>(F));
			const float Ghost = GhostP ? *GhostP : HP;
			const bool bTheirs = F->Team == EZSRaidTeam::Hostile;
			const FLinearColor SideCol = ZSWar::SideColor(bTheirs ? Them : Mine);
			const float Hurt = F->HurtAt >= 0.0 ? FMath::Clamp(1.f - float(Now - F->HurtAt) / 0.3f, 0.f, 1.f) : 0.f;
			// The plate behind it all.
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.42f * A), X - 16.f * K, Y - 52.f * K, BW + 32.f * K, BH + 86.f * K);
			DrawRect(FLinearColor(SideCol.R, SideCol.G, SideCol.B, 0.8f * A), X - 16.f * K, Y - 52.f * K, 3.f * K, BH + 86.f * K);
			// Its name, big; its side under the bar; its armour as a number at the right; its state.
			const FString Name = Title(F);
			DrawText(Name, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + 2.f, Y - 47.f * K + 2.f, Display, 1.05f * K);
			DrawText(Name, FLinearColor(0.95f, 0.92f, 0.84f, A), X, Y - 47.f * K, Display, 1.05f * K);
			const FString Pct = F->IsAlive() ? FString::Printf(TEXT("%d%%"), FMath::CeilToInt(HP * 100.f)) : TEXT("0%");
			float PW, PH;
			GetTextSize(Pct, PW, PH, Display, 1.05f * K);
			DrawText(Pct, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + BW - PW + 2.f, Y - 47.f * K + 2.f, Display, 1.05f * K);
			DrawText(Pct, FLinearColor(SideCol.R, SideCol.G, SideCol.B, A), X + BW - PW, Y - 47.f * K, Display, 1.05f * K);
			Bar(X, Y, BW, BH, K, HP, Ghost, SideCol, Hurt, A);
			FLinearColor StateCol;
			FString State = StageText(F, HP, StateCol);
			const FString Whose = bTheirs ? TEXT("ENEMY ARMOUR") : TEXT("FRIENDLY ARMOUR");
			const FString Under = State.IsEmpty() ? Whose : FString::Printf(TEXT("%s   -   %s"), *Whose, *State);
			DrawText(Under, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + 2.f, Y + BH + 8.f * K + 2.f, Cond, 1.05f * K);
			DrawText(Under, FLinearColor(State.IsEmpty() ? 0.8f : StateCol.R, State.IsEmpty() ? 0.79f : StateCol.G, State.IsEmpty() ? 0.74f : StateCol.B, 0.95f * A),
				X, Y + BH + 8.f * K, Cond, 1.05f * K);
			if (bTheirs && F->IsAlive())
			{
				const FString Tip = TEXT("WEAK SPOT: ENGINE DECK");
				float TW, TH;
				GetTextSize(Tip, TW, TH, Cond, 1.05f * K);
				DrawText(Tip, FLinearColor(0.f, 0.f, 0.f, 0.6f * A), X + BW - TW + 2.f, Y + BH + 8.f * K + 2.f, Cond, 1.05f * K);
				DrawText(Tip, FLinearColor(0.85f, 0.72f, 0.45f, 0.8f * A), X + BW - TW, Y + BH + 8.f * K, Cond, 1.05f * K);
			}
		}
	}

	// Your round on its armour: did it glance off, or find the engine deck behind the turret?
	if (LastStruck)
	{
		const float Age = float(Now - LastStruck->PlayerHitAt);
		const float A = FMath::Clamp(1.f - (Age - 0.35f) / 0.35f, 0.f, 1.f);
		const FVector2D At = GetAimScreenPoint();
		if (LastStruck->bPlayerHitWeak)
		{
			DrawPunchText(TEXT("ENGINE DECK"), At.X, At.Y + 44.f * Scale, Cond, 1.0f * Scale, FLinearColor(1.f, 0.7f, 0.25f, A));
		}
		else
		{
			DrawPunchText(TEXT("GLANCING  -  HIT THE ENGINE DECK"), At.X, At.Y + 44.f * Scale, Cond, 0.85f * Scale, FLinearColor(0.8f, 0.8f, 0.78f, 0.85f * A));
		}
	}
	// (Forget the tanks that are gone.)
	for (auto It = TankGhost.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Shown.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}
