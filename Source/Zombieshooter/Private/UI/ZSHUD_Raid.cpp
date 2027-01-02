// The SEAL mission's own part of the HUD: what the team is doing, what was said on the radio, and how it ended.

#include "UI/ZSHUD.h"
#include "Input/ZSInputSet.h"
#include "Core/ZSGameUserSettings.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMap.h"
#include "Kismet/GameplayStatics.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidLayout.h"
#include "War/ZSWar.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCivilian.h"
#include "Seal/ZSStreetLife.h"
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
#include "GlobalRenderResources.h"   // (GWhiteTexture: the insertion title's shade, round 6)
#include "EngineUtils.h"
#include "War/ZSWarTank.h"
#include "War/ZSGameMode_War.h"
#include "War/ZSWarMarket.h"
#include "Seal/ZSGameMode_Seal.h"
#include "Seal/ZSSealMenus.h"
#include "Profile/ZSProfileSubsystem.h"

static TAutoConsoleVariable<float> CVarHudTitleShade(TEXT("zs.Hud.TitleShade"), 1.f,
	TEXT("Round 6: how dark the shade under the drop's title (the place, the clock) is, 0-1; 0 = none (round 5: white on a bright sky)."));
static TAutoConsoleVariable<int32> CVarHudLootNoteB47(TEXT("zs.Hud.LootNoteB47"), 1,
	TEXT("1947 (round 6): 1 = the pick-up notes (\"+ FIELD RADIO  $290\") on the Bionic 47 riveted plate with their rarity down the side, sliding in; 0 = the round-5 dark strip."));
static TAutoConsoleVariable<int32> CVarHudBossBarB47(TEXT("zs.Hud.BossBarB47"), 1,
	TEXT("1947 (round 6): 1 = the Dread Commander's and the President's bars in the Bionic 47 riveted track; 0 = the round-5 flat bars."));
static TAutoConsoleVariable<int32> CVarHudKillFeed(TEXT("zs.Hud.KillFeed"), 1,
	TEXT("1947 (round 6): 1 = a kill feed under the war panel, top right - YOU or the side's colour, then the fallen man's rank (GRENADIER, IRON GUARD); one of ours down or killed in red; 5 lines, each for zs.Hud.KillFeedHold seconds; 0 = none."));
static TAutoConsoleVariable<float> CVarHudKillFeedHold(TEXT("zs.Hud.KillFeedHold"), 5.f,
	TEXT("1947 (round 6): seconds a line of the kill feed stays (it fades over the last half second)."));
static TAutoConsoleVariable<int32> CVarHudObjCardB47(TEXT("zs.Hud.ObjCardB47"), 1,
	TEXT("1947 (round 6): 1 = the NEW OBJECTIVE card on the Bionic 47 riveted plate (reads over fire and sky); 0 = the grey glass card."));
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
static TAutoConsoleVariable<int32> CVarHudDebriefB47(TEXT("zs.Hud.DebriefB47"), 1,
	TEXT("1947 (round 6): the debrief on the Bionic 47 plates - loot, pay and experience as lit plates that count up, the mission and the squad on riveted panels, HQ's word on a band, the way on as buttons. 0 = the round-5 text on black."));

/** A spoken line as one row or two: broken at the space nearest the middle, the speaker's name counted in. */
static TArray<FString> ZSWordRows(const FString& Line, int32 NameChars, bool bTwo)
{
	int32 Cut = -1;
	const int32 Mid = FMath::Max(1, (Line.Len() - NameChars) / 2);
	if (bTwo) { for (int32 i = 1; i < Line.Len() - 1; ++i) { if (Line[i] == TEXT(' ') && (Cut < 0 || FMath::Abs(i - Mid) < FMath::Abs(Cut - Mid))) { Cut = i; } } }
	return Cut > 0 ? TArray<FString>{ Line.Left(Cut), Line.Mid(Cut + 1) } : TArray<FString>{ Line };
}

void AZSHUD::DrawRadioLine(const AZSGameState_Raid* GS, float Scale, float YShare)
{
	const float Now = GetWorld()->GetTimeSeconds(), W = Canvas->ClipX, H = Canvas->ClipY;
	const FLinearColor Amber(FColor(232, 176, 82)), Bone(FColor(226, 221, 208));
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	const bool bHolo = IsWarHud(), bSealHud = !GS->bWar && AZSRaidTerrain::IsSealTheatre();
	auto Text = [&](const FString& S, float X, float Y, UFont* Font, float Size, const FLinearColor& Colour)
	{
		DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.8f * Colour.A), X + 2.f, Y + 2.f, Font, Size);
		DrawText(S, Colour, X, Y, Font, Size);
	};
	// ---- The radio: subtitles, bottom middle, the speaker's name coloured by side (the team green, command blue,
	//      the enemy red, anyone else amber) ----
	const float SinceRadio = Now - GS->RadioTime, ForRadio = FMath::Max(7.f, GS->RadioFor + 1.2f);
	if (SinceRadio >= 0.f && SinceRadio < ForRadio && !GS->RadioLine.IsEmpty())
	{
		const float A = FMath::Clamp(SinceRadio / 0.2f, 0.f, 1.f) * FMath::Clamp((ForRadio - SinceRadio) / 0.8f, 0.f, 1.f);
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
		// (1.1 was thirteen dots high on a 900 line screen: the orders are in these words, and nobody could read them in a fight.)
		const float Sub = (bSealHud ? 1.34f : 1.1f) * FMath::Clamp(UZSGameUserSettings::Get()->SubtitleSize, 1.f, 1.5f);
		GetTextSize(Who, WW, WH, Cond, Sub * Scale);
		GetTextSize(GS->RadioLine, LW, LH, Body, Sub * Scale);
		// (Too long for the screen: two rows, and only then smaller. Never off the edges.)
		const TArray<FString> Rows = ZSWordRows(GS->RadioLine, Who.Len(), WW + LW > W * 0.8f);
		float W0 = LW, W1 = 0.f, RowH = LH;
		if (Rows.Num() > 1) { GetTextSize(Rows[0], W0, RowH, Body, Sub * Scale); GetTextSize(Rows[1], W1, RowH, Body, Sub * Scale); LH = RowH * 2.f; }
		LW = FMath::Max(W0, W1 - WW);
		const float Fit = FMath::Min(1.f, W * 0.8f / FMath::Max(WW + LW, 1.f));
		const float RX = W * 0.5f - (WW + LW) * Fit * 0.5f, RY = H * YShare - (Rows.Num() > 1 ? RowH * Fit : 0.f);
		WordsPlate = FBox2D(FVector2D(RX - 8.f * Scale, RY - 2.f * Scale), FVector2D(RX + (WW + LW) * Fit + 8.f * Scale, RY + FMath::Max(WH, LH) * Fit + 4.f * Scale));
		WordsFrame = GFrameCounter;
		if (bHolo)
		{
			DrawHolo(RX - 16.f * Scale, RY - 8.f * Scale, (WW + LW) * Fit + 32.f * Scale, FMath::Max(WH, LH) * Fit + 16.f * Scale, WhoColour, A, Scale);
		}
		else
		{
			if (bSealHud)
			{
				const float SW2 = (WW + LW) * Fit * 0.5f + 90.f * Scale, SH2 = FMath::Max(WH, LH) * Fit + 14.f * Scale;
				DrawSealShade(W * 0.5f, RY - 7.f * Scale, SW2, SH2, 0.72f * A, 1);
				DrawSealShade(W * 0.5f - SW2, RY - 7.f * Scale, SW2, SH2, 0.72f * A, -1);
			}
			else { DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * A), RX - 16.f * Scale, RY - 8.f * Scale, (WW + LW) * Fit + 32.f * Scale, FMath::Max(WH, LH) * Fit + 16.f * Scale); }
		}
		const float X0 = W * 0.5f - (WW + W0) * Fit * 0.5f;
		Text(Who, X0, RY, Cond, Sub * Scale * Fit, FLinearColor(WhoColour.R, WhoColour.G, WhoColour.B, A));
		Text(Rows[0], X0 + WW * Fit, RY, Body, Sub * Scale * Fit, FLinearColor(Bone.R, Bone.G, Bone.B, A));
		if (Rows.Num() > 1) { Text(Rows[1], W * 0.5f - W1 * Fit * 0.5f, RY + RowH * Fit, Body, Sub * Scale * Fit, FLinearColor(Bone.R, Bone.G, Bone.B, A)); }
	}
}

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
	if (GS->Phase != EZSRaidPhase::Insertion && GS->InsertionOutTime > 0.f && AZSSealMap::GetPlaceNow() == 3 && Now - GS->InsertionOutTime < 0.7f)
	{
		return;   // (round 11: still black after the swim, the goggles coming down; the squad is counted a moment later)
	}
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
		// (Round 6: a shade under the title from the left, fading out to the right - over the drop's bright sky and the
		// flak bursts the place and the clock were white on white. zs.Hud.TitleShade.)
		float WordA = 0.f;   // (the outro's code word, where the title stood)
		if (bOutro && !GS->CodeWord.IsEmpty())
		{
			const float SW0 = Now - GS->CodeWordTime;
			WordA = SW0 >= 0.f && SW0 < 5.f ? FMath::Clamp(SW0 / 0.3f, 0.f, 1.f) * FMath::Clamp(5.f - SW0, 0.f, 1.f) : 0.f;
		}
		const float ShadeA = FMath::Clamp(bOutro ? WordA : TitleA, 0.f, 1.f) * FMath::Clamp(CVarHudTitleShade.GetValueOnGameThread(), 0.f, 1.f);
		if (ShadeA > 0.f)
		{
			// (Triangles with a shade at each corner, so the fade is smooth both ways - flat columns showed their steps over
			// the bright flak: 12 columns across, the alpha falling off as (1 - x)^2, and soft top and bottom edges.)
			constexpr int32 Cols = 12;
			const float SY = H * 0.70f - 26.f * Scale, SH = 150.f * Scale, SW = W * 0.55f, EH = SH * 0.24f;
			const float RowYs[4] = { SY, SY + EH, SY + SH - EH, SY + SH };
			const float RowMul[4] = { 0.f, 1.f, 1.f, 0.f };
			TArray<FCanvasUVTri> ShadeTris;
			ShadeTris.Reserve(Cols * 3 * 2);
			auto ShadeAt = [ShadeA](float Tc, float Mul) { return FLinearColor(0.f, 0.f, 0.f, 0.66f * ShadeA * (1.f - Tc) * (1.f - Tc) * Mul); };
			for (int32 c = 0; c < Cols; ++c)
			{
				const float CX0 = SW * c / Cols, CX1 = SW * (c + 1) / Cols;
				for (int32 r = 0; r < 3; ++r)
				{
					const FVector2D P00(CX0, RowYs[r]), P10(CX1, RowYs[r]), P11(CX1, RowYs[r + 1]), P01(CX0, RowYs[r + 1]);
					const float Tc0 = static_cast<float>(c) / Cols, Tc1 = static_cast<float>(c + 1) / Cols;
					const FLinearColor C00 = ShadeAt(Tc0, RowMul[r]), C10 = ShadeAt(Tc1, RowMul[r]), C11 = ShadeAt(Tc1, RowMul[r + 1]), C01 = ShadeAt(Tc0, RowMul[r + 1]);
					FCanvasUVTri& T1 = ShadeTris.AddDefaulted_GetRef();
					T1.V0_Pos = P00; T1.V1_Pos = P10; T1.V2_Pos = P11; T1.V0_Color = C00; T1.V1_Color = C10; T1.V2_Color = C11;
					FCanvasUVTri& T2 = ShadeTris.AddDefaulted_GetRef();
					T2.V0_Pos = P00; T2.V1_Pos = P11; T2.V2_Pos = P01; T2.V0_Color = C00; T2.V1_Color = C11; T2.V2_Color = C01;
				}
			}
			FCanvasTriangleItem ShadeItem(ShadeTris, GWhiteTexture);
			ShadeItem.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(ShadeItem);
		}
		if (TitleA > 0.f)
		{
			DrawText(GS->InsertionPlace, FLinearColor(Bone.R, Bone.G, Bone.B, TitleA), W * 0.07f, H * 0.70f, Display, 1.7f * Scale);
			DrawText(GS->InsertionClock + TEXT("     ") + GS->OperationName, FLinearColor(Amber.R, Amber.G, Amber.B, TitleA), W * 0.07f, H * 0.70f + 58.f * Scale, Cond, 1.1f * Scale);
		}
		const float SinceLine = Now - GS->RadioTime, ForLine = FMath::Max(4.6f, GS->RadioFor + 0.8f);
		if (SinceLine >= 0.f && SinceLine < ForLine && !GS->RadioLine.IsEmpty() && Out <= 0.f && GS->RadioTime >= (bOutro ? GS->OutroTime : GS->InsertionTime))
		{
			const float A = FMath::Clamp(SinceLine / 0.25f, 0.f, 1.f) * FMath::Clamp((ForLine - SinceLine) / 0.6f, 0.f, 1.f);
			const FString Who = GS->RadioWho + TEXT(":  ");
			float WW, WH, LW, LH;
			const float Sub = 1.15f * Scale * FMath::Clamp(UZSGameUserSettings::Get()->SubtitleSize, 1.f, 1.5f);
			GetTextSize(Who, WW, WH, Cond, Sub);
			GetTextSize(GS->RadioLine, LW, LH, Body, Sub);
			const TArray<FString> Rows = ZSWordRows(GS->RadioLine, Who.Len(), WW + LW > W * 0.86f);
			float W1 = 0.f;
			if (Rows.Num() > 1) { GetTextSize(Rows[0], LW, LH, Body, Sub); GetTextSize(Rows[1], W1, LH, Body, Sub); }
			const float RX = W * 0.5f - (WW + LW) * 0.5f, RY = H - Bar * 0.5f - FMath::Max(WH, LH) * 0.5f * Rows.Num();
			DrawText(Who, FLinearColor(Amber.R, Amber.G, Amber.B, A), RX, RY, Cond, Sub);
			DrawText(Rows[0], FLinearColor(Bone.R, Bone.G, Bone.B, A), RX + WW, RY, Body, Sub);
			if (Rows.Num() > 1) { DrawText(Rows[1], FLinearColor(Bone.R, Bone.G, Bone.B, A), W * 0.5f - W1 * 0.5f, RY + LH, Body, Sub); }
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
			if (!GS->RideAsk.IsEmpty())
			{
				// His one decision on the way in: what it is, and what each hand says.
				const UCommonInputSubsystem* In = PlayerOwner ? UCommonInputSubsystem::Get(PlayerOwner->GetLocalPlayer()) : nullptr;
				const bool bPadNow = In && In->GetCurrentInputType() == ECommonInputType::Gamepad;
				const float A = FMath::Clamp((Now - GS->RideAskTime) / 0.3f, 0.f, 1.f) * (GS->RideAnswer != 0 ? FMath::Clamp((1.6f - (Now - GS->RideAskTime)) / 0.4f, 0.f, 1.f) : 1.f);
				const float PW = 940.f * Scale, PH = 138.f * Scale, PX = W * 0.5f - PW * 0.5f, PY = H - Bar - PH - 26.f * Scale;
				DrawRect(FLinearColor(0.008f, 0.012f, 0.014f, 0.62f * A), PX, PY, PW, PH);
				DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, A), PX, PY, PW, 2.f * Scale);
				float TW, TH;
				GetTextSize(GS->RideAsk, TW, TH, Cond, 1.6f * Scale);
				DrawText(GS->RideAsk, FLinearColor(Bone.R, Bone.G, Bone.B, A), W * 0.5f - TW * 0.5f, PY + 14.f * Scale, Cond, 1.6f * Scale);
				const FString Say[] = { FString(bPadNow ? TEXT("LT") : TEXT("RIGHT MOUSE")) + TEXT("   HOLD FIRE   +$1,500"), FString(bPadNow ? TEXT("RT") : TEXT("LEFT MOUSE")) + TEXT("   DOOR GUN, FIRE") };
				for (int32 i = 0; i < 2; ++i)
				{
					const bool bSaid = GS->RideAnswer == (i == 0 ? 2 : 1);
					const float BW = PW * 0.5f - 24.f * Scale, BX = PX + 16.f * Scale + i * (BW + 16.f * Scale), BY = PY + 68.f * Scale, BH = 54.f * Scale;
					DrawRect(bSaid ? FLinearColor(Amber.R, Amber.G, Amber.B, 0.92f * A) : FLinearColor(Bone.R, Bone.G, Bone.B, 0.10f * A), BX, BY, BW, BH);
					GetTextSize(Say[i], TW, TH, Cond, 1.4f * Scale);
					DrawText(Say[i], bSaid ? FLinearColor(0.01f, 0.01f, 0.01f, A) : FLinearColor(Bone.R, Bone.G, Bone.B, (GS->RideAnswer != 0 ? 0.35f : 0.95f) * A), BX + (BW - TW) * 0.5f, BY + (BH - TH) * 0.5f, Cond, 1.4f * Scale);
				}
			}
			const AZSGameMode_Raid* Ride = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
			const bool bHold = Ride && Ride->HoldsToSkip();
			const bool bPadHint = PadInHand(PlayerOwner);
			const TCHAR* Hint = bHold ? (bPadHint ? TEXT("HOLD A TO SKIP") : TEXT("HOLD ENTER TO SKIP")) : (bPadHint ? TEXT("A   skip") : TEXT("ENTER   skip"));
			const float HX = W * 0.93f;
			float SW, SH;
			GetTextSize(Hint, SW, SH, Cond, 1.12f * Scale);
			DrawText(Hint, FLinearColor(Bone.R, Bone.G, Bone.B, GS->SkipHold > 0.f ? 0.95f : 0.55f), HX - SW, Bar * 0.5f - SH * 0.5f, Cond, 1.12f * Scale);
			if (GS->SkipHold > 0.f)
			{
				DrawRect(FLinearColor(Bone.R, Bone.G, Bone.B, 0.2f), HX - SW, Bar * 0.5f + SH * 0.62f, SW, 3.f * Scale);
				DrawRect(Amber, HX - SW, Bar * 0.5f + SH * 0.62f, SW * GS->SkipHold, 3.f * Scale);
			}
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
					: FString(TEXT("Dropping in beside the squad.  You are the last.")), H * 0.46f + 40.f * Scale, Body, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.75f));
			}
			else
			{
				DrawCentered(TEXT("C H E C K P O I N T"), H * 0.46f, Cond, 1.25f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, CA));
				DrawCentered(FString(TEXT("Back in it, One.")), H * 0.46f + 40.f * Scale, Body, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.75f));
			}
		}
		return;
	}
	// A checkpoint taken: a word under the squad's panel for a couple of seconds.
	// (Not in the SEAL raids: one life, and nothing to come back to. Round 10.)
	if (GS->CheckpointTime > 0.f && Now - GS->CheckpointTime < 2.6f && !AZSRaidTerrain::IsSealTheatre() && GS->Phase != EZSRaidPhase::Success && GS->Phase != EZSRaidPhase::Failed)
	{
		const float K = Now - GS->CheckpointTime;
		const float CA = FMath::Clamp(K / 0.25f, 0.f, 1.f) * FMath::Clamp((2.6f - K) / 0.6f, 0.f, 1.f);
		DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f * CA), W * 0.033f, H * 0.247f, 7.f * Scale, 7.f * Scale);
		DrawText(TEXT("CHECKPOINT REACHED"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.85f * CA), W * 0.033f + 14.f * Scale, H * 0.247f - 5.f * Scale, Cond, 1.02f * Scale);
	}

	// ---- The end: one plain screen ----
	if (GS->Phase == EZSRaidPhase::Success || GS->Phase == EZSRaidPhase::Failed)
	{
		const bool bWon = GS->Phase == EZSRaidPhase::Success;
		const float A = FMath::Clamp((Now - GS->EndTime - 0.6f) / 1.2f, 0.f, 1.f);
		const bool bSealEnd = AZSRaidTerrain::IsSealTheatre();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, (bSealEnd ? 0.5f : 0.78f) * A), 0.f, 0.f, W, H);
		if (!bWon && GS->bRulesBroken && Now < GS->EndTime + 1.8f)
		{
			// Called off: what he did, in plain words, before the debrief comes up over it.
			const FLinearColor Blood(FColor(196, 62, 48));
			const float DA = FMath::Clamp((Now - (GS->EndTime - 3.f)) / 0.4f, 0.f, 1.f) * FMath::Clamp((GS->EndTime + 0.65f - Now) / 0.6f, 0.f, 1.f);      // (gone before the page is there: it showed through it)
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
			const float DA = FMath::Clamp((T - 0.4f) / 0.8f, 0.f, 1.f) * FMath::Clamp((GS->EndTime + 0.65f - Now) / 0.6f, 0.f, 1.f);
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
		if (bSealEnd)
		{
			DrawSealDebrief(GS, bWon, A, Scale * 1.14f);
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
			DrawCentered(Spaced, PY + PH * 0.1f, Cond, 1.02f * Scale, FLinearColor(Cream.R, Cream.G, Cream.B, 0.85f * A));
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
				if (bWon && !WarGM->GetPayParts().IsEmpty())
				{
					Left.Emplace(TEXT("PAID FOR"), WarGM->GetPayParts());
				}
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
				Right.Emplace(TEXT("CODEX ORBS BROUGHT OUT"), bWon ? FString::Printf(TEXT("%d"), GS->WarOrbs) : FString::Printf(TEXT("%d LOST"), GS->WarOrbs));   // (the checklist stops at the number asked: "5 / 5" beside "6" read as a miscount)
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
		// (Round 6: 1947's debrief on the pack's plates, under the same banner - see DrawWarDebriefB47.)
		if (GS->bWar && EndBanner && CVarHudDebriefB47.GetValueOnGameThread() != 0)
		{
			DrawWarDebriefB47(GS, Left, Right, bWon, A, H * (GS->bRulesBroken ? 0.39f : 0.352f), Scale);
			return;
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
	const bool bSealHud = !GS->bWar && AZSRaidTerrain::IsSealTheatre();   // (no plates: shades and hairlines, as in the menus)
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
			GetTextSize(AZSRaidTerrain::IsSealTheatre() ? TEXT("LONGBOW IS DOWN") : TEXT("MULE IS WAITING"), MW, MH, Cond, 1.12f * Scale);
			OW += 16.f * Scale + MW;
		}
		// (A new one glows for a few seconds.)
		const float Glow = FMath::Clamp(1.f - (SinceObjective - 3.5f) / 1.5f, 0.f, 1.f) * (SinceObjective >= 0.f ? 1.f : 0.f);
		if (bHolo)
		{
			DrawHolo(X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale, Amber, 1.f, Scale);
		}
		else if (bSealHud)
		{
			// (No box: one shade from the edge of the screen behind the objective and the team.)
			DrawSealShade(0.f, Y - 26.f * Scale, FMath::Max(OW * 1.5f, 560.f * Scale), 108.f * Scale, 0.55f, 1);
		}
		else
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.38f), X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale);
		}
		if (!bSealHud) { DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, 0.18f * Glow), X0 - 8.f * Scale, Y - 6.f * Scale, OW + 44.f * Scale, 66.f * Scale); }
		DrawRect(Amber, X0, Y + 2.f * Scale, (bSealHud ? 2.f + 2.f * Glow : 3.f) * Scale, (bSealHud ? 46.f : 50.f) * Scale);
	}
	if (!bCine)
	{
		Text(TEXT("O B J E C T I V E"), X0 + 14.f * Scale, Y, Cond, (bSealHud ? 0.86f : 1.0f) * Scale, bSealHud ? Amber : Dim);
		Text(GS->Objective.ToString().ToUpper(), X0 + 14.f * Scale, Y + 20.f * Scale, Cond, 1.4f * Scale, Bone);
	}
	// A new objective is announced across the screen for a few seconds (the step before it ticked off first) - while it
	// is quiet. Once the compound is alerted a banner in the middle of the fight hides the men shooting at you: the
	// line top left glows instead.
	// (Here a code word goes first and the objective after it, in the same place, high up: the two and the old one ticked off stood in
	// three layers over the middle of the view, with an armed man behind them. Round 10.)
	const float SinceWordNow = Now - GS->CodeWordTime;
	const bool bWordFirst = bSealHud && !GS->CodeWord.IsEmpty() && SinceWordNow >= 0.f && FMath::Abs(SinceWordNow - SinceObjective) < 3.5f;
	if (const float SinceCard = bWordFirst ? SinceWordNow - 3.6f : SinceObjective; SinceCard >= 0.f && SinceCard < 4.6f && !GS->bAlarm && !GS->Defuse.bOn)
	{
		const float BY = H * (bSealHud ? 0.20f : 0.345f);   // (under the code word, which sits at a fifth of the height)
		if (!GS->PrevObjective.IsEmpty() && SinceCard < 2.2f)
		{
			const float PA = FMath::Clamp(SinceCard / 0.2f, 0.f, 1.f) * FMath::Clamp((2.2f - SinceCard) / 0.5f, 0.f, 1.f);
			DrawCentered(FString::Printf(TEXT("%s   -   DONE"), *GS->PrevObjective.ToString().ToUpper()), BY - 46.f * Scale, Cond, 1.12f * Scale,
				FLinearColor(0.55f, 0.85f, 0.5f, 0.9f * PA));
		}
		const float NA = FMath::Clamp((SinceCard - 0.35f) / 0.3f, 0.f, 1.f) * FMath::Clamp((4.6f - SinceCard) / 0.7f, 0.f, 1.f);
		if (NA > 0.f)
		{
			float NW, NH;
			GetTextSize(GS->Objective.ToString().ToUpper(), NW, NH, Display, 1.25f * Scale);
			// (Round 6, zs.Hud.ObjCardB47: in the 1947 HUD the card is the pack's riveted plate, dark enough to read over fire
			// and a bright sky - the grey glass washed out over the drop's flak.)
			UTexture2D* const ObjCardTex = bB47Hud && CVarHudObjCardB47.GetValueOnGameThread() != 0 ? B47(TEXT("T_B47_Tooltip_Box")) : nullptr;
			if (ObjCardTex)
			{
				const float OCW = NW + 110.f * Scale, OCH = NH + 62.f * Scale, OCX = W * 0.5f - OCW * 0.5f, OCY = BY - 20.f * Scale;
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * NA), OCX + 10.f * Scale, OCY + 10.f * Scale, OCW - 20.f * Scale, OCH - 20.f * Scale);
				DrawNine(ObjCardTex, OCX, OCY, OCW, OCH, 112.f, 112.f, 112.f, 112.f, 0.1f * Scale, FLinearColor(1.f, 1.f, 1.f, 0.97f * NA));
			}
			else
			{
				if (bSealHud)
				{
					const float SW2 = NW * 0.5f + 150.f * Scale;
					DrawSealShade(W * 0.5f, BY - 12.f * Scale, SW2, NH + 50.f * Scale, 0.6f * NA, 1);
					DrawSealShade(W * 0.5f - SW2, BY - 12.f * Scale, SW2, NH + 50.f * Scale, 0.6f * NA, -1);
				}
				else
				{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f * NA), W * 0.5f - NW * 0.5f - 40.f * Scale, BY - 10.f * Scale, NW + 80.f * Scale, NH + 46.f * Scale);
				DrawRect(FLinearColor(Amber.R, Amber.G, Amber.B, NA), W * 0.5f - NW * 0.5f - 40.f * Scale, BY - 10.f * Scale, NW + 80.f * Scale, 2.f * Scale);
				}
			}
			DrawCentered(TEXT("N E W   O B J E C T I V E"), BY, Cond, 1.02f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, NA));
			DrawCentered(GS->Objective.ToString().ToUpper(), BY + 22.f * Scale, Display, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, NA));
		}
	}
	if (GS->Phase == EZSRaidPhase::Exfil && (GS->bMuleWaiting || GS->MuleEta > 0.f))
	{
		// (Where the truck is: on its way, or waiting.)
		float OW, OH;
		GetTextSize(GS->Objective.ToString().ToUpper(), OW, OH, Cond, 1.4f * Scale);   // (as the line is drawn: at 1.3 it ran over the last word)
		const bool bBird = AZSRaidTerrain::IsSealTheatre();
		Text(GS->bMuleWaiting ? FString(bBird ? TEXT("LONGBOW IS DOWN") : TEXT("MULE IS WAITING")) : FString::Printf(TEXT("%s %d S OUT"), bBird ? TEXT("LONGBOW") : TEXT("MULE"), FMath::CeilToInt32(GS->MuleEta / 5.f) * 5), X0 + 30.f * Scale + OW, Y + 25.f * Scale, Cond, 1.12f * Scale, Amber);
	}
	// (Not while aiming, and not when he is standing on it: the study's "hidden under 4 m or in ADS".)
	// (First person: the body always carries the gun up for its shadow, so its aim says nothing - the sights do.)
	const bool bAimingNow = Char && (Char->IsFirstPerson() ? (Char->GetWeaponComponent() ? Char->GetWeaponComponent()->GetADSAlpha() : 0.f) : Char->GetAimAlpha()) > 0.5f;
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
			// (And only in the valley's compound: by the lake the mark hangs over a roof, and a cottage with one floor had him "upstairs".)
			const bool bInside = AZSSealMap::GetPlaceNow() == 0 && FMath::Abs(GS->ObjectivePoint.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(GS->ObjectivePoint.Y) < ZSRaidLayout::CompoundHalfY;
			Label += !bInside ? TEXT("") : (Rise > 230.f ? TEXT("  /  UPSTAIRS") : (Rise < -280.f ? TEXT("  /  BELOW") : TEXT("")));
		}
		DrawWorldMarker(GS->ObjectivePoint, Label, Amber, Scale, true);
	}
	// (Jobs nobody ordered: smaller and pale, only while they are on the screen.)
	if (!bAimingNow && Canvas)
	{
		for (const AZSGameState_Raid::FSideJob& J : GS->SideJobs)
		{
			const FVector JS = J.bOn ? Canvas->Project(J.At) : FVector::ZeroVector;
			if (JS.Z > 0.f && JS.X > 0.f && JS.X < W && JS.Y > 0.f && JS.Y < H && (!Char || FVector::Dist(Char->GetActorLocation(), J.At) > 250.f)) { DrawWorldMarker(J.At, J.Label, Bone, Scale * 0.85f, false); }
		}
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
		const float Peak = (0.25f + 0.75f * Facing * Facing) * FMath::Clamp(1.f - (D - 300.f) / 1600.f, 0.f, 1.f) * (bSeen ? 1.f : 0.15f) * GS->FlashGlare * (UZSGameUserSettings::Get()->bReduceFlashes ? 0.3f : 1.f);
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
		float SY = Y + 78.f * Scale;   // (round 6: at 62 its frame lay over the bottom of the objective's)
		// (The orders' key list only while it is being learnt - the first minute - and for a few seconds after an order.)
		const bool bOrderHints = GS->SquadUp > 0 && !GS->bOpsWind && (GS->MissionTime < 60.f || Now - GS->OrderTime < 4.f);
		// (A dark backing: against the bright sky the list washed out.)
		const FString OrderKeys = PadInHand(PlayerOwner) ? FString(TEXT("VIEW  FOLLOW OR HOLD    HOLD VIEW  MOVE UP    LT + HOLD VIEW  BREACH")) : FString::Printf(TEXT("%s FOLLOW    %s HOLD    %s MOVE UP    %s BREACH"), *UZSInputSet::KeyWord(TEXT("Team1")), *UZSInputSet::KeyWord(TEXT("Team2")), *UZSInputSet::KeyWord(TEXT("Team3")), *UZSInputSet::KeyWord(TEXT("Team4")));
		float KeysW = 0.f, KeysH = 0.f;
		GetTextSize(OrderKeys, KeysW, KeysH, Cond, 1.06f * Scale);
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
			if (bSealHud) { DrawSealShade(0.f, SY - 14.f * Scale, FMath::Max(BackW * 1.35f, 440.f * Scale), BackH + 18.f * Scale, 0.5f * PA, 1); }
			else { DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.32f * PA), X0, SY - 6.f * Scale, BackW, BackH); }
		}
		bool bAnyLeft = GS->SquadUp > 0;
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			bAnyLeft |= Mate.Status == FZSRaidMate::Down;   // (lying wounded: he can still be helped up)
		}
		if (bAnyLeft)
		{
			const TCHAR* OrderName = GS->bOpsWind ? TEXT("AT THE BOMB") : GS->SquadOrder == EZSRaidOrder::Follow ? TEXT("ON YOU") : (GS->SquadOrder == EZSRaidOrder::Hold ? TEXT("HOLDING")
				: (GS->SquadOrder == EZSRaidOrder::MoveUp ? TEXT("MOVING UP") : TEXT("BREACHING")));
			const bool bFresh = Now - GS->OrderTime < 2.5f;
			// (The squad's own name, letter-spaced: KESTREL in the SEAL mission, the war squad's call sign in 1947.)
			const FString TeamWord = GS->TeamName.IsEmpty() ? FString(TEXT("KESTREL")) : GS->TeamName.ToUpper();
			FString TeamSpaced;
			for (int32 c = 0; c < TeamWord.Len(); ++c) { TeamSpaced.AppendChar(TeamWord[c]); if (c + 1 < TeamWord.Len()) { TeamSpaced.AppendChar(TEXT(' ')); } }
			if (bSealHud)
			{
				float WW, WH;
				GetTextSize(TeamSpaced, WW, WH, Cond, 0.86f * Scale);
				Text(*TeamSpaced, X0 + 14.f * Scale, SY + 3.f * Scale, Cond, 0.86f * Scale, Fade(Dim));
				DrawRect(Fade(FLinearColor(Bone.R, Bone.G, Bone.B, 0.35f)), X0 + 24.f * Scale + WW, SY + 6.f * Scale, 1.f, WH * 0.62f);
				Text(OrderName, X0 + 34.f * Scale + WW, SY + 3.f * Scale, Cond, 0.86f * Scale, Fade(bFresh ? Amber : Bone));
			}
			else
			{
			Text(*TeamSpaced, X0 + 14.f * Scale, SY + 2.f * Scale, Cond, 1.06f * Scale, Fade(Dim));
			Text(OrderName, X0 + 132.f * Scale, SY - 2.f * Scale, Cond, 1.15f * Scale, Fade(bFresh ? Amber : Bone));
			}
		}
		else
		{
			const FString TeamWord = GS->TeamName.IsEmpty() ? FString(TEXT("KESTREL")) : GS->TeamName.ToUpper();
			FString TeamSpaced;
			for (int32 c = 0; c < TeamWord.Len(); ++c) { TeamSpaced.AppendChar(TeamWord[c]); if (c + 1 < TeamWord.Len()) { TeamSpaced.AppendChar(TEXT(' ')); } }
			Text(*(TeamSpaced + TEXT("   -   NOBODY LEFT")), X0 + 14.f * Scale, SY, Cond, 1.1f * Scale, Red);
		}
		SY += 30.f * Scale;
		TArray<FVector2D, TInlineAllocator<4>> DownTags;      // (where the names of those who lie have gone: two beside each other were printed one over the other)
		static const TCHAR* StatusNames[] = { TEXT("ON YOU"), TEXT("HOLDING"), TEXT("MOVING"), TEXT("IN CONTACT"), TEXT("IN COVER"), TEXT("RELOADING"), TEXT("DOWN"), TEXT("LOST") };
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			const bool bOutOfSight = GS->StealthLight >= 0.f || (bSealHud && AZSSealMap::GetPlaceNow() == 0 && !GS->bSpotted && GS->AlarmStage == 0 && GS->Phase == EZSRaidPhase::Approach);
			const bool bUnseen = bOutOfSight && !GS->bAlarm && Mate.Status == FZSRaidMate::Contact;      // (he has a man in sight and nobody knows we are there)
			const bool bHot = !bUnseen && (Mate.Status == FZSRaidMate::Contact || Mate.Status == FZSRaidMate::InCover || Mate.Status == FZSRaidMate::Reloading);
			const FLinearColor Pip = !Mate.bUp ? Red : (bHot ? Amber : Bone);
			if (bSealHud) { DrawRect(Fade(Pip), X0, SY + 4.f * Scale, 2.f * Scale, 15.f * Scale); }
			else { DrawRect(Fade(Pip), X0 + 14.f * Scale, SY + 8.f * Scale, 7.f * Scale, 7.f * Scale); }
			Text(bSealHud ? Mate.Name.ToUpper() : Mate.Name, X0 + (bSealHud ? 14.f : 30.f) * Scale, SY, Cond, 1.1f * Scale, Fade(Mate.bUp ? Bone : FLinearColor(Red.R, Red.G, Red.B, 0.9f)));
			// (How hurt he is: a short bar that empties.)
			const float BX = X0 + (bSealHud ? 76.f : 100.f) * Scale, BW = 64.f * Scale, BT = (bSealHud ? 3.f : 5.f) * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * PA), BX, SY + 10.f * Scale, BW, BT);
			DrawRect(Fade(Mate.Health < 0.4f ? Red : Bone), BX, SY + 10.f * Scale, BW * Mate.Health, BT);
			const FString StatusText = Mate.Status == FZSRaidMate::Down ? FString::Printf(TEXT("DOWN  %d S"), FMath::CeilToInt32(Mate.BleedLeft)) : bUnseen ? FString(TEXT("EYES ON")) : FString(StatusNames[FMath::Min<int32>(Mate.Status, FZSRaidMate::Lost)]);
			// (Loud for four seconds after it changes, then quiet: "IN CONTACT" three times over, all fight long, was noise.)
			TPair<int32, float>& Seen = MateStatusSeen.FindOrAdd(Mate.Name, TPair<int32, float>(-1, 0.f));
			if (Seen.Key != int32(Mate.Status))
			{
				Seen = TPair<int32, float>(int32(Mate.Status), Now);
			}
			const float Loud = !Mate.bUp ? 1.f : FMath::GetMappedRangeValueClamped(FVector2D(4.f, 5.f), FVector2D(1.f, bSealHud ? 0.88f : 0.72f), Now - Seen.Value);
			const FLinearColor StatusColour = !Mate.bUp ? Red : (bHot ? Amber : bSealHud ? Bone : Dim);
			Text(StatusText, BX + BW + 12.f * Scale, SY + (bSealHud ? 2.5f : 1.f) * Scale, Cond, (bSealHud ? 0.95f : 1.1f) * Scale, FLinearColor(StatusColour.R, StatusColour.G, StatusColour.B, StatusColour.A * Loud * PA));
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
						FVector TagAt = MateAt;
						if (FVector2D Now2D; CamPC->ProjectWorldLocationToScreen(MateAt, Now2D, false) && CamPC->PlayerCameraManager)
						{
							const double PerPixel = Dist * FMath::Tan(FMath::DegreesToRadians(CamPC->PlayerCameraManager->GetFOVAngle() * 0.5f)) / (W * 0.5f);
							for (int32 Try = 0; Try < 3; ++Try)
							{
								if (!DownTags.ContainsByPredicate([&](const FVector2D& T) { return FMath::Abs(T.X - Now2D.X) < 150.f * Scale && FMath::Abs(T.Y - Now2D.Y) < 50.f * Scale; })) { break; }
								Now2D.Y -= 52.f * Scale;
								TagAt.Z += 52.0 * Scale * PerPixel;
							}
							DownTags.Add(Now2D);
						}
						DrawWorldMarker(TagAt, FString::Printf(TEXT("%s DOWN  %d s"), *Mate.Name, FMath::CeilToInt32(Mate.BleedLeft)), FLinearColor(Red.R, Red.G, Red.B, Flash), Scale * 0.9f, false);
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
					GetTextSize(Mate.Name, TW, TH, Cond, 1.1f * Scale);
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
					Text(Mate.Name, P.X - TW * 0.5f, P.Y - TH - 8.f * Scale, Cond, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
					DrawTri(FVector2D(P.X - 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X + 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X, P.Y), FLinearColor(Bone.R, Bone.G, Bone.B, A));
				}
			}
		}
		if (GS->SquadUp > 0)
		{
			if (bOrderHints)
			{
				Text(OrderKeys, X0 + 14.f * Scale, SY + 8.f * Scale, Cond, (bSealHud ? 0.95f : 1.06f) * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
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
			if (bSealHud)
			{
				// (A shade out from the middle, no box, and the heading as a number under the caret.)
				DrawSealShade(CX, CY - 12.f * Scale, Half * 1.15f, 50.f * Scale, 0.42f, 1);
				DrawSealShade(CX - Half * 1.15f, CY - 12.f * Scale, Half * 1.15f, 50.f * Scale, 0.42f, -1);
			}
			else { DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.28f), CX - Half - 12.f * Scale, CY - 6.f * Scale, Half * 2.f + 24.f * Scale, 38.f * Scale); }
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
		if (GS->bOpsWind || GS->OpsClockEnd > 0.0) {}      // (in the cities the clock stands here)
		else if (GS->bAlarm)
		{
			const bool bLock = GS->AlarmStage >= 4;
			const float Flash = SinceAlarm < 5.f ? 0.6f + 0.4f * FMath::Abs(FMath::Sin(SinceAlarm * 5.f)) : 0.75f;
			if (bSealHud)
			{
				// (White on a red tag: the thin red capitals sank into the sky.)
				const FString Word = SinceAlarm < 5.f ? TEXT("C O M P O U N D   A L E R T E D") : (bLock ? TEXT("L O C K D O W N") : TEXT("A L E R T E D"));
				const float TS = (SinceAlarm < 5.f ? 1.05f : 0.82f) * Scale;
				float TW, TH;
				GetTextSize(Word, TW, TH, Cond, TS);
				DrawRect(FLinearColor(0.46f, 0.035f, 0.018f, 0.9f * Flash), W * 0.5f - TW * 0.5f - 9.f * Scale, CompassFoot - 1.f * Scale, TW + 18.f * Scale, TH + 2.f * Scale);
				DrawText(Word, FLinearColor(0.95f, 0.94f, 0.9f, FMath::Min(1.f, Flash + 0.2f)), W * 0.5f - TW * 0.5f, CompassFoot, Cond, TS);
			}
			else
			{
			DrawCentered(SinceAlarm < 5.f ? TEXT("C O M P O U N D   A L E R T E D") : (bLock ? TEXT("L O C K D O W N") : TEXT("A L E R T E D")), CompassFoot, Cond, (SinceAlarm < 5.f ? 1.2f : 0.95f) * Scale, FLinearColor(Red.R, Red.G, Red.B, Flash));
			}
		}
		else if (GS->bSpotted)
		{
			// (News for six seconds. Where there is no alarm to follow it - the hospital - it stood there all mission.)
			if (SpottedSince < 0.f) { SpottedSince = Now; }
			const float Left = bSealHud ? FMath::Clamp(6.f - (Now - SpottedSince), 0.f, 1.f) : 1.f;
			if (Left > 0.f) { DrawCentered(TEXT("S P O T T E D"), CompassFoot, Cond, 1.1f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f * Left)); }
		}
		else if (GS->AlarmStage == 1)
		{
			DrawCentered(TEXT("S U S P I C I O U S"), CompassFoot, Cond, 1.1f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.85f));
		}
		else if (GS->Phase == EZSRaidPhase::Approach && GS->AlarmStage == 0 && GS->StealthKnown <= 0.f && (!bSealHud || AZSSealMap::GetPlaceNow() == 0 || AZSSealMap::GetPlaceNow() == 3))      // (only where there is a guard to be hidden from: it stood over the city after the shooting; not while one of them is calling it in)
		{
			DrawCentered(TEXT("U N D E T E C T E D"), CompassFoot, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.8f));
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
		Text(FString::Printf(TEXT("%s  IN  %s"), *ZSWar::SideName(Theirs), *GS->WarTerritoryName.ToUpper()), PX, PY, Cond, 1.02f * Scale, Dim);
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
			Text(Line.Key.ToUpper(), PX + 22.f * Scale, PY, Cond, 1.1f * Scale, C);
			PY += 27.f * Scale;
		}
		const FLinearColor MineColour = ZSWar::SideColor(Mine);
		const bool bOneLife = GS->WarReinforcements + GS->WarReinforcementsUsed == 0;   // (20 Dec: the campaign's rule)
		Text(bOneLife ? FString(TEXT("ONE LIFE")) : FString::Printf(TEXT("REINFORCEMENTS  %d"), GS->WarReinforcements), PX, PY + 4.f * Scale, Cond, 1.06f * Scale,
			bOneLife || GS->WarReinforcements > 0 ? FLinearColor(MineColour.R, MineColour.G, MineColour.B, 0.95f) : FLinearColor(0.93f, 0.36f, 0.3f, 0.95f));
		// (The market, 20 Dec evening: what he carries - his only if he gets out.)
		if (const AZSGameMode_War* LootGM = GetWorld() ? GetWorld()->GetAuthGameMode<AZSGameMode_War>() : nullptr)
		{
			const int32 N = LootGM->GetCarriedLoot().Num();
			const FLinearColor Gold(1.f, 0.72f, 0.2f, 0.95f);
			Text(FString::Printf(TEXT("LOOT  %d"), N), PX, PY + 34.f * Scale, Cond, 1.06f * Scale, N > 0 ? Gold : FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			const FString Val = ZSWarMarket::Money(LootGM->GetCarriedValue());
			float VW, VH;
			GetTextSize(Val, VW, VH, Cond, 1.06f * Scale);
			Text(Val, PX + PW - VW, PY + 34.f * Scale, Cond, 1.06f * Scale, N > 0 ? Gold : FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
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
				UTexture2D* const NoteTex = bB47Hud && CVarHudLootNoteB47.GetValueOnGameThread() != 0 ? B47(TEXT("T_B47_Tooltip_Box")) : nullptr;
				if (NoteTex)
				{
					// (Round 6: on the Bionic 47 riveted tooltip plate, its rarity in a bar down the left and in the words;
					// sliding in from the right as it comes.)
					const float Slide = (1.f - FMath::Clamp(Age / 0.18f, 0.f, 1.f)) * 30.f * Scale;
					const float BX = NX - 16.f * Scale + Slide, BY = NY - 9.f * Scale, BW = NW + 36.f * Scale, BH = NH + 18.f * Scale;
					DrawNine(NoteTex, BX, BY, BW, BH, 112.f, 112.f, 112.f, 112.f, 0.085f * Scale, FLinearColor(1.f, 1.f, 1.f, 0.95f * A));
					DrawRect(FLinearColor(Note.Color.R, Note.Color.G, Note.Color.B, 0.95f * A), BX + 9.f * Scale, BY + 10.f * Scale, 4.f * Scale, BH - 20.f * Scale);
					Text(Note.Text, NX + 4.f * Scale + Slide, NY, Cond, 1.2f * Scale, FLinearColor(Note.Color.R, Note.Color.G, Note.Color.B, A));
					NY += BH + 6.f * Scale;
					continue;
				}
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
			GetTextSize(Name, NW, NH, Cond, 1.1f * Scale);
			Text(Name, (W - NW) * 0.5f, Y, Cond, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.95f));
			const float BY = Y + 28.f * Scale;
			if (UTexture2D* const Track = bB47Hud && CVarHudBossBarB47.GetValueOnGameThread() != 0 ? B47(TEXT("T_B47_Slider_Track")) : nullptr)
			{
				// (Round 6: the bar in the Bionic 47 riveted track, as the health bar: 1600 x 165, its slot 62..1538 x 46..121.)
				// (Under the name, clear of it: the plate 34 px tall at 1080, its slot 15 - the round-5 bar was 14.)
				const float TrkH = 34.f * Scale, TrkK = TrkH / 165.f, TrkX = BX - 62.f * TrkK, TrkW = BW + 124.f * TrkK, TrkY = Y + 23.f * Scale;
				DrawNine(Track, TrkX, TrkY, TrkW, TrkH, 160.f, 82.5f, 160.f, 82.5f, TrkK, FLinearColor::White);
				const float SY = TrkY + 47.f * TrkK, SH = 73.f * TrkK;
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), BX, SY, BW, SH);
				DrawRect(FLinearColor(Col.R, Col.G, Col.B, 0.95f), BX, SY, BW * FMath::Clamp(Frac, 0.f, 1.f), SH);
				DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.14f), BX, SY, BW * FMath::Clamp(Frac, 0.f, 1.f), SH * 0.35f);
				for (int32 q = 1; q < 4; ++q)
				{
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), BX + BW * q * 0.25f - 1.f * Scale, SY, 2.f * Scale, SH);
				}
				return;
			}
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX - 3.f * Scale, BY - 3.f * Scale, BW + 6.f * Scale, 14.f * Scale + 6.f * Scale);
			DrawRect(FLinearColor(Col.R * 0.25f, Col.G * 0.25f, Col.B * 0.25f, 0.8f), BX, BY, BW, 14.f * Scale);
			DrawRect(FLinearColor(Col.R, Col.G, Col.B, 0.95f), BX, BY, BW * FMath::Clamp(Frac, 0.f, 1.f), 14.f * Scale);
			// (Quarter marks, so "half his plate gone" can be seen at a glance.)
			for (int32 q = 1; q < 4; ++q)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), BX + BW * q * 0.25f - 1.f * Scale, BY, 2.f * Scale, 14.f * Scale);
			}
		};
		// (Round 6) The kill feed, under the panel.
		DrawKillFeed(GS, PX + PW + 14.f * Scale, 44.f * Scale - 8.f * Scale + (78.f + 27.f * GS->WarChecklist.Num() + 62.f) * Scale + 16.f * Scale, Scale);
		float BarY = (bB47Hud ? 164.f : 112.f) * Scale;   // (round 6: 164 - at 150 the name sat on the compass's ALERTED stamp)
		if (GS->WarBossHealth >= 0.f)
		{
			Bar(GS->WarBossName, GS->WarBossHealth, FLinearColor(0.92f, 0.16f, 0.1f), BarY);
			BarY += (bB47Hud ? 64.f : 58.f) * Scale;
		}
		if (GS->WarVipHealth >= 0.f)
		{
			Bar(GS->WarVipName, GS->WarVipHealth, ZSWar::SideColor(Mine), BarY);
		}
	}
	// ---- The body camera's stamp, top right ----
	// (Not in the SEAL raid: a "REC" lamp all fight long is a gimmick, and the clean corner is worth more.)
	if (CVarRaidBodyCamOverlay.GetValueOnGameThread() != 0 && !bCine && !GS->bWar && !bSealHud)
	{
		// (The team went in at 18:40 local; the clock runs with the mission.)
		const int32 Clock = (AZSRaidTerrain::IsSealTheatre() ? AZSRaidTerrain::SealClock() : 18 * 3600 + 40 * 60) + FMath::FloorToInt32(GS->MissionTime);
		const FString Stamp = FString::Printf(TEXT("KESTREL 1   CAM 04   %02d:%02d:%02d L"), (Clock / 3600) % 24, (Clock / 60) % 60, Clock % 60);
		float TW, TH;
		GetTextSize(Stamp, TW, TH, Cond, 1.12f * Scale);
		const float RX = W - 48.f * Scale - TW, RY = 44.f * Scale;
		Text(Stamp, RX, RY, Cond, 1.12f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f));
		const bool bDot = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.2f) < 0.8f;
		if (bDot)
		{
			DrawRect(FLinearColor(Red.R, Red.G, Red.B, 0.9f), RX - 74.f * Scale, RY + 7.f * Scale, 9.f * Scale, 9.f * Scale);
		}
		Text(TEXT("REC"), RX - 58.f * Scale, RY, Cond, 1.12f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f));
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
					DrawWorldMarker(Tin + FVector(0.f, 0.f, 60.f), GS->bAmmoGrenadesOnly ? TEXT("GRENADES") : TEXT("AMMO"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.5f), Scale * 0.85f, false);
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
	// (What his hands are doing, on a plate of its own: thin white words on a sunlit wall could not be read. Round 10.)
	auto Plated = [&](const FString& Words, float At)
	{
		float PW = 0.f, PH = 0.f;
		GetTextSize(Words, PW, PH, Cond, 1.25f * Scale);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.5f - PW * 0.5f - 10.f * Scale, At - 4.f * Scale, PW + 20.f * Scale, PH + 8.f * Scale);
		DrawCentered(Words, At, Cond, 1.25f * Scale, Bone);
	};
	if (GS->HelpProgress > 0.f)
	{
		const float BW = 320.f * Scale, BH = 8.f * Scale, BX = W * 0.5f - BW * 0.5f, BY = H * 0.62f;
		Plated(GS->HelpLabel, BY - 32.f * Scale);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY, BW, BH);
		DrawRect(Amber, BX, BY, BW * GS->HelpProgress, BH);
	}
	else if (AZSRaidTerrain::IsSealTheatre() && GS->ConfirmProgress <= 0.03f && !GS->ProgressLabel.IsEmpty() && (GS->ConfirmProgress > 0.f || GS->bProgressAsk || GS->bProgressSay) && GS->Phase >= EZSRaidPhase::Approach && GS->Phase <= EZSRaidPhase::Exfil)
	{
		// Something here to work on: the button and what it does, and no bar yet.
		Plated(GS->ProgressLabel, H * 0.62f - 32.f * Scale);
	}
	// (The SEAL raids hold things in every part of the mission - the intel, the doctor's ropes, the charges, the power: only in
	// these two phases did any of it show, and a man stood there not knowing that it was working.)
	else if ((GS->Phase == EZSRaidPhase::Confirm || GS->Phase == EZSRaidPhase::Exfil || GS->bWar || (AZSRaidTerrain::IsSealTheatre() && GS->Phase >= EZSRaidPhase::Approach && GS->Phase <= EZSRaidPhase::Exfil)) && GS->ConfirmProgress > 0.f)
	{
		// (In the set shot, down in the bottom bar: in the middle it sat across the picture.)
		const bool bShot = Char && Char->IsInConfirmShot() && Char->GetConfirmCam() > 0.55f;   // (once the bars are in)
		const float BW = 320.f * Scale, BH = (bShot ? 4.f : 8.f) * Scale, BX = W * 0.5f - BW * 0.5f;
		const float BY = bShot ? FMath::Min(H - 24.f * Scale, H * 0.5f + W / 2.3f * 0.5f + 34.f * Scale) : H * 0.62f;
		Plated(GS->ProgressLabel.IsEmpty() ? FString(TEXT("CONFIRMING TARGET")) : GS->ProgressLabel, BY - 32.f * Scale);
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
			GetTextSize(CoverPromptText, PW, PH, Cond, 1.1f * Scale);
			const float PY = H * 0.715f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * CoverPromptAlpha), W * 0.5f - PW * 0.5f - 18.f * Scale, PY - 6.f * Scale, PW + 36.f * Scale, PH + 12.f * Scale);
			DrawCentered(CoverPromptText, PY, Cond, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.9f * CoverPromptAlpha));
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
			const int32 Left = GS->CheckFiresLeft;
			const FString Warn = Left <= 1 ? FString(TEXT("CIVILIAN HIT.  ONE MORE AND THE OPERATION IS OVER."))
				: FString::Printf(TEXT("CIVILIAN HIT.  %d MORE AND THE OPERATION IS OVER."), Left);
			DrawCentered(Warn, H * 0.29f + 48.f * Scale, Cond, 1.1f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, CA * 0.9f));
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
			const bool bOn = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look * 30000.f, ZS_TRACE_WEAPON, Q);
			// (The people of the streets have no bodies to trace, and were never named under the sights: every one of Kuwait's crowd.)
			if (const AZSStreetLife* Street = AZSStreetLife::Get(GetWorld()))
			{
				int32 Who = INDEX_NONE;
				FHitResult Passer;
				bCivilian = Street->TraceBody(Eye, Look, bOn ? Hit.Distance : 30000.f, Passer, Who);
			}
			if (bOn && !bCivilian)
			{
				const AZSRaidCivilian* Civ = Cast<AZSRaidCivilian>(Hit.GetActor());
				// (Not the bomber once he has been named: "THAT IS HIM" and "CIVILIAN, HOLD FIRE" stood over the same man.)
				bCivilian = Civ && Civ->IsAlive() && Civ != GS->OpsNamed.Get();
			}
		}
		CivilianTagAlpha = FMath::FInterpTo(CivilianTagAlpha, bCivilian ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), bCivilian ? 14.f : 5.f);
		if (CivilianTagAlpha > 0.02f)
		{
			DrawCentered(TEXT("CIVILIAN"), H * 0.5f + 30.f * Scale, Cond, 1.05f * Scale, FLinearColor(CivBlue.R, CivBlue.G, CivBlue.B, 0.95f * CivilianTagAlpha));
			DrawCentered(TEXT("HOLD FIRE"), H * 0.5f + 54.f * Scale, Cond, 1.0f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, 0.7f * CivilianTagAlpha));
		}
	}

	if (!bGlassUp) { DrawRadioLine(GS, Scale, 0.845f); }      // (in a scope's glass: under it, drawn when the glass is)

	// ---- A guard's shout near by: in translation, just above the radio, his words in his side's red ----
	const float SinceShout = Now - GS->ShoutTime;
	// (Not over the set shot: a stale "Too much fire!" hung behind Mako's line as the camera stood over the Broker.)
	if (SinceShout >= 0.f && SinceShout < 3.2f && !GS->ShoutLine.IsEmpty() && !(Char && Char->GetConfirmCam() > 0.2f))
	{
		const float A = FMath::Clamp(SinceShout / 0.12f, 0.f, 1.f) * FMath::Clamp((3.2f - SinceShout) / 0.6f, 0.f, 1.f);
		const FString Tag = !GS->bWar ? TEXT("[TRANSLATED]  ") : (EZSWarSide(GS->WarSide) == EZSWarSide::US ? TEXT("[GERMAN]  ") : TEXT(""));
		float TW, TH, LW, LH;
		const float Big = (bSealHud ? 1.16f : 1.f) * FMath::Clamp(UZSGameUserSettings::Get()->SubtitleSize, 1.f, 1.5f);
		GetTextSize(Tag, TW, TH, Cond, 1.06f * Big * Scale);
		GetTextSize(GS->ShoutLine, LW, LH, Body, 1.12f * Big * Scale);
		// (Bigger words, or two rows of them, on the radio: above those.)
		const bool bRadioUp = WordsPlate.bIsValid && WordsFrame == GFrameCounter;
		const float SX = W * 0.5f - (TW + LW) * 0.5f, SY = FMath::Min(H * (bSealHud ? 0.788f : 0.795f), bRadioUp ? float(WordsPlate.Min.Y) - FMath::Max(TH, LH) - 14.f * Scale : H);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.4f * A), SX - 12.f * Scale, SY - 6.f * Scale, TW + LW + 24.f * Scale, FMath::Max(TH, LH) + 12.f * Scale);
		Text(Tag, SX, SY + 2.f * Scale, Cond, 1.06f * Big * Scale, FLinearColor(0.93f, 0.36f, 0.3f, A * 0.9f));
		Text(GS->ShoutLine, SX + TW, SY, Body, 1.12f * Big * Scale, FLinearColor(0.93f, 0.86f, 0.8f, A * 0.92f));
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
		const float WordY = H * (bSealHud ? 0.155f : 0.2f);
		// (On a dark band, fading out at the ends: over the low sun LEDGER sat on 90% white and could not be read.)
		{
			// (Smooth, from vertex colours: drawn as strips of stepped darkness it read as a striped grey box.)
			const float BandY = WordY - 14.f * Scale, BandH = (bSealHud ? 84.f : 110.f) * Scale, BandW = 760.f * Scale;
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
		DrawCentered(Spaced, WordY, Display, (bSealHud ? 1.6f : 2.2f) * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, A));
		DrawCentered(GS->CodeWordMeaning.ToUpper(), WordY + (bSealHud ? 46.f : 74.f) * Scale, Cond, 1.12f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A * 0.9f));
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
	// Where the big bar stands: under the compass, or under the commander's plate and the President's life when they are
	// shown. (Round 6: in Paris the Tiger's bar was drawn right over the President's.)
	const int32 TopBars = (GS->WarBossHealth >= 0.f ? 1 : 0) + (GS->WarVipHealth >= 0.f ? 1 : 0);
	const float FocusTop = TopBars > 0 ? (bB47 ? 164.f + 64.f * TopBars : 112.f + 58.f * TopBars) + 58.f : 204.f;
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
			Y = FMath::Max(Y, (FocusFade > 0.05f ? FocusTop + 62.f : (TopBars > 0 ? FocusTop - 52.f : 176.f)) * Scale + 28.f * K);
		}
		// (Round 6: nor under the side panels - our own tank's bar beside you showed through the squad's list.)
		if (X < 370.f * Scale)
		{
			Y = FMath::Max(Y, (150.f + 25.f * GS->Mates.Num()) * Scale + 58.f * K);
		}
		else if (X + BW > W - 476.f * Scale)
		{
			Y = FMath::Max(Y, (184.f + 27.f * GS->WarChecklist.Num()) * Scale + 28.f * K);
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
			const float Y = FocusTop * K;   // (under the compass and its heading, and the bars there)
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
			DrawPunchText(TEXT("ENGINE DECK"), At.X, At.Y + 44.f * Scale, Cond, 1.12f * Scale, FLinearColor(1.f, 0.7f, 0.25f, A));
		}
		else
		{
			DrawPunchText(TEXT("GLANCING  -  HIT THE ENGINE DECK"), At.X, At.Y + 44.f * Scale, Cond, 1.02f * Scale, FLinearColor(0.8f, 0.8f, 0.78f, 0.85f * A));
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

// ---- Round 6 (ui-r6): the 1947 debrief on the Bionic 47 plates --------------------------------------------------------
// Under the winged banner: what he brought home (the loot, the contract's pay, the experience) on the pack's lit tag
// plates, each figure counting up as it comes in; the mission's list and the squad's on riveted panels (a lamp per
// objective, green done, red not); HQ's word on a band; the way on as the pack's buttons. Laid out for 1080 and scaled
// with the height (the owner plays at 2560 x 1440). The round-5 text on black stays behind zs.Hud.DebriefB47 0.
namespace ZSDebriefB47
{
	// "18 PIECES  $4,265  BANKED" -> "$4,265" + "18 PIECES  BANKED"; "+91 XP   LEVEL 2" -> "+91 XP" + "LEVEL 2";
	// "$1,500   CREDITS $2,660" -> "$1,500" + "CREDITS $2,660". No figure in it: Else, and the whole line under it.
	static void SplitFigure(const FString& Line, const TCHAR* Else, FString& Big, FString& Sub)
	{
		Big.Reset();
		Sub.Reset();
		TArray<FString> Parts;
		Line.ParseIntoArray(Parts, TEXT("  "), true);   // (the game mode builds the lines with two or three spaces between parts)
		for (FString& P : Parts) { P.TrimStartAndEndInline(); }
		Parts.RemoveAll([](const FString& P) { return P.IsEmpty(); });
		int32 Pick = INDEX_NONE;
		for (int32 i = 0; i < Parts.Num() && Pick == INDEX_NONE; ++i)
		{
			if (Parts[i].StartsWith(TEXT("$")) || Parts[i].StartsWith(TEXT("+"))) { Pick = i; }
		}
		if (Pick == INDEX_NONE)
		{
			Big = Else;
			Sub = Line.TrimStartAndEnd();
			return;
		}
		Big = Parts[Pick];
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			if (i != Pick) { Sub += (Sub.IsEmpty() ? FString() : FString(TEXT("   "))) + Parts[i]; }
		}
	}

	// The figure's number at T (0..1) of its count: "$4,265" from $0, "+91 XP" from +0 (eased, so it settles).
	static FString CountUp(const FString& Fig, float T)
	{
		if (T >= 1.f) { return Fig; }
		int32 Start = INDEX_NONE, End = INDEX_NONE;
		for (int32 i = 0; i < Fig.Len(); ++i)
		{
			const bool bNum = FChar::IsDigit(Fig[i]) || (Start != INDEX_NONE && Fig[i] == TEXT(','));
			if (bNum && Start == INDEX_NONE) { Start = i; }
			if (!bNum && Start != INDEX_NONE) { End = i; break; }
		}
		if (Start == INDEX_NONE) { return Fig; }
		if (End == INDEX_NONE) { End = Fig.Len(); }
		const int64 V = FCString::Atoi64(*Fig.Mid(Start, End - Start).Replace(TEXT(","), TEXT("")));
		const double E = 1.0 - FMath::Pow(1.0 - FMath::Clamp(static_cast<double>(T), 0.0, 1.0), 3.0);
		return Fig.Left(Start) + FText::AsNumber(static_cast<int64>(FMath::RoundToDouble(static_cast<double>(V) * E))).ToString() + Fig.Mid(End);
	}
}

// ---- The SEAL raid's debrief: what it paid, over the valley they are leaving --------------------------------------

void AZSHUD::DrawSealDebrief(const AZSGameState_Raid* GS, bool bWon, float A, float Scale)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float T = GetWorld()->GetTimeSeconds() - GS->EndTime - 1.2f;
	const FLinearColor Amber(FColor(232, 176, 82)), Bone(FColor(232, 228, 216)), Dim(FColor(176, 172, 160)), Red(FColor(206, 72, 56)), Green(FColor(142, 190, 122));
	const FLinearColor Head = bWon ? Amber : Red;
	UFont* Display = ZSFonts::Display();
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	auto Col = [](const FLinearColor& C, float Al) { return FLinearColor(C.R, C.G, C.B, FMath::Clamp(Al, 0.f, 1.f)); };
	auto Put = [&](const FString& S, float X, float Y, UFont* Font, float Size, const FLinearColor& C)
	{
		DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.6f * C.A), X + 2.f * Scale, Y + 2.f * Scale, Font, Size);
		DrawText(S, C, X, Y, Font, Size);
	};
	auto PutRight = [&](const FString& S, float X, float Y, UFont* Font, float Size, const FLinearColor& C)
	{
		float TW, TH;
		GetTextSize(S, TW, TH, Font, Size);
		Put(S, X - TW, Y, Font, Size, C);
	};
	auto In = [&](float At, float Over) { return A * FMath::Clamp((T - At) / Over, 0.f, 1.f); };
	auto Money = [](int32 V) { return TEXT("$") + FText::AsNumber(V).ToString(); };
	auto Clock = [](float Seconds) { const int32 S = FMath::Max(FMath::RoundToInt32(Seconds), 0); return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60); };

	const float M = 0.07f * W, ColW = 0.40f * W, X2 = W - M - ColW;
	// The word.
	FString Spaced;
	for (const TCHAR C : GS->OperationName) { Spaced.AppendChar(C); Spaced.AppendChar(TEXT(' ')); }
	Put(Spaced, M, 0.075f * H, Cond, 1.05f * Scale, Col(Dim, A));
	DrawRect(Col(Head, A), M, 0.105f * H, 90.f * Scale, 4.f * Scale);
	Put(bWon ? AZSGameMode_Seal::OperationWon() : TEXT("MISSION FAILED"), M, 0.12f * H, Display, 3.6f * Scale, Col(bWon ? Bone : Red, A));
	Put(GS->EndReason.ToString(), M, 0.205f * H, Body, 1.2f * Scale, Col(Bone, 0.9f * A));

	const float Top = 0.275f * H, RowH = 40.f * Scale, Pad = 24.f * Scale;
	const AZSGameMode_Seal* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Seal>();
	const FZSRaidTally& Ty = GS->Tally;
	auto Panel = [&](float X, float Y, float PW, float PH)
	{
		DrawRect(FLinearColor(0.012f, 0.013f, 0.014f, 0.72f * A), X, Y, PW, PH);
		DrawRect(Col(Head, 0.9f * A), X, Y, 3.f * Scale, PH);
	};
	auto Row = [&](float X, float Y, const FString& K, const FString& V, float Al, const FLinearColor& VC)
	{
		Put(K, X + Pad, Y, Cond, 1.15f * Scale, Col(Dim, Al));
		PutRight(V, X + ColW - Pad, Y - 2.f * Scale, Cond, 1.35f * Scale, Col(VC, Al));
	};

	// ---- The piece of kit supply lets him have for it ----
	FString GName, GKind, GPic;
	FLinearColor GCol;
	if (bWon && ZSSealMenus::Released(GName, GKind, GPic, GCol))
	{
		const float GA = In(1.6f, 0.5f), GH = 0.165f * H, GY = 0.085f * H, S = GH - 20.f * Scale;
		DrawRect(FLinearColor(0.012f, 0.013f, 0.014f, 0.72f * GA), X2, GY, ColW, GH);
		DrawRect(FLinearColor(GCol.R, GCol.G, GCol.B, GA), X2, GY, 3.f * Scale, GH);
		DrawRect(FLinearColor(GCol.R, GCol.G, GCol.B, 0.35f * GA), X2 + 12.f * Scale, GY + 10.f * Scale, S, S);
		static TWeakObjectPtr<UTexture2D> GTex;
		static FString GTexOf;
		if (GTexOf != GPic || !GTex.IsValid()) { GTexOf = GPic; GTex = LoadObject<UTexture2D>(nullptr, *GPic, nullptr, LOAD_NoWarn | LOAD_Quiet); }
		if (UTexture2D* Pic = GTex.Get()) { DrawTexture(Pic, X2 + 12.f * Scale, GY + 10.f * Scale, S, S, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, GA), BLEND_Translucent); }
		const float GX = X2 + S + 32.f * Scale;
		Put(TEXT("RELEASED TO YOU BY SUPPLY"), GX, GY + 16.f * Scale, Cond, 1.1f * Scale, Col(Head, GA));
		Put(GName, GX, GY + 42.f * Scale, Cond, 1.9f * Scale, Col(Bone, GA));
		Put(GKind, GX, GY + 84.f * Scale, Body, 1.05f * Scale, Col(Dim, GA));
	}

	// ---- What it paid, a line at a time ----
	const float PanelH = 0.55f * H;
	Panel(M, Top, ColW, PanelH);
	Put(TEXT("PAYOUT"), M + Pad, Top + 16.f * Scale, Cond, 1.15f * Scale, Col(Head, A));
	float Y = Top + 58.f * Scale;
	int32 Shown = 0;
	float At = 0.3f;
	// (A good raid pays ten lines and they ran into the total: the more lines, the closer together.)
	const float PayH = GM ? FMath::Min(RowH, (PanelH - 252.f * Scale) / FMath::Max(1, GM->GetPay().Num())) : RowH;
	if (GM)
	{
		for (const TPair<FString, int32>& P : GM->GetPay())
		{
			const float Al = In(At, 0.25f);
			Row(M, Y, P.Key, TEXT("+") + Money(P.Value), Al, Bone);
			Shown += FMath::RoundToInt32(P.Value * FMath::Clamp((T - At) / 0.4f, 0.f, 1.f));
			At += 0.35f;
			Y += PayH;
		}
	}
	if (!bWon)
	{
		// What it cost him: one of everything he paid for and had with him.
		const TArray<ZSSealProgress::FLoss>& Gone = ZSSealMenus::Lost();
		Put(Gone.Num() > 0 ? TEXT("LOST WITH THE MISSION") : TEXT("You had nothing with you that you paid for. What you learned is yours."), M + Pad, Y, Gone.Num() > 0 ? Cond : Body, 1.1f * Scale, Col(Gone.Num() > 0 ? Red : Bone, 0.9f * In(0.4f, 0.3f)));
		Y += 32.f * Scale;
		const float GoneH = 27.f * Scale;
		const int32 Room = FMath::Max(1, FMath::FloorToInt32((Top + PanelH - 262.f * Scale - Y) / GoneH));
		for (int32 i = 0; i < Gone.Num(); ++i)
		{
			const float GA = In(0.5f + 0.12f * i, 0.25f);
			if (i == Room - 1 && Gone.Num() > Room)
			{
				Put(FString::Printf(TEXT("AND %d MORE"), Gone.Num() - i), M + Pad, Y, Cond, 1.02f * Scale, Col(Dim, GA));
				Y += GoneH;
				break;
			}
			Put(Gone[i].Name, M + Pad, Y, Cond, 1.02f * Scale, Col(Bone, GA));
			PutRight(Gone[i].Left > 0 ? FString::Printf(TEXT("%d LEFT"), Gone[i].Left) : FString(TEXT("NONE LEFT")), M + ColW - Pad, Y, Cond, 1.02f * Scale, Col(Gone[i].Left > 0 ? Dim : Red, GA));
			Y += GoneH;
		}
	}
	Y += 8.f * Scale;
	DrawRect(Col(Dim, 0.4f * A), M + Pad, Y, ColW - 2.f * Pad, 1.f);
	Y += 14.f * Scale;
	Put(TEXT("TOTAL"), M + Pad, Y + 14.f * Scale, Cond, 1.3f * Scale, Col(Bone, A));
	PutRight(Money(Shown), M + ColW - Pad, Y, Display, 2.5f * Scale, Col(Head, A));
	const float Al2 = In(At + 0.2f, 0.4f);
	const UZSProfileSubsystem* Prof = UZSProfileSubsystem::Get(this);
	if (Prof && Al2 > 0.f)
	{
		float FY = Top + PanelH - 118.f * Scale;
		Row(M, FY, TEXT("ACCOUNT"), Money(int32(Prof->GetCash())), Al2, Bone);
		FY += 34.f * Scale;
		const bool bUp = GS->LevelBefore > 0 && Prof->GetLevel() > GS->LevelBefore;
		Row(M, FY, bUp ? FString::Printf(TEXT("LEVEL UP  %d TO %d"), GS->LevelBefore, Prof->GetLevel()) : FString::Printf(TEXT("LEVEL %d"), Prof->GetLevel()), FString::Printf(TEXT("+%s XP"), *FText::AsNumber(ZSSealMenus::RaidXP(this, bWon, GS->KillsByYou)).ToString()), Al2, bUp ? Green : Bone);
		FY += 36.f * Scale;
		FString Next;
		int32 Price = 0;
		if (ZSSealMenus::NextUnlock(this, Next, Price))
		{
			const bool bCan = Prof->GetCash() >= Price;
			const float BarW = ColW - 2.f * Pad;
			// (NOW only when this raid paid for it: after a loss it was no news.)
			int32 Paid = 0;
			if (GM) { for (const TPair<FString, int32>& P : GM->GetPay()) { Paid += P.Value; } }
			Put(bCan ? FString::Printf(TEXT("%s  %s"), bWon && Prof->GetCash() - Paid < Price ? TEXT("YOU CAN NOW AFFORD") : TEXT("YOU CAN AFFORD"), *Next) : FString::Printf(TEXT("NEXT  %s"), *Next), M + Pad, FY, Cond, 1.1f * Scale, Col(bCan ? Green : Dim, Al2));
			PutRight(Money(Price), M + ColW - Pad, FY, Cond, 1.1f * Scale, Col(bCan ? Green : Dim, Al2));
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f * Al2), M + Pad, FY + 25.f * Scale, BarW, 5.f * Scale);
			DrawRect(Col(bCan ? Green : Amber, Al2), M + Pad, FY + 25.f * Scale, BarW * FMath::Clamp(Prof->GetCash() / float(FMath::Max(Price, 1)), 0.f, 1.f), 5.f * Scale);
		}
	}

	// ---- What happened ----
	Panel(X2, Top, ColW, PanelH);
	Put(TEXT("THE RAID"), X2 + Pad, Top + 16.f * Scale, Cond, 1.15f * Scale, Col(Head, A));
	Y = Top + 58.f * Scale;
	const float R1 = In(0.2f, 0.5f), R2 = In(0.7f, 0.5f), RH = 32.f * Scale;
	auto Fact = [&](const FString& K, const FString& V, float Al, const FLinearColor& C) { Row(X2, Y, K, V, Al, C); Y += RH; };
	Fact(TEXT("TIME ON THE GROUND"), Clock(GS->MissionTime), R1, Bone);
	for (const AZSGameState_Raid::FOpsFact& F : GS->OpsFacts) { Fact(F.What, F.How, R1, F.bGood ? Green : Red); }
	if (GS->OpsFacts.Num() == 0)
	{
	Fact(TEXT("THE QUARTERMASTER"), GS->bBrokerDown ? (Ty.JackpotTime >= 0.f ? TEXT("DOWN AT ") + Clock(Ty.JackpotTime) : FString(TEXT("DOWN"))) : FString(TEXT("STILL ALIVE")), R1, GS->bBrokerDown ? Bone : Red);
	Fact(TEXT("THE ALARM"), Ty.AlarmAt >= 0.f ? TEXT("RAISED AT ") + Clock(Ty.AlarmAt) : FString(TEXT("NEVER RAISED")), R1, Ty.AlarmAt >= 0.f ? Bone : Green);
	}
	Fact(TEXT("DOWN TO YOU  /  THE TEAM"), FString::Printf(TEXT("%d  /  %d"), GS->KillsByYou, GS->KillsBySquad), R1, Bone);
	Fact(TEXT("ROUNDS ON TARGET"), Ty.Rounds > 0 ? FString::Printf(TEXT("%d OF %d   %d%%"), Ty.RoundsOnTarget, Ty.Rounds, FMath::RoundToInt32(100.f * Ty.RoundsOnTarget / float(Ty.Rounds))) : FString(TEXT("NOT A SHOT FIRED")), R1, Bone);
	const int32 Civ = GS->CiviliansKilled + GS->CiviliansHurt;
	if (GS->bFolkLost) { Fact(TEXT("CIVILIANS"), FString(TEXT("MANY DEAD")), R1, Red); }
	else Fact(TEXT("CIVILIANS"), Civ == 0 ? FString(TEXT("NONE HURT")) : FString::Printf(TEXT("%d KILLED   %d WOUNDED"), GS->CiviliansKilled, GS->CiviliansHurt), R1, Civ == 0 ? Green : Red);
	Y += 16.f * Scale;
	Put(TEXT("THE TEAM"), X2 + Pad, Y, Cond, 1.15f * Scale, Col(Head, R2));
	Y += 40.f * Scale;
	const APawn* MeNow = GetOwningPawn();
	const UZSHealthComponent* MyHealth = MeNow ? MeNow->FindComponentByClass<UZSHealthComponent>() : nullptr;
	const bool bStanding = MyHealth && !MyHealth->IsDead() && !GS->bBlownUp;
	Fact(TEXT("YOU"), !bWon ? FString(bStanding ? TEXT("STILL UP") : TEXT("DOWN")) : (Ty.HitsTaken == 0 ? FString(TEXT("HOME, NOT A SCRATCH")) : FString::Printf(TEXT("HOME, HIT %d TIME%s"), Ty.HitsTaken, Ty.HitsTaken == 1 ? TEXT("") : TEXT("S"))), R2, bWon || bStanding ? Bone : Red);
	for (const FZSRaidMate& Mate : GS->Mates)
	{
		const bool bUp = Mate.Status != FZSRaidMate::Lost && Mate.Status != FZSRaidMate::Down && !GS->bBlownUp;
		Fact(Mate.Name.ToUpper(), Mate.Status == FZSRaidMate::Lost ? FString(TEXT("LOST")) : (!bUp ? FString(bWon ? TEXT("WOUNDED, CARRIED OUT") : TEXT("DOWN"))
			: (FString(bWon ? TEXT("HOME") : TEXT("STILL UP")) + (Mate.TimesDown > 0 ? TEXT(", WOUNDED") : TEXT("")))), R2, bUp ? Bone : Red);
	}
	if (!GS->Verdict.IsEmpty())
	{
		const float VA = In(At + 0.6f, 0.6f);
		Put(GS->HQName + TEXT(":"), M, 0.855f * H, Cond, 1.2f * Scale, Col(Amber, VA));
		float NW, NH;
		GetTextSize(GS->HQName + TEXT(":   "), NW, NH, Cond, 1.2f * Scale);
		Put(GS->Verdict, M + NW, 0.855f * H, Body, 1.2f * Scale, Col(Bone, VA));
	}
	if (T > 1.3f)
	{
		Put(PadInHand(PlayerOwner) ? TEXT("A   back to base          Y   go again") : TEXT("ENTER   back to base          R   go again"), M, 0.92f * H, Cond, 1.1f * Scale, Col(Dim, A));
	}
}

void AZSHUD::DrawWarDebriefB47(const AZSGameState_Raid* GS, const TArray<TPair<FString, FString>>& Left, const TArray<TPair<FString, FString>>& Right, bool bWon, float A, float Top, float Scale)
{
	if (!GS || !Canvas || !GetWorld())
	{
		return;
	}
	const float W = Canvas->ClipX, H = Canvas->ClipY, S = Scale;
	const float Since = GetWorld()->GetTimeSeconds() - GS->EndTime;
	const float Real = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	const FLinearColor Amber(FColor(232, 176, 82)), Cream(FColor(238, 226, 198)), CreamHi(FColor(255, 243, 212));
	const FLinearColor Dim(0.74f, 0.72f, 0.68f, 0.92f), Good(FColor(146, 214, 112)), Bad(FColor(224, 88, 64)), Gold(1.f, 0.76f, 0.3f);
	auto WithA = [](FLinearColor C, float Al) { C.A *= Al; return C; };
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	auto Size = [this](const FString& Str, UFont* F, float Sz) { float TW = 0.f, TH = 0.f; GetTextSize(Str, TW, TH, F, Sz); return FVector2D(TW, TH); };
	auto Shadowed = [this](const FString& Str, float X, float Y, UFont* F, float Sz, const FLinearColor& C)
	{
		DrawText(Str, FLinearColor(0.f, 0.f, 0.f, 0.75f * C.A), X + 2.f, Y + 2.f, F, Sz);
		DrawText(Str, C, X, Y, F, Sz);
	};
	auto Spaced = [](const FString& Str) { FString O; for (int32 i = 0; i < Str.Len(); ++i) { O.AppendChar(Str[i]); if (i + 1 < Str.Len()) { O.AppendChar(TEXT(' ')); } } return O; };
	// (Each part comes in on its own beat after the banner, never faster than the screen itself.)
	auto Beat = [Since, A](float At, float Len) { return A * FMath::Clamp((Since - At) / Len, 0.f, 1.f); };
	const AZSGameMode_War* WarGM = GetWorld()->GetAuthGameMode<AZSGameMode_War>();
	const bool bRewards = WarGM && WarGM->HasResult();
	float Y = Top;

	// ---- What he brought home: three lit plates ----
	if (bRewards)
	{
		struct FPlate { const TCHAR* Icon; const TCHAR* Label; FString Line; const TCHAR* Else; FLinearColor Fig; };
		const FString Loot = WarGM->GetLootLine();
		const bool bLootLost = Loot.Contains(TEXT("LOST"));
		const FPlate Plates[] = {
			{ TEXT("T_B47_Stat_Weight"), TEXT("LOOT"), Loot, TEXT("$0"), bLootLost ? Bad : Gold },
			{ TEXT("T_B47_Currency_Credits"), TEXT("CONTRACT PAY"), WarGM->GetPayLine(), TEXT("$0"), bWon ? Gold : Bad },
			{ TEXT("T_B47_Stat_XP"), TEXT("EXPERIENCE"), WarGM->GetXPLine(), TEXT("+0 XP"), CreamHi } };
		UTexture2D* Tag = B47(TEXT("T_B47_Info_Tag"));
		const float PH = 92.f * S, Gap = 22.f * S;
		const float PW = FMath::Min(552.f * S, (W - 2.f * Gap - 80.f * S) / 3.f);
		const float TexK = PH / 277.f;   // (the plate is 1113 x 277: its octagon for the icon, its green plate for the words)
		float PX = (W - (PW * 3.f + Gap * 2.f)) * 0.5f;
		for (int32 i = 0; i < 3; ++i)
		{
			const FPlate& P = Plates[i];
			const float PA = Beat(0.9f + 0.18f * i, 0.35f);
			if (PA > 0.f)
			{
				const float PY = Y + (1.f - PA) * 14.f * S;
				if (Tag)
				{
					// (Stretched along its length only: the octagon and the riveted end keep their shape.)
					DrawNine(Tag, PX, PY, PW, PH, 300.f, 138.5f, 130.f, 138.5f, TexK, WithA(FLinearColor::White, PA));
				}
				else
				{
					DrawRect(FLinearColor(0.05f, 0.06f, 0.04f, 0.9f * PA), PX, PY, PW, PH);
				}
				if (UTexture2D* Ic = B47(P.Icon))
				{
					const float IS = PH * 0.54f, CX = PX + 143.f * TexK, CY = PY + PH * 0.5f;
					DrawTexture(Ic, CX - IS * 0.5f, CY - IS * 0.5f, IS, IS, 0.f, 0.f, 1.f, 1.f, WithA(FLinearColor::White, PA), BLEND_Translucent);
				}
				FString Big, Sub;
				ZSDebriefB47::SplitFigure(P.Line, P.Else, Big, Sub);
				const float TX = PX + 300.f * TexK + 8.f * S, TR = PX + PW - 128.f * TexK - 6.f * S;
				const float LS = 0.74f * S;
				const FVector2D LZ = Size(Spaced(P.Label), Cond, LS);
				Shadowed(Spaced(P.Label), TX, PY + PH * 0.25f, Cond, LS, WithA(Amber, PA));
				// The figure: sized for its final value (no jitter while it counts), shrunk if the plate is narrow.
				float BS = 1.5f * S;
				FVector2D BZ = Size(Big, Cond, BS);
				const float BigRoom = (TR - TX) * 0.62f;
				if (BZ.X > BigRoom && BZ.X > 1.f) { BS *= FMath::Max(0.6f, BigRoom / BZ.X); BZ = Size(Big, Cond, BS); }
				const float BY = PY + PH * 0.25f + LZ.Y * 0.88f;   // (0.25: the label below the plate's brass rim - at 0.17 it sat on it)
				Shadowed(ZSDebriefB47::CountUp(Big, (Since - 1.1f - 0.18f * i) / 0.9f), TX, BY, Cond, BS, WithA(P.Fig, PA));
				if (!Sub.IsEmpty())
				{
					float SS = 0.86f * S;
					FVector2D SZ = Size(Sub, Cond, SS);
					const float Room = TR - (TX + BZ.X + 16.f * S);
					if (SZ.X > Room && SZ.X > 1.f) { SS *= FMath::Max(0.55f, Room / SZ.X); SZ = Size(Sub, Cond, SS); }
					Shadowed(Sub, TR - SZ.X, BY + BZ.Y * 0.82f - SZ.Y, Cond, SS, WithA(Cream, 0.85f * PA));
				}
			}
			PX += PW + Gap;
		}
		Y += PH + 36.f * S;   // (the panels' frames stand 24 above their tops)
	}
	else
	{
		Y += 16.f * S;
	}

	// ---- The mission and the squad, on riveted panels ----
	TArray<TPair<FString, FString>> Squad;
	for (const TPair<FString, FString>& R : Right)
	{
		// (The rewards are on the plates above: not twice.)
		if (bRewards && (R.Key == TEXT("LOOT") || R.Key == TEXT("CONTRACT PAY") || R.Key == TEXT("EXPERIENCE")))
		{
			continue;
		}
		Squad.Add(R);
	}
	TSet<FString> Checklist;
	for (const TPair<FString, bool>& C : GS->WarChecklist) { Checklist.Add(C.Key.ToUpper()); }
	const int32 Rows = FMath::Max3(Left.Num(), Squad.Num(), 1);
	const float HeadH = 52.f * S;
	const float Foot = H - 112.f * S;   // (room under the panels for HQ's word and the buttons)
	const float RowH = FMath::Clamp((Foot - 116.f * S - Y - HeadH - 14.f * S) / Rows, 25.f * S, 36.f * S);
	const float PanGap = 46.f * S;
	const float PanW = FMath::Min(790.f * S, (W - PanGap - 120.f * S) * 0.5f);
	const float PanH = HeadH + Rows * RowH + 14.f * S;
	UTexture2D* Panel = B47(TEXT("T_B47_Panel_Dialog"));
	auto Column = [&](const FString& Heading, const TArray<TPair<FString, FString>>& Rws, float X, float PA)
	{
		if (PA <= 0.f) { return; }
		if (Panel)
		{
			DrawNine(Panel, X - 14.f * S, Y - 24.f * S, PanW + 28.f * S, PanH + 48.f * S, 118.f, 118.f, 118.f, 118.f, 0.255f * S, WithA(FLinearColor::White, 0.97f * PA));
		}
		else
		{
			DrawRect(FLinearColor(0.03f, 0.03f, 0.025f, 0.9f * PA), X, Y, PanW, PanH);
		}
		const float IX = X + 24.f * S, IW = PanW - 48.f * S;
		const FVector2D HZ = Size(TEXT("A"), Cond, 0.98f * S);
		Shadowed(Spaced(Heading.ToUpper()), IX, Y + (HeadH - HZ.Y) * 0.5f - 2.f * S, Cond, 0.98f * S, WithA(Amber, PA));
		DrawRect(WithA(Amber, 0.5f * PA), IX - 6.f * S, Y + HeadH - 6.f * S, IW + 12.f * S, 1.5f * S);
		float RY = Y + HeadH;
		for (int32 i = 0; i < Rws.Num(); ++i)
		{
			const TPair<FString, FString>& Row = Rws[i];
			const float RA = PA * FMath::Clamp((Since - 1.45f - 0.05f * i) / 0.25f, 0.f, 1.f);
			if (RA <= 0.f) { break; }
			if (i % 2 == 0)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.24f * RA), IX - 8.f * S, RY, IW + 16.f * S, RowH);
			}
			const bool bCheck = Checklist.Contains(Row.Key);
			const bool bDone = Row.Value == TEXT("DONE");
			const FString Val = (bCheck && !bDone) ? FString(TEXT("NOT DONE")) : Row.Value;
			FLinearColor VC = Cream;
			if (bCheck) { VC = bDone ? Good : WithA(Bad, 0.9f); }
			else if (Val == TEXT("DOWN") || Val.Contains(TEXT("LOST"))) { VC = Bad; }
			else if (Val.StartsWith(TEXT("OUT")) || Val == TEXT("STILL UP")) { VC = Good; }
			float KX = IX;
			if (bCheck)
			{
				// A lamp per objective: lit green when done, a dull red when not.
				if (UTexture2D* Lamp = B47(bDone ? TEXT("T_B47_Lamp_Green") : TEXT("T_B47_Lamp_Red")))
				{
					const float LH = RowH * 0.66f, LW = LH * 152.f / 239.f;
					DrawTexture(Lamp, IX, RY + (RowH - LH) * 0.5f, LW, LH, 0.f, 0.f, 1.f, 1.f, WithA(FLinearColor::White, (bDone ? 1.f : 0.5f) * RA), BLEND_Translucent);
					KX = IX + LW + 10.f * S;
				}
			}
			const float KS = 0.92f * S;
			FString Key = Row.Key;
			FVector2D KZ = Size(Key, Cond, KS);
			// (A long key - "DESTROY THE FLAK GUNS: STAND AT EACH TO SET A CHARGE" - keeps to two thirds of the row.)
			while (Key.Len() > 6 && KZ.X > IW * 0.66f) { Key = Key.LeftChop(2).TrimEnd() + TEXT("."); KZ = Size(Key, Cond, KS); }
			DrawText(Key, WithA(Dim, RA), KX, RY + (RowH - KZ.Y) * 0.5f, Cond, KS);
			float VS = 1.06f * S;
			FVector2D VZ = Size(Val, Cond, VS);
			const float Room = FMath::Max(IX + IW - (KX + KZ.X + 20.f * S), IW * 0.3f);
			if (VZ.X > Room && VZ.X > 1.f) { VS *= FMath::Max(0.55f, Room / VZ.X); VZ = Size(Val, Cond, VS); }
			Shadowed(Val, IX + IW - VZ.X, RY + (RowH - VZ.Y) * 0.5f, Cond, VS, WithA(VC, RA));
			RY += RowH;
		}
	};
	const float CX0 = (W - PanW * 2.f - PanGap) * 0.5f;
	Column(TEXT("THE MISSION"), Left, CX0, Beat(1.3f, 0.35f));
	Column(GS->TeamName, Squad, CX0 + PanW + PanGap, Beat(1.4f, 0.35f));
	Y += PanH + 44.f * S;   // (round 6: the frame stands 24 out top and bottom - its brass rims were on the heading and the last row)

	// ---- HQ's word: on a dark band with a brass edge, wrapped to the panels' width (two lines at most, then smaller) ----
	if (!GS->Verdict.IsEmpty())
	{
		const float VA = Beat(2.2f, 0.8f);
		if (VA > 0.f)
		{
			const FString HQTag = GS->HQName + TEXT(":  ");
			const float MaxW = PanW * 2.f + PanGap - 40.f * S;
			float VS = 1.08f * S;
			TArray<FString> Lines;
			for (int32 Try = 0; Try < 4; ++Try)
			{
				Lines.Reset();
				TArray<FString> Words;
				GS->Verdict.ParseIntoArrayWS(Words);
				const float TagW = Size(HQTag, Cond, VS).X;
				FString Cur;
				for (const FString& Wd : Words)
				{
					const FString Next = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
					const float Limit = Lines.Num() == 0 ? MaxW - TagW : MaxW;
					if (!Cur.IsEmpty() && Size(Next, Body, VS).X > Limit) { Lines.Add(Cur); Cur = Wd; }
					else { Cur = Next; }
				}
				if (!Cur.IsEmpty()) { Lines.Add(Cur); }
				if (Lines.Num() <= 2) { break; }
				VS *= 0.9f;
			}
			const float TagW = Size(HQTag, Cond, VS).X;
			const float LH = Size(TEXT("Ag"), Body, VS).Y * 1.1f;
			const float BandH = LH * Lines.Num() + 18.f * S;
			const float BandX = (W - MaxW) * 0.5f - 26.f * S, BandW = MaxW + 52.f * S;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * VA), BandX, Y - 9.f * S, BandW, BandH);
			DrawRect(WithA(Amber, 0.75f * VA), BandX, Y - 9.f * S, 4.f * S, BandH);
			for (int32 l = 0; l < Lines.Num(); ++l)
			{
				const float LW = Size(Lines[l], Body, VS).X + (l == 0 ? TagW : 0.f);
				const float LX = (W - LW) * 0.5f;
				if (l == 0)
				{
					Shadowed(HQTag, LX, Y + l * LH, Cond, VS, WithA(Amber, VA));
				}
				Shadowed(Lines[l], LX + (l == 0 ? TagW : 0.f), Y + l * LH, Body, VS, WithA(Cream, VA));
			}
		}
	}

	// ---- The way on: the pack's buttons, the first one's lamp breathing ----
	if (Since > 2.5f)
	{
		const float BA = Beat(2.5f, 0.4f);
		struct FBtn { const TCHAR* Key; const TCHAR* Text; };
		const FBtn Btns[] = { { TEXT("ENTER / A"), TEXT("BACK TO THE WAR MAP") }, { TEXT("R / Y"), TEXT("GO AGAIN") } };
		const float BH = 56.f * S, KS = 0.86f * S, TS = 1.0f * S, BGap = 28.f * S;
		float BW[2];
		float Total = 0.f;
		for (int32 b = 0; b < 2; ++b)
		{
			BW[b] = 70.f * S + Size(Btns[b].Key, Cond, KS).X + 18.f * S + Size(Btns[b].Text, Cond, TS).X + 34.f * S;
			Total += BW[b] + (b > 0 ? BGap : 0.f);
		}
		float BX = (W - Total) * 0.5f;
		const float BY = H - 30.f * S - BH;
		UTexture2D* Btn = B47(TEXT("T_B47_Button_Normal"));
		for (int32 b = 0; b < 2; ++b)
		{
			const float Glow = b == 0 ? 0.82f + 0.18f * FMath::Abs(FMath::Sin(Real * 2.4f)) : 0.78f;
			if (Btn)
			{
				DrawNine(Btn, BX, BY, BW[b], BH, 100.f, 70.f, 100.f, 70.f, BH / 263.f, FLinearColor(Glow, Glow, Glow, BA));
			}
			if (UTexture2D* Lamp = B47(b == 0 ? TEXT("T_B47_Lamp_Green") : TEXT("T_B47_Lamp_Amber")))
			{
				const float LH = BH * 0.6f, LW = LH * 152.f / 239.f;
				DrawTexture(Lamp, BX + 22.f * S, BY + (BH - LH) * 0.5f, LW, LH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, BA * (b == 0 ? Glow : 0.75f)), BLEND_Translucent);
			}
			const FVector2D KZ = Size(Btns[b].Key, Cond, KS), TZ = Size(Btns[b].Text, Cond, TS);
			float TX = BX + 70.f * S;
			Shadowed(Btns[b].Key, TX, BY + (BH - KZ.Y) * 0.5f, Cond, KS, WithA(Amber, BA));
			TX += KZ.X + 18.f * S;
			Shadowed(Btns[b].Text, TX, BY + (BH - TZ.Y) * 0.5f, Cond, TS, WithA(Cream, BA));
			BX += BW[b] + BGap;
		}
	}
}

// ---- (Round 6, ui-r6) The 1947 kill feed -----------------------------------------------------------------------------
// The HUD watches the fighters itself (no hook in the game mode): a man who was standing and is now dead makes a line.
// Yours when the tally of your kills went up as he fell, or your rounds were the last to hit him.

namespace ZSKillFeed
{
	struct FSeen
	{
		uint8 State = 0;      // 0 on his feet, 1 down, 2 dead
		int32 Rounds = 0;     // the leader's rounds in him
		double RoundAt = -100.0;
	};
	struct FLine
	{
		FString Who, What;
		FLinearColor WhoC, WhatC;
		bool bYou = false;
		double At = 0.0;
	};
	static TArray<FLine> Lines;
	static TMap<TWeakObjectPtr<AZSRaidSoldier>, FSeen> Seen;
	static TWeakObjectPtr<UWorld> SeenWorld;
	static int32 LastYou = -1;
}

void AZSHUD::DrawKillFeed(const AZSGameState_Raid* GS, float Right, float Top, float Scale)
{
	using namespace ZSKillFeed;
	UWorld* const Wd = GetWorld();
	if (!GS || !Wd || !GS->bWar || CVarHudKillFeed.GetValueOnGameThread() == 0)
	{
		return;
	}
	const double Now = Wd->GetTimeSeconds();
	if (SeenWorld.Get() != Wd)
	{
		SeenWorld = Wd;
		Lines.Reset();
		Seen.Reset();
		LastYou = -1;
	}
	const bool bFirst = LastYou < 0;   // (first look: everyone as he is; no lines for the dead already lying there)
	int32 YouNew = bFirst ? 0 : FMath::Max(0, GS->KillsByYou - LastYou);
	LastYou = GS->KillsByYou;
	const EZSWarSide Mine = EZSWarSide(GS->WarSide);
	const FLinearColor MineC = ZSWar::SideColor(Mine), TheirC = ZSWar::SideColor(ZSWar::Enemy(Mine));
	const FLinearColor YouC(1.f, 0.72f, 0.24f), Pale(0.93f, 0.89f, 0.8f), Lost(0.95f, 0.3f, 0.22f);
	TArray<TPair<AZSRaidSoldier*, int32>> Fell;   // (hostiles down this frame, and how recently the leader hit them)
	for (TActorIterator<AZSRaidSoldier> It(Wd); It; ++It)
	{
		AZSRaidSoldier* S = *It;
		const uint8 St = !S->IsAlive() ? 2 : (S->IsDown() ? 1 : 0);
		FSeen* Was = Seen.Find(TWeakObjectPtr<AZSRaidSoldier>(S));
		if (!Was)
		{
			FSeen First;
			First.State = St;
			First.Rounds = S->GetPlayerRounds();
			Seen.Add(TWeakObjectPtr<AZSRaidSoldier>(S), First);
			continue;
		}
		if (S->GetPlayerRounds() != Was->Rounds)
		{
			Was->Rounds = S->GetPlayerRounds();
			Was->RoundAt = Now;
		}
		if (St == Was->State)
		{
			continue;
		}
		const uint8 Before = Was->State;
		Was->State = St;
		if (bFirst || St == 0)
		{
			continue;
		}
		const FString Name = S->CallSign.ToString().ToUpper();
		if (S->Team == EZSRaidTeam::Hostile)
		{
			if (St == 2 && Before != 2)
			{
				Fell.Emplace(S, Now - Was->RoundAt < 0.4 ? 2 : (Was->Rounds > 0 ? 1 : 0));
			}
			continue;
		}
		// One of ours: the squad by name (the infantry beside them, by rank, are left out - there are many).
		bool bRanks = Name.IsEmpty();
		for (int32 t = 1; t <= ZSWar::MaxTier && !bRanks; ++t)
		{
			bRanks = Name.Equals(ZSWar::TierName(Mine, t), ESearchCase::IgnoreCase);
		}
		if (bRanks)
		{
			continue;
		}
		FLine L;
		L.Who = Name;
		L.WhoC = MineC;
		L.What = St == 1 ? TEXT("IS DOWN") : TEXT("KILLED IN ACTION");
		L.WhatC = St == 1 ? YouC : Lost;
		L.At = Now;
		Lines.Add(L);
	}
	// Who gets which of the fallen: the leader's tally first, to the men he hit last; then a man his round hit as he fell.
	Fell.Sort([](const TPair<AZSRaidSoldier*, int32>& A, const TPair<AZSRaidSoldier*, int32>& B) { return A.Value > B.Value; });
	for (const TPair<AZSRaidSoldier*, int32>& F : Fell)
	{
		const bool bYou = YouNew > 0 || F.Value == 2;
		YouNew = FMath::Max(0, YouNew - 1);
		FLine L;
		L.bYou = bYou;
		L.Who = bYou ? FString(TEXT("YOU")) : GS->TeamName.ToUpper();
		L.WhoC = bYou ? YouC : MineC;
		L.What = F.Key->CallSign.ToString().ToUpper();
		if (L.What.IsEmpty())
		{
			L.What = TEXT("ENEMY");
		}
		L.WhatC = TheirC;
		L.At = Now;
		Lines.Add(L);
	}
	const float Hold = FMath::Max(1.f, CVarHudKillFeedHold.GetValueOnGameThread());
	Lines.RemoveAll([Now, Hold](const FLine& L) { return Now - L.At > Hold || Now < L.At; });
	while (Lines.Num() > 5)
	{
		Lines.RemoveAt(0);
	}
	if (Lines.Num() == 0)
	{
		return;
	}
	// Newest at the foot; each a dark band with a brass edge on the right, the skull plate between who and whom.
	UFont* const Cond = ZSFonts::Condensed();
	const float TSz = 0.95f * Scale, Row = 30.f * Scale, IconS = 22.f * Scale;
	UTexture2D* const Skull = IsB47Hud() ? B47(TEXT("T_B47_Stat_Kills")) : nullptr;
	float Y = Top;
	for (const FLine& L : Lines)
	{
		const float Age = float(Now - L.At);
		const float A = FMath::Clamp((Hold - Age) / 0.5f, 0.f, 1.f) * FMath::Clamp(Age / 0.12f, 0.f, 1.f);
		const float Slide = (1.f - FMath::Clamp(Age / 0.18f, 0.f, 1.f)) * 40.f * Scale;
		float WW, WH, VW, VH;
		GetTextSize(L.Who, WW, WH, Cond, TSz);
		GetTextSize(L.What, VW, VH, Cond, TSz);
		const bool bKill = L.What != TEXT("IS DOWN") && L.What != TEXT("KILLED IN ACTION");
		const float Mid = bKill ? IconS + 16.f * Scale : 10.f * Scale;
		const float LineW = WW + Mid + VW + 30.f * Scale;
		const float X0 = Right - LineW + Slide;
		// (A band that darkens toward the right, so the words read over smoke and fire.)
		constexpr int32 Bands = 8;
		for (int32 b = 0; b < Bands; ++b)
		{
			const float T = (b + 0.5f) / Bands;
			DrawRect(FLinearColor(0.02f, 0.018f, 0.014f, (0.25f + 0.45f * T) * A), X0 + LineW * b / Bands, Y, LineW / Bands + 0.5f, Row - 4.f * Scale);
		}
		DrawRect(FLinearColor(L.bYou ? YouC.R : 0.78f, L.bYou ? YouC.G : 0.6f, L.bYou ? YouC.B : 0.32f, 0.9f * A), Right - 3.f * Scale + Slide, Y, 3.f * Scale, Row - 4.f * Scale);
		const float TY = Y + (Row - 4.f * Scale - WH) * 0.5f;
		float X = X0 + 12.f * Scale;
		DrawText(L.Who, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), X + 1.5f * Scale, TY + 1.5f * Scale, Cond, TSz);
		DrawText(L.Who, FLinearColor(L.WhoC.R, L.WhoC.G, L.WhoC.B, A), X, TY, Cond, TSz);
		X += WW + 8.f * Scale;
		if (bKill)
		{
			const float IY = Y + (Row - 4.f * Scale - IconS) * 0.5f;
			if (Skull)
			{
				DrawTexture(Skull, X, IY, IconS, IconS, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
			}
			else
			{
				DrawRect(FLinearColor(Pale.R, Pale.G, Pale.B, 0.8f * A), X + IconS * 0.25f, IY + IconS * 0.45f, IconS * 0.5f, 2.f * Scale);
			}
			X += IconS + 8.f * Scale;
		}
		else
		{
			X += 2.f * Scale;
		}
		DrawText(L.What, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), X + 1.5f * Scale, TY + 1.5f * Scale, Cond, TSz);
		DrawText(L.What, FLinearColor(L.WhatC.R, L.WhatC.G, L.WhatC.B, A), X, TY, Cond, TSz);
		Y += Row;
	}
}

bool AZSHUD::PadInHand(const APlayerController* PC)
{
	const ULocalPlayer* LP = PC ? PC->GetLocalPlayer() : nullptr;
	const UCommonInputSubsystem* In = LP ? LP->GetSubsystem<UCommonInputSubsystem>() : nullptr;
	return In && In->GetCurrentInputType() == ECommonInputType::Gamepad;
}
