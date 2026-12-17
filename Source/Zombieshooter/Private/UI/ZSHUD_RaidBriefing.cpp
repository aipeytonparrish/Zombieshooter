// The commander's briefing: what, where, how, who with. Three pages and a map of the compound drawn from its own plan.

#include "UI/ZSHUD.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Engine/Canvas.h"

namespace
{
	struct FBriefPage
	{
		const TCHAR* Head;
		const TCHAR* Paras[5];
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
			TEXT("When he is confirmed, move to the extraction point two hundred metres east of the compound. Mule comes back for you there."),
			TEXT("Code words:  AMBER, dismounted.  BRASS, at the wall.  COPPER, inside.  JACKPOT, Broker confirmed.  DELTA, moving to extraction.  EMBER, out.") } },
		{ TEXT("YOUR TEAM"), {
			TEXT("You are Kestrel One. Mako, Brick and Doc go where you go and shoot what you shoot. They call what they see: listen to them."),
			TEXT("Your orders to them:  1 follow me.  2 hold here.  3 move up to where I am looking.  4 breach where I am looking."),
			TEXT("Their rifles kill as fast as yours. Four or five hits and you are finished, and nobody is coming to pick you up. A guard goes down to three or four rounds, fewer to the head."),
			TEXT("So use the walls. Lean round a corner with Q and E before you step past it. Aim to steady the camera. A quiet approach buys you the first shots; the first loud one wakes the whole compound."),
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
	const FBriefPage& Page = GPages[PageIndex];

	// ---- Head ----
	const float X0 = W * 0.07f, ColW = W * 0.40f;
	float Y = H * 0.10f;
	DrawText(TEXT("O P E R A T I O N   E M B E R   T I D E"), Dim, X0, Y, Cond, 1.1f * Scale);
	DrawText(TEXT("BRIEFING     ANCHOR TO KESTREL     18:10 LOCAL"), FLinearColor(Dim.R, Dim.G, Dim.B, 0.6f), X0, Y + 26.f * Scale, Cond, 0.9f * Scale);
	Y += 70.f * Scale;
	DrawRect(Amber, X0, Y + 6.f * Scale, 4.f * Scale, 44.f * Scale);
	DrawText(Page.Head, Bone, X0 + 18.f * Scale, Y, Display, 2.0f * Scale);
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
	for (const TCHAR* Para : Page.Paras)
	{
		if (!Para || Budget <= 0)
		{
			break;
		}
		TArray<FString> Words;
		FString(Para).ParseIntoArray(Words, TEXT(" "), true);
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

	// ---- The map: the compound from above, north up ----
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
	DrawText(PageIndex + 1 < AZSGameState_Raid::BriefingPages ? TEXT("ENTER / A     next") : TEXT("ENTER / A     mount up"), FLinearColor(Bone.R, Bone.G, Bone.B, Blink), X0, H * 0.885f, Cond, 1.15f * Scale);
	DrawText(FString::Printf(TEXT("%d / %d"), PageIndex + 1, AZSGameState_Raid::BriefingPages), FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f), X0 + ColW - 40.f * Scale, H * 0.885f, Cond, 1.0f * Scale);
}

float AZSHUD::RaidBriefingPageLength(int32 PageIndex)
{
	int32 Chars = 0;
	for (const TCHAR* Para : GPages[FMath::Clamp(PageIndex, 0, AZSGameState_Raid::BriefingPages - 1)].Paras)
	{
		Chars += Para ? FCString::Strlen(Para) + 1 : 0;
	}
	return Chars / 75.f;
}
