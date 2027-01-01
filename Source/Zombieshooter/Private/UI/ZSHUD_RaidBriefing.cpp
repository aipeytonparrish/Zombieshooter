// The commander's briefing: what, where, how, who with. Three pages and a map of the compound drawn from its own plan.

#include "UI/ZSHUD.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "War/ZSWar.h"
#include "War/ZSWarLayout.h"
#include "War/ZSWarTown.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarHudBriefFit(TEXT("zs.Hud.BriefFit"), 1.5f,
	TEXT("1947 brief (round 6): the read-out's words grow to fill the panel, from 1.2 up to this times the screen's scale (a short page reads big, a long one stays at 1.2). 1.2 = always the round-5 size."));

namespace
{
	struct FBriefPage
	{
		const TCHAR* Head;
		const TCHAR* Paras[6];
	};
	const FBriefPage GPages[AZSGameState_Raid::BriefingPages] = {
		{ TEXT("SITUATION"), {
			TEXT("Kestrel, this is Anchor. Listen up."),
			TEXT("The Sarab Network runs rifles and rockets across the southern desert to anyone who pays. The man who built it is known to us only as the Broker. We have never had a face. Tonight we have a place."),
			TEXT("He is at a walled compound in the dunes, and he is not alone: about thirty-five of his men hold it. Rifles on the walls, a sentry in each tower, his own guard in the main house with him."),
			TEXT("He moves again at first light. This is the one chance we get."),
			nullptr } },
		{ TEXT("MISSION"), {
			TEXT("Go in, find the Broker, and make sure he does not leave. Confirm it with your own eyes. Then get your team out."),
			TEXT("Mule drops you a hundred and twenty-five metres south of the gate at dusk, behind the ridge. There are three ways through the wall: the main gate in the south wall, a hole in the west wall, and a back door in the north wall, east end."),
			TEXT("He will be in the main house on the north side, upper floor. One stair, outside, on its west face."),
			TEXT("There is a village outside the south-west corner, a few families, and some of its men work inside the walls. They are not his. Identify before you fire: kill a civilian and the operation is over."),
			TEXT("When he is confirmed, move to the extraction point two hundred metres east of the compound. Mule comes back for you there."),
			TEXT("Code words:  AMBER, dismounted.  BRASS, at the wall.  COPPER, inside.  JACKPOT, Broker confirmed.  DELTA, moving to extraction.  EMBER, out.") } },
		{ TEXT("YOUR TEAM"), {
			TEXT("You are Kestrel One. Mako, Brick and Doc go where you go and shoot what you shoot. They call what they see: listen to them."),
			TEXT("Your orders to them:  1 follow me.  2 hold here.  3 move up to where I am looking.  4 breach where I am looking."),
			TEXT("Their rifles kill as fast as yours. Four or five hits and you are finished, and nobody is coming to pick you up. A guard goes down to three or four rounds, fewer to the head."),
			TEXT("So use the walls. Lean round a corner with Q or E (left or right on the D-pad) before you step past it: press once to stay there, again to stand straight. Aim to steady the camera. A quiet approach buys you the first shots; the first loud one wakes the whole compound."),
			TEXT("Good hunting, Kestrel. Anchor out.") } } };
}

void AZSHUD::DrawRaidBriefing(const AZSGameState_Raid* GS, float Scale)
{
	if (!GS || !Canvas)
	{
		return;
	}
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float Now = GetWorld()->GetTimeSeconds();
	if (AZSRaidTerrain::IsSealTheatre())
	{
		DrawSealOrders(Now - GS->BriefingPageTime, (Now - GS->BriefingPageTime) / FMath::Max(0.1f, GS->BriefingPageReadTime));
		return;
	}
	// (Laid out for 16:9; on a narrower screen everything shrinks so the page still clears the map.)
	Scale *= FMath::Clamp((W / FMath::Max(H, 1.f)) / 1.6f, 0.6f, 1.f);
	const FLinearColor Amber(FColor(232, 176, 82));
	const FLinearColor Bone(FColor(226, 221, 208));
	const FLinearColor Dim(0.72f, 0.70f, 0.66f, 0.9f);
	const FLinearColor Red(FColor(206, 70, 54));
	UFont* Display = ZSFonts::Display();
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();

	DrawRect(FLinearColor(0.003f, 0.003f, 0.004f, 1.f), 0.f, 0.f, W, H);
	const int32 PageIndex = FMath::Clamp(GS->BriefingPage, 0, AZSGameState_Raid::BriefingPages - 1);
	// (1947's pages come from the game state - ZSWar::Briefing - the SEAL mission's are written out above.)
	const bool bWar = GS->bWar && GS->WarBriefParas.IsValidIndex(PageIndex);
	FString PageHead;
	TArray<FString> PageParas;
	if (bWar)
	{
		PageHead = GS->WarBriefHeads.IsValidIndex(PageIndex) ? GS->WarBriefHeads[PageIndex] : FString();
		PageParas = GS->WarBriefParas[PageIndex];
	}
	else
	{
		PageHead = GPages[PageIndex].Head;
		for (const TCHAR* Para : GPages[PageIndex].Paras)
		{
			if (Para) { PageParas.Add(Para); }
		}
	}

	// 1947 in the Bionic 47 look: the same pages, on the pack's plates (see DrawWarBriefingB47).
	if (bWar && IsB47Hud())
	{
		DrawWarBriefingB47(GS, PageIndex, PageHead, PageParas, Scale);
		return;
	}

	// ---- Head ----
	const float X0 = W * 0.07f, ColW = W * 0.40f;
	float Y = H * 0.10f;
	{
		FString Spaced;
		for (int32 i = 0; i < GS->OperationName.Len(); ++i)
		{
			Spaced.AppendChar(GS->OperationName[i]);
			if (i + 1 < GS->OperationName.Len()) { Spaced.AppendChar(TEXT(' ')); }
		}
		DrawText(Spaced, Dim, X0, Y, Cond, 1.1f * Scale);
	}
	DrawText(bWar ? FString::Printf(TEXT("BRIEFING     %s TO %s     OCTOBER 1947"), *GS->HQName, *GS->TeamName) : FString(TEXT("BRIEFING     ANCHOR TO KESTREL     18:10 LOCAL")),
		FLinearColor(Dim.R, Dim.G, Dim.B, 0.6f), X0, Y + 26.f * Scale, Cond, 0.9f * Scale);
	Y += 70.f * Scale;
	DrawRect(Amber, X0, Y + 6.f * Scale, 4.f * Scale, 44.f * Scale);
	DrawText(PageHead, Bone, X0 + 18.f * Scale, Y, Display, 2.0f * Scale);
	Y += 84.f * Scale;

	// ---- The page, read out a line at a time (word-wrapped to the column) ----
	const float Since = Now - GS->BriefingPageTime;
	const float CharsPerSecond = 75.f;
	int32 Budget = FMath::FloorToInt32(FMath::Max(Since, 0.f) * CharsPerSecond);
	const float Size = 1.25f * Scale;
	float SpaceW, LineH;
	GetTextSize(TEXT("a a"), SpaceW, LineH, Body, Size);
	float AW, AH;
	GetTextSize(TEXT("aa"), AW, AH, Body, Size);
	SpaceW -= AW;
	LineH = FMath::Max(LineH, AH) * 1.32f;
	for (const FString& Para : PageParas)
	{
		if (Budget <= 0)
		{
			break;
		}
		TArray<FString> Words;
		Para.ParseIntoArray(Words, TEXT(" "), true);
		float X = 0.f;
		FString Line;
		for (const FString& Word : Words)
		{
			if (Budget <= 0)
			{
				break;
			}
			const FString Shown = Word.Left(Budget);
			Budget -= Word.Len() + 1;
			float WW, WH;
			GetTextSize(Word, WW, WH, Body, Size);
			if (X + WW > ColW && X > 0.f)
			{
				DrawText(Line, Bone, X0, Y, Body, Size);
				Y += LineH;
				Line.Reset();
				X = 0.f;
			}
			Line += Shown + TEXT(" ");
			X += WW + SpaceW;
		}
		if (!Line.IsEmpty())
		{
			DrawText(Line, Bone, X0, Y, Body, Size);
			Y += LineH;
		}
		Y += LineH * 0.55f;
	}

	// ---- 1947: the village from above, north up ----
	if (bWar)
	{
		DrawWarBriefingMap(GS, PageIndex, Scale);
	}
	// ---- The map: the compound from above, north up ----
	else
	{
		const float MX = W * 0.74f, MY = H * 0.46f;
		const float K = FMath::Min(H * 0.64f, W * 0.40f) / (ZSRaidLayout::CompoundHalfX * 2.f + 2600.f);   // (room for the ground outside the wall)
		auto SX = [&](float WorldY) { return MX + WorldY * K; };
		auto SY = [&](float WorldX) { return MY - WorldX * K; };
		auto Box = [&](float X0w, float X1w, float Y0w, float Y1w, const FLinearColor& Fill, const FLinearColor& Edge)
		{
			const float L = SX(Y0w), R = SX(Y1w), T = SY(X1w), B = SY(X0w);
			DrawRect(Fill, L, T, R - L, B - T);
			DrawRect(Edge, L, T, R - L, 2.f);
			DrawRect(Edge, L, B - 2.f, R - L, 2.f);
			DrawRect(Edge, L, T, 2.f, B - T);
			DrawRect(Edge, R - 2.f, T, 2.f, B - T);
		};
		auto Label = [&](const FString& Text, float WorldX, float WorldY, const FLinearColor& Colour, float TextSize, bool bBelow = false)
		{
			float TW, TH;
			GetTextSize(Text, TW, TH, Cond, TextSize * Scale);
			DrawText(Text, Colour, SX(WorldY) - TW * 0.5f, SY(WorldX) + (bBelow ? 6.f * Scale : -TH * 0.5f), Cond, TextSize * Scale);
		};
		const float HX = ZSRaidLayout::CompoundHalfX, HY = ZSRaidLayout::CompoundHalfY;
		const FLinearColor Ground(0.022f, 0.019f, 0.015f, 1.f), WallC(Bone.R, Bone.G, Bone.B, 0.85f), Roof(0.07f, 0.058f, 0.045f, 1.f), RoofEdge(Bone.R, Bone.G, Bone.B, 0.45f);
		Box(-HX, HX, -HY, HY, Ground, WallC);
		for (const FZSRaidMapShape& Shape : AZSRaidCompound::MapShapes())
		{
			const bool bHouse = Shape.Kind == 2;
			Box(Shape.Min.X, Shape.Max.X, Shape.Min.Y, Shape.Max.Y, bHouse ? FLinearColor(0.16f, 0.09f, 0.02f, 1.f) : (Shape.Kind == 3 ? FLinearColor(0.14f, 0.025f, 0.02f, 1.f) : Roof), bHouse ? Amber : (Shape.Kind == 3 ? Red : RoofEdge));
			if (!Shape.Label.IsEmpty())
			{
				Label(Shape.Label, (Shape.Min.X + Shape.Max.X) * 0.5f, (Shape.Min.Y + Shape.Max.Y) * 0.5f, bHouse ? Amber : (Shape.Kind == 3 ? Red : Dim), bHouse ? 1.05f : 0.85f);
			}
		}
		// The three ways in: gaps in the wall, marked.
		auto Gap = [&](float WX0, float WX1, float WY0, float WY1, const TCHAR* Name, float LX, float LY)
		{
			const float L = SX(WY0) - 3.f, R = SX(WY1) + 3.f, T = SY(WX1) - 3.f, B = SY(WX0) + 3.f;
			DrawRect(Ground, L, T, R - L, B - T);
			DrawRect(Amber, L, T, R - L, B - T);
			Label(Name, LX, LY, Amber, 0.95f);
		};
		Gap(-HX, -HX, -260.f, 260.f, TEXT("MAIN GATE"), -HX - 330.f, 0.f);
		Gap(-1500.f, -1180.f, -HY, -HY, TEXT("HOLE IN THE WALL"), -1340.f, -HY - 900.f);
		Gap(HX, HX, 1490.f, 1660.f, TEXT("BACK DOOR"), HX + 330.f, 1575.f);
		// North, the way in, the way out.
		Label(TEXT("N"), HX + 1050.f, -HY - 600.f, Bone, 1.2f);
		DrawRect(Bone, SX(-HY - 600.f) - 1.f, SY(HX + 900.f), 2.f, 28.f * Scale);
		Label(TEXT("MULE DROPS YOU HERE, 125 M SOUTH"), -HX - 1050.f, 0.f, Bone, 0.95f);
		DrawRect(FLinearColor(Bone.R, Bone.G, Bone.B, 0.6f), SX(0.f) - 1.f, SY(-HX - 420.f), 2.f, 520.f * K);
		Label(TEXT("EXTRACTION"), ZSRaidLayout::Extraction.X + 450.f, HY + 1150.f, Bone, 0.95f);
		Label(TEXT("<  VILLAGE: CIVILIANS"), -HX - 500.f, -HY - 150.f, FLinearColor(0.55f, 0.78f, 1.f, 0.9f), 0.9f);
		Label(TEXT("200 M EAST  >"), ZSRaidLayout::Extraction.X, HY + 1150.f, FLinearColor(Bone.R, Bone.G, Bone.B, 0.7f), 0.9f);
		// What is asked of him on this page.
		const TCHAR* Caption = PageIndex == 0 ? TEXT("THE COMPOUND.  ABOUT 35 GUARDS.  A SENTRY IN EACH TOWER.") : (PageIndex == 1 ? TEXT("THE BROKER: MAIN HOUSE, UPPER FLOOR.  THREE WAYS IN.") : TEXT("FOUR OF YOU.  THIRTY-SIX OF THEM."));
		float TW, TH;
		GetTextSize(Caption, TW, TH, Cond, 0.95f * Scale);
		DrawText(Caption, Dim, MX - TW * 0.5f, H * 0.885f, Cond, 0.95f * Scale);
	}

	// ---- Foot ----
	const bool bRead = Since >= GS->BriefingPageReadTime;
	const float Blink = bRead ? 0.65f + 0.35f * FMath::Abs(FMath::Sin(GetWorld()->GetRealTimeSeconds() * 2.6f)) : 0.5f;
	DrawText(PageIndex + 1 < AZSGameState_Raid::BriefingPages ? TEXT("ENTER / A     next") : (bWar ? TEXT("ENTER / A     drop") : TEXT("ENTER / A     mount up")), FLinearColor(Bone.R, Bone.G, Bone.B, Blink), X0, H * 0.885f, Cond, 1.15f * Scale);
	DrawText(FString::Printf(TEXT("%d / %d"), PageIndex + 1, AZSGameState_Raid::BriefingPages), FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f), X0 + ColW - 40.f * Scale, H * 0.885f, Cond, 1.0f * Scale);
}

float AZSHUD::RaidBriefingPageLength(int32 PageIndex, const AZSGameState_Raid* GS)
{
	int32 Chars = 0;
	if (GS && GS->bWar && GS->WarBriefParas.IsValidIndex(PageIndex))
	{
		for (const FString& Para : GS->WarBriefParas[PageIndex])
		{
			Chars += Para.Len() + 1;
		}
		return Chars / 75.f;
	}
	for (const TCHAR* Para : GPages[FMath::Clamp(PageIndex, 0, AZSGameState_Raid::BriefingPages - 1)].Paras)
	{
		Chars += Para ? FCString::Strlen(Para) + 1 : 0;
	}
	return Chars / 75.f;
}

void AZSHUD::DrawWarBriefingB47(const AZSGameState_Raid* GS, int32 PageIndex, const FString& PageHead, const TArray<FString>& PageParas, float Scale)
{
	// The owner, 20 Dec: the mission briefs rebuilt with the new UI so the words, the art and the plates read as one.
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float K = Scale;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Real = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	const FLinearColor Amber(FColor(232, 176, 82));
	const FLinearColor Cream(FColor(238, 226, 198));
	const FLinearColor Dim(0.72f, 0.70f, 0.66f, 0.9f);
	const FLinearColor Alarm(FColor(226, 86, 64));
	auto WithA = [](FLinearColor C, float A) { C.A *= A; return C; };
	UFont* Display = ZSFonts::Display();
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	const EZSWarSide Mine = EZSWarSide(GS->WarSide);
	const bool bReich = Mine == EZSWarSide::Reich;
	const FLinearColor Theirs = ZSWar::SideColor(ZSWar::Enemy(Mine));
	auto TextW = [this](const FString& S, UFont* F, float Sz) { float TW = 0.f, TH = 0.f; GetTextSize(S, TW, TH, F, Sz); return FVector2D(TW, TH); };
	auto Spaced = [](const FString& S) { FString O; for (int32 i = 0; i < S.Len(); ++i) { O.AppendChar(S[i]); if (i + 1 < S.Len()) { O.AppendChar(TEXT(' ')); } } return O; };

	// The backdrop: the pack's war painting, dark, drifting slowly from side to side; darker under the words.
	DrawRect(FLinearColor(0.003f, 0.003f, 0.004f, 1.f), 0.f, 0.f, W, H);
	if (UTexture2D* Bg = B47(TEXT("T_B47_BG_Loading")))
	{
		float DW = W * 1.1f, DH = DW * 9.f / 16.f;
		if (DH < H * 1.1f) { DH = H * 1.1f; DW = DH * 16.f / 9.f; }
		const float T = 0.5f + 0.5f * FMath::Sin(Real * 0.078f);
		DrawTexture(Bg, -(DW - W) * T, -(DH - H) * 0.5f, DW, DH, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.30f, 0.28f, 0.27f, 1.f), BLEND_Opaque);
	}
	constexpr int32 Bands = 16;
	for (int32 i = 0; i < Bands; ++i)
	{
		const float F = static_cast<float>(i) / Bands;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.66f * (1.f - F)), W * 0.56f * F, 0.f, W * 0.56f / Bands + 1.f, H);
	}
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), 0.f, H * 0.93f, W, H * 0.07f);

	// ---- Head: the side's emblem, the operation, who briefs whom ----
	const float X0 = W * 0.055f;
	float TX = X0;
	const float HeadY = H * 0.045f;
	if (UTexture2D* Em = B47(bReich ? TEXT("T_B47_Emblem_Axis") : TEXT("T_B47_Emblem_Allies")))
	{
		const float EH = 66.f * K, EW = EH * 2.8f;
		DrawTexture(Em, X0 - 14.f * K, HeadY - 6.f * K, EW, EH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
		TX = X0 - 14.f * K + EW + 8.f * K;
	}
	DrawText(Spaced(GS->OperationName), Amber, TX, HeadY + 2.f * K, Cond, 1.25f * K);
	DrawText(FString::Printf(TEXT("BRIEFING   /   %s TO %s   /   %s   /   OCTOBER 1947"), *GS->HQName, *GS->TeamName, *GS->WarTerritoryName.ToUpper()),
		WithA(Dim, 0.85f), TX, HeadY + 32.f * K, Cond, 0.85f * K);

	// ---- The pages as tabs: the one being read lit ----
	const float TabY = H * 0.155f, TabW = 238.f * K, TabH = 50.f * K;
	for (int32 i = 0; i < AZSGameState_Raid::BriefingPages; ++i)
	{
		const bool bOn = i == PageIndex;
		const float X = X0 + i * (TabW + 10.f * K);
		const float L = bOn ? 1.f : 0.48f;
		DrawNine(B47(TEXT("T_B47_Tab_Header")), X, TabY, TabW, TabH, 120.f, 60.f, 120.f, 60.f, TabH / 226.f, FLinearColor(L, L, L, bOn ? 1.f : 0.9f));
		const FString Lb = FString::Printf(TEXT("%d   %s"), i + 1, GS->WarBriefHeads.IsValidIndex(i) ? *GS->WarBriefHeads[i].ToUpper() : TEXT(""));
		const FVector2D Sz = TextW(Lb, Cond, 0.92f * K);
		DrawText(Lb, bOn ? Amber : WithA(Dim, 0.75f), X + (TabW - Sz.X) * 0.5f, TabY + (TabH - Sz.Y) * 0.5f, Cond, 0.92f * K);
	}

	// ---- The page, read out on a riveted panel ----
	const float PX = X0, PY = TabY + TabH + 22.f * K, PW = W * 0.415f, PH = H * 0.855f - PY;
	DrawNine(B47(TEXT("T_B47_Panel_Dialog")), PX - 14.f * K, PY - 12.f * K, PW + 28.f * K, PH + 24.f * K, 118.f, 118.f, 118.f, 118.f, 0.17f * K, FLinearColor(1.f, 1.f, 1.f, 0.97f));
	const float IX = PX + 34.f * K, IW = PW - 68.f * K;
	float Y = PY + 26.f * K;
	DrawRect(Amber, IX, Y + 7.f * K, 4.f * K, 40.f * K);
	DrawText(PageHead.ToUpper(), Cream, IX + 16.f * K, Y, Display, 1.65f * K);
	Y += 70.f * K;
	const float Since = Now - GS->BriefingPageTime;
	int32 Budget = FMath::FloorToInt32(FMath::Max(Since, 0.f) * 75.f);
	float YMax = PY + PH - 24.f * K;

	// ---- The page in a few lines, at the foot of the panel: what is at stake, what to do (numbered as on the map),
	// the orders. The words and the map agree. ----
	{
		struct FKey { FString Tag; FString Text; FLinearColor Col; };
		TArray<FKey> Keys;
		FString KeyHead;
		const FLinearColor OursC = FMath::Lerp(ZSWar::SideColor(Mine), Cream, 0.25f);
		const FLinearColor TheirsC = FMath::Lerp(Theirs, Cream, 0.25f);
		if (PageIndex == 0)
		{
			KeyHead = TEXT("WHAT IS AT STAKE");
			Keys.Add({ TEXT("WIN"), FString::Printf(TEXT("THEY LOSE %d%% OF %s"), FMath::RoundToInt32(ZSWar::WinTake()), *GS->WarTerritoryName.ToUpper()), OursC });
			Keys.Add({ TEXT("LOSE"), FString::Printf(TEXT("THEY WIN %d%% BACK  -  AT 100%% THEY STRIKE YOUR NEAREST GROUND"), FMath::RoundToInt32(ZSWar::LossGive())), TheirsC });
			Keys.Add({ TEXT("LIVES"), GS->WarReinforcements > 0 ? FString::Printf(TEXT("%d MEN TO SEND IN AFTER YOU"), GS->WarReinforcements) : FString(TEXT("ONE  -  GO DOWN AND THE MISSION IS LOST")), GS->WarReinforcements > 0 ? Cream : Alarm });
		}
		else if (PageIndex == 1)
		{
			KeyHead = TEXT("OBJECTIVES");
			for (int32 i = 0; i < GS->WarChecklist.Num() && i < 5; ++i)
			{
				Keys.Add({ FString::Printf(TEXT("%d"), i + 1), GS->WarChecklist[i].Key.ToUpper(), Cream });
			}
			if (Keys.Num() == 0)
			{
				// (Before the drop the mission's checklist is still empty - the box was missing from this page: the map's
				// four numbered marks, in words.)
				Keys.Add({ TEXT("1"), FString::Printf(TEXT("PUT %d OF THEM DOWN  -  ANYWHERE"), GS->WarQuota), Cream });
				Keys.Add({ TEXT("2"), TEXT("KILL THEIR COMMANDER WHEN HE COMES OUT"), Cream });
				Keys.Add({ TEXT("3"), TEXT("TAKE THE INTEL OFF HIS BODY"), Cream });
				Keys.Add({ TEXT("4"), TEXT("THE LANDING ZONE  -  GET OUT AND GET PAID"), Cream });
			}
		}
		else if (PageIndex == 2)
		{
			KeyHead = TEXT("ORDERS");
			Keys.Add({ TEXT("1"), TEXT("FOLLOW ME"), Cream });
			Keys.Add({ TEXT("2"), TEXT("HOLD"), Cream });
			Keys.Add({ TEXT("3"), TEXT("MOVE UP TO WHERE I AM LOOKING"), Cream });
			Keys.Add({ TEXT("4"), TEXT("BREACH WHERE I AM LOOKING"), Cream });
		}
		if (Keys.Num() > 0)
		{
			const float RowH = 38.f * K, KS = 0.98f * K;
			const float KH = 44.f * K + Keys.Num() * RowH;
			const float KY = PY + PH - 26.f * K - KH;
			const float Fade = FMath::Clamp((Since - 0.3f) / 0.6f, 0.f, 1.f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.32f * Fade), IX - 12.f * K, KY, IW + 24.f * K, KH);
			DrawRect(WithA(Amber, 0.55f * Fade), IX - 12.f * K, KY, IW + 24.f * K, 2.f * K);
			DrawText(Spaced(KeyHead), WithA(Amber, Fade), IX, KY + 10.f * K, Cond, 0.86f * K);
			float RY = KY + 40.f * K;
			for (const FKey& Key : Keys)
			{
				// The tag on a small lit plate (a number as on the map, or WIN / LOSE), then the line.
				const FVector2D TS = TextW(Key.Tag, Cond, KS);
				const float PlW = FMath::Max(TS.X + 18.f * K, 34.f * K), PlH = 28.f * K;
				DrawRect(WithA(FLinearColor(0.16f, 0.12f, 0.06f, 1.f), 0.9f * Fade), IX, RY, PlW, PlH);
				DrawRect(WithA(Amber, 0.7f * Fade), IX, RY + PlH - 2.f * K, PlW, 2.f * K);
				DrawText(Key.Tag, WithA(Amber, Fade), IX + (PlW - TS.X) * 0.5f, RY + (PlH - TS.Y) * 0.5f, Cond, KS);
				const FVector2D LS = TextW(Key.Text, Cond, KS);
				DrawText(Key.Text, WithA(Key.Col, Fade), IX + PlW + 14.f * K, RY + (PlH - LS.Y) * 0.5f, Cond, KS);
				RY += RowH;
			}
			YMax = KY - 16.f * K;
		}
	}
	// (Round 6, zs.Hud.BriefFit: the words as big as the room under the heading allows, 1.2 up to zs.Hud.BriefFit times the
	// screen's scale - the second and third pages are short, and read small in a tall empty panel at 1440p.)
	float Size = 1.2f * K;   // (1.06 left half the panel empty and the words small - 20 Dec)
	{
		const float MaxSize = FMath::Max(1.2f, CVarHudBriefFit.GetValueOnGameThread()) * K;
		auto HeightAt = [&](float Sz)
		{
			const float Sp = TextW(TEXT("a a"), Body, Sz).X - TextW(TEXT("aa"), Body, Sz).X;
			const float LH = TextW(TEXT("Ag"), Body, Sz).Y * 1.34f;
			float HTot = 0.f;
			for (const FString& Para : PageParas)
			{
				TArray<FString> Words;
				Para.ParseIntoArray(Words, TEXT(" "), true);
				float X = 0.f;
				int32 Lines = Words.Num() > 0 ? 1 : 0;
				for (const FString& Word : Words)
				{
					const float WW = TextW(Word, Body, Sz).X;
					if (X + WW > IW && X > 0.f) { ++Lines; X = 0.f; }
					X += WW + Sp;
				}
				HTot += Lines * LH + LH * 0.5f;
			}
			return HTot;
		};
		for (float Sz = MaxSize; Sz > Size + 0.01f * K; Sz -= 0.1f * K)
		{
			if (Y + HeightAt(Sz) <= YMax) { Size = Sz; break; }
		}
	}
	const float SpaceW = TextW(TEXT("a a"), Body, Size).X - TextW(TEXT("aa"), Body, Size).X;
	const float LineH = TextW(TEXT("Ag"), Body, Size).Y * 1.34f;
	for (const FString& Para : PageParas)
	{
		if (Budget <= 0 || Y > YMax)
		{
			break;
		}
		TArray<FString> Words;
		Para.ParseIntoArray(Words, TEXT(" "), true);
		float X = 0.f;
		FString Line;
		for (const FString& Word : Words)
		{
			if (Budget <= 0)
			{
				break;
			}
			const FString Shown = Word.Left(Budget);
			Budget -= Word.Len() + 1;
			const float WW = TextW(Word, Body, Size).X;
			if (X + WW > IW && X > 0.f)
			{
				DrawText(Line, Cream, IX, Y, Body, Size);
				Y += LineH;
				Line.Reset();
				X = 0.f;
				if (Y > YMax) { break; }   // (never into the key points under it)
			}
			Line += Shown + TEXT(" ");
			X += WW + SpaceW;
		}
		if (!Line.IsEmpty())
		{
			DrawText(Line, Cream, IX, Y, Body, Size);
			Y += LineH;
		}
		Y += LineH * 0.5f;
	}

	// ---- The rules of this mission, as lit chips under the panel ----
	{
		struct FChip { const TCHAR* Icon; FString Text; FLinearColor Col; };
		const int32 Lives = GS->WarReinforcements;
		const FChip Chips[] = {
			{ TEXT("T_B47_Stat_Health"), Lives <= 0 ? FString(TEXT("ONE LIFE  -  DIE AND IT FAILS")) : FString::Printf(TEXT("%d REINFORCEMENTS"), Lives), Lives <= 0 ? Alarm : Cream },
			{ TEXT("T_B47_Stat_Time"), FString(TEXT("8 - 15 MINUTES")), Cream },
			{ TEXT("T_B47_Stat_Kills"), FString::Printf(TEXT("THEY HOLD IT AT %d%%"), FMath::RoundToInt32(GS->WarStrengthStart)), FMath::Lerp(Theirs, Cream, 0.3f) } };
		float CX = PX;
		const float CY = H * 0.885f, IS = 38.f * K;
		for (const FChip& C : Chips)
		{
			if (UTexture2D* Ic = B47(C.Icon))
			{
				DrawTexture(Ic, CX, CY - IS * 0.5f, IS, IS, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
			}
			const FVector2D Sz = TextW(C.Text, Cond, 0.9f * K);
			DrawText(C.Text, C.Col, CX + IS + 8.f * K, CY - Sz.Y * 0.5f, Cond, 0.9f * K);
			CX += IS + 8.f * K + Sz.X + 30.f * K;
		}
	}

	// ---- The way on: a lit plate, its lamp amber while the page is read out, green once it is ----
	{
		const bool bRead = Since >= GS->BriefingPageReadTime;
		const bool bLast = PageIndex + 1 >= AZSGameState_Raid::BriefingPages;
		const float BW = 268.f * K, BH = 58.f * K, BX = W * 0.945f - BW, BY = H * 0.885f - BH * 0.5f;
		const float Glow = bRead ? 0.75f + 0.25f * FMath::Abs(FMath::Sin(Real * 2.6f)) : 0.6f;
		DrawNine(B47(TEXT("T_B47_Button_Normal")), BX, BY, BW, BH, 100.f, 70.f, 100.f, 70.f, BH / 263.f, FLinearColor(Glow, Glow, Glow, 1.f));
		if (UTexture2D* Lamp = B47(bRead ? TEXT("T_B47_Lamp_Green") : TEXT("T_B47_Lamp_Amber")))
		{
			const float LH2 = BH * 0.62f, LW2 = LH2 * 152.f / 239.f;
			DrawTexture(Lamp, BX + 20.f * K, BY + (BH - LH2) * 0.5f, LW2, LH2, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, bRead ? Glow : 0.8f), BLEND_Translucent);
		}
		const FString Go = bLast ? TEXT("ENTER / A     DROP") : TEXT("ENTER / A     NEXT");
		const FVector2D Sz = TextW(Go, Cond, 1.0f * K);
		DrawText(Go, WithA(Cream, bRead ? 1.f : 0.6f), BX + 46.f * K + (BW - 60.f * K - Sz.X) * 0.5f, BY + (BH - Sz.Y) * 0.5f, Cond, 1.0f * K);
		const FString Pg = FString::Printf(TEXT("%d / %d"), PageIndex + 1, AZSGameState_Raid::BriefingPages);
		const FVector2D PSz = TextW(Pg, Cond, 0.95f * K);
		DrawText(Pg, WithA(Dim, 0.8f), BX - PSz.X - 16.f * K, BY + (BH - PSz.Y) * 0.5f, Cond, 0.95f * K);
	}

	// ---- The town from above, in a lamp-lit frame ----
	DrawWarBriefingMap(GS, PageIndex, Scale);
}

void AZSHUD::DrawWarBriefingMap(const AZSGameState_Raid* GS, int32 PageIndex, float Scale)
{
	// The old town from above: the street, the squares, what stands and what has fallen (as AZSWarTown built it),
	// and where everything in the mission is.
	using namespace ZSWarLayout;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const FLinearColor Amber(FColor(232, 176, 82));
	const FLinearColor Bone(FColor(226, 221, 208));
	const FLinearColor Dim(0.72f, 0.70f, 0.66f, 0.9f);
	const EZSWarSide Mine = EZSWarSide(GS->WarSide);
	const FLinearColor Ours = ZSWar::SideColor(Mine), Theirs = ZSWar::SideColor(ZSWar::Enemy(Mine));
	UFont* Cond = ZSFonts::Condensed();
	const bool bB47 = IsB47Hud();
	const float Real = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	const float MX = W * (bB47 ? 0.725f : 0.74f), MY = H * (bB47 ? 0.43f : 0.465f);
	const float K = FMath::Min(H * (bB47 ? 0.68f : 0.74f) / 40000.f, W * 0.40f / 24000.f);
	const float CX = -1000.f, CY = 0.f;   // (the middle of the picture, in the world)
	auto SX = [&](float WorldY) { return MX + (WorldY - CY) * K; };
	auto SY = [&](float WorldX) { return MY - (WorldX - CX) * K; };
	auto Label = [&](const FString& Text, float WorldX, float WorldY, const FLinearColor& Colour, float TextSize, float DY = 0.f)
	{
		float TW, TH;
		GetTextSize(Text, TW, TH, Cond, TextSize * Scale);
		DrawText(Text, Colour, SX(WorldY) - TW * 0.5f, SY(WorldX) - TH * 0.5f + DY * Scale, Cond, TextSize * Scale);
	};
	auto Box = [&](float X0, float X1, float Y0, float Y1, const FLinearColor& Fill)
	{
		const float BL = SX(Y0), BR = SX(Y1), BT = SY(X1), BB = SY(X0);
		DrawRect(Fill, BL, BT, BR - BL, BB - BT);
	};
	// The ground: the bombed town round it.
	const float GX0 = -21000.f, GX1 = 19000.f, GY = 11000.f;
	if (bB47)
	{
		// The side's lamp-lit frame round the map (its lamps lit in the side's colour; the centre is the map's own).
		const float FL = SX(-GY), FR = SX(GY), FT = SY(GX1), FB = SY(GX0);
		const float FS = 0.2f * Scale;
		DrawNine(B47(Mine == EZSWarSide::Reich ? TEXT("T_B47_Frame_Axis") : TEXT("T_B47_Frame_Allies")), FL - 46.f * Scale, FT - 30.f * Scale, FR - FL + 92.f * Scale, FB - FT + 52.f * Scale,
			240.f, 300.f, 240.f, 120.f, FS, FLinearColor::White);
	}
	Box(GX0, GX1, -GY, GY, FLinearColor(0.02f, 0.018f, 0.016f, 1.f));
	const FLinearColor Frame(Bone.R, Bone.G, Bone.B, 0.25f);
	DrawRect(Frame, SX(-GY), SY(GX1), SX(GY) - SX(-GY), 1.f);
	DrawRect(Frame, SX(-GY), SY(GX0), SX(GY) - SX(-GY), 1.f);
	DrawRect(Frame, SX(-GY), SY(GX1), 1.f, SY(GX0) - SY(GX1));
	DrawRect(Frame, SX(GY), SY(GX1), 1.f, SY(GX0) - SY(GX1));
	// The streets and squares, paler.
	// (In the Bionic 47 look the plan is inked in the pack's sepia and brass: the streets warm and paler than the blocks, the
	// blocks dark with amber edges - it read as flat grey blocks, a review, 20 Dec.)
	const FLinearColor Street = bB47 ? FLinearColor(0.115f, 0.085f, 0.05f, 1.f) : FLinearColor(0.085f, 0.08f, 0.072f, 1.f);
	Box(RowsSouth - 900.f, CathedralX - 1800.f, -StreetHalfWidth, StreetHalfWidth, Street);
	Box(SquareSouthX, SquareNorthX, -SquareHalfY, SquareHalfY, Street);
	Box(RowsNorth, CathedralX - 1800.f, -PlazaHalfY, PlazaHalfY, Street);
	for (const float X : { CrossSouthX, CrossNorthX })
	{
		Box(X - CrossHalfWidth, X + CrossHalfWidth, -8000.f, 8000.f, Street);
	}
	// What stands (filled, edged), what is gutted (edged), what has fallen (hatched brown).
	const FLinearColor Edge = bB47 ? FLinearColor(0.91f, 0.69f, 0.32f, 0.42f) : FLinearColor(Bone.R, Bone.G, Bone.B, 0.5f);
	const FLinearColor Standing = bB47 ? FLinearColor(0.05f, 0.042f, 0.03f, 1.f) : FLinearColor(0.1f, 0.09f, 0.08f, 1.f);
	const FLinearColor Gutted = bB47 ? FLinearColor(0.028f, 0.024f, 0.02f, 1.f) : FLinearColor(0.05f, 0.045f, 0.04f, 1.f);
	for (const FZSTownPrint& P : AZSWarTown::GetPrints())
	{
		const float X0 = FMath::Max(P.Box.Min.X, GX0), X1 = FMath::Min(P.Box.Max.X, GX1);
		const float Y0 = FMath::Max(P.Box.Min.Y, -GY), Y1 = FMath::Min(P.Box.Max.Y, GY);
		if (X1 <= X0 || Y1 <= Y0)
		{
			continue;
		}
		const float BL = SX(Y0), BR = SX(Y1), BT = SY(X1), BB = SY(X0);
		if (P.Kind == 2)
		{
			DrawRect(bB47 ? FLinearColor(0.26f, 0.1f, 0.04f, 0.5f) : FLinearColor(0.16f, 0.1f, 0.06f, 0.55f), BL, BT, BR - BL, BB - BT);
			continue;
		}
		DrawRect(P.Kind == 0 ? Standing : Gutted, BL, BT, BR - BL, BB - BT);
		const FLinearColor E = P.Kind == 0 ? Edge : FLinearColor(Edge.R, Edge.G, Edge.B, 0.28f);
		DrawRect(E, BL, BT, BR - BL, 1.5f);
		DrawRect(E, BL, BB - 1.5f, BR - BL, 1.5f);
		DrawRect(E, BL, BT, 1.5f, BB - BT);
		DrawRect(E, BR - 1.5f, BT, 1.5f, BB - BT);
		if (!P.Name.IsEmpty())
		{
			Label(P.Name, (X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, Dim, 0.7f);
		}
	}
	Label(TEXT("MARKET SQUARE"), (SquareSouthX + SquareNorthX) * 0.5f, -SquareHalfY + 900.f, FLinearColor(Dim.R, Dim.G, Dim.B, 0.55f), 0.65f);
	// A mark: a ring with a word beside it.
	const bool bReichSide = Mine == EZSWarSide::Reich;
	// (In the Bionic 47 look each mark is the pack's own token or marker; the one this page is about pulses.)
	auto Mark = [&](const FVector2D& At, const FString& Text, const FLinearColor& Colour, float Size, bool bBelow, const TCHAR* Icon = nullptr, bool bPulse = false)
	{
		const float PX = SX(At.Y), PY = SY(At.X), Rr = 9.f * Scale;
		UTexture2D* const Tex = bB47 && Icon ? B47(Icon) : nullptr;
		if (bPulse && bB47)
		{
			const float P = FMath::Fmod(Real, 1.6f) / 1.6f;
			const float R2 = (16.f + 26.f * P) * Scale;
			for (int32 i = 0; i < 24; ++i)
			{
				const float A0 = i / 24.f * UE_TWO_PI, A1 = (i + 1) / 24.f * UE_TWO_PI;
				DrawLine(PX + R2 * FMath::Cos(A0), PY + R2 * FMath::Sin(A0), PX + R2 * FMath::Cos(A1), PY + R2 * FMath::Sin(A1), FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f * (1.f - P)), 2.f * Scale);
			}
		}
		if (Tex)
		{
			const float IH = 34.f * Scale, IW = IH * static_cast<float>(Tex->GetSizeX()) / FMath::Max(1.f, static_cast<float>(Tex->GetSizeY()));
			DrawTexture(Tex, PX - IW * 0.5f, PY - IH * 0.5f, IW, IH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
			Label(Text, At.X, At.Y, Colour, Size, bBelow ? 30.f : -30.f);
			return;
		}
		for (int32 i = 0; i < 16; ++i)
		{
			const float A0 = i / 16.f * UE_TWO_PI, A1 = (i + 1) / 16.f * UE_TWO_PI;
			DrawLine(PX + Rr * FMath::Cos(A0), PY + Rr * FMath::Sin(A0), PX + Rr * FMath::Cos(A1), PY + Rr * FMath::Sin(A1), Colour, 2.f * Scale);
		}
		DrawRect(Colour, PX - 2.5f * Scale, PY - 2.5f * Scale, 5.f * Scale, 5.f * Scale);
		Label(Text, At.X, At.Y, Colour, Size, bBelow ? 22.f : -22.f);
	};
	const bool bMission = PageIndex >= 1;
	// Where their reinforcements will come down (under the marks): the pack's arrow in their colour, pointing in.
	for (const FVector2D& In : { ReinforceNorth, ReinforceEast })
	{
		const FVector2D To = In + (FVector2D(3000.f, 0.f) - In).GetSafeNormal() * 3500.f;
		UTexture2D* const Arrow = bB47 ? B47(bReichSide ? TEXT("T_B47_Arrow_Allies") : TEXT("T_B47_Arrow_Axis")) : nullptr;
		if (Arrow)
		{
			const FVector2D P0(SX(In.Y), SY(In.X)), P1(SX(To.Y), SY(To.X));
			const FVector2D D = P1 - P0;
			const float AW = FMath::Clamp(D.Size(), 40.f * Scale, 80.f * Scale), AH = AW * 317.f / 512.f;
			const FVector2D Mid = (P0 + P1) * 0.5f;
			DrawTexture(Arrow, Mid.X - AW * 0.5f, Mid.Y - AH * 0.5f, AW, AH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.92f), BLEND_Translucent, 1.f, false,
				FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), FVector2D(0.5f, 0.5f));
		}
		else
		{
			DrawLine(SX(In.Y), SY(In.X), SX(To.Y), SY(To.X), FLinearColor(Theirs.R, Theirs.G, Theirs.B, 0.8f), 2.f * Scale);
		}
		Label(TEXT("THEIR DROPS"), In.X, In.Y, FLinearColor(Theirs.R, Theirs.G, Theirs.B, 0.85f), 0.75f, bB47 ? -30.f : -18.f);
	}
	const TCHAR* OurInf = bReichSide ? TEXT("T_B47_Token_Axis_Infantry") : TEXT("T_B47_Token_Allies_Infantry");
	const TCHAR* TheirGun = bReichSide ? TEXT("T_B47_Token_Allies_Artillery") : TEXT("T_B47_Token_Axis_Artillery");
	const TCHAR* OurFlag = bReichSide ? TEXT("T_B47_Flag_Axis") : TEXT("T_B47_Flag_Allies");
	Mark(DropZone, TEXT("YOU DROP HERE"), Ours, 0.9f, true, OurInf, PageIndex == 0);
	Mark(Checkpoint + FVector2D(-1500.f, 0.f), TEXT("THE GATE"), Amber, 0.85f, true, TEXT("T_B47_Marker_Objective"), PageIndex == 1);
	Mark(FlakA, TEXT("FLAK"), Theirs, 0.85f, false, TheirGun);
	Mark(FlakB, TEXT("FLAK"), Theirs, 0.85f, false, TheirGun);
	Mark(LandingZone, bMission ? TEXT("4  LANDING ZONE") : TEXT("LANDING ZONE"), Ours, 0.85f, true, OurFlag, PageIndex == 2);
	if (bMission)
	{
		if (bB47)
		{
			Mark(FVector2D(5200.f, 0.f), TEXT("1  HUNT THEM"), Amber, 0.85f, false, TEXT("T_B47_Marker_Battle"));
		}
		else
		{
			Label(TEXT("1  HUNT THEM"), 5200.f, 0.f, Amber, 0.85f);
		}
	}
	// North.
	Label(TEXT("N"), GX1 - 900.f, -GY + 1200.f, Bone, 1.2f);
	DrawRect(Bone, SX(-GY + 1200.f) - 1.f, SY(GX1 - 1700.f), 2.f, 26.f * Scale);
	if (bB47)
	{
		// A reconnaissance plate under glass: faint scan lines, and a bright line sweeping down it every five seconds.
		const float FL = SX(-GY), FR = SX(GY), FT = SY(GX1), FB = SY(GX0);
		for (float LY = FT; LY < FB; LY += 4.f * Scale)
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.16f), FL, LY, FR - FL, 1.f);
		}
		const float SweepY = FT + (FB - FT) * (FMath::Fmod(Real, 5.f) / 5.f);
		for (int32 i = 0; i < 10; ++i)
		{
			DrawRect(FLinearColor(0.47f, 0.92f, 0.59f, 0.022f * (10 - i)), FL, SweepY - i * 3.f * Scale, FR - FL, 3.f * Scale);
		}
		DrawRect(FLinearColor(0.6f, 1.f, 0.7f, 0.28f), FL, SweepY, FR - FL, 1.5f * Scale);
	}
	// What is asked of him on this page.
	const FString Caption = GS->WarBriefCaptions.IsValidIndex(PageIndex) ? GS->WarBriefCaptions[PageIndex] : FString();
	float TW, TH;
	GetTextSize(Caption, TW, TH, Cond, 0.95f * Scale);
	DrawText(Caption, bB47 ? Amber : Dim, MX - TW * 0.5f, bB47 ? SY(GX0) + 34.f * Scale : H * 0.885f, Cond, 0.95f * Scale);
}
