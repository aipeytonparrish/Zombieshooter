// The SEAL mission's own part of the HUD: what the team is doing, what was said on the radio, and how it ended.

#include "UI/ZSHUD.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Combat/ZSHealthComponent.h"
#include "Engine/Canvas.h"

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
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float Now = GetWorld()->GetTimeSeconds();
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

	// ---- The end: one plain screen ----
	if (GS->Phase == EZSRaidPhase::Success || GS->Phase == EZSRaidPhase::Failed)
	{
		const bool bWon = GS->Phase == EZSRaidPhase::Success;
		const float A = FMath::Clamp((Now - GS->EndTime - 0.6f) / 1.2f, 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.78f * A), 0.f, 0.f, W, H);
		if (A <= 0.f)
		{
			return;
		}
		const FLinearColor Head = bWon ? Amber : FLinearColor(FColor(196, 62, 48));
		DrawRect(FLinearColor(Head.R, Head.G, Head.B, A), W * 0.5f - 220.f * Scale, H * 0.29f, 440.f * Scale, 3.f * Scale);
		DrawCentered(TEXT("O P E R A T I O N   E M B E R   T I D E"), H * 0.235f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
		DrawCentered(bWon ? TEXT("MISSION COMPLETE") : TEXT("MISSION FAILED"), H * 0.31f, Display, 3.0f * Scale, FLinearColor(Head.R, Head.G, Head.B, A));
		DrawCentered(GS->EndReason.ToString(), H * 0.43f, Body, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
		const int32 Secs = FMath::RoundToInt32(GS->MissionTime);
		const FString Lines[] = {
			FString::Printf(TEXT("TIME ON THE GROUND     %d:%02d"), Secs / 60, Secs % 60),
			FString::Printf(TEXT("THE BROKER     %s"), GS->bConfirmed ? TEXT("CONFIRMED DOWN") : (GS->bBrokerDown ? TEXT("DOWN, NOT CONFIRMED") : TEXT("ALIVE"))),
			FString::Printf(TEXT("GUARDS DOWN     %d OF %d"), GS->GuardsDown, GS->GuardsTotal),
			FString::Printf(TEXT("KESTREL STILL UP     %d OF %d"), GS->SquadUp + (bWon ? 1 : 0), GS->SquadTotal + 1) };
		float Y = H * 0.52f;
		for (const FString& L : Lines)
		{
			DrawCentered(L, Y, Cond, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
			Y += 40.f * Scale;
		}
		if (Now - GS->EndTime > 2.5f)
		{
			DrawCentered(TEXT("ENTER / A   back to the bunker          R / Y   go again"), H * 0.8f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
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

	// ---- The objective: a line top left, and a marker in the world ----
	const float X0 = 48.f * Scale;
	float Y = 44.f * Scale;
	DrawRect(Amber, X0, Y + 4.f * Scale, 3.f * Scale, 46.f * Scale);
	Text(TEXT("O B J E C T I V E"), X0 + 14.f * Scale, Y, Cond, 0.8f * Scale, Dim);
	Text(GS->Objective.ToString().ToUpper(), X0 + 14.f * Scale, Y + 20.f * Scale, Cond, 1.3f * Scale, Bone);
	if (GS->bObjectivePoint)
	{
		DrawWorldMarker(GS->ObjectivePoint, GS->ObjectiveLabel.ToString(), Amber, Scale, true);
	}

	// ---- The squad's standing order (a line under the objective; a marker where they were sent) ----
	if (GS->SquadTotal > 0 && GS->SquadUp > 0)
	{
		const TCHAR* OrderName = GS->SquadOrder == EZSRaidOrder::Follow ? TEXT("ON YOU") : (GS->SquadOrder == EZSRaidOrder::Hold ? TEXT("HOLDING")
			: (GS->SquadOrder == EZSRaidOrder::MoveUp ? TEXT("MOVING UP") : TEXT("BREACHING")));
		const bool bFresh = Now - GS->OrderTime < 2.5f;
		Text(FString::Printf(TEXT("KESTREL   %s"), OrderName), X0 + 14.f * Scale, Y + 58.f * Scale, Cond, 0.95f * Scale, bFresh ? Amber : Dim);
		Text(TEXT("1 FOLLOW   2 HOLD   3 MOVE UP   4 BREACH"), X0 + 14.f * Scale, Y + 78.f * Scale, Cond, 0.7f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.55f));
		if (GS->SquadOrder == EZSRaidOrder::MoveUp || GS->SquadOrder == EZSRaidOrder::Breach)
		{
			DrawWorldMarker(GS->OrderPoint + FVector(0.f, 0.f, 60.f), GS->SquadOrder == EZSRaidOrder::Breach ? TEXT("BREACH") : TEXT("MOVE"), Bone, Scale * 0.8f, false);
		}
	}

	// ---- Standing over the Broker ----
	if (GS->Phase == EZSRaidPhase::Confirm && GS->ConfirmProgress > 0.f)
	{
		const float BW = 320.f * Scale, BH = 8.f * Scale, BX = W * 0.5f - BW * 0.5f, BY = H * 0.62f;
		DrawCentered(TEXT("CONFIRMING TARGET"), BY - 30.f * Scale, Cond, 1.1f * Scale, Bone);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY, BW, BH);
		DrawRect(Amber, BX, BY, BW * GS->ConfirmProgress, BH);
	}

	// ---- The radio: the last line, for a few seconds ----
	const float SinceRadio = Now - GS->RadioTime;
	if (SinceRadio >= 0.f && SinceRadio < 7.f && !GS->RadioLine.IsEmpty())
	{
		const float A = FMath::Clamp(SinceRadio / 0.25f, 0.f, 1.f) * FMath::Clamp((7.f - SinceRadio) / 0.8f, 0.f, 1.f);
		const FString Who = GS->RadioWho + TEXT(":  ");
		float WW, WH, LW, LH;
		GetTextSize(Who, WW, WH, Cond, 1.1f * Scale);
		GetTextSize(GS->RadioLine, LW, LH, Body, 1.1f * Scale);
		const float RX = W * 0.5f - (WW + LW) * 0.5f, RY = H * 0.115f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.42f * A), RX - 16.f * Scale, RY - 8.f * Scale, WW + LW + 32.f * Scale, FMath::Max(WH, LH) + 16.f * Scale);
		Text(Who, RX, RY, Cond, 1.1f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, A));
		Text(GS->RadioLine, RX + WW, RY, Body, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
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
		DrawCentered(Spaced, H * 0.2f, Display, 2.2f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, A));
		DrawCentered(GS->CodeWordMeaning.ToUpper(), H * 0.2f + 74.f * Scale, Cond, 1.0f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A * 0.9f));
	}
}
