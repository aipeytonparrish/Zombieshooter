// The SEAL mission's own part of the HUD: what the team is doing, what was said on the radio, and how it ended.

#include "UI/ZSHUD.h"
#include "UI/ZSFonts.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Combat/ZSHealthComponent.h"
#include "Engine/Canvas.h"

static TAutoConsoleVariable<int32> CVarRaidBodyCamOverlay(TEXT("zs.Raid.BodyCamOverlay"), 1,
	TEXT("Raid: the small body-camera stamp top right (REC, call sign, clock). 0 = off."));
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
			DrawText(TEXT("SOUTHERN AFGHANISTAN"), FLinearColor(Bone.R, Bone.G, Bone.B, TitleA), W * 0.07f, H * 0.70f, Display, 1.7f * Scale);
			DrawText(TEXT("18:38 LOCAL     OPERATION EMBER TIDE"), FLinearColor(Amber.R, Amber.G, Amber.B, TitleA), W * 0.07f, H * 0.70f + 58.f * Scale, Cond, 1.1f * Scale);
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
		DrawRect(FLinearColor(Head.R, Head.G, Head.B, A), W * 0.5f - 220.f * Scale, H * 0.165f, 440.f * Scale, 3.f * Scale);
		DrawCentered(TEXT("O P E R A T I O N   E M B E R   T I D E"), H * 0.11f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
		DrawCentered(bWon ? TEXT("MISSION COMPLETE") : TEXT("MISSION FAILED"), H * 0.18f, Display, 3.0f * Scale, FLinearColor(Head.R, Head.G, Head.B, A));
		DrawCentered(GS->EndReason.ToString(), H * 0.305f, Body, 1.25f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));

		// The debrief: what happened to the mission on the left, what happened to the team on the right.
		const FZSRaidTally& Ty = GS->Tally;
		auto Clock = [](float Seconds)
		{
			const int32 S = FMath::Max(FMath::RoundToInt32(Seconds), 0);
			return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
		};
		TArray<TPair<FString, FString>> Left, Right;
		Left.Emplace(TEXT("TIME ON THE GROUND"), Clock(GS->MissionTime));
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

		Right.Emplace(TEXT("KESTREL ONE"), !bWon ? FString(TEXT("DOWN")) : (Ty.HitsTaken == 0 ? FString(TEXT("HOME, NOT A SCRATCH"))
			: FString::Printf(TEXT("HOME, HIT %d TIME%s"), Ty.HitsTaken, Ty.HitsTaken == 1 ? TEXT("") : TEXT("S"))));
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			const TCHAR* Fine = bWon ? TEXT("HOME") : TEXT("STILL UP");
			Right.Emplace(Mate.Name, Mate.Status == FZSRaidMate::Lost ? FString(TEXT("LOST")) : (Mate.Status == FZSRaidMate::Down ? FString(TEXT("DOWN, CARRIED OUT"))
				: (Mate.TimesDown == 0 ? FString(Fine) : FString::Printf(TEXT("%s, SHOT DOWN %s"), Fine, Mate.TimesDown == 1 ? TEXT("ONCE") : TEXT("TWICE")))));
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
		const float ColW = FMath::Min(W * 0.36f, 620.f * Scale), Gap = 70.f * Scale, RowH = 41.f * Scale, Top = H * 0.385f;
		auto Column = [&](const TCHAR* Heading, const TArray<TPair<FString, FString>>& Rows, float X)
		{
			DrawText(Heading, FLinearColor(Head.R, Head.G, Head.B, A), X, Top, Cond, 1.1f * Scale);
			DrawRect(FLinearColor(Dim.R, Dim.G, Dim.B, 0.35f * A), X, Top + 30.f * Scale, ColW, 1.f);
			float Y = Top + 44.f * Scale;
			for (const TPair<FString, FString>& Row : Rows)
			{
				float VW, VH;
				GetTextSize(Row.Value, VW, VH, Cond, 1.35f * Scale);
				DrawText(Row.Key, FLinearColor(Dim.R, Dim.G, Dim.B, A * 0.9f), X, Y, Cond, 1.15f * Scale);
				DrawText(Row.Value, FLinearColor(Bone.R, Bone.G, Bone.B, A), X + ColW - VW, Y - 3.f * Scale, Cond, 1.35f * Scale);
				Y += RowH;
			}
		};
		Column(TEXT("THE MISSION"), Left, W * 0.5f - Gap * 0.5f - ColW);
		Column(TEXT("KESTREL"), Right, W * 0.5f + Gap * 0.5f);
		if (!GS->Verdict.IsEmpty())
		{
			const float VY = Top + 44.f * Scale + FMath::Max(Left.Num(), Right.Num()) * RowH + 26.f * Scale;
			float WW, WH, LW, LH;
			GetTextSize(TEXT("ANCHOR:  "), WW, WH, Cond, 1.3f * Scale);
			GetTextSize(GS->Verdict, LW, LH, Body, 1.3f * Scale);
			// (One line, made smaller if the screen is narrow: never off the edges.)
			const float Fit = FMath::Min(1.f, W * 0.94f / FMath::Max(WW + LW, 1.f));
			WW *= Fit;
			LW *= Fit;
			const float VA = A * FMath::Clamp((Now - GS->EndTime - 2.2f) / 0.8f, 0.f, 1.f);
			DrawText(TEXT("ANCHOR:  "), FLinearColor(Amber.R, Amber.G, Amber.B, VA), W * 0.5f - (WW + LW) * 0.5f, VY, Cond, 1.3f * Scale * Fit);
			DrawText(GS->Verdict, FLinearColor(Bone.R, Bone.G, Bone.B, VA), W * 0.5f - (WW + LW) * 0.5f + WW, VY, Body, 1.3f * Scale * Fit);
		}
		if (Now - GS->EndTime > 2.5f)
		{
			DrawCentered(TEXT("ENTER / A   back to the bunker          R / Y   go again"), H * 0.9f, Cond, 1.1f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, A));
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
	if (GS->Phase == EZSRaidPhase::Exfil && (GS->bMuleWaiting || GS->MuleEta > 0.f))
	{
		// (Where the truck is: on its way, or waiting.)
		float OW, OH;
		GetTextSize(GS->Objective.ToString().ToUpper(), OW, OH, Cond, 1.3f * Scale);
		Text(GS->bMuleWaiting ? FString(TEXT("MULE IS WAITING")) : FString::Printf(TEXT("MULE %d S OUT"), FMath::CeilToInt32(GS->MuleEta / 5.f) * 5), X0 + 30.f * Scale + OW, Y + 25.f * Scale, Cond, 1.0f * Scale, Amber);
	}
	if (GS->bObjectivePoint)
	{
		DrawWorldMarker(GS->ObjectivePoint, GS->ObjectiveLabel.ToString(), Amber, Scale, true);
	}

	// ---- The squad: its standing order, each man, and a marker where they were sent ----
	const FLinearColor Red(FColor(206, 70, 54));
	const APlayerController* CamPC = GetOwningPlayerController();
	const FVector CamAt = CamPC && CamPC->PlayerCameraManager ? CamPC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FRotator CamRot = CamPC && CamPC->PlayerCameraManager ? CamPC->PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
	if (GS->SquadTotal > 0)
	{
		float SY = Y + 62.f * Scale;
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
			Text(TEXT("K E S T R E L"), X0 + 14.f * Scale, SY + 2.f * Scale, Cond, 0.9f * Scale, Dim);
			Text(OrderName, X0 + 132.f * Scale, SY - 2.f * Scale, Cond, 1.15f * Scale, bFresh ? Amber : Bone);
		}
		else
		{
			Text(TEXT("K E S T R E L   -   NOBODY LEFT"), X0 + 14.f * Scale, SY, Cond, 0.95f * Scale, Red);
		}
		SY += 30.f * Scale;
		static const TCHAR* StatusNames[] = { TEXT("ON YOU"), TEXT("HOLDING"), TEXT("MOVING"), TEXT("IN CONTACT"), TEXT("IN COVER"), TEXT("RELOADING"), TEXT("DOWN"), TEXT("LOST") };
		for (const FZSRaidMate& Mate : GS->Mates)
		{
			const bool bHot = Mate.Status == FZSRaidMate::Contact || Mate.Status == FZSRaidMate::InCover || Mate.Status == FZSRaidMate::Reloading;
			const FLinearColor Pip = !Mate.bUp ? Red : (bHot ? Amber : Bone);
			DrawRect(Pip, X0 + 14.f * Scale, SY + 8.f * Scale, 7.f * Scale, 7.f * Scale);
			Text(Mate.Name, X0 + 30.f * Scale, SY, Cond, 1.1f * Scale, Mate.bUp ? Bone : FLinearColor(Red.R, Red.G, Red.B, 0.9f));
			// (How hurt he is: a short bar that empties.)
			const float BX = X0 + 100.f * Scale, BW = 64.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), BX, SY + 9.f * Scale, BW, 5.f * Scale);
			DrawRect(Mate.Health < 0.4f ? Red : Bone, BX, SY + 9.f * Scale, BW * Mate.Health, 5.f * Scale);
			const FString StatusText = Mate.Status == FZSRaidMate::Down ? FString::Printf(TEXT("DOWN  %d S"), FMath::CeilToInt32(Mate.BleedLeft)) : FString(StatusNames[FMath::Min<int32>(Mate.Status, FZSRaidMate::Lost)]);
			Text(StatusText, BX + BW + 12.f * Scale, SY + 1.f * Scale, Cond, 0.95f * Scale, !Mate.bUp ? Red : (bHot ? Amber : Dim));
			SY += 25.f * Scale;

			// Over his head, when he is near: who that is. Down: where he lies.
			if (CamPC && CVarRaidSquadTags.GetValueOnGameThread() != 0)
			{
				// (Where he is this frame: the squad's own record is only refreshed five times a second.)
				const FVector MateAt = Mate.bUp && Mate.Man.IsValid() ? Mate.Man->GetActorLocation() : Mate.Where;
				const float Dist = FVector::Dist(CamAt, MateAt);
				FVector2D P;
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
					const float A = FMath::Clamp((4500.f - Dist) / 1500.f, 0.f, 1.f) * 0.8f;
					float TW, TH;
					GetTextSize(Mate.Name, TW, TH, Cond, 0.95f * Scale);
					Text(Mate.Name, P.X - TW * 0.5f, P.Y - TH - 8.f * Scale, Cond, 0.95f * Scale, FLinearColor(Bone.R, Bone.G, Bone.B, A));
					DrawTri(FVector2D(P.X - 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X + 5.f * Scale, P.Y - 7.f * Scale), FVector2D(P.X, P.Y), FLinearColor(Bone.R, Bone.G, Bone.B, A));
				}
			}
		}
		if (GS->SquadUp > 0)
		{
			Text(TEXT("1 FOLLOW    2 HOLD    3 MOVE UP    4 BREACH"), X0 + 14.f * Scale, SY + 8.f * Scale, Cond, 0.9f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.7f));
			if (GS->SquadOrder == EZSRaidOrder::MoveUp || GS->SquadOrder == EZSRaidOrder::Breach)
			{
				DrawWorldMarker(GS->OrderPoint + FVector(0.f, 0.f, 60.f), GS->SquadOrder == EZSRaidOrder::Breach ? TEXT("BREACH") : TEXT("MOVE"), Bone, Scale * 0.8f, false);
			}
		}
	}

	// ---- The compass: a tape across the top, with the objective and the squad's order on it ----
	if (CamPC)
	{
		const float CX = W * 0.5f, CY = 30.f * Scale, Half = 290.f * Scale, Span = 70.f;   // (70 degrees each side)
		const float Heading = FRotator::NormalizeAxis(CamRot.Yaw);   // world yaw 0 is north (+X), 90 east (+Y)
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.28f), CX - Half - 12.f * Scale, CY - 6.f * Scale, Half * 2.f + 24.f * Scale, 38.f * Scale);
		static const TCHAR* Points[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		for (int32 Deg = 0; Deg < 360; Deg += 15)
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
		DrawTri(FVector2D(CX - 5.f * Scale, CY - 7.f * Scale), FVector2D(CX + 5.f * Scale, CY - 7.f * Scale), FVector2D(CX, CY - 1.f * Scale), Amber);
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
			DrawCentered(SinceAlarm < 5.f ? TEXT("C O M P O U N D   A L E R T E D") : (bLock ? TEXT("L O C K D O W N") : TEXT("A L E R T E D")), CY + 40.f * Scale, Cond, (SinceAlarm < 5.f ? 1.2f : 0.95f) * Scale, FLinearColor(Red.R, Red.G, Red.B, Flash));
		}
		else if (GS->bSpotted)
		{
			DrawCentered(TEXT("S P O T T E D"), CY + 40.f * Scale, Cond, 0.95f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.9f));
		}
		else if (GS->AlarmStage == 1)
		{
			DrawCentered(TEXT("S U S P I C I O U S"), CY + 40.f * Scale, Cond, 0.95f * Scale, FLinearColor(Amber.R, Amber.G, Amber.B, 0.85f));
		}
		else if (GS->Phase == EZSRaidPhase::Approach)
		{
			DrawCentered(TEXT("U N D E T E C T E D"), CY + 40.f * Scale, Cond, 0.95f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, 0.8f));
		}
	}

	// ---- The body camera's stamp, top right ----
	if (CVarRaidBodyCamOverlay.GetValueOnGameThread() != 0)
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
			if (FVector::DistSquared(Tin, CamAt) < FMath::Square(4500.f))
			{
				DrawWorldMarker(Tin + FVector(0.f, 0.f, 60.f), TEXT("AMMUNITION"), FLinearColor(Bone.R, Bone.G, Bone.B, 0.85f), Scale, false);
			}
		}
	}
	if (GS->HelpProgress > 0.f)
	{
		const float BW = 320.f * Scale, BH = 8.f * Scale, BX = W * 0.5f - BW * 0.5f, BY = H * 0.62f;
		DrawCentered(GS->HelpLabel, BY - 30.f * Scale, Cond, 1.1f * Scale, Bone);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY, BW, BH);
		DrawRect(Amber, BX, BY, BW * GS->HelpProgress, BH);
	}
	else if ((GS->Phase == EZSRaidPhase::Confirm || GS->Phase == EZSRaidPhase::Exfil) && GS->ConfirmProgress > 0.f)
	{
		const float BW = 320.f * Scale, BH = 8.f * Scale, BX = W * 0.5f - BW * 0.5f, BY = H * 0.62f;
		DrawCentered(GS->ProgressLabel.IsEmpty() ? FString(TEXT("CONFIRMING TARGET")) : GS->ProgressLabel, BY - 30.f * Scale, Cond, 1.1f * Scale, Bone);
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
