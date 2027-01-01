// The city and the rooftop on the HUD: the clock that runs out, the man they are after, the wind and the range.
#include "UI/ZSHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSGameMode_Raid.h"
#include "UI/ZSFonts.h"
#include "Weapons/ZSWeaponComponent.h"

void AZSHUD::DrawOps(const AZSGameState_Raid* GS, const AZSPlayerCharacter* Char, float Scale)
{
	if (!GS || !Canvas || !Char || GS->Phase < EZSRaidPhase::Approach || GS->Phase > EZSRaidPhase::Exfil) { return; }
	if (GS->OpsClockEnd < 0.0 && !GS->bOpsWind && GS->OpsNotes.Num() == 0) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const APlayerController* PC = GetOwningPlayerController();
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
