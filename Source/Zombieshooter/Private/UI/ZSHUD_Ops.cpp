// The city and the rooftop on the HUD: the clock that runs out, the man they are after, the wind and the range.
#include "UI/ZSHUD.h"
#include "Input/ZSInputSet.h"
#include "Core/ZSGameUserSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMenus.h"
#include "UI/ZSFonts.h"
#include "Weapons/ZSWeaponComponent.h"

void AZSHUD::DrawOps(const AZSGameState_Raid* GS, const AZSPlayerCharacter* Char, float Scale)
{
	if (!GS || !Canvas || !Char || GS->Phase < EZSRaidPhase::Approach || GS->Phase > EZSRaidPhase::Exfil) { return; }
	if (GS->InsertionOutTime > 0.f && AZSRaidTerrain::IsSealNight() && GetWorld()->GetTimeSeconds() - GS->InsertionOutTime < 0.7f) { return; }
	if (GS->OpsClockEnd < 0.0 && !GS->bOpsWind && GS->OpsNotes.Num() == 0 && GS->StealthLight < 0.f && !GS->Defuse.bOn) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const APlayerController* PC = GetOwningPlayerController();
	if (const AZSPlayerController* MenuPC = Cast<AZSPlayerController>(PC); MenuPC && MenuPC->IsMenuOpen()) { return; }      // (the clock and the man's description lay over the pause menu's rows)
	const UZSWeaponComponent* Gun = Char->GetWeaponComponent();
	const bool bGlass = Gun && Gun->GetADSAlpha() > 0.6f;
	UFont* Cond = ZSFonts::Condensed();
	const FLinearColor Bone(FColor(226, 221, 208)), Sand(FColor(214, 178, 110)), Red(0.86f, 0.14f, 0.07f), Green(0.42f, 0.80f, 0.42f);
	auto Size = [this, Cond](const FString& S, float Sc) { float A = 0.f, B = 0.f; GetTextSize(S, A, B, Cond, Sc); return FVector2D(A, B); };
	auto Put = [this, Cond, Scale](const FString& S, const FLinearColor& C, float X, float Y, float Sc)
	{
		DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.7f * C.A), X + 1.4f * Scale, Y + 1.6f * Scale, Cond, Sc);
		DrawText(S, C, X, Y, Cond, Sc);
	};
	// ---- The clock: top, in the middle; red and beating when it is nearly done ----
	const float ClockY = (bGlass ? 0.012f : 0.075f) * H;
	if (GS->OpsClockEnd > 0.0)
	{
		const float Left = FMath::Max(0.f, float(GS->OpsClockEnd - Now));
		const bool bLast = Left < 30.f;
		const float Beat = bLast ? 0.72f + 0.28f * FMath::Abs(FMath::Sin(float(Now) * PI)) : 1.f;
		const FString T = Left < 10.f ? FString::Printf(TEXT("%.1f"), Left) : FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt32(Left / 60.f), FMath::FloorToInt32(Left) % 60);
		const float Sc = (bGlass ? 1.5f : 2.3f) * Scale;
		const FVector2D M = Size(T, Sc);
		FLinearColor C = bLast ? Red : Bone;
		C.A = Beat;
		if (bGlass) { Put(T, C, (W - M.X) * 0.5f, ClockY, Sc); }
		if (!bGlass)
		{
			// (Dark behind it: pale letters sank into a pale sky.)
			const FVector2D Lb = Size(GS->OpsClockLabel, 0.95f * Scale);
			const float PW = FMath::Max(M.X, Lb.X) + 36.f * Scale;
			DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.55f), (W - PW) * 0.5f, ClockY - 3.f * Scale, PW, M.Y * 0.92f + Lb.Y + 8.f * Scale);
			Put(T, C, (W - M.X) * 0.5f, ClockY, Sc);
			const FVector2D L = Size(GS->OpsClockLabel, 0.95f * Scale);
			Put(GS->OpsClockLabel, bLast ? Red : Sand, (W - L.X) * 0.5f, ClockY + M.Y * 0.92f, 0.95f * Scale);
		}
	}
	// ---- Who he is: under the clock at the left ----
	if (GS->OpsNotes.Num() > 0 && !bGlass)
	{
		float Y = 0.30f * H;
		const float X = 0.026f * W;
		DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.5f), X, Y - 4.f * Scale, 292.f * Scale, (36.f + 21.f * GS->OpsNotes.Num() + (GS->OpsAreaRadius > 0.f ? 26.f : 0.f)) * Scale);
		DrawRect(Sand, X, Y + 2.f * Scale, 3.f * Scale, (24.f + 21.f * GS->OpsNotes.Num()) * Scale);
		Put(TEXT("LOOK FOR"), Sand, X + 12.f * Scale, Y, 0.95f * Scale);
		Y += 22.f * Scale;
		for (const FString& N : GS->OpsNotes) { Put(N, Bone, X + 12.f * Scale, Y, 1.05f * Scale); Y += 21.f * Scale; }
		if (GS->OpsAreaRadius > 0.f)
		{
			const float D = FVector::Dist2D(Char->GetActorLocation(), GS->OpsArea);
			const bool bIn = D < GS->OpsAreaRadius;
			Put(bIn ? FString(TEXT("YOU ARE IN THE SEARCH AREA")) : FString::Printf(TEXT("SEARCH AREA %d M AWAY"), FMath::RoundToInt32((D - GS->OpsAreaRadius) / 100.f)), bIn ? Green : Sand, X + 12.f * Scale, Y + 6.f * Scale, 0.95f * Scale);
		}
	}
	// ---- The case: its wires named where they lie, his notes beside it ----
	if (GS->Defuse.bOn)
	{
		const AZSGameState_Raid::FDefuse& D = GS->Defuse;

		for (int32 i = 0; i < D.Wires.Num(); ++i)
		{
			const AZSGameState_Raid::FDefuse::FWire& Wr = D.Wires[i];
			const FVector S = Canvas->Project(Wr.At);
			if (S.Z <= 0.f) { continue; }
			const bool bHis = i == D.Chosen;
			const FString T = Wr.Turn > 0 ? FString::Printf(TEXT("%d  OUT"), Wr.Turn) : Wr.Name;
			const FVector2D Tz = Size(T, 1.15f * Scale);
			const float X = S.X - Tz.X * 0.5f, Y = S.Y - 74.f * Scale;
			DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, bHis ? 0.9f : 0.6f), X - 9.f * Scale, Y - 3.f * Scale, Tz.X + 18.f * Scale, Tz.Y + 12.f * Scale);
			DrawRect(Wr.Turn > 0 ? FLinearColor(0.2f, 0.2f, 0.2f, 1.f) : FLinearColor(FMath::Sqrt(Wr.Colour.R), FMath::Sqrt(Wr.Colour.G), FMath::Sqrt(Wr.Colour.B), 1.f), X - 9.f * Scale, Y + Tz.Y + 5.f * Scale, Tz.X + 18.f * Scale, 4.f * Scale);
			Put(T, Wr.Turn > 0 ? FLinearColor(0.5f, 0.5f, 0.48f, 1.f) : bHis ? Bone : Sand, X, Y, 1.15f * Scale);
			if (bHis) { DrawLine(S.X - 8.f * Scale, Y + Tz.Y + 15.f * Scale, S.X, Y + Tz.Y + 24.f * Scale, Bone, 2.5f * Scale); DrawLine(S.X + 8.f * Scale, Y + Tz.Y + 15.f * Scale, S.X, Y + Tz.Y + 24.f * Scale, Bone, 2.5f * Scale); }
		}
		// (Paper: ink on a yellowed sheet, a tape across its top.)
		const FLinearColor Sheet(FColor(214, 201, 164)), Ink(FColor(38, 34, 30)), InkRed(FColor(134, 32, 22));
		const float PW = 400.f * Scale, PX = W - PW - 0.035f * W, PY = 0.085f * H, Row = 35.f * Scale, PH = 78.f * Scale + Row * D.Notes.Num() + (D.Missing > 0 ? 32.f * Scale : 0.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), PX + 5.f * Scale, PY + 6.f * Scale, PW, PH);
		DrawRect(Sheet, PX, PY, PW, PH);
		DrawRect(FLinearColor(0.75f, 0.72f, 0.58f, 0.75f), PX + PW * 0.37f, PY - 9.f * Scale, PW * 0.26f, 20.f * Scale);
		DrawText(TEXT("HIS NOTES"), InkRed, PX + 18.f * Scale, PY + 18.f * Scale, Cond, 1.2f * Scale);
		DrawRect(Ink, PX + 18.f * Scale, PY + 46.f * Scale, PW - 36.f * Scale, 1.5f * Scale);
		float NY = PY + 56.f * Scale;
		for (const AZSGameState_Raid::FDefuse::FNote& N : D.Notes) { DrawText(N.Text, Ink, PX + 18.f * Scale, NY, Cond, 1.34f * Scale); NY += Row; }
		if (D.Missing > 0) { DrawText(FString::Printf(TEXT("%d MORE PAGE%s SOMEWHERE IN THE BUILDING"), D.Missing, D.Missing == 1 ? TEXT("") : TEXT("S")), InkRed, PX + 18.f * Scale, NY + 4.f * Scale, Cond, 1.0f * Scale); }
		const FString Help = PadInHand(PC) ? FString(TEXT("D-PAD   CHOOSE        RT   CUT        B   STEP BACK")) : FString::Printf(TEXT("%s  %s   CHOOSE        LEFT MOUSE   CUT        %s   STEP BACK"), *UZSInputSet::KeyWord(TEXT("Left")), *UZSInputSet::KeyWord(TEXT("Right")), *UZSInputSet::KeyWord(TEXT("Use")));
		const FVector2D Hz = Size(Help, 1.f * Scale);
		DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.6f), (W - Hz.X) * 0.5f - 14.f * Scale, 0.90f * H - 5.f * Scale, Hz.X + 28.f * Scale, Hz.Y + 10.f * Scale);
		Put(Help, Bone, (W - Hz.X) * 0.5f, 0.90f * H, 1.f * Scale);
		const FString Bad = FString::Printf(TEXT("WRONG WIRES  %d OF 3"), D.Mistakes);
		if (D.Mistakes > 0) { const FVector2D Bz = Size(Bad, 1.05f * Scale); Put(Bad, Red, (W - Bz.X) * 0.5f, 0.15f * H, 1.05f * Scale); }      // (under the clock it cost him: lower down the words over the radio lay on it)
		if (const float Ago = float(Now - D.FlashAt); D.FlashAt > 0.0 && Ago < 0.9f) { DrawRect(FLinearColor(0.75f, 0.04f, 0.02f, (UZSGameUserSettings::Get()->bReduceFlashes ? 0.12f : 0.38f) * (1.f - Ago / 0.9f)), 0.f, 0.f, W, H); }
	}
	// ---- The lake: how well he is seen, how well he is heard, and who is about to say so ----
	if (GS->StealthLight >= 0.f)
	{
		if (!bGlass)
		{
			const float BW = 150.f * Scale, X = 0.026f * W, Y0 = 0.735f * H;
			DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.5f), X, Y0, BW + 24.f * Scale, 62.f * Scale);
			auto Bar = [&](const TCHAR* Name, float V, float Y, const FLinearColor& C)
			{
				Put(Name, Sand, X + 12.f * Scale, Y, 0.85f * Scale);
				for (int32 i = 0; i < 12; ++i) { DrawRect(i < FMath::RoundToInt32(V * 12.f) ? C : FLinearColor(1.f, 1.f, 1.f, 0.12f), X + 12.f * Scale + i * BW / 12.f, Y + 17.f * Scale, BW / 12.f - 2.f * Scale, 5.f * Scale); }
			};
			const float Lt = FMath::Clamp(GS->StealthLight, 0.f, 1.f), Ns = FMath::Clamp(GS->StealthNoise, 0.f, 1.f);
			Bar(Lt < 0.12f ? TEXT("IN THE DARK") : Lt < 0.5f ? TEXT("HALF LIGHT") : TEXT("IN THE LIGHT"), Lt, Y0 + 5.f * Scale, Lt < 0.5f ? Bone : FLinearColor(FColor(255, 206, 96)));
			Bar(TEXT("NOISE"), Ns, Y0 + 33.f * Scale, Ns < 0.6f ? Bone : Red);
		}
		if (GS->StealthKnown > 0.f && GS->StealthKnown < 1.f)
		{
			// (Under the new order or the code word, when one of them is up.)
			const double Since = GetWorld()->GetTimeSeconds();
			const bool bUnder = Since - GS->CodeWordTime < 8.5 || Since - GS->ObjectiveTime < 4.8;
			const float BW = 260.f * Scale, Y = (bUnder ? 0.285f : 0.16f) * H, X = (W - BW) * 0.5f;
			const FString T = TEXT("HE IS CALLING IT IN");
			Put(T, Red, (W - Size(T, 1.15f * Scale).X) * 0.5f, Y, 1.15f * Scale);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y + 27.f * Scale, BW, 6.f * Scale);
			DrawRect(Red, X, Y + 27.f * Scale, BW * GS->StealthKnown, 6.f * Scale);
			// (And who: "stop him" was said, and nothing showed which of fifty he was. Over his head when he is in front of you; else which way to turn.)
			const AActor* Who = GS->StealthCaller.Get();
			const APlayerController* Mine = GetOwningPlayerController();
			if (Who && Mine && Mine->PlayerCameraManager)
			{
				const FVector Eye = Mine->PlayerCameraManager->GetCameraLocation(), Top = Who->GetActorLocation() + FVector(0.0, 0.0, 112.0);
				const FVector S = Canvas->Project(Top);
				const FString Far = FString::Printf(TEXT("%d m"), FMath::RoundToInt32(FVector::Dist(Eye, Top) / 100.0));
				if (S.Z > 0.f && S.X > 0.04f * W && S.X < 0.96f * W && S.Y > 0.05f * H && S.Y < 0.95f * H)
				{
					const float R = 7.f * Scale;
					for (int32 k = 0; k < 3; ++k) { const float O = k * 1.2f * Scale; DrawLine(S.X - R, S.Y - R - O, S.X, S.Y - O, Red, 2.2f * Scale); DrawLine(S.X, S.Y - O, S.X + R, S.Y - R - O, Red, 2.2f * Scale); }
					Put(Far, Red, S.X - Size(Far, 0.9f * Scale).X * 0.5f, S.Y - R - 24.f * Scale, 0.9f * Scale);
				}
				else
				{
					const float Turn = FRotator::NormalizeAxis(float((Top - Eye).Rotation().Yaw) - Mine->PlayerCameraManager->GetCameraRotation().Yaw);
					const FString T2 = (FMath::Abs(Turn) > 130.f ? FString(TEXT("BEHIND YOU")) : Turn < 0.f ? FString(TEXT("TO YOUR LEFT")) : FString(TEXT("TO YOUR RIGHT"))) + TEXT(", ") + Far;
					Put(T2, Red, (W - Size(T2, 0.95f * Scale).X) * 0.5f, Y + 37.f * Scale, 0.95f * Scale);
				}
			}
		}
		for (int32 i = 0; i < GS->StealthMarks.Num(); ++i)
		{
			const AActor* A = GS->StealthMarks[i].Man.Get();
			const FVector S = A ? Canvas->Project(A->GetActorLocation() + FVector(0.0, 0.0, 118.0)) : FVector::ZeroVector;
			if (S.Z <= 0.f) { continue; }
			const FLinearColor C = GS->StealthMarks[i].bReady ? Green : Sand;
			const float R = 8.f * Scale;
			DrawLine(S.X, S.Y - R, S.X + R, S.Y, C, 2.f * Scale); DrawLine(S.X + R, S.Y, S.X, S.Y + R, C, 2.f * Scale);
			DrawLine(S.X, S.Y + R, S.X - R, S.Y, C, 2.f * Scale); DrawLine(S.X - R, S.Y, S.X, S.Y - R, C, 2.f * Scale);
			const FString T = GS->StealthMarks[i].bReady ? TEXT("READY") : TEXT("NO SHOT");
			Put(T, C, S.X - Size(T, 0.85f * Scale).X * 0.5f, S.Y - R - 20.f * Scale, 0.85f * Scale);
		}
	}
	// ---- The word on the man in the sights ----
	if (const float Age = float(Now - GS->OpsVerdictTime); Age >= 0.f && Age < 3.2f)
	{
		FLinearColor C = GS->OpsVerdictKind > 0 ? Red : Bone;
		C.A = FMath::Clamp(Age / 0.12f, 0.f, 1.f) * FMath::Clamp((3.2f - Age) / 0.5f, 0.f, 1.f);
		const FVector2D M = Size(GS->OpsVerdict, 1.5f * Scale);
		Put(GS->OpsVerdict, C, (W - M.X) * 0.5f, 0.70f * H, 1.5f * Scale);
	}
	// ---- The wind, as he would say it: how strong, and from which side of where he looks ----
	if (GS->bOpsWind && PC && PC->PlayerCameraManager)
	{
		const FVector Look = PC->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D(), Right(-Look.Y, Look.X, 0.0);
		const double Ahead = GS->OpsWind | Look, Side = GS->OpsWind | Right, Speed = GS->OpsWind.Size2D();
		const float X = bGlass ? W - 0.105f * W : W - 0.075f * W, Y = bGlass ? 0.43f * H : 0.30f * H, R = 27.f * Scale;
		// (The arrow is the way it blows, seen from above with his front at the top.)
		const FVector2D D = Speed > 0.05 ? FVector2D(Side, -Ahead) / Speed : FVector2D(0.0, 0.0), N(-D.Y, D.X), C(X, Y);
		if (!bGlass) { DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.55f), X - 62.f * Scale, Y - R - 10.f * Scale, 124.f * Scale, 2.f * R + 70.f * Scale); }
		for (int32 i = 0; i < 40; ++i)
		{
			const float A0 = 2.f * PI * i / 40.f, A1 = 2.f * PI * (i + 1) / 40.f;
			DrawLine(X + R * FMath::Cos(A0), Y + R * FMath::Sin(A0), X + R * FMath::Cos(A1), Y + R * FMath::Sin(A1), FLinearColor(Bone.R, Bone.G, Bone.B, 0.35f), 1.3f * Scale);
		}
		const FVector2D Tip = C + D * R * 0.86f, Tail = C - D * R * 0.80f, B1 = Tip - D * 11.f * Scale + N * 7.f * Scale, B2 = Tip - D * 11.f * Scale - N * 7.f * Scale;
		DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, Sand, 2.6f * Scale);
		DrawLine(B1.X, B1.Y, Tip.X, Tip.Y, Sand, 2.6f * Scale);
		DrawLine(B2.X, B2.Y, Tip.X, Tip.Y, Sand, 2.6f * Scale);
		auto Mid = [&](const FString& S, const FLinearColor& Col, float AtY, float Sc) { Put(S, Col, X - Size(S, Sc).X * 0.5f, AtY, Sc); };
		Mid(FString::Printf(TEXT("%.1f M/S"), Speed), Bone, Y + R + 7.f * Scale, 1.1f * Scale);
		Mid(FMath::Abs(Side) < 0.4 ? FString(TEXT("NO CROSSWIND")) : FString::Printf(TEXT("%.1f TO THE %s"), FMath::Abs(Side), Side > 0.0 ? TEXT("RIGHT") : TEXT("LEFT")), Sand, Y + R + 30.f * Scale, 0.95f * Scale);
		// ---- The rangefinder, in the glass only ----
		if (bGlass)
		{
			const float LX = 0.105f * W;
			auto MidL = [&](const FString& S, const FLinearColor& Col, float AtY, float Sc) { Put(S, Col, LX - Size(S, Sc).X * 0.5f, AtY, Sc); };
			MidL(TEXT("RANGE"), Sand, 0.395f * H, 0.95f * Scale);
			MidL(GS->OpsRange > 1.f ? FString::Printf(TEXT("%d M"), FMath::RoundToInt32(GS->OpsRange)) : FString(TEXT("- - -")), Bone, 0.415f * H, 1.7f * Scale);
			if (GS->bOpsHold && GS->OpsRange > 1.f)
			{
				const double Wd = GS->OpsHold.Y;
				MidL(FString::Printf(TEXT("HOLD %.1f %s"), FMath::Abs(GS->OpsHold.X), GS->OpsHold.X >= 0.0 ? TEXT("HIGH") : TEXT("LOW")), Green, 0.465f * H, 1.05f * Scale);
				MidL(FMath::Abs(Wd) < 0.05 ? FString(TEXT("NO WIND HOLD")) : FString::Printf(TEXT("AND %.1f %s"), FMath::Abs(Wd), Wd > 0.0 ? TEXT("LEFT") : TEXT("RIGHT")), Green, 0.487f * H, 1.05f * Scale);
			}
		}
	}
}

void AZSHUD::DrawXP(const AZSGameState_Raid* GS, float Scale)
{
	const UZSProfileSubsystem* Prof = UZSProfileSubsystem::Get(this);
	if (!GS || !Canvas || !Prof || GS->Phase < EZSRaidPhase::Approach || GS->Phase > EZSRaidPhase::Exfil) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	UFont* Cond = ZSFonts::Condensed();
	const FLinearColor Bone(FColor(226, 221, 208)), Sand(FColor(214, 178, 110));
	auto Size = [this, Cond](const FString& S, float Sc) { float A = 0.f, B = 0.f; GetTextSize(S, A, B, Cond, Sc); return FVector2D(A, B); };
	auto Put = [this, Cond, Scale](const FString& S, FLinearColor C, float Al, float X, float Y, float Sc)
	{
		C.A *= Al;
		DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.75f * C.A), X + 1.4f * Scale, Y + 1.6f * Scale, Cond, Sc);
		DrawText(S, C, X, Y, Cond, Sc);
	};
	// ---- A man down: what it was worth, small, beside the middle and below it, gone in a second and a half ----
	if (const float Age = float(Now - GS->XPPopTime); Age >= 0.f && Age < 1.7f)
	{
		const float Al = FMath::Clamp(Age / 0.08f, 0.f, 1.f) * FMath::Clamp((1.7f - Age) / 0.5f, 0.f, 1.f);
		Put(FString::Printf(TEXT("+%d XP"), GS->XPPop), Sand, Al, W * 0.5f + 62.f * Scale, H * 0.5f + 34.f * Scale - 8.f * Scale * FMath::Min(Age, 1.f), 1.15f * Scale);
	}
	// ---- A new level: under the compass, over the fight and never in front of it ----
	const float Age = float(Now - GS->LevelTime), Long = GS->bNewRank ? 5.2f : 4.f;
	if (Age < 0.f || Age > Long || GS->LevelMade <= 0) { return; }
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.28f, 0.f, 1.f), 3.f), Al = In * FMath::Clamp((Long - Age) / 0.6f, 0.f, 1.f);
	const bool bClock = GS->OpsClockEnd > 0.0;
	// (Under the code word and the new objective, when one of them is up: a boss down brings all three.)
	const bool bWords = Now - GS->CodeWordTime < 8.5 || (Now - GS->ObjectiveTime < 4.8 && !GS->bAlarm);
	const float PW = 430.f * Scale, PH = 96.f * Scale, X = (W - PW) * 0.5f, Y = (bWords && GS->StealthKnown > 0.f && GS->StealthKnown < 1.f ? 0.362f : bWords ? 0.285f : GS->StealthKnown > 0.f && GS->StealthKnown < 1.f ? 0.236f : bClock ? 0.165f : 0.095f) * H - 10.f * Scale * (1.f - In);
	DrawRect(FLinearColor(0.012f, 0.014f, 0.018f, 0.62f * Al), X, Y, PW, PH);
	DrawRect(FLinearColor(Sand.R, Sand.G, Sand.B, Al), X + PW * 0.5f * (1.f - In), Y, PW * In, 2.5f * Scale);
	const FString Head = GS->bNewRank ? TEXT("LEVEL UP  -  PROMOTED") : TEXT("LEVEL UP");
	const FString Lv = FString::Printf(TEXT("%d"), GS->LevelMade);
	// The level's number on the left, in a box of its own; the rank beside it.
	const FVector2D Ls = Size(Lv, 3.f * Scale);
	DrawRect(FLinearColor(Sand.R, Sand.G, Sand.B, 0.16f * Al), X + 10.f * Scale, Y + 12.f * Scale, 72.f * Scale, 72.f * Scale);
	Put(Lv, Bone, Al, X + 46.f * Scale - Ls.X * 0.5f, Y + 48.f * Scale - Ls.Y * 0.5f, 3.f * Scale);
	const float Tx = X + 98.f * Scale;
	Put(Head, Sand, Al, Tx, Y + 10.f * Scale, 1.25f * Scale);
	const FString Rank = ZSSealMenus::RankName(GS->LevelMade);
	Put(Rank, Bone, Al, Tx, Y + 32.f * Scale, 1.35f * Scale);
	const int32 NextAt = ZSSealMenus::NextRankLevel(GS->LevelMade);
	const TArray<FString> Opens = Prof->GetPrestige() == 0 ? ZSSealProgress::OpensAt(GS->LevelMade) : TArray<FString>();
	if (Opens.Num() > 0) { Put(TEXT("OPEN TO BUY: ") + Opens[0] + (Opens.Num() > 1 ? FString::Printf(TEXT(" AND %d MORE"), Opens.Num() - 1) : FString()), Bone, 0.75f * Al, Tx, Y + 57.f * Scale, 0.85f * Scale); }
	else if (NextAt > 0) { Put(FString::Printf(TEXT("NEXT: %s AT LEVEL %d"), ZSSealMenus::RankName(NextAt), NextAt), Bone, 0.62f * Al, Tx, Y + 57.f * Scale, 0.85f * Scale); }
	const float Bw = PW - 110.f * Scale, Full = FMath::Clamp(float(Prof->GetLevelXP()) / FMath::Max(1, Prof->GetXPToNextLevel()), 0.f, 1.f);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.16f * Al), Tx, Y + 80.f * Scale, Bw, 4.f * Scale);
	DrawRect(FLinearColor(Sand.R, Sand.G, Sand.B, Al), Tx, Y + 80.f * Scale, Bw * Full * In, 4.f * Scale);
}
