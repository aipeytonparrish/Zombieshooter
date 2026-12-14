#include "UI/ZSHUD.h"
#include "Profile/ZSLoot.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerCharacter.h"
#include "Core/ZSGameUserSettings.h"
#include "Combat/ZSHealthComponent.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Interaction/ZSInteractionComponent.h"
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Player/ZSPlayerController.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Core/ZSCharacterCatalog.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Zombies/ZSZombieBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "UI/ZSFonts.h"
#include "World/ZSLootItem.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Core/ZSValuableCatalog.h"

namespace
{
	const FLinearColor HudWhite(0.95f, 0.95f, 0.95f, 0.9f);
	const FLinearColor HudShadow(0.f, 0.f, 0.f, 0.6f);
	const FLinearColor KillRed(1.f, 0.15f, 0.1f, 1.f);
	const FLinearColor HeadGold(1.f, 0.8f, 0.2f, 1.f);

	// Left 4 Dead health colours.
	FLinearColor HealthColor(float Frac)
	{
		if (Frac > 0.4f) { return FLinearColor(0.36f, 0.85f, 0.3f, 1.f); }
		if (Frac > 0.24f) { return FLinearColor(0.96f, 0.8f, 0.2f, 1.f); }
		return FLinearColor(0.95f, 0.18f, 0.12f, 1.f);
	}
	const FLinearColor PlateTint(0.025f, 0.025f, 0.025f, 0.78f);
	const FLinearColor LabelColor(0.86f, 0.82f, 0.72f, 0.95f);

	FText FireModeText(EZSFireMode Mode)
	{
		switch (Mode)
		{
		case EZSFireMode::Auto:  return NSLOCTEXT("ZS", "Auto", "AUTO");
		case EZSFireMode::Burst: return NSLOCTEXT("ZS", "Burst", "BURST");
		default:                 return NSLOCTEXT("ZS", "Semi", "SEMI");
		}
	}
}

void AZSHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwningPawn());
	// Everything is authored for 1080p and scaled to the actual resolution.
	const float Scale = Canvas->ClipY / 1080.f;
	if (const UZSWeaponComponent* WC = Char ? Char->GetWeaponComponent() : nullptr)
	{
		const AZSWeaponBase* Cur = WC->GetCurrentWeapon();
		if (Cur && Cur->bScopeOverlay && Cur->IsScopedView())
		{
			DrawScopeOverlay(Scale);
		}
	}
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	AZSBunkerGameMode* Bunker = GetWorld()->GetAuthGameMode<AZSBunkerGameMode>();
	if (Char && !Bunker)
	{
		DrawHealth(Char, Scale);
	}
	if (Bunker)
	{
		DrawBunker(Bunker, Scale);
	}
	if (Char)
	{
		DrawInteractPrompt(Char, Scale);
	}
	DrawToasts(Scale);
	{
		const float Now = GetWorld()->GetRealTimeSeconds();
		DrawScreenBlood(FMath::Clamp(Now - LastDrawTime, 0.f, 0.1f));
		LastDrawTime = Now;
	}
	if (GS)
	{
		// The arcade layer is live play only: not over the pause menu (world time is frozen there), the run's end or results.
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PlayerOwner);
		const bool bLive = !GS->bShowResults && GS->Phase != EZSRoundPhase::GameOver && !(PlayerOwner && PlayerOwner->IsPaused()) && !(ZPC && ZPC->GetTopMenu());
		if (bLive)
		{
			DrawEnemyBars(Scale);
			DrawWorldPopups(GS, Scale);
		}
		DrawSurvival(GS, Char, Scale);
		if (bLive)
		{
			DrawAnnouncement(GS, Scale);
			DrawCombo(GS, Scale);
			DrawBand(Scale);
		}
		BandMsgs.Reset();
	}
	else
	{
		DrawPauseMenu(Scale);
	}
	UZSWeaponComponent* Weapons = Char ? Char->GetWeaponComponent() : nullptr;
	if (!Weapons || !Weapons->GetCurrentWeapon() || (Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead()) || (GS && GS->bShowResults))
	{
		return;
	}
	DrawCrosshair(Weapons, Scale);
	DrawHitMarkers(Weapons, Scale);
	DrawDamageNumbers(Weapons, Scale);
	DrawAmmo(Weapons, Scale);
}

void AZSHUD::DrawText(const FString& Text, FLinearColor TextColor, float ScreenX, float ScreenY, UFont* Font, float Scale, bool bScalePosition)
{
	Super::DrawText(Text, TextColor, ScreenX, ScreenY, Font, Scale * ZSFonts::ScaleFor(Font), bScalePosition);
}

void AZSHUD::GetTextSize(const FString& Text, float& OutWidth, float& OutHeight, UFont* Font, float Scale) const
{
	Super::GetTextSize(Text, OutWidth, OutHeight, Font, Scale * ZSFonts::ScaleFor(Font));
}

void AZSHUD::EnsureHudTextures()
{
	if (bTriedHudTextures)
	{
		return;
	}
	bTriedHudTextures = true;
	PlateTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/ZS/Textures/FX/T_ZS_HudPlate.T_ZS_HudPlate"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	SmearTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/ZS/Textures/FX/T_ZS_HudSmear.T_ZS_HudSmear"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void AZSHUD::DrawPlate(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	EnsureHudTextures();
	if (PlateTex)
	{
		// A random-looking but stable window into the grunge texture, so plates don't all look identical.
		const float U = FMath::Frac(X * 0.0013f), V = FMath::Frac(Y * 0.0017f);
		DrawTexture(PlateTex, X, Y, W, H, U * 0.3f, V * 0.3f, 0.7f, 0.7f * FMath::Min(1.f, H / FMath::Max(W, 1.f)) + 0.3f, Tint, BLEND_Translucent);
	}
	else
	{
		DrawRect(Tint, X, Y, W, H);
	}
	// A thin worn rule along the top edge.
	DrawRect(FLinearColor(0.6f, 0.55f, 0.45f, 0.18f * Tint.A), X + 6.f, Y + 3.f, W - 12.f, 1.f);
}

void AZSHUD::DrawSmear(float X, float Y, float W, float H, float Alpha)
{
	EnsureHudTextures();
	if (SmearTex)
	{
		DrawTexture(SmearTex, X, Y, W, H, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.55f, 0.5f, 0.5f, Alpha), BLEND_Translucent);
	}
}

void AZSHUD::DrawScopeOverlay(float Scale)
{
	// A round field of view: black outside a circle (one strip per few rows), a soft dark rim, then a duplex crosshair:
	// thick posts from the rim, fine lines through the middle, a small red dot.
	const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.5f;
	const float R = Canvas->ClipY * 0.47f;
	const FLinearColor Black(0.f, 0.f, 0.f, 1.f);
	DrawRect(Black, 0.f, 0.f, Canvas->ClipX, FMath::Max(0.f, CY - R));
	DrawRect(Black, 0.f, CY + R, Canvas->ClipX, FMath::Max(0.f, Canvas->ClipY - CY - R));
	const float Step = FMath::Max(1.f, FMath::RoundToFloat(Canvas->ClipY / 540.f));
	for (float Y = CY - R; Y < CY + R; Y += Step)
	{
		const float Dy = (Y + Step * 0.5f) - CY;
		const float Half = FMath::Sqrt(FMath::Max(0.f, R * R - Dy * Dy));
		DrawRect(Black, 0.f, Y, CX - Half + 1.f, Step);
		DrawRect(Black, CX + Half - 1.f, Y, Canvas->ClipX - CX - Half + 1.f, Step);
		// Rim shading: a few translucent bands just inside the edge.
		for (int32 k = 1; k <= 4; ++k)
		{
			const float In = R * 0.018f * k;
			const float H2 = FMath::Sqrt(FMath::Max(0.f, (R - In) * (R - In) - Dy * Dy));
			if (H2 <= 0.f) { continue; }
			const FLinearColor Rim(0.f, 0.f, 0.f, 0.22f);
			DrawRect(Rim, CX - Half, Y, Half - H2, Step);
			DrawRect(Rim, CX + H2, Y, Half - H2, Step);
		}
	}
	const float Thin = FMath::Max(1.f, 1.6f * Scale), Thick = 7.f * Scale;
	const float Gap = R * 0.32f;
	const FLinearColor Line(0.02f, 0.02f, 0.02f, 0.95f);
	DrawRect(Line, CX - R, CY - Thick * 0.5f, R - Gap, Thick);
	DrawRect(Line, CX + Gap, CY - Thick * 0.5f, R - Gap, Thick);
	DrawRect(Line, CX - Thick * 0.5f, CY + Gap, Thick, R - Gap);
	DrawRect(Line, CX - Thick * 0.5f, CY - R, Thick, R - Gap);
	DrawRect(Line, CX - Gap, CY - Thin * 0.5f, Gap * 2.f, Thin);
	DrawRect(Line, CX - Thin * 0.5f, CY - Gap, Thin, Gap * 2.f);
	for (int32 i = 1; i <= 4; ++i)   // range ticks under the centre
	{
		const float TY = CY + Gap * 0.22f * i;
		const float TW = (i % 2 ? 10.f : 16.f) * Scale;
		DrawRect(Line, CX - TW * 0.5f, TY, TW, Thin);
	}
	const float Dot = FMath::Max(3.f, 4.f * Scale);
	DrawRect(FLinearColor(1.f, 0.08f, 0.04f, 1.f), CX - Dot * 0.5f, CY - Dot * 0.5f, Dot, Dot);
}

void AZSHUD::DrawCrosshair(UZSWeaponComponent* Weapons, float Scale)
{
	const float ADS = Weapons->GetADSAlpha();
	const AZSWeaponBase* Cur = Weapons->GetCurrentWeapon();
	if (Weapons->IsWeaponLowered() || (Cur && Cur->bScopeOverlay && Cur->IsScopedView()))
	{
		return;
	}

	const APlayerController* PC = GetOwningPlayerController();
	const float FOV = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 80.f;
	const float HalfW = Canvas->ClipX * 0.5f;
	const float HalfH = Canvas->ClipY * 0.5f;

	// Spread angle -> pixels on screen.
	const float SpreadPx = FMath::Tan(FMath::DegreesToRadians(Weapons->GetCurrentSpread())) / FMath::Tan(FMath::DegreesToRadians(FOV * 0.5f)) * HalfW;
	const float Gap = FMath::Max(SpreadPx, 3.f * Scale);
	const float Len = FMath::Lerp(9.f, 6.f, ADS) * Scale;
	const float Thick = 2.f * Scale;
	FLinearColor Color = HudWhite;
	// Third person: if the gun's own line to the target is blocked (a wall at the shoulder, the lip of cover), go red.
	if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwningPawn()); Char && Cur && !Char->IsFirstPerson())
	{
		const FVector Muzzle = Cur->GetMuzzleWorldLocation();
		const FVector Target = Char->GetAimPoint(8000.f);
		FHitResult Hit;
		FCollisionQueryParams P(SCENE_QUERY_STAT(ZSHudMuzzle), false, Char);
		P.AddIgnoredActor(Cur);
		if (FVector::Dist(Muzzle, Target) > 80.f && GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, Target, ECC_Visibility, P) &&
			!Cast<APawn>(Hit.GetActor()) && Hit.Distance < FVector::Dist(Muzzle, Target) - 40.f)
		{
			Color = KillRed;
			FVector2D S;
			if (GetOwningPlayerController()->ProjectWorldLocationToScreen(Hit.ImpactPoint, S, false))
			{
				const float D = 6.f * Scale;
				DrawLine(S.X - D, S.Y - D, S.X + D, S.Y + D, KillRed, 2.f * Scale);
				DrawLine(S.X - D, S.Y + D, S.X + D, S.Y - D, KillRed, 2.f * Scale);
			}
		}
	}

	auto Line = [this, Thick](float X1, float Y1, float X2, float Y2, const FLinearColor& C)
	{
		DrawLine(X1 + 1.f, Y1 + 1.f, X2 + 1.f, Y2 + 1.f, HudShadow * FLinearColor(1, 1, 1, C.A), Thick + 1.f);
		DrawLine(X1, Y1, X2, Y2, C, Thick);
	};
	Line(HalfW - Gap - Len, HalfH, HalfW - Gap, HalfH, Color);
	Line(HalfW + Gap, HalfH, HalfW + Gap + Len, HalfH, Color);
	Line(HalfW, HalfH - Gap - Len, HalfW, HalfH - Gap, Color);
	Line(HalfW, HalfH + Gap, HalfW, HalfH + Gap + Len, Color);
	DrawRect(Color, HalfW - Thick * 0.5f, HalfH - Thick * 0.5f, Thick, Thick);
}

void AZSHUD::DrawHitMarkers(UZSWeaponComponent* Weapons, float Scale)
{
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	bool bKill = false, bHead = false;
	float Newest = -100.f, NewestKill = -100.f;
	for (const FZSHitInfo& H : Weapons->GetRecentHits())
	{
		if (Now - H.Time <= 0.4f)
		{
			bHead |= H.bHeadshot && Now - H.Time <= 0.2f;
			Newest = FMath::Max(Newest, H.Time);
			if (H.bKill) { bKill = true; NewestKill = FMath::Max(NewestKill, H.Time); }
		}
	}
	const float Age = bKill ? Now - NewestKill : Now - Newest;
	const float Duration = bKill ? 0.4f : 0.2f;
	if (Age < 0.f || Age > Duration)
	{
		return;
	}

	// Four thick outlined bars; a kill is bigger, red, and throws four sparks outward; a headshot is gold.
	const float T = Age / Duration;
	const float Alpha = 1.f - T * T;
	const float Pop = 1.f + (bKill ? 0.7f : 0.45f) * FMath::Square(FMath::Clamp(1.f - Age / 0.08f, 0.f, 1.f));
	const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.5f;
	const float Inner = (bKill ? 9.f : 7.f) * Scale * Pop, Outer = (bKill ? 24.f : 17.f) * Scale * Pop;
	FLinearColor Color = bKill ? FLinearColor(1.f, 0.12f, 0.08f, 1.f) : (bHead ? HeadGold : FLinearColor(1.f, 1.f, 1.f, 1.f));
	Color.A = Alpha;
	const float Thick = (bKill ? 4.5f : 3.2f) * Scale;
	const FLinearColor Outline(0.f, 0.f, 0.f, 0.7f * Alpha);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			const float SX = (i & 1) ? 1.f : -1.f;
			const float SY = (i & 2) ? 1.f : -1.f;
			const float D = Pass == 0 ? 1.2f * Scale : 0.f;
			DrawThickLine(CX + SX * (Inner - D), CY + SY * (Inner - D), CX + SX * (Outer + D), CY + SY * (Outer + D),
				Pass == 0 ? Thick + 2.5f * Scale : Thick, Pass == 0 ? Outline : Color);
		}
	}
	if (bKill)
	{
		// Sparks fly out along the axes.
		const float R0 = (22.f + 40.f * T) * Scale, R1 = R0 + 9.f * Scale * (1.f - T);
		FLinearColor S = FLinearColor(1.f, 0.75f, 0.3f, Alpha);
		DrawThickLine(CX, CY - R0, CX, CY - R1, 2.5f * Scale, S);
		DrawThickLine(CX, CY + R0, CX, CY + R1, 2.5f * Scale, S);
		DrawThickLine(CX - R0, CY, CX - R1, CY, 2.5f * Scale, S);
		DrawThickLine(CX + R0, CY, CX + R1, CY, 2.5f * Scale, S);
	}
	else if (bHead)
	{
		// A small diamond in the middle for the crit.
		const float R = 4.f * Scale * Pop;
		DrawQuad(FVector2D(CX, CY - R), FVector2D(CX + R, CY), FVector2D(CX, CY + R), FVector2D(CX - R, CY), Color);
	}
}

void AZSHUD::DrawQuad(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, const FLinearColor& Color)
{
	FCanvasTriangleItem T1(A, B, C, GWhiteTexture);
	T1.SetColor(Color);
	T1.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T1);
	FCanvasTriangleItem T2(A, C, D, GWhiteTexture);
	T2.SetColor(Color);
	T2.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T2);
}

void AZSHUD::DrawThickLine(float X1, float Y1, float X2, float Y2, float Thick, const FLinearColor& Color)
{
	const FVector2D P1(X1, Y1), P2(X2, Y2);
	const FVector2D Dir = (P2 - P1).GetSafeNormal();
	const FVector2D N(-Dir.Y * Thick * 0.5f, Dir.X * Thick * 0.5f);
	DrawQuad(P1 + N, P2 + N, P2 - N, P1 - N, Color);
}

void AZSHUD::PostBand(const FString& Text, const FLinearColor& Color, float TextScale, float Start, const FString& SubText)
{
	FBandMsg& M = BandMsgs.AddDefaulted_GetRef();
	M.Text = Text;
	M.SubText = SubText;
	M.Color = Color;
	M.TextScale = TextScale;
	M.Start = Start;
}

void AZSHUD::DrawBand(float Scale)
{
	if (BandMsgs.Num() == 0)
	{
		return;
	}
	const FBandMsg* Best = &BandMsgs[0];
	for (const FBandMsg& M : BandMsgs)
	{
		if (M.Start > Best->Start) { Best = &M; }
	}
	const float Age = GetWorld()->GetTimeSeconds() - Best->Start;
	const float Punch = 1.f + 0.35f * FMath::Square(FMath::Clamp(1.f - Age / 0.14f, 0.f, 1.f));
	const float Y = Canvas->ClipY * 0.4f;
	DrawPunchText(Best->Text, Canvas->ClipX * 0.5f, Y, ZSFonts::Display(), Best->TextScale * 0.8f * Punch * Scale, Best->Color);
	if (!Best->SubText.IsEmpty())
	{
		DrawPunchText(Best->SubText, Canvas->ClipX * 0.5f, Y + 46.f * Scale, ZSFonts::Condensed(), 1.5f * Scale, HudWhite * FLinearColor(1, 1, 1, Best->Color.A));
	}
}

void AZSHUD::DrawRoundDial(const AZSGameState_Survival* GS, float Scale)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (GS->Round != DialRound)
	{
		DialRound = GS->Round;
		DialTotal = 0;
		DialStampTime = Now;
	}
	if (GS->Phase == EZSRoundPhase::Active)
	{
		DialTotal = FMath::Max(DialTotal, GS->ZombiesRemaining);
	}
	const bool bActive = GS->Phase == EZSRoundPhase::Active;
	const float Progress = bActive ? (DialTotal > 0 ? 1.f - float(GS->ZombiesRemaining) / DialTotal : 0.f) : 1.f;

	const float CX = 124.f * Scale, CY = 178.f * Scale;
	const float R1 = 62.f * Scale;
	// The round number, painted in blood. A new round's number arrives big in the middle of the screen (DrawSurvival)
	// and lands here; until it has landed this slot stays empty.
	const float Landed = GS->Phase == EZSRoundPhase::Active ? (Now - GS->RoundStartTime >= 2.65f ? 1.f : 0.f) : 1.f;
	if (Landed > 0.f)
	{
		const float Pulse = GS->Phase == EZSRoundPhase::Break ? 0.75f + 0.25f * FMath::Sin(Now * 4.f) : 1.f;
		DrawBloodNumber(GS->Round, CX, CY - 100.f * Scale, 190.f * Scale, Landed * Pulse, 1.f, true);
	}
	// Progress under the counts: a thin bar that fills red as the round's infected die.
	{
		const float BX = CX + 124.f * Scale, BY = CY + 44.f * Scale, BW = 170.f * Scale, BH = 5.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), BX, BY, BW, BH);
		const FLinearColor Fill = GS->Phase == EZSRoundPhase::Break ? FLinearColor(0.9f, 0.75f, 0.35f, 0.9f) : FLinearColor(0.85f, 0.08f, 0.05f, 0.95f);
		DrawRect(Fill, BX, BY, BW * FMath::Clamp(Progress, 0.f, 1.f), BH);
	}
	// Right of the dial: the label and the round's counts.
	UFont* Label = ZSFonts::Condensed();
	const float TX = CX + 124.f * Scale;
	DrawText(TEXT("ROUND"), HudShadow, TX + 2.f, CY - 52.f * Scale + 2.f, Label, 1.1f * Scale);
	DrawText(TEXT("ROUND"), LabelColor, TX, CY - 52.f * Scale, Label, 1.1f * Scale);
	if (bActive)
	{
		DrawText(TEXT("INFECTED"), LabelColor * FLinearColor(1, 1, 1, 0.8f), TX, CY - 20.f * Scale, Label, 1.f * Scale);
		const FString Left = FString::Printf(TEXT("%d"), GS->ZombiesRemaining);
		DrawPunchText(Left, TX + 92.f * Scale, CY - 23.f * Scale, ZSFonts::Display(), 1.25f * Scale, FLinearColor(1.f, 0.32f, 0.22f, 1.f), false);
	}
	else if (GS->Phase == EZSRoundPhase::Break)
	{
		DrawText(TEXT("CLEARED"), FLinearColor(0.95f, 0.8f, 0.4f, 1.f), TX, CY - 20.f * Scale, Label, 1.1f * Scale);
	}
	DrawText(TEXT("KILLS"), LabelColor * FLinearColor(1, 1, 1, 0.8f), TX, CY + 12.f * Scale, Label, 1.f * Scale);
	DrawPunchText(FString::Printf(TEXT("%d"), GS->Kills), TX + 92.f * Scale, CY + 9.f * Scale, ZSFonts::Display(), 1.25f * Scale, HudWhite, false);
}

void AZSHUD::DrawBloodNumber(int32 Number, float X, float Y, float H, float Alpha, float Reveal, bool bSplat)
{
	UTexture2D* Tex = GetMenuImage(TEXT("/Game/ZS/UI/T_BloodDigits.T_BloodDigits"));
	if (!Tex || Alpha <= 0.f)
	{
		return;
	}
	const float CellU = 1.f / 11.f;
	const float W = H * (256.f / 384.f);
	const float Advance = W * 0.74f;
	const FString Digits = FString::FromInt(FMath::Max(0, Number));
	const float Total = Advance * (Digits.Len() - 1) + W;
	if (bSplat)
	{
		const float SW = FMath::Max(Total * 1.25f, W * 1.3f), SH = H * 1.2f;
		DrawTexture(Tex, X - SW * 0.5f, Y - H * 0.08f, SW, SH, 10.f * CellU, 0.f, CellU, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.55f * Alpha), BLEND_Translucent);
	}
	const float V = FMath::Lerp(0.66f, 1.f, FMath::Clamp(Reveal, 0.f, 1.f));   // the drips run down as it reveals
	float Left = X - Total * 0.5f;
	for (int32 i = 0; i < Digits.Len(); ++i)
	{
		const int32 D = Digits[i] - TEXT('0');
		// Dark shadow first so the red reads on bright walls.
		DrawTexture(Tex, Left + 3.f, Y + 4.f, W, H * V, D * CellU, 0.f, CellU, V, FLinearColor(0.f, 0.f, 0.f, 0.85f * Alpha), BLEND_Translucent);
		DrawTexture(Tex, Left - 2.f, Y - 2.f, W, H * V, D * CellU, 0.f, CellU, V, FLinearColor(0.f, 0.f, 0.f, 0.5f * Alpha), BLEND_Translucent);
		DrawTexture(Tex, Left, Y, W, H * V, D * CellU, 0.f, CellU, V, FLinearColor(1.f, 1.f, 1.f, Alpha), BLEND_Translucent);
		Left += Advance;
	}
}

float AZSHUD::DrawBloodText(const FString& Text, float X, float Y, float H, float Alpha, float Reveal)
{
	UTexture2D* Tex = GetMenuImage(TEXT("/Game/ZS/UI/T_BloodLetters.T_BloodLetters"));
	if (!Tex || Alpha <= 0.f)
	{
		return 0.f;
	}
	// Cell layout and each glyph's painted left/right edge (pixels in its 224 x 320 cell): Tools/UI/blood_letters.ps1.
	static const TCHAR* Chars = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ!-'.?");
	static const int32 Edges[][2] = { {23,151},{32,149},{35,161},{30,155},{40,158},{39,159},{33,160},{27,159},{68,124},{36,146},{33,160},{43,140},{9,180},{26,163},{29,158},{30,162},{28,156},{33,149},{36,159},{45,160},{31,160},{39,169},{14,189},{23,163},{36,165},{38,145},{67,130},{62,126},{80,118},{69,106},{53,152} };
	constexpr float CW = 224.f, CH = 320.f, Cols = 8.f, Rows = 4.f;
	const float K = H / CH;
	const float Gap = 6.f * K;
	auto Find = [](TCHAR C) { for (int32 i = 0; Chars[i]; ++i) { if (Chars[i] == C) { return i; } } return -1; };
	const FString Up = Text.ToUpper();
	float Total = 0.f;
	for (const TCHAR C : Up)
	{
		const int32 I = Find(C);
		Total += I < 0 ? H * 0.32f : (Edges[I][1] - Edges[I][0]) * K + Gap;
	}
	Total -= Gap;
	const float V = FMath::Lerp(0.68f, 1.f, FMath::Clamp(Reveal, 0.f, 1.f));   // drips run as it reveals
	float Left = X - Total * 0.5f;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		float Pen = Left;
		for (const TCHAR C : Up)
		{
			const int32 I = Find(C);
			if (I < 0) { Pen += H * 0.32f; continue; }
			const float U0 = (I % 8) / Cols, V0 = (I / 8) / Rows;
			const float DX = Pen - Edges[I][0] * K;
			const FLinearColor Col = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.6f * Alpha) : FLinearColor(1.f, 1.f, 1.f, Alpha);
			const float Off = Pass == 0 ? FMath::Max(2.f, H * 0.03f) : 0.f;
			DrawTexture(Tex, DX + Off, Y + Off * 1.3f, CW * K, CH * K * V, U0, V0, 1.f / Cols, V / Rows, Col, BLEND_Translucent);
			Pen += (Edges[I][1] - Edges[I][0]) * K + Gap;
		}
	}
	return Total;
}

void AZSHUD::DrawDamageNumbers(UZSWeaponComponent* Weapons, float Scale)
{
	if (!UZSGameUserSettings::Get()->bShowDamageNumbers)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	UFont* Font = ZSFonts::Display();
	for (const FZSHitInfo& H : Weapons->GetRecentHits())
	{
		const float Age = Now - H.Time;
		const float Life = H.bKill ? 1.1f : 0.85f;
		if (Age > Life)
		{
			continue;
		}
		// Arcade numbers: each one punches in big, settles, and drifts up and out to its own side so a burst fans out
		// instead of stacking into one smear.
		const uint32 Seed = GetTypeHash(FMath::RoundToInt(H.Time * 1000.f)) ^ GetTypeHash(H.Location.X);
		const float Side = ((Seed % 1000) / 1000.f - 0.5f) * 2.f;
		const FVector Screen = Project(H.Location + FVector(0.f, 0.f, 30.f + Age * 70.f));
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		const float Punch = 1.f + 0.7f * FMath::Square(FMath::Clamp(1.f - Age / 0.12f, 0.f, 1.f));
		FLinearColor Color = H.bKill ? KillRed : (H.bHeadshot ? HeadGold : HudWhite);
		Color.A = FMath::Clamp((Life - Age) / 0.3f, 0.f, 1.f);
		FString Text = FString::Printf(TEXT("%d"), FMath::RoundToInt(H.Damage));
		if (H.bHeadshot)
		{
			Text += TEXT("!");
		}
		const float TextScale = (H.bKill ? 1.75f : (H.bHeadshot ? 1.55f : 1.15f)) * Punch * Scale;
		DrawPunchText(Text, Screen.X + Side * (20.f + Age * 70.f) * Scale, Screen.Y, Font, TextScale, Color);
	}
}

void AZSHUD::DrawPunchText(const FString& Text, float X, float Y, UFont* Font, float TextScale, const FLinearColor& Color, bool bCenter)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, TextScale);
	if (bCenter)
	{
		X -= W * 0.5f;
		Y -= H * 0.5f;
	}
	const FLinearColor Outline(0.f, 0.f, 0.f, 0.85f * Color.A);
	const float O = FMath::Max(1.5f, TextScale * 1.6f);
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.5f * Color.A), X + O * 1.8f, Y + O * 2.2f, Font, TextScale);
	DrawText(Text, Outline, X - O, Y, Font, TextScale);
	DrawText(Text, Outline, X + O, Y, Font, TextScale);
	DrawText(Text, Outline, X, Y - O, Font, TextScale);
	DrawText(Text, Outline, X, Y + O, Font, TextScale);
	DrawText(Text, Color, X, Y, Font, TextScale);
}

void AZSHUD::DrawCombo(const AZSGameState_Survival* GS, float Scale)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Left = GS->ComboExpires - Now;
	if (GS->Combo < 3 || Left <= 0.f)
	{
		LastDrawnCombo = 0;
		return;
	}
	if (GS->Combo != LastDrawnCombo)
	{
		LastDrawnCombo = GS->Combo;
		ComboBumpTime = Now;
	}
	const float Bump = FMath::Max(0.f, 1.f - (Now - ComboBumpTime) / 0.18f);
	const float Mul = GS->GetComboMultiplier();
	// Heat: white -> gold -> orange -> red as the multiplier climbs.
	const float Heat = FMath::Clamp((Mul - 1.f) / 2.f, 0.f, 1.f);
	const FLinearColor Col = Heat < 0.5f ? FMath::Lerp(FLinearColor(1.f, 1.f, 1.f), FLinearColor(1.f, 0.78f, 0.15f), Heat * 2.f)
		: FMath::Lerp(FLinearColor(1.f, 0.78f, 0.15f), FLinearColor(1.f, 0.22f, 0.08f), (Heat - 0.5f) * 2.f);
	const float A = FMath::Clamp(Left / 0.6f, 0.f, 1.f);
	const float X = Canvas->ClipX * 0.5f + 190.f * Scale;
	const float Y = Canvas->ClipY * 0.5f + 40.f * Scale;
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	DrawPunchText(FString::Printf(TEXT("x%.1f"), Mul), X, Y, Big, (1.5f + 0.5f * Bump) * Scale, FLinearColor(Col.R, Col.G, Col.B, A), false);
	DrawPunchText(FString::Printf(TEXT("COMBO %d"), GS->Combo), X + 2.f * Scale, Y + 38.f * Scale, Small, 1.15f * Scale, FLinearColor(1.f, 1.f, 1.f, 0.85f * A), false);
	// Draining timer bar.
	const float BW = 110.f * Scale, BH = 4.f * Scale, BY = Y + 58.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), X, BY, BW, BH);
	DrawRect(FLinearColor(Col.R, Col.G, Col.B, 0.95f * A), X, BY, BW * FMath::Clamp(Left / GS->ComboWindow, 0.f, 1.f), BH);
}

void AZSHUD::DrawAnnouncement(const AZSGameState_Survival* GS, float Scale)
{
	const FZSAnnouncement& A = GS->Announcement;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Age = Now - A.Time;
	const float Life = A.Tier >= 3 ? 2.3f : 1.8f;
	if (A.Text.IsEmpty() || Age < 0.f || Age > Life)
	{
		return;
	}
	static const FLinearColor Heat[] = {
		FLinearColor(0.92f, 0.92f, 0.9f),    // info
		FLinearColor(1.f, 0.85f, 0.3f),      // gold
		FLinearColor(1.f, 0.55f, 0.12f),     // orange
		FLinearColor(1.f, 0.22f, 0.1f),      // red
		FLinearColor(0.9f, 0.05f, 0.2f),     // crimson
		FLinearColor(0.75f, 0.3f, 1.f),      // purple
		FLinearColor(1.f, 0.62f, 0.08f),     // exotic
	};
	FLinearColor C = Heat[FMath::Clamp(A.Tier, 0, 6)];
	if (A.Tier >= 6)
	{
		C = FMath::Lerp(C, FLinearColor(1.f, 0.95f, 0.6f), 0.5f + 0.5f * FMath::Sin(Age * 14.f));   // exotic shimmer
	}
	C.A = FMath::Clamp((Life - Age) / 0.4f, 0.f, 1.f);
	// Slam in: big, then settles; hotter tiers shake for a beat.
	const float Punch = 1.f + 0.6f * FMath::Square(FMath::Clamp(1.f - Age / 0.16f, 0.f, 1.f));
	const float Shake = A.Tier >= 4 ? FMath::Clamp(1.f - Age / 0.35f, 0.f, 1.f) * 7.f * Scale : 0.f;
	const float X = Canvas->ClipX * 0.5f + FMath::Sin(Age * 90.f) * Shake;
	const float Y = Canvas->ClipY * 0.29f + FMath::Cos(Age * 77.f) * Shake;
	UFont* Big = ZSFonts::Display();
	const float TextScale = (A.Tier == 0 ? 1.8f : 2.6f + 0.2f * A.Tier) * Punch * Scale;
	DrawPunchText(A.Text.ToString(), X, Y, Big, TextScale, C);
	if (!A.SubText.IsEmpty())
	{
		FLinearColor S = LabelColor;
		S.A *= C.A;
		float TW, TH;
		GetTextSize(A.Text.ToString(), TW, TH, Big, TextScale);
		DrawPunchText(A.SubText.ToString(), Canvas->ClipX * 0.5f, Y + TH * 0.5f + 16.f * Scale, ZSFonts::Condensed(), 1.05f * Scale, S);
	}
}

void AZSHUD::DrawWorldPopups(const AZSGameState_Survival* GS, float Scale)
{
	const float Now = GetWorld()->GetTimeSeconds();
	UFont* Font = ZSFonts::Display();
	for (const FZSWorldPopup& P : GS->WorldPopups)
	{
		const float Age = Now - P.Time;
		const float Life = 1.2f;
		if (Age < 0.f || Age > Life)
		{
			continue;
		}
		const FVector Screen = Project(P.Location + FVector(0.f, 0.f, Age * 90.f));
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		FLinearColor C = P.Color;
		C.A = FMath::Clamp((Life - Age) / 0.35f, 0.f, 1.f);
		const float Punch = 1.f + 0.5f * FMath::Square(FMath::Clamp(1.f - Age / 0.15f, 0.f, 1.f));
		DrawPunchText(P.Text.ToString(), Screen.X, Screen.Y, Font, 1.45f * P.Scale * Punch * Scale, C);
	}
}

void AZSHUD::DrawEnemyBars(float Scale)
{
	const APawn* Pawn = GetOwningPawn();
	if (!Pawn || !PlayerOwner)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Dt = FMath::Clamp(Now - LastBarTime, 0.f, 0.1f);
	LastBarTime = Now;
	const FVector Eye = PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetCameraLocation() : Pawn->GetActorLocation();
	UFont* Small = ZSFonts::Condensed();
	static const FName HeadBone(TEXT("head"));

	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		const AZSZombieBase* Z = *It;
		const UZSHealthComponent* HC = Z ? Z->GetHealth() : nullptr;
		if (!HC || Z->IsDead() || Z->IsBoss() || HC->IsDead())
		{
			continue;
		}
		const bool bSpecial = Z->IsSpecial();
		const float SinceHit = Now - Z->GetLastHitTime();
		const float Dist = FVector::Dist(Eye, Z->GetActorLocation());
		const bool bRecent = SinceHit < 4.f;
		if ((!bRecent && !(bSpecial && Dist < 2200.f)) || Dist > 3200.f || !Z->WasRecentlyRendered(0.2f))
		{
			continue;
		}
		const USkeletalMeshComponent* Mesh = Z->GetMesh();
		FVector Top = Z->GetActorLocation() + FVector(0.f, 0.f, 110.f);
		if (Mesh && Mesh->DoesSocketExist(HeadBone))
		{
			Top = Mesh->GetSocketLocation(HeadBone) + FVector(0.f, 0.f, 40.f);
		}
		const FVector S = Project(Top);
		if (S.Z <= 0.f)
		{
			continue;
		}
		const float Alpha = bRecent ? FMath::Clamp((4.f - SinceHit) / 0.6f, 0.f, 1.f) : 0.85f;
		const float Pct = FMath::Clamp(HC->GetHealth() / FMath::Max(1.f, HC->MaxHealth), 0.f, 1.f);
		float& Chip = BarChip.FindOrAdd(Z, Pct);
		Chip = Pct > Chip ? Pct : (SinceHit > 0.3f ? FMath::Max(Pct, Chip - Dt * 0.9f) : Chip);

		const float DistScale = FMath::Clamp(1500.f / FMath::Max(Dist, 1.f), 0.65f, 1.25f);
		const float W = (bSpecial ? 130.f : 90.f) * DistScale * Scale;
		const float H = (bSpecial ? 10.f : 7.f) * DistScale * Scale;
		const float X = S.X - W * 0.5f, Y = S.Y - H;
		// Elites read gold (their name sits above), the rank and file red.
		const FLinearColor Fill = bSpecial ? FLinearColor(1.f, 0.72f, 0.12f, Alpha) : FLinearColor(0.92f, 0.12f, 0.08f, Alpha);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f * Alpha), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
		DrawRect(FLinearColor(0.15f, 0.02f, 0.02f, 0.7f * Alpha), X, Y, W, H);
		DrawRect(FLinearColor(1.f, 0.95f, 0.85f, 0.85f * Alpha), X, Y, W * Chip, H);
		DrawRect(Fill, X, Y, W * Pct, H);
		// Armor: segmented plates above the health bar.
		if (HC->MaxArmor > 0.f && HC->GetArmor() > 0.f)
		{
			const float APct = FMath::Clamp(HC->GetArmor() / HC->MaxArmor, 0.f, 1.f);
			const int32 Segs = 4;
			const float SegW = (W - (Segs - 1) * 2.f) / Segs;
			for (int32 i = 0; i < Segs; ++i)
			{
				const float Fillf = FMath::Clamp(APct * Segs - i, 0.f, 1.f);
				const float SX = X + i * (SegW + 2.f);
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * Alpha), SX, Y - H - 3.f, SegW, H * 0.8f);
				DrawRect(FLinearColor(0.85f, 0.9f, 1.f, 0.9f * Alpha), SX, Y - H - 3.f, SegW * Fillf, H * 0.8f);
			}
		}
		if (bSpecial)
		{
			FLinearColor NC(1.f, 0.78f, 0.25f, Alpha);
			DrawPunchText(AZSZombieBase::TypeName(Z->ZombieType).ToString().ToUpper(), S.X, Y - H * 2.4f - 8.f * Scale, Small, 1.15f * DistScale * Scale, NC);
		}
	}
	for (auto ItC = BarChip.CreateIterator(); ItC; ++ItC)
	{
		if (!ItC.Key().IsValid())
		{
			ItC.RemoveCurrent();
		}
	}
}

void AZSHUD::DrawAmmo(UZSWeaponComponent* Weapons, float Scale)
{
	const AZSWeaponBase* W = Weapons->GetCurrentWeapon();
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();

	// Weapon card, bottom right: a grungy plate with the name, a big magazine count, reserve, and a row of rounds.
	const float CardW = 380.f * Scale, CardH = 112.f * Scale;
	const float CardX = Canvas->ClipX - 40.f * Scale - CardW, CardY = Canvas->ClipY - 36.f * Scale - CardH;
	DrawPlate(CardX, CardY, CardW, CardH, PlateTint);
	const float Right = CardX + CardW - 22.f * Scale;
	const float Bottom = CardY + CardH - 16.f * Scale;

	const int32 Mag = W->GetAmmoInMag();
	const int32 MagSize = FMath::Max(1, W->Stats.MagSize);
	const FLinearColor MagColor = Mag == 0 ? KillRed : (Mag <= MagSize / 4 ? HeadGold : FLinearColor(0.95f, 0.93f, 0.88f, 1.f));
	const FString MagText = FString::Printf(TEXT("%d"), Mag);
	const FString ReserveText = FString::Printf(TEXT("%d"), W->GetReserveAmmo());

	float MagW, MagH, ResW, ResH;
	GetTextSize(MagText, MagW, MagH, Big, 3.6f * Scale);
	GetTextSize(ReserveText, ResW, ResH, Small, 1.8f * Scale);
	const float ResX = Right - ResW;
	const float MagX = ResX - MagW - 18.f * Scale;
	const float MagY = Bottom - MagH + 10.f * Scale;
	DrawText(MagText, HudShadow, MagX + 3.f, MagY + 3.f, Big, 3.6f * Scale);
	DrawText(MagText, MagColor, MagX, MagY, Big, 3.6f * Scale);
	DrawRect(FLinearColor(0.7f, 0.65f, 0.55f, 0.5f), ResX - 10.f * Scale, Bottom - MagH * 0.75f, 2.f * Scale, MagH * 0.6f);   // divider
	DrawText(ReserveText, HudShadow, ResX + 2.f, Bottom - ResH - 4.f * Scale + 2.f, Small, 1.8f * Scale);
	DrawText(ReserveText, LabelColor, ResX, Bottom - ResH - 4.f * Scale, Small, 1.8f * Scale);

	FString Name = W->Stats.DisplayName.ToString().ToUpper();
	if (const UZSProfileSubsystem* Pr = UZSProfileSubsystem::Get(this); Pr && !W->ItemId.IsNone())
	{
		Name += FString::Printf(TEXT("   LV %d"), Pr->GetWeaponLevel(W->ItemId));
		int32 XP = 0, Needed = 0;
		Pr->GetWeaponLevelProgress(W->ItemId, XP, Needed);
		if (Needed > 0)
		{
			const float BarW = 160.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CardX + 22.f * Scale, CardY + 40.f * Scale, BarW, 3.f * Scale);
			DrawRect(FLinearColor(0.95f, 0.75f, 0.3f, 0.9f), CardX + 22.f * Scale, CardY + 40.f * Scale, BarW * XP / Needed, 3.f * Scale);
		}
	}
	DrawText(Name, HudShadow, CardX + 22.f * Scale + 2.f, CardY + 14.f * Scale + 2.f, Small, 1.25f * Scale);
	DrawText(Name, LabelColor, CardX + 22.f * Scale, CardY + 14.f * Scale, Small, 1.25f * Scale);
	const FString Mode = FireModeText(W->GetFireMode()).ToString();
	float ModeW, ModeH;
	GetTextSize(Mode, ModeW, ModeH, Small, 0.95f * Scale);
	DrawRect(FLinearColor(0.75f, 0.1f, 0.06f, 0.85f), Right - ModeW - 12.f * Scale, CardY + 14.f * Scale, ModeW + 12.f * Scale, ModeH + 2.f * Scale);
	DrawText(Mode, FLinearColor(1.f, 0.92f, 0.85f, 1.f), Right - ModeW - 6.f * Scale, CardY + 15.f * Scale, Small, 0.95f * Scale);
	// Pipe charges: little pips left of the fire mode.
	if (const AZSPlayerCharacter* GChar = Cast<AZSPlayerCharacter>(GetOwningPawn()))
	{
		const float GX = Right - ModeW - 22.f * Scale;
		for (int32 g = 0; g < AZSPlayerCharacter::MaxGrenades; ++g)
		{
			const bool bHave = g < GChar->Grenades;
			const float X = GX - (g + 1) * 11.f * Scale;
			DrawRect(bHave ? FLinearColor(0.95f, 0.65f, 0.2f, 0.95f) : FLinearColor(0.f, 0.f, 0.f, 0.45f), X, CardY + 16.f * Scale, 7.f * Scale, ModeH - 2.f * Scale);
		}
	}

	// Rounds: one pip per round (grouped for big mags), spent ones dark.
	{
		const int32 Pips = FMath::Min(MagSize, 40);
		const float PerPip = float(MagSize) / Pips;
		const float PipArea = MagX - (CardX + 22.f * Scale) - 16.f * Scale;
		const float PipW = FMath::Clamp(PipArea / Pips - 2.f * Scale, 2.f * Scale, 7.f * Scale);
		const float PipH = 22.f * Scale;
		const float PipY = Bottom - PipH - 4.f * Scale;
		for (int32 i = 0; i < Pips; ++i)
		{
			const bool bFull = (i + 0.5f) * PerPip <= Mag;
			const float PX = CardX + 22.f * Scale + i * (PipW + 2.f * Scale);
			DrawRect(bFull ? FLinearColor(0.85f, 0.7f, 0.35f, 0.95f) : FLinearColor(0.2f, 0.18f, 0.15f, 0.7f), PX, PipY, PipW, PipH);
		}
	}

	// Reload bar under the crosshair.
	const float Progress = Weapons->GetReloadProgress();
	if (Progress > 0.f)
	{
		const float BarW = 160.f * Scale, BarH = 6.f * Scale;
		const float X = Canvas->ClipX * 0.5f - BarW * 0.5f, Y = Canvas->ClipY * 0.5f + 60.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, Y, BarW, BarH);
		DrawRect(HudWhite, X, Y, BarW * Progress, BarH);
		const FString Label = TEXT("RELOADING");
		float LW, LH;
		GetTextSize(Label, LW, LH, Small, 1.1f * Scale);
		DrawText(Label, HudWhite, Canvas->ClipX * 0.5f - LW * 0.5f, Y + BarH + 4.f * Scale, Small, 1.1f * Scale);
	}
	else if (Mag == 0 && W->GetReserveAmmo() == 0)
	{
		const FString Label = TEXT("NO AMMO");
		float LW, LH;
		GetTextSize(Label, LW, LH, Small, 1.3f * Scale);
		DrawText(Label, KillRed, Canvas->ClipX * 0.5f - LW * 0.5f, Canvas->ClipY * 0.5f + 60.f * Scale, Small, 1.3f * Scale);
	}
}

void AZSHUD::DrawHealth(const AZSPlayerCharacter* Char, float Scale)
{
	const UZSHealthComponent* Health = Char->GetHealthComponent();
	if (!Health)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Frac = FMath::Clamp(Health->GetHealth() / FMath::Max(Health->MaxHealth, 1.f), 0.f, 1.f);

	// Red screen edge: a flash when hit plus a slow pulse when low.
	const float Flash = FMath::Clamp(1.f - (Now - Char->GetLastDamageTime()) / 0.45f, 0.f, 1.f);
	const float Low = Frac < 0.35f ? (0.35f - Frac) / 0.35f * (0.6f + 0.4f * FMath::Sin(Now * 5.f)) : 0.f;
	const float EdgeAlpha = FMath::Clamp(Flash * 0.45f + Low * 0.35f, 0.f, 0.7f);
	if (EdgeAlpha > 0.01f)
	{
		const int32 Steps = 10;
		const float Band = Canvas->ClipY * 0.22f / Steps;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float A = EdgeAlpha * (1.f - float(i) / Steps) * 0.35f;
			const FLinearColor C(0.55f, 0.f, 0.f, A);
			const float O = i * Band;
			DrawRect(C, O, O, Canvas->ClipX - 2.f * O, Band);                          // top
			DrawRect(C, O, Canvas->ClipY - O - Band, Canvas->ClipX - 2.f * O, Band);   // bottom
			DrawRect(C, O, O + Band, Band, Canvas->ClipY - 2.f * O - 2.f * Band);      // left
			DrawRect(C, Canvas->ClipX - O - Band, O + Band, Band, Canvas->ClipY - 2.f * O - 2.f * Band); // right
		}
	}

	// Survivor card, bottom left (Left 4 Dead style): name, big health number and bar in green / yellow / red,
	// a white trail showing damage just taken, armour plates underneath.
	const float CardW = 440.f * Scale, CardH = 118.f * Scale;
	const float CardX = 40.f * Scale, CardY = Canvas->ClipY - 36.f * Scale - CardH;
	DrawPlate(CardX, CardY, CardW, CardH, PlateTint);
	UFont* Small = ZSFonts::Condensed();
	UFont* BigFont = ZSFonts::Display();
	const FLinearColor HC = HealthColor(Frac);

	FString Name = TEXT("SURVIVOR");
	if (const UZSProfileSubsystem* Profile = GetGameInstance() ? GetGameInstance()->GetSubsystem<UZSProfileSubsystem>() : nullptr)
	{
		const TArray<ZSCharacterCatalog::FBody>& Bodies = ZSCharacterCatalog::Bodies();
		if (Bodies.IsValidIndex(Profile->GetLook().Body))
		{
			Name = Bodies[Profile->GetLook().Body].DisplayName.ToString().ToUpper();
		}
		Name += FString::Printf(TEXT("   LV %d"), Profile->GetLevel());
	}
	DrawText(Name, HudShadow, CardX + 22.f * Scale + 2.f, CardY + 14.f * Scale + 2.f, Small, 1.15f * Scale);
	DrawText(Name, LabelColor, CardX + 22.f * Scale, CardY + 14.f * Scale, Small, 1.15f * Scale);

	const FString HPText = FString::Printf(TEXT("%d"), FMath::CeilToInt(Health->GetHealth()));
	float HPW, HPH;
	GetTextSize(HPText, HPW, HPH, BigFont, 3.4f * Scale);
	const float HPX = CardX + 22.f * Scale, HPY = CardY + CardH - HPH - 4.f * Scale;
	const float Pulse = Frac <= 0.24f ? 0.65f + 0.35f * FMath::Sin(Now * 7.f) : 1.f;
	DrawText(HPText, HudShadow, HPX + 3.f, HPY + 3.f, BigFont, 3.4f * Scale);
	DrawText(HPText, HC * FLinearColor(1.f, 1.f, 1.f, Pulse), HPX, HPY, BigFont, 3.4f * Scale);

	// Damage trail: holds for a moment after a hit, then drains down to the real value.
	const float Real = Health->GetHealth();
	if (HealthTrail < 0.f) { HealthTrail = Real; LastHealthSeen = Real; }
	if (Real < LastHealthSeen) { HealthTrailHold = 0.5f; }
	LastHealthSeen = Real;
	const float Dt = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.1f);
	if (HealthTrailHold > 0.f) { HealthTrailHold -= Dt; }
	else { HealthTrail = FMath::FInterpConstantTo(HealthTrail, Real, Dt, Health->MaxHealth * 0.6f); }
	HealthTrail = FMath::Max(HealthTrail, Real);
	const float TrailFrac = FMath::Clamp(HealthTrail / FMath::Max(Health->MaxHealth, 1.f), 0.f, 1.f);

	const float W = CardW - (HPX - CardX) - 130.f * Scale - 22.f * Scale, H = 16.f * Scale;
	const float X = HPX + 130.f * Scale, Y = CardY + CardH - 50.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
	DrawRect(FLinearColor(0.08f, 0.07f, 0.06f, 0.9f), X, Y, W, H);
	DrawRect(FLinearColor(0.9f, 0.88f, 0.85f, 0.8f), X, Y, W * TrailFrac, H);
	DrawRect(HC * FLinearColor(0.8f, 0.8f, 0.8f, 1.f), X, Y, W * Frac, H);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.18f), X, Y, W * Frac, H * 0.35f);   // sheen
	for (int32 i = 1; i < 10; ++i)   // segment ticks
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X + W * i / 10.f, Y, 1.f, H);
	}
	if (Frac <= 0.24f)
	{
		const FString Warn = TEXT("BLEEDING OUT");
		DrawText(Warn, FLinearColor(0.95f, 0.2f, 0.12f, Pulse), X, Y - 26.f * Scale, Small, 1.05f * Scale);
	}

	// Armor plates: one segment per 50 points, above the health bar.
	if (Health->MaxArmor > 0.f)
	{
		// (Gear adds part-plates: the last segment is drawn shorter.)
		const int32 Plates = FMath::Max(1, FMath::CeilToInt(Health->MaxArmor / 50.f - 0.01f));
		const float Gap = 6.f * Scale;
		const float LastFrac = FMath::Clamp((Health->MaxArmor - (Plates - 1) * 50.f) / 50.f, 0.2f, 1.f);
		const float SegW = (W - Gap * (Plates - 1)) / (Plates - 1 + LastFrac);
		const float SegH = 7.f * Scale;
		const float SegY = Y + H + 8.f * Scale;
		const float SegX0 = X;
		for (int32 i = 0; i < Plates; ++i)
		{
			const bool bLast = i == Plates - 1;
			const float Cap = bLast ? LastFrac * 50.f : 50.f;
			const float Fill = FMath::Clamp((Health->GetArmor() - i * 50.f) / Cap, 0.f, 1.f);
			const float SX = SegX0 + i * (SegW + Gap);
			const float ThisW = bLast ? SegW * LastFrac : SegW;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), SX - 1.f, SegY - 1.f, ThisW + 2.f, SegH + 2.f);
			DrawRect(FLinearColor(0.25f, 0.6f, 1.f, 0.95f), SX, SegY, ThisW * Fill, SegH);
		}
	}

	if (Health->IsDead() && !GetWorld()->GetGameState<AZSGameState_Survival>())
	{
		DrawRect(FLinearColor(0.15f, 0.f, 0.f, 0.45f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		const FString Text = TEXT("YOU WERE KILLED");
		float TW, TH;
		UFont* Big = ZSFonts::Display();
		GetTextSize(Text, TW, TH, Big, 4.f * Scale);
		DrawText(Text, KillRed, Canvas->ClipX * 0.5f - TW * 0.5f, Canvas->ClipY * 0.38f, Big, 4.f * Scale);
	}
}

// ---- Survival / interaction / toasts ---------------------------------------------------------

void AZSHUD::Toast(const APawn* Player, const FText& Message)
{
	if (const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr)
	{
		if (AZSHUD* HUD = Cast<AZSHUD>(PC->GetHUD()))
		{
			HUD->AddToast(Message);
		}
	}
}

void AZSHUD::AddToast(const FText& Message)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// The same message again: if it's the one showing, keep it up a little longer; if it's waiting, it waits once.
	if (Toasts.Num() && Toasts[0].Time >= 0.f && Toasts[0].Text.EqualTo(Message))
	{
		Toasts[0].End = FMath::Max(Toasts[0].End, Now + 1.2f);
		return;
	}
	if (Toasts.ContainsByPredicate([&Message](const FToast& T) { return T.Text.EqualTo(Message); }))
	{
		return;
	}
	// Something else is waiting now: the one showing hurries (never cut short of a 0.3 s fade, or under 1.4 s on screen).
	if (Toasts.Num() && Toasts[0].Time >= 0.f)
	{
		Toasts[0].End = FMath::Min(Toasts[0].End, FMath::Max(Now + 0.3f, Toasts[0].Time + 1.4f));
	}
	FToast& T = Toasts.AddDefaulted_GetRef();
	T.Text = Message;
	// Never a backlog: past four waiting, the oldest waiting one (not the one showing) is dropped.
	if (Toasts.Num() > 5)
	{
		Toasts.RemoveAt(1);
	}
}

void AZSHUD::DrawCentered(const FString& Text, float Y, UFont* Font, float TextScale, const FLinearColor& Color)
{
	float TW, TH;
	GetTextSize(Text, TW, TH, Font, TextScale);
	const float X = Canvas->ClipX * 0.5f - TW * 0.5f;
	DrawText(Text, HudShadow * FLinearColor(1, 1, 1, Color.A), X + 2.f, Y + 2.f, Font, TextScale);
	DrawText(Text, Color, X, Y, Font, TextScale);
}

void AZSHUD::DrawToasts(float Scale)
{
	const float Now = GetWorld()->GetTimeSeconds();
	while (Toasts.Num() && Toasts[0].Time >= 0.f && Now >= Toasts[0].End)
	{
		Toasts.RemoveAt(0);
	}
	if (!Toasts.Num())
	{
		return;
	}
	FToast& T = Toasts[0];
	if (T.Time < 0.f)
	{
		// Shorter turns while others wait, so a burst of unlocks still clears in a few seconds.
		T.Time = Now;
		T.End = Now + (Toasts.Num() > 1 ? 1.4f : 2.2f);
	}
	const float Age = Now - T.Time;
	const float A = FMath::Clamp(Age / 0.12f, 0.f, 1.f) * FMath::Clamp((T.End - Now) / 0.3f, 0.f, 1.f);
	const float In = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.2f, 0.f, 1.f), 3.f);
	UFont* Font = ZSFonts::Condensed();
	const FString Text = T.Text.ToString();
	const float TS = 1.35f * Scale;
	float TW, TH;
	GetTextSize(Text, TW, TH, Font, TS);
	const float X = Canvas->ClipX * 0.5f - TW * 0.5f + (1.f - In) * -40.f * Scale;
	const float Y = Canvas->ClipY * 0.68f;
	// A dark brush stroke behind it with a gold notch: the menus' look, in the match.
	DrawStroke(X - 46.f * Scale, Y - 10.f * Scale, TW + 92.f * Scale, TH + 20.f * Scale, FLinearColor(0.04f, 0.02f, 0.02f, 0.85f * A));
	DrawRect(HeadGold * FLinearColor(1, 1, 1, A), X - 20.f * Scale, Y + 2.f * Scale, 4.f * Scale, TH - 4.f * Scale);
	DrawText(Text, HudShadow * FLinearColor(1, 1, 1, A), X + 2.f, Y + 2.f, Font, TS);
	DrawText(Text, HudWhite * FLinearColor(1, 1, 1, A), X, Y, Font, TS);
}

void AZSHUD::DrawInteractPrompt(const AZSPlayerCharacter* Char, float Scale)
{
	const UZSInteractionComponent* Interaction = Char->GetInteraction();
	if (!Interaction || !Interaction->GetFocused())
	{
		return;
	}
	bool bGamepad = false;
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const UCommonInputSubsystem* Input = PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCommonInputSubsystem>() : nullptr)
		{
			bGamepad = Input->GetCurrentInputType() == ECommonInputType::Gamepad;
		}
	}
	// A key chip (the menus' style) and the prompt, below the reload bar so the two never overlap.
	UFont* Font = ZSFonts::Condensed();
	const FString Key = bGamepad ? TEXT("X") : TEXT("E");
	const FString Text = Interaction->GetPrompt().ToString();
	const float TS = 1.4f * Scale;
	float KW, KH, TW, TH;
	GetTextSize(Key, KW, KH, Font, TS);
	GetTextSize(Text, TW, TH, Font, TS);
	const float ChipW = FMath::Max(KW + 18.f * Scale, TH + 2.f * Scale);
	const float Gap = 12.f * Scale;
	const float Total = ChipW + Gap + TW;
	const float X = Canvas->ClipX * 0.5f - Total * 0.5f;
	const float Y = Canvas->ClipY * 0.5f + 104.f * Scale;
	DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.6f), X - 10.f * Scale, Y - 6.f * Scale, Total + 20.f * Scale, TH + 12.f * Scale);
	DrawRect(FLinearColor(0.88f, 0.84f, 0.76f, 0.95f), X, Y - 1.f * Scale, ChipW, TH + 2.f * Scale);
	DrawText(Key, FLinearColor(0.06f, 0.05f, 0.05f, 1.f), X + (ChipW - KW) * 0.5f, Y, Font, TS);
	DrawText(Text, HudShadow, X + ChipW + Gap + 2.f, Y + 2.f, Font, TS);
	DrawText(Text, HeadGold, X + ChipW + Gap, Y, Font, TS);
}

void AZSHUD::DrawSurvival(const AZSGameState_Survival* GS, const AZSPlayerCharacter* Char, float Scale)
{
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	const FLinearColor RoundRed(0.75f, 0.06f, 0.04f, 0.95f);

	// Expeditions have their own operation card, LZ marker and exfil hold instead of rounds.
	if (GS->bExpedition)
	{
		if (GS->Phase == EZSRoundPhase::GameOver)
		{
			DrawResults(GS, Scale);
		}
		else if ((ResultsShownAt = -1.f, !DrawExpedition(GS, Scale)))
		{
			DrawRunEconomy(GS, Scale);
			DrawMissionTracker(Scale);
			DrawPowerUps(GS, Scale);
		}
		DrawPauseMenu(Scale);
		return;
	}

	// Top-left objective bar: the task if one is running, else what the round wants from you.
	if (GS->Phase != EZSRoundPhase::GameOver && !GS->bShowResults)
	{
		FString Obj;
		FLinearColor ObjColor = HudWhite;
		if (GS->bTaskActive)
		{
			Obj = FString::Printf(TEXT("%s  -  %s"), *GS->TaskTitle.ToString(), *GS->TaskStatus.ToString());
			ObjColor = FLinearColor(1.f, 0.72f, 0.3f, 1.f);
		}
		else if (GS->Phase == EZSRoundPhase::PreGame)
		{
			Obj = TEXT("Get ready - find cover and check your gear");
		}
		else if (GS->Phase == EZSRoundPhase::Break)
		{
			Obj = FString::Printf(TEXT("Restock and regroup - next wave in %d s"), FMath::CeilToInt(GS->PhaseTimeLeft));
		}
		else if (GS->bBossActive)
		{
			Obj = TEXT("Kill the Abomination");
			ObjColor = FLinearColor(1.f, 0.45f, 0.35f, 1.f);
		}
		else
		{
			Obj = FString::Printf(TEXT("Survive round %d - %d infected left"), GS->Round, GS->ZombiesRemaining);
		}
		float OW, OH;
		GetTextSize(Obj, OW, OH, Small, 1.15f * Scale);
		const float BarW = FMath::Max(OW + 120.f * Scale, 380.f * Scale);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 30.f * Scale, 30.f * Scale, BarW, 40.f * Scale);
		DrawRect(FLinearColor(0.75f, 0.1f, 0.06f, 0.9f), 30.f * Scale, 30.f * Scale, 5.f * Scale, 40.f * Scale);
		DrawText(TEXT("OBJECTIVE"), LabelColor * FLinearColor(1, 1, 1, 0.8f), 46.f * Scale, 41.f * Scale, Small, 0.85f * Scale);
		DrawText(Obj, HudShadow, 148.f * Scale, 39.f * Scale, Small, 1.15f * Scale);
		DrawText(Obj, ObjColor, 146.f * Scale, 37.f * Scale, Small, 1.15f * Scale);
	}

	// Under it: the round dial with infected left and kills.
	if (GS->Round > 0)
	{
		DrawRoundDial(GS, Scale);
	}

	const float CY = Canvas->ClipY * 0.15f;   // the round banner band (the announcer has its own, lower)
	if (SeenPhase != uint8(GS->Phase))
	{
		SeenPhase = uint8(GS->Phase);
		PhaseSeenTime = Now;
	}
	const float PhaseAge = Now - PhaseSeenTime;
	switch (GS->Phase)
	{
	case EZSRoundPhase::PreGame:
		// Painted in blood, the drips running as the countdown starts; the seconds under it in bone white.
		DrawBloodText(TEXT("GET READY"), Canvas->ClipX * 0.5f, CY - 40.f * Scale, 110.f * Scale, FMath::Clamp(PhaseAge / 0.25f, 0.f, 1.f), FMath::Clamp(PhaseAge / 1.2f, 0.f, 1.f));
		DrawPunchText(FString::Printf(TEXT("%d"), FMath::CeilToInt(GS->PhaseTimeLeft)), Canvas->ClipX * 0.5f, CY + 92.f * Scale, Big, 1.7f * Scale, FLinearColor(0.92f, 0.88f, 0.8f, 1.f));
		break;

	case EZSRoundPhase::Active:
	{
		// The round number slams into the middle of the screen in blood, its drips run, then it flies to the corner.
		const float Age = Now - GS->RoundStartTime;
		if (Age < 2.65f)
		{
			FLinearColor C = RoundRed;
			C.A = FMath::Clamp(Age / 0.12f, 0.f, 1.f);
			const float Fly = FMath::Clamp((Age - 2.3f) / 0.35f, 0.f, 1.f);
			const float Ease = Fly * Fly * (3.f - 2.f * Fly);
			const float Slam = 1.f + 0.5f * FMath::Square(FMath::Clamp(1.f - Age / 0.2f, 0.f, 1.f));
			const float BigH = 300.f * Scale * Slam;
			const float NX = FMath::Lerp(Canvas->ClipX * 0.5f, 124.f * Scale, Ease);
			const float NY = FMath::Lerp(Canvas->ClipY * 0.2f, 78.f * Scale, Ease);   // the dial's number sits at CY - 100
			const float NH = FMath::Lerp(BigH, 190.f * Scale, Ease);
			const float Shake = FMath::Clamp(1.f - Age / 0.3f, 0.f, 1.f) * 8.f * Scale;
			DrawBloodNumber(GS->Round, NX + FMath::Sin(Age * 90.f) * Shake, NY, NH, 1.f - 0.3f * Ease, FMath::Clamp((Age - 0.1f) / 1.f, 0.f, 1.f), true);
			if (Fly <= 0.f)
			{
				FLinearColor Bone(0.92f, 0.88f, 0.8f, C.A);
				DrawPunchText(TEXT("ROUND"), Canvas->ClipX * 0.5f, NY - 34.f * Scale, Big, 1.6f * Scale, Bone);
			}
			if (GS->bBlitzRound)
			{
				FLinearColor B = HeadGold;
				B.A = C.A;
				DrawPunchText(TEXT("BLITZ - THEY ALL RUN"), Canvas->ClipX * 0.5f, NY + NH * 0.98f, Small, 1.6f * Scale, B);
			}
		}
		break;
	}

	case EZSRoundPhase::Break:
		DrawPunchText(FString::Printf(TEXT("ROUND %d"), GS->Round), Canvas->ClipX * 0.5f, CY - 52.f * Scale, Big, 1.5f * Scale, FLinearColor(0.92f, 0.88f, 0.8f, 1.f));
		DrawBloodText(TEXT("SURVIVED"), Canvas->ClipX * 0.5f, CY - 22.f * Scale, 104.f * Scale, FMath::Clamp(PhaseAge / 0.2f, 0.f, 1.f), FMath::Clamp(PhaseAge / 1.f, 0.f, 1.f));
		DrawPunchText(FString::Printf(TEXT("NEXT ROUND IN %d"), FMath::CeilToInt(GS->PhaseTimeLeft)), Canvas->ClipX * 0.5f, CY + 112.f * Scale, Small, 1.5f * Scale, HeadGold);
		break;

	case EZSRoundPhase::GameOver:
		DrawResults(GS, Scale);
		break;
	}

	if (GS->Phase != EZSRoundPhase::GameOver)
	{
		DrawRunEconomy(GS, Scale);
		DrawTask(GS, Scale);
		DrawMissionTracker(Scale);
		DrawPowerUps(GS, Scale);
		DrawBoss(GS, Scale);
	}
	DrawPauseMenu(Scale);
}

void AZSHUD::DrawBunker(AZSBunkerGameMode* GM, float Scale)
{
	const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	const AZSPlayerController* PC = Cast<AZSPlayerController>(GetOwningPlayerController());
	if (!Profile || (PC && PC->IsMenuOpen()))
	{
		return;
	}
	// Survivor card, in the menus' style: a slanted dark plate with a red edge, the place in big italics, a gold level
	// badge with the XP bar, cash, and what you'd deploy with.
	UFont* Font = ZSFonts::Condensed();
	UFont* Big = ZSFonts::Display();
	const FLinearColor Bone(0.92f, 0.88f, 0.8f, 1.f);
	const float PX = 36.f * Scale, PY = 28.f * Scale, PW = 470.f * Scale, PH = (Profile->GetPrestige() || Profile->CanPrestige() ? 262.f : 236.f) * Scale, Lean = 24.f * Scale;
	DrawQuad(FVector2D(PX, PY), FVector2D(PX + PW + Lean, PY), FVector2D(PX + PW, PY + PH), FVector2D(PX, PY + PH), FLinearColor(0.02f, 0.02f, 0.025f, 0.72f));
	DrawRect(FLinearColor(0.85f, 0.1f, 0.07f, 0.95f), PX, PY, 5.f * Scale, PH);
	const float X = PX + 26.f * Scale;
	float Y = PY + 16.f * Scale;
	DrawPunchText(GetWorld()->GetMapName().Contains(TEXT("Rooftop")) ? TEXT("THE ROOFTOP") : TEXT("THE BUNKER"), X, Y, Big, 2.1f * Scale, Bone, false);
	Y += 62.f * Scale;
	DrawQuad(FVector2D(X, Y), FVector2D(X + 190.f * Scale, Y), FVector2D(X + 184.f * Scale, Y + 4.f * Scale), FVector2D(X, Y + 4.f * Scale), FLinearColor(0.85f, 0.1f, 0.07f, 0.9f));
	Y += 16.f * Scale;

	// Level badge and XP.
	const float BW = 92.f * Scale, BH = 38.f * Scale;
	DrawQuad(FVector2D(X, Y), FVector2D(X + BW + 8.f * Scale, Y), FVector2D(X + BW, Y + BH), FVector2D(X, Y + BH), FLinearColor(0.95f, 0.72f, 0.2f, 0.95f));
	DrawText(FString::Printf(TEXT("LV %d"), Profile->GetLevel()), FLinearColor(0.08f, 0.06f, 0.03f, 1.f), X + 10.f * Scale, Y + 4.f * Scale, Big, 1.15f * Scale);
	const float Pct = FMath::Clamp(static_cast<float>(Profile->GetLevelXP()) / FMath::Max(1, Profile->GetXPToNextLevel()), 0.f, 1.f);
	const float XBX = X + BW + 20.f * Scale, XBW = 290.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), XBX, Y + 20.f * Scale, XBW, 7.f * Scale);
	DrawRect(FLinearColor(0.95f, 0.72f, 0.2f, 0.95f), XBX, Y + 20.f * Scale, XBW * Pct, 7.f * Scale);
	DrawText(FString::Printf(TEXT("%d / %d XP"), Profile->GetLevelXP(), Profile->GetXPToNextLevel()), FLinearColor(0.8f, 0.8f, 0.8f, 0.9f), XBX, Y - 4.f * Scale, Font, 1.1f * Scale);
	Y += BH + 10.f * Scale;
	if (const int32 Rank = Profile->GetPrestige())
	{
		DrawText(FString::Printf(TEXT("PRESTIGE %d  %s"), Rank, *UZSProfileSubsystem::PrestigeTier(Rank).ToString().ToUpper()), UZSProfileSubsystem::PrestigeColor(Rank), X, Y, Font, 1.05f * Scale);
		Y += 26.f * Scale;
	}
	else if (Profile->CanPrestige())
	{
		DrawText(TEXT("PRESTIGE READY - MISSION BOARD"), HeadGold, X, Y, Font, 1.05f * Scale);
		Y += 26.f * Scale;
	}

	// Cash, then what you'd take out.
	DrawPunchText(FString::Printf(TEXT("$%s"), *FText::AsNumber(Profile->GetCash()).ToString()), X, Y, Big, 1.6f * Scale, FLinearColor(0.55f, 0.95f, 0.45f, 1.f), false);
	Y += 48.f * Scale;
	FString Loadout;
	for (const FText& N : Profile->GetLoadoutNames())
	{
		Loadout += (Loadout.IsEmpty() ? TEXT("") : TEXT("  /  ")) + N.ToString().ToUpper();
	}
	DrawText(FString::Printf(TEXT("LOADOUT %d"), Profile->GetActiveLoadoutIndex() + 1), FLinearColor(0.95f, 0.2f, 0.15f, 1.f), X, Y, Font, 1.2f * Scale);
	DrawText(Loadout.IsEmpty() ? TEXT("FREE P9 SIDEARM") : Loadout, HudWhite, X + 110.f * Scale, Y, Font, 1.2f * Scale);

	// Small dot so stations are easy to aim at.
	FCanvasTileItem Dot(FVector2D(Canvas->ClipX * 0.5f - 2.f * Scale, Canvas->ClipY * 0.5f - 2.f * Scale), FVector2D(4.f * Scale, 4.f * Scale), HudWhite);
	Dot.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Dot);

	{
		// A key chip, not a sentence: what to do here, at a glance.
		const FString Hint = TEXT("WALK UP TO A STATION AND INTERACT       DEPLOY FROM THE MAP TABLE");
		float TW = 0.f, TH = 0.f;
		GetTextSize(Hint, TW, TH, Font, 1.25f * Scale);
		const float HX = Canvas->ClipX * 0.5f - TW * 0.5f, HY = Canvas->ClipY - 82.f * Scale;
		DrawQuad(FVector2D(HX - 24.f * Scale, HY - 8.f * Scale), FVector2D(HX + TW + 34.f * Scale, HY - 8.f * Scale), FVector2D(HX + TW + 24.f * Scale, HY + TH + 8.f * Scale), FVector2D(HX - 34.f * Scale, HY + TH + 8.f * Scale), FLinearColor(0.02f, 0.02f, 0.025f, 0.62f));
		DrawRect(FLinearColor(0.85f, 0.1f, 0.07f, 0.9f), HX - 24.f * Scale, HY + TH + 6.f * Scale, TW + 48.f * Scale, 2.f * Scale);
		DrawText(Hint, FLinearColor(0.9f, 0.88f, 0.84f, 0.95f), HX, HY, Font, 1.25f * Scale);
	}

	if (GM->NoticeTime > 0.f)
	{
		GM->NoticeTime -= GetWorld()->GetDeltaSeconds();
		DrawCentered(GM->Notice.ToString(), Canvas->ClipY * 0.3f, Font, 1.3f * Scale, HeadGold);
	}
}

void AZSHUD::DrawTask(const AZSGameState_Survival* GS, float Scale)
{
	UFont* Font = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	const float X = 46.f * Scale;
	float Y = 262.f * Scale;
	auto Text = [&](const FString& S, float TextScale, const FLinearColor& C)
	{
		DrawText(S, HudShadow, X + 2.f, Y + 2.f, Font, TextScale * Scale);
		DrawText(S, C, X, Y, Font, TextScale * Scale);
		Y += 28.f * TextScale * Scale;
	};

	if (GS->bTaskActive)
	{
		const FLinearColor Orange(1.f, 0.6f, 0.15f, 1.f);
		Text(FString::Printf(TEXT("TASK: %s"), *GS->TaskTitle.ToString()), 1.35f, Orange);
		Text(GS->TaskStatus.ToString(), 1.05f, HudWhite);
		// Time bar (and progress, where it applies).
		const float BarW = 300.f * Scale, BarH = 6.f * Scale;
		FCanvasTileItem Back(FVector2D(X, Y), FVector2D(BarW, BarH), FLinearColor(0.f, 0.f, 0.f, 0.5f));
		Back.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Back);
		FCanvasTileItem Fill(FVector2D(X, Y), FVector2D(BarW * FMath::Clamp(GS->TaskProgress, 0.f, 1.f), BarH), FLinearColor(0.4f, 0.95f, 0.4f, 0.95f));
		Fill.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Fill);
		Y += 14.f * Scale;
		const bool bHurry = GS->TaskTimeLeft < 10.f;
		Text(FString::Printf(TEXT("%d s"), FMath::CeilToInt(GS->TaskTimeLeft)), 1.2f, bHurry ? KillRed : HudWhite);
		if (Now - GS->TaskStartTime < 3.f)
		{
			PostBand(FString::Printf(TEXT("NEW TASK: %s"), *GS->TaskTitle.ToString()), Orange, 1.8f, GS->TaskStartTime);
		}

		// Beacon indicator: on screen above the marker, or clamped to the screen edge.
		const APlayerController* PC = GetOwningPlayerController();
		if (GS->bTaskHasMarker && PC && PC->GetPawn())
		{
			FVector2D P;
			const FVector World = GS->TaskMarker + FVector(0.f, 0.f, 150.f);
			const bool bOnScreen = PC->ProjectWorldLocationToScreen(World, P, false);
			const FVector ToMarker = World - PC->PlayerCameraManager->GetCameraLocation();
			const bool bBehind = FVector::DotProduct(ToMarker, PC->PlayerCameraManager->GetCameraRotation().Vector()) < 0.f;
			const float M = 40.f * Scale;
			if (!bOnScreen || bBehind)
			{
				// Point toward it along the bottom of the screen.
				const FVector Local = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(ToMarker);
				P.X = Local.Y >= 0.f ? Canvas->ClipX - M : M;
				P.Y = Canvas->ClipY * 0.5f;
			}
			P.X = FMath::Clamp(P.X, M, Canvas->ClipX - M);
			P.Y = FMath::Clamp(P.Y, M, Canvas->ClipY - M);
			const float Dist = FVector::Dist(PC->GetPawn()->GetActorLocation(), GS->TaskMarker) / 100.f;
			const FLinearColor C = GS->TaskTitle.ToString().Contains(TEXT("BEACON")) ? FLinearColor(0.3f, 0.85f, 1.f, 1.f) : Orange;
			const float D = 10.f * Scale;
			DrawLine(P.X, P.Y - D, P.X + D, P.Y, C, 3.f);
			DrawLine(P.X + D, P.Y, P.X, P.Y + D, C, 3.f);
			DrawLine(P.X, P.Y + D, P.X - D, P.Y, C, 3.f);
			DrawLine(P.X - D, P.Y, P.X, P.Y - D, C, 3.f);
			const FString DistText = FString::Printf(TEXT("%.0f m"), Dist);
			float TW, TH;
			GetTextSize(DistText, TW, TH, Font, Scale);
			DrawText(DistText, C, P.X - TW * 0.5f, P.Y + D + 4.f, Font, Scale);
		}
	}
	else if (Now - GS->TaskResultTime < 3.f && !GS->TaskResult.IsEmpty())
	{
		const bool bOk = GS->TaskResult.ToString().Contains(TEXT("COMPLETE"));
		FLinearColor C = bOk ? HeadGold : KillRed;
		C.A = FMath::Clamp(3.f - (Now - GS->TaskResultTime), 0.f, 1.f);
		PostBand(GS->TaskResult.ToString(), C, 2.f, GS->TaskResultTime);
	}
}

void AZSHUD::DrawWorldMarker(const FVector& World, const FString& Label, const FLinearColor& Color, float Scale, bool bPinToEdge)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	UFont* Font = ZSFonts::Condensed();
	FVector2D P;
	const bool bOnScreen = PC->ProjectWorldLocationToScreen(World, P, false);
	const FVector ToMarker = World - PC->PlayerCameraManager->GetCameraLocation();
	const bool bBehind = FVector::DotProduct(ToMarker, PC->PlayerCameraManager->GetCameraRotation().Vector()) < 0.f;
	const float M = 56.f * Scale;
	bool bEdge = false;
	if (!bOnScreen || bBehind || P.X < M || P.X > Canvas->ClipX - M || P.Y < M || P.Y > Canvas->ClipY - M)
	{
		if (!bPinToEdge)
		{
			return;   // the compass shows which way
		}
		// Off screen: pinned to the edge, on the side to turn towards.
		const FVector Local = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(ToMarker);
		const FVector2D Dir = FVector2D(Local.Y, -Local.Z).GetSafeNormal();
		const FVector2D Mid(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		const float Reach = FMath::Min(Canvas->ClipX * 0.5f - M, Canvas->ClipY * 0.5f - M);
		P = Mid + (bBehind && FMath::Abs(Dir.X) < 0.2f ? FVector2D(Local.Y >= 0.f ? 1.f : -1.f, 0.f) : Dir) * Reach;
		bEdge = true;
	}
	const float D = 12.f * Scale;
	// A diamond with a pulse ring; on the edge, a chevron pointing out.
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f);
	DrawQuad(FVector2D(P.X, P.Y - D), FVector2D(P.X + D, P.Y), FVector2D(P.X, P.Y + D), FVector2D(P.X - D, P.Y), FLinearColor(Color.R, Color.G, Color.B, 0.85f));
	const float R = D * (1.6f + 0.5f * Pulse);
	DrawLine(P.X, P.Y - R, P.X + R, P.Y, FLinearColor(Color.R, Color.G, Color.B, 0.5f * (1.f - Pulse)), 2.f);
	DrawLine(P.X + R, P.Y, P.X, P.Y + R, FLinearColor(Color.R, Color.G, Color.B, 0.5f * (1.f - Pulse)), 2.f);
	DrawLine(P.X, P.Y + R, P.X - R, P.Y, FLinearColor(Color.R, Color.G, Color.B, 0.5f * (1.f - Pulse)), 2.f);
	DrawLine(P.X - R, P.Y, P.X, P.Y - R, FLinearColor(Color.R, Color.G, Color.B, 0.5f * (1.f - Pulse)), 2.f);
	const float Dist = PC->GetPawn() ? FVector::Dist(PC->GetPawn()->GetActorLocation(), World) / 100.f : 0.f;
	const FString Text = FString::Printf(TEXT("%s  %.0f m"), *Label, Dist);
	float TW, TH;
	GetTextSize(Text, TW, TH, Font, 1.05f * Scale);
	const float TX = FMath::Clamp(P.X - TW * 0.5f, 8.f, Canvas->ClipX - TW - 8.f);
	const float TY = bEdge && P.Y > Canvas->ClipY * 0.5f ? P.Y - D - TH - 6.f : P.Y + D + 6.f;
	DrawText(Text, HudShadow, TX + 2.f, TY + 2.f, Font, 1.05f * Scale);
	DrawText(Text, Color, TX, TY, Font, 1.05f * Scale);
}

void AZSHUD::DrawCompass(const AZSGameState_Survival* GS, float Scale)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	UFont* Font = ZSFonts::Condensed();
	const float W = 640.f * Scale, H = 30.f * Scale;
	const float CX = Canvas->ClipX * 0.5f, Y = 14.f * Scale;
	const float Span = 150.f;   // degrees shown across the strip
	const float Yaw = PC->PlayerCameraManager->GetCameraRotation().Yaw;
	// A soft dark band that fades out at both ends.
	const int32 Bands = 16;
	for (int32 i = 0; i < Bands; ++i)
	{
		const float T = (i + 0.5f) / Bands;
		const float A = 0.62f * FMath::Sin(T * PI);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, A), CX - W * 0.5f + W * i / Bands, Y, W / Bands + 1.f, H);
	}
	auto ToX = [&](float Bearing, float& OutX) -> bool
	{
		const float D = FRotator::NormalizeAxis(Bearing - Yaw);
		OutX = CX + D / (Span * 0.5f) * (W * 0.5f);
		return FMath::Abs(D) <= Span * 0.5f;
	};
	// Ticks every 15 degrees, letters on the eighths.
	static const TCHAR* Names[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	for (int32 B = 0; B < 360; B += 15)
	{
		float X;
		if (!ToX(float(B), X))
		{
			continue;
		}
		const float Edge = 1.f - FMath::Abs(X - CX) / (W * 0.5f);
		const FLinearColor C(1.f, 1.f, 1.f, 0.85f * FMath::Clamp(Edge * 2.f, 0.f, 1.f));
		if (B % 45 == 0)
		{
			const FString L = Names[B / 45];
			float TW, TH;
			GetTextSize(L, TW, TH, Font, (B % 90 == 0 ? 1.15f : 0.9f) * Scale);
			DrawText(L, B == 0 ? FLinearColor(1.f, 0.35f, 0.25f, C.A) : C, X - TW * 0.5f, Y + (H - TH) * 0.5f, Font, (B % 90 == 0 ? 1.15f : 0.9f) * Scale);
		}
		else
		{
			DrawRect(C * FLinearColor(1.f, 1.f, 1.f, 0.6f), X - 1.f, Y + H * 0.62f, 2.f, H * 0.3f);
		}
	}
	// The nearest ammo caches (amber), up to three within 120 m.
	const APawn* Me = GetOwningPawn();
	if (const AZSGameMode_Expedition* GM = Me ? GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>() : nullptr)
	{
		TArray<TPair<float, FVector>> Near;
		for (const TWeakObjectPtr<AActor>& Weak : GM->GetSupplyCaches())
		{
			if (const AActor* Crate = Weak.Get())
			{
				const float D = FVector::Dist2D(Crate->GetActorLocation(), Me->GetActorLocation());
				if (D < 12000.f) { Near.Emplace(D, Crate->GetActorLocation()); }
			}
		}
		Near.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key < B.Key; });
		for (int32 i = 0; i < FMath::Min(3, Near.Num()); ++i)
		{
			float AX;
			if (ToX((Near[i].Value - Me->GetActorLocation()).Rotation().Yaw, AX))
			{
				const FLinearColor C(1.f, 0.72f, 0.2f, i == 0 ? 0.95f : 0.6f);
				const float S = 5.f * Scale;
				DrawRect(C, AX - S, Y + H * 0.5f - S, S * 2.f, S * 2.f);
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), AX - S * 0.25f, Y + H * 0.5f - S * 0.7f, S * 0.5f, S * 1.4f);   // a round standing in the box
				if (i == 0)
				{
					const FString T = FString::Printf(TEXT("AMMO %.0fm"), Near[i].Key / 100.f);
					float TW, TH;
					GetTextSize(T, TW, TH, Font, 0.75f * Scale);
					DrawText(T, HudShadow, AX - TW * 0.5f + 1.f, Y + H + 3.f * Scale + 1.f, Font, 0.75f * Scale);
					DrawText(T, C, AX - TW * 0.5f, Y + H + 3.f * Scale, Font, 0.75f * Scale);
				}
			}
		}
	}
	// The LZ (green; red while the exfil is held).
	float LX;
	if (Me && ToX((GS->LZ - Me->GetActorLocation()).Rotation().Yaw, LX))
	{
		const FLinearColor C = GS->ExfilState == 1 ? KillRed : FLinearColor(0.4f, 1.f, 0.45f, 1.f);
		const float D = 7.f * Scale, MY = Y + H + 7.f * Scale;
		DrawQuad(FVector2D(LX, MY - D), FVector2D(LX + D, MY), FVector2D(LX, MY + D), FVector2D(LX - D, MY), C);
		const FString T = FString::Printf(TEXT("LZ %.0fm"), FVector::Dist2D(Me->GetActorLocation(), GS->LZ) / 100.f);
		float TW, TH;
		GetTextSize(T, TW, TH, Font, 0.85f * Scale);
		DrawText(T, HudShadow, LX - TW * 0.5f + 1.5f, MY + D + 3.f * Scale + 1.5f, Font, 0.85f * Scale);
		DrawText(T, C, LX - TW * 0.5f, MY + D + 3.f * Scale, Font, 0.85f * Scale);
	}
	// Centre notch and the heading in degrees.
	DrawRect(FLinearColor(1.f, 0.8f, 0.3f, 0.95f), CX - 1.5f, Y - 4.f * Scale, 3.f, 8.f * Scale);
}

bool AZSHUD::DrawExpedition(const AZSGameState_Survival* GS, float Scale)
{
	// Insertion: cinematic bars that slide away, the operation's title card and a typed location line, as the
	// helicopter lifts off.
	{
		const float T = GetWorld()->GetTimeSeconds() - GS->InsertionTime;
		if (T >= 0.f && T < 7.f)
		{
			const float Bars = T < 4.5f ? 1.f : 1.f - FMath::SmoothStep(4.5f, 6.5f, T);
			const float BH = Canvas->ClipY * 0.11f * Bars;
			DrawRect(FLinearColor::Black, 0.f, 0.f, Canvas->ClipX, BH);
			DrawRect(FLinearColor::Black, 0.f, Canvas->ClipY - BH, Canvas->ClipX, BH);
			// Title card: in at 0.6 s, out by 4.8 s.
			const float TitleA = FMath::SmoothStep(0.6f, 1.2f, T) * (1.f - FMath::SmoothStep(4.0f, 4.8f, T));
			if (TitleA > 0.01f)
			{
				const float Y0 = Canvas->ClipY * 0.28f;
				DrawPunchText(GS->OperationName.ToString(), Canvas->ClipX * 0.5f, Y0, ZSFonts::Display(), (2.2f + 0.15f * (1.f - TitleA)) * Scale,
					FLinearColor(0.95f, 0.92f, 0.85f, TitleA));
				const float RuleW = 560.f * Scale * TitleA;
				DrawRect(FLinearColor(0.8f, 0.1f, 0.06f, 0.9f * TitleA), Canvas->ClipX * 0.5f - RuleW * 0.5f, Y0 + 44.f * Scale, RuleW, 3.f * Scale);
				DrawPunchText(FString::Printf(TEXT("KILL %s INFECTED   OR   RECOVER $%s IN VALUABLES"), *FText::AsNumber(GS->KillTarget).ToString(),
					*FText::AsNumber(GS->ValueTarget).ToString()), Canvas->ClipX * 0.5f, Y0 + 74.f * Scale, ZSFonts::Condensed(), 1.35f * Scale, FLinearColor(1.f, 1.f, 1.f, 0.9f * TitleA));
				DrawPunchText(TEXT("THEN CALL THE EXFIL AT THE LZ AND HOLD IT"), Canvas->ClipX * 0.5f, Y0 + 106.f * Scale, ZSFonts::Condensed(), 1.1f * Scale,
					FLinearColor(0.75f, 0.95f, 0.75f, 0.85f * TitleA));
			}
			const FString Line = TEXT("ASHFORD  -  EAST QUARTER  -  DAY 41 OF THE OUTBREAK");
			const int32 Shown = FMath::Clamp(FMath::FloorToInt((T - 0.6f) * 28.f), 0, Line.Len());
			if (Shown > 0 && Bars > 0.05f)
			{
				const FString Typed = Line.Left(Shown) + ((Shown < Line.Len() && FMath::Frac(T * 3.f) < 0.5f) ? TEXT("_") : TEXT(""));
				UFont* Mono = ZSFonts::Condensed();
				DrawText(Typed, FLinearColor(0.75f, 0.95f, 0.75f, 0.9f * Bars), 60.f * Scale, Canvas->ClipY - BH + BH * 0.32f, Mono, 1.15f * Scale);
			}
			if (T < 4.5f)
			{
				return true;   // nothing else on screen while the bars are down
			}
		}
	}
	DrawCompass(GS, Scale);
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Green(0.4f, 1.f, 0.45f, 1.f), Gold(1.f, 0.78f, 0.3f, 1.f), Dim(0.65f, 0.63f, 0.6f, 0.9f), Bone(0.92f, 0.88f, 0.8f, 1.f);
	auto Num = [](int32 N) { return FText::AsNumber(N).ToString(); };

	// ---- The operation card (top left) ----
	const float X = 30.f * Scale, W = 470.f * Scale;
	float Y = 30.f * Scale;
	const float CardH = (GS->bObjectiveDone ? 150.f : 196.f) * Scale;
	DrawPlate(X, Y, W, CardH, FLinearColor(0.02f, 0.02f, 0.02f, 0.72f));
	DrawRect(GS->bObjectiveDone ? Green : FLinearColor(0.75f, 0.08f, 0.05f, 0.95f), X, Y, 5.f * Scale, CardH);
	const FString Op = GS->OperationName.ToString();
	DrawText(Op, HudShadow, X + 22.f * Scale, Y + 12.f * Scale, Big, 0.95f * Scale);
	DrawText(Op, Bone, X + 20.f * Scale, Y + 10.f * Scale, Big, 0.95f * Scale);
	// Threat chip on the right of the title; it flashes when it rises.
	{
		const FString Threat = FString::Printf(TEXT("THREAT %d"), FMath::Max(1, GS->Round));
		float TW, TH;
		GetTextSize(Threat, TW, TH, Small, 1.f * Scale);
		const float Flash = FMath::Clamp(1.f - (Now - GS->ThreatTime) / 1.5f, 0.f, 1.f) * (0.5f + 0.5f * FMath::Sin(Now * 18.f));
		const float CX = X + W - TW - 26.f * Scale, CY = Y + 14.f * Scale;
		DrawRect(FLinearColor(0.55f + 0.4f * Flash, 0.06f, 0.04f, 0.9f), CX - 8.f * Scale, CY - 3.f * Scale, TW + 16.f * Scale, TH + 6.f * Scale);
		DrawText(Threat, FLinearColor::White, CX, CY, Small, 1.f * Scale);
	}
	Y += 58.f * Scale;
	auto ObjectiveLine = [&](const FString& Label, const FString& Count, float Frac, const FLinearColor& BarColor)
	{
		DrawText(Label, HudShadow, X + 22.f * Scale, Y + 2.f, Small, 1.1f * Scale);
		DrawText(Label, HudWhite, X + 20.f * Scale, Y, Small, 1.1f * Scale);
		float CW, CH;
		GetTextSize(Count, CW, CH, Small, 1.1f * Scale);
		DrawText(Count, BarColor, X + W - CW - 18.f * Scale, Y, Small, 1.1f * Scale);
		Y += 30.f * Scale;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.1f), X + 20.f * Scale, Y, W - 38.f * Scale, 5.f * Scale);
		DrawRect(BarColor, X + 20.f * Scale, Y, (W - 38.f * Scale) * FMath::Clamp(Frac, 0.f, 1.f), 5.f * Scale);
		Y += 14.f * Scale;
	};
	if (GS->bObjectiveDone)
	{
		const float P = 0.75f + 0.25f * FMath::Sin(Now * 4.f);
		DrawText(TEXT("OBJECTIVE COMPLETE"), FLinearColor(Green.R, Green.G, Green.B, P), X + 20.f * Scale, Y, Small, 1.35f * Scale);
		Y += 36.f * Scale;
		DrawText(TEXT("Get to the LZ and call the exfil - or keep looting"), HudWhite, X + 20.f * Scale, Y, Small, 1.f * Scale);
		Y += 28.f * Scale;
	}
	else
	{
		ObjectiveLine(FString::Printf(TEXT("KILL %s INFECTED"), *Num(GS->KillTarget)), FString::Printf(TEXT("%s / %s"), *Num(GS->Kills), *Num(GS->KillTarget)),
			float(GS->Kills) / FMath::Max(1, GS->KillTarget), FLinearColor(0.85f, 0.15f, 0.1f, 0.95f));
		DrawText(TEXT("- OR -"), Dim, X + W * 0.5f - 22.f * Scale, Y - 6.f * Scale, Small, 0.85f * Scale);
		Y += 14.f * Scale;
		ObjectiveLine(FString::Printf(TEXT("RECOVER $%s IN VALUABLES"), *Num(GS->ValueTarget)), FString::Printf(TEXT("$%s"), *Num(GS->HaulValue)),
			float(GS->HaulValue) / FMath::Max(1, GS->ValueTarget), Gold);
	}
	// Carried haul: at risk until you're out.
	Y = 30.f * Scale + CardH + 8.f * Scale;
	if (GS->HaulItems > 0)
	{
		const FString Haul = FString::Printf(TEXT("HAUL  $%s  -  %d ITEM%s  (LOST IF YOU DIE)"), *Num(GS->HaulValue), GS->HaulItems, GS->HaulItems == 1 ? TEXT("") : TEXT("S"));
		DrawText(Haul, HudShadow, X + 2.f, Y + 2.f, Small, 1.f * Scale);
		DrawText(Haul, Gold, X, Y, Small, 1.f * Scale);
	}

	// ---- Loot labels: what's lying near you (Division-style): a tier-coloured tag with the name and value. ----
	{
		const APlayerController* PC = GetOwningPlayerController();
		const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		const FVector Fwd = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
		int32 Traces = 0;
		for (const TWeakObjectPtr<AZSLootItem>& Weak : AZSLootItem::GetAll())
		{
			const AZSLootItem* V = Weak.Get();
			if (!V || !PC)
			{
				continue;
			}
			const FZSValuable& Val = V->GetValuable();
			const FVector At = V->GetLabelPoint();
			const float Dist = FVector::Dist(Cam, At);
			const float Range = Val.Tier >= 2 ? 3500.f : (Val.Tier == 1 ? 1800.f : 1000.f);
			if (Dist > Range || FVector::DotProduct((At - Cam).GetSafeNormal(), Fwd) < 0.55f || Traces >= 14)
			{
				continue;
			}
			++Traces;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLootLabel), false, PC->GetPawn());
			Params.AddIgnoredActor(V);
			if (GetWorld()->LineTraceTestByChannel(Cam, At, ECC_Visibility, Params))
			{
				continue;   // behind a wall
			}
			FVector2D S;
			if (!PC->ProjectWorldLocationToScreen(At, S, false))
			{
				continue;
			}
			const FLinearColor C = ZSValuableCatalog::TierColor(Val.Tier);
			const float Fade = FMath::Clamp((Range - Dist) / (Range * 0.25f), 0.f, 1.f);
			const float D = 6.f * Scale;
			DrawQuad(FVector2D(S.X, S.Y - D), FVector2D(S.X + D, S.Y), FVector2D(S.X, S.Y + D), FVector2D(S.X - D, S.Y), FLinearColor(C.R, C.G, C.B, 0.9f * Fade));
			// Close: name and value. Further off (valuable / rare only): just the value.
			const FString Text = Dist < 900.f ? FString::Printf(TEXT("%s  $%d"), *Val.Name.ToUpper(), Val.Value) : FString::Printf(TEXT("$%d"), Val.Value);
			float TW, TH;
			GetTextSize(Text, TW, TH, Small, 0.95f * Scale);
			DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.7f * Fade), S.X + D + 6.f * Scale + 1.5f, S.Y - TH * 0.5f + 1.5f, Small, 0.95f * Scale);
			DrawText(Text, FLinearColor(C.R, C.G, C.B, Fade), S.X + D + 6.f * Scale, S.Y - TH * 0.5f, Small, 0.95f * Scale);
		}
	}

	// ---- The LZ marker ----
	const APawn* Me = GetOwningPawn();
	const float LZDist = Me ? FVector::Dist2D(Me->GetActorLocation(), GS->LZ) : 0.f;
	if (GS->ExfilState == 1 ? GS->bOutsideLZ : LZDist > 2500.f || GS->bObjectiveDone)
	{
		const bool bUrgent = GS->ExfilState == 1;
		DrawWorldMarker(GS->LZ + FVector(0.f, 0.f, 350.f), GS->ExfilState == 1 ? TEXT("EXFIL") : TEXT("LZ"), bUrgent ? KillRed : Green, Scale, false);
	}
	// Ammo caches close by (on screen only; the compass shows the way to the nearest).
	if (const AZSGameMode_Expedition* GM = Me ? GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>() : nullptr)
	{
		for (const TWeakObjectPtr<AActor>& Weak : GM->GetSupplyCaches())
		{
			const AActor* Crate = Weak.Get();
			if (Crate && FVector::DistSquared(Crate->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(2500.f)
				&& FVector::DistSquared(Crate->GetActorLocation(), Me->GetActorLocation()) > FMath::Square(250.f))
			{
				DrawWorldMarker(Crate->GetActorLocation() + FVector(0.f, 0.f, 140.f), TEXT("AMMO"), FLinearColor(1.f, 0.72f, 0.2f, 1.f), Scale, false);
			}
		}
	}

	// ---- The exfil hold (top centre) ----
	if (GS->ExfilState >= 1)
	{
		const float CX = Canvas->ClipX * 0.5f, TopY = 84.f * Scale;   // under the compass
		if (GS->ExfilState == 2)
		{
			DrawPunchText(TEXT("EXTRACTING"), CX, TopY + 20.f * Scale, Big, 1.6f * Scale, Green);
		}
		else
		{
			const int32 Secs = FMath::CeilToInt(GS->ExfilTimeLeft);
			const FString Title = GS->bOutsideLZ ? TEXT("GET BACK TO THE LZ") : TEXT("HOLD THE LZ");
			const FLinearColor TC = GS->bOutsideLZ ? FLinearColor(1.f, 0.25f, 0.2f, 0.7f + 0.3f * FMath::Sin(Now * 9.f)) : Bone;
			// Big and plain: it's read in glances mid-fight. The last 5 seconds pulse.
			const float Last = Secs <= 5 ? 0.5f + 0.5f * FMath::Abs(FMath::Sin(Now * 6.f)) : 0.f;
			DrawPunchText(Title, CX, TopY + 6.f * Scale, Small, 2.3f * Scale, TC);
			DrawPunchText(FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60), CX, TopY + 66.f * Scale, Big, (2.6f + 0.4f * Last) * Scale,
				GS->bOutsideLZ ? Dim : FMath::Lerp(Green, FLinearColor::White, Last));
			const float BW = 520.f * Scale, BY = TopY + 116.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CX - BW * 0.5f - 2.f, BY - 2.f, BW + 4.f, 12.f * Scale + 4.f);
			DrawRect(Green, CX - BW * 0.5f, BY, BW * (1.f - GS->ExfilTimeLeft / FMath::Max(1.f, GS->ExfilHold)), 12.f * Scale);
		}
	}
	return false;
}

void AZSHUD::AddScreenBlood(const APawn* Player, float Amount)
{
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	AZSHUD* HUD = PC ? Cast<AZSHUD>(PC->GetHUD()) : nullptr;
	if (!HUD)
	{
		return;
	}
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Amount * 7.f), 1, 10);
	for (int32 i = 0; i < Count; ++i)
	{
		FBloodBlob& B = HUD->BloodBlobs.AddDefaulted_GetRef();
		// Mostly towards the edges, some across the middle for big splatters.
		const float Edge = FMath::FRand() < 0.75f ? 1.f : 0.5f;
		B.Pos = FVector2D(FMath::FRandRange(0.05f, 0.95f), FMath::FRandRange(0.05f, 0.95f));
		B.Pos = FVector2D(0.5f, 0.5f) + (B.Pos - FVector2D(0.5f, 0.5f)).GetSafeNormal() * FMath::FRandRange(0.2f, 0.48f) * Edge;
		B.Radius = FMath::FRandRange(30.f, 90.f) * (0.6f + Amount);
		B.MaxLife = B.Life = FMath::FRandRange(1.8f, 3.2f);
		for (int32 s = 0; s < 16; ++s) { B.Shape.Add(FMath::FRandRange(0.65f, 1.25f)); }
		B.Pool = HUD->TakeBloodMaterial();
		B.Rot = FMath::FRandRange(0.f, 360.f);
	}
	while (HUD->BloodBlobs.Num() > 30) { HUD->BloodBlobs.RemoveAt(0); }
}

int32 AZSHUD::TakeBloodMaterial()
{
	// A pool of material instances, each showing one of the blood decal pack's splatters (colour + opacity textures).
	if (!bBloodPoolTried)
	{
		bBloodPoolTried = true;
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_ScreenBlood.M_ZS_ScreenBlood"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		static const int32 Sets[] = { 2, 3, 4, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20 };
		TArray<TPair<UTexture*, UTexture*>> Tex;
		for (const int32 N : Sets)
		{
			UTexture* Col = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/textures/bs_%d_color.bs_%d_color"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet);
			UTexture* Op = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/textures/bs_%d_opacity.bs_%d_opacity"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Col && Op) { Tex.Emplace(Col, Op); }
		}
		if (Base && Tex.Num() > 0)
		{
			for (int32 i = 0; i < 32; ++i)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
				const TPair<UTexture*, UTexture*>& T = Tex[i % Tex.Num()];
				MID->SetTextureParameterValue(TEXT("Splat"), T.Key);
				MID->SetTextureParameterValue(TEXT("Mask"), T.Value);
				MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.3f, 0.015f, 0.01f));   // the pack's colour maps are near grey: push them to blood red
				BloodPool.Add(MID);
			}
		}
	}
	if (BloodPool.Num() == 0)
	{
		return -1;
	}
	NextBloodPool = (NextBloodPool + 1) % BloodPool.Num();   // round robin: 32 > the 30-blob cap, so live blobs never share one
	return NextBloodPool;
}

void AZSHUD::DrawScreenBlood(float DeltaTime)
{
	const float Scale = Canvas->ClipY / 1080.f;
	for (int32 i = BloodBlobs.Num() - 1; i >= 0; --i)
	{
		FBloodBlob& B = BloodBlobs[i];
		B.Life -= DeltaTime;
		if (B.Life <= 0.f)
		{
			BloodBlobs.RemoveAt(i);   // keep age order: the pool round-robin relies on it
			continue;
		}
		const float A = FMath::Clamp(B.Life / (B.MaxLife * 0.6f), 0.f, 1.f) * 0.8f;
		const FVector2D C(B.Pos.X * Canvas->ClipX, B.Pos.Y * Canvas->ClipY + (B.MaxLife - B.Life) * 6.f * Scale);   // slowly runs down
		const float R = B.Radius * Scale;
		if (BloodPool.IsValidIndex(B.Pool) && BloodPool[B.Pool])
		{
			// A real splatter, rotated, running down the lens as it fades.
			UMaterialInstanceDynamic* MID = BloodPool[B.Pool];
			MID->SetScalarParameterValue(TEXT("Alpha"), FMath::Clamp(A * 1.15f, 0.f, 0.95f));
			const float S = R * 2.6f;
			FCanvasTileItem Tile(C - FVector2D(S, S) * 0.5f, MID->GetRenderProxy(), FVector2D(S, S));
			Tile.Rotation = FRotator(0.f, B.Rot, 0.f);
			Tile.PivotPoint = FVector2D(0.5f, 0.5f);
			Canvas->DrawItem(Tile);
			continue;
		}
		const FLinearColor Col(0.35f, 0.f, 0.f, A);
		const int32 N = B.Shape.Num();
		for (int32 s = 0; s < N; ++s)
		{
			const float A0 = 2.f * PI * s / N, A1 = 2.f * PI * (s + 1) / N;
			const FVector2D P0 = C + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R * B.Shape[s];
			const FVector2D P1 = C + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R * B.Shape[(s + 1) % N];
			FCanvasTriangleItem Tri(C, P0, P1, GWhiteTexture);
			Tri.SetColor(Col);
			Tri.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tri);
		}
	}
}

void AZSHUD::DrawBoss(const AZSGameState_Survival* GS, float Scale)
{
	UFont* Font = ZSFonts::Condensed();
	UFont* Big = ZSFonts::Display();
	const float Now = GetWorld()->GetTimeSeconds();
	if (GS->bBossActive)
	{
		const float W = 760.f * Scale, H = 16.f * Scale;
		const float X = (Canvas->ClipX - W) * 0.5f, Y = 70.f * Scale;
		DrawCentered(GS->BossName.ToString(), Y - 38.f * Scale, Font, 1.5f * Scale, FLinearColor(0.95f, 0.3f, 0.2f, 1.f));
		FCanvasTileItem Back(FVector2D(X - 3.f, Y - 3.f), FVector2D(W + 6.f, H + 6.f), FLinearColor(0.f, 0.f, 0.f, 0.6f));
		Back.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Back);
		const FLinearColor Fill = GS->bBossExposed ? FLinearColor(1.f, 0.85f, 0.2f, 1.f) : FLinearColor(0.75f, 0.06f, 0.04f, 1.f);
		FCanvasTileItem Bar(FVector2D(X, Y), FVector2D(W * FMath::Clamp(GS->BossHealthPct, 0.f, 1.f), H), Fill);
		Canvas->DrawItem(Bar);
		// Phase marks at 66 % and 33 %.
		for (const float Mark : { 0.66f, 0.33f })
		{
			FCanvasTileItem Tick(FVector2D(X + W * Mark - 1.f, Y - 4.f), FVector2D(2.f * Scale, H + 8.f), FLinearColor(1.f, 1.f, 1.f, 0.7f));
			Canvas->DrawItem(Tick);
		}
		DrawCentered(FString::Printf(TEXT("PHASE %d%s"), GS->BossPhase, GS->bBossExposed ? TEXT("   -   WEAK POINTS EXPOSED") : TEXT("")),
			Y + H + 6.f * Scale, Font, 1.f * Scale, GS->bBossExposed ? HeadGold : HudWhite);
	}
	if (Now - GS->BossCalloutTime < 2.5f && !GS->BossCallout.IsEmpty())
	{
		FLinearColor C(1.f, 0.4f, 0.25f, FMath::Clamp(2.5f - (Now - GS->BossCalloutTime), 0.f, 1.f));
		PostBand(GS->BossCallout.ToString(), C, 1.8f, GS->BossCalloutTime);
	}
	if (Now - GS->BossDeathTime < 1.5f)   // world seconds (slow motion makes this ~3 s)
	{
		PostBand(TEXT("THE ABOMINATION IS DEAD"), HeadGold, 3.f, GS->BossDeathTime, TEXT("YOU SURVIVED"));
	}
}

void AZSHUD::DrawPowerUps(const AZSGameState_Survival* GS, float Scale)
{
	UFont* Font = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<EZSPowerUp> Active;
	for (int32 i = 1; i < (int32)EZSPowerUp::MAX; ++i)
	{
		if (GS->PowerUpTimeLeft((EZSPowerUp)i) > 0.f) { Active.Add((EZSPowerUp)i); }
	}
	// Perks: a row of coloured badges above the survivor card (initials, e.g. IH = Iron Hide).
	{
		float BX = 40.f * Scale;
		const float BS = 38.f * Scale;
		const float BY = Canvas->ClipY - 36.f * Scale - 118.f * Scale - BS - 10.f * Scale;
		for (int32 i = 0; i < (int32)EZSPerk::MAX; ++i)
		{
			const EZSPerk P = (EZSPerk)i;
			if (!GS->HasPerk(P))
			{
				continue;
			}
			const FLinearColor C = AZSGameState_Survival::PerkColor(P);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX - 2.f, BY - 2.f, BS + 4.f, BS + 4.f);
			DrawRect(C * FLinearColor(0.55f, 0.55f, 0.55f, 0.95f), BX, BY, BS, BS);
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.2f), BX, BY, BS, BS * 0.3f);
			FString Initials;
			TArray<FString> Words;
			AZSGameState_Survival::PerkName(P).ToString().ParseIntoArray(Words, TEXT(" "));
			for (const FString& Wd : Words) { if (Wd.Len() > 0) { Initials.AppendChar(Wd[0]); } }
			float TW, TH;
			GetTextSize(Initials, TW, TH, Font, 1.1f * Scale);
			DrawText(Initials, FLinearColor(1.f, 1.f, 1.f, 0.97f), BX + (BS - TW) * 0.5f, BY + (BS - TH) * 0.5f, Font, 1.1f * Scale);
			BX += BS + 8.f * Scale;
		}
	}

	const float W = 190.f * Scale;
	float X = Canvas->ClipX * 0.5f - Active.Num() * W * 0.5f;
	const float Y = Canvas->ClipY - 150.f * Scale;
	for (const EZSPowerUp P : Active)
	{
		const float Left = GS->PowerUpTimeLeft(P);
		FLinearColor C = AZSGameState_Survival::PowerUpColor(P);
		if (Left < 4.f && FMath::Fmod(Now * 4.f, 1.f) < 0.4f) { C.A = 0.35f; }
		const FString Name = AZSGameState_Survival::PowerUpName(P).ToString();
		float TW, TH;
		GetTextSize(Name, TW, TH, Font, 1.2f * Scale);
		DrawText(Name, HudShadow, X + (W - TW) * 0.5f + 2.f, Y + 2.f, Font, 1.2f * Scale);
		DrawText(Name, C, X + (W - TW) * 0.5f, Y, Font, 1.2f * Scale);
		const float Dur = FMath::Max(1.f, GS->PowerUpDuration[(int32)P]);
		FCanvasTileItem Bar(FVector2D(X + 20.f * Scale, Y + 30.f * Scale), FVector2D((W - 40.f * Scale) * Left / Dur, 5.f * Scale), C);
		Bar.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Bar);
		X += W;
	}
	if (Now - GS->PowerUpFlashTime < 2.f)
	{
		FLinearColor C = HeadGold;
		C.A = FMath::Clamp(2.f - (Now - GS->PowerUpFlashTime), 0.f, 1.f);
		PostBand(GS->PowerUpFlash.ToString(), C, 2.4f, GS->PowerUpFlashTime);
	}
}

void AZSHUD::DrawMissionTracker(float Scale)
{
	const UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this);
	if (!Missions || !Missions->IsRunActive())
	{
		return;
	}
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	if (!GS || GS->bTaskActive || GS->Phase == EZSRoundPhase::Active)
	{
		return;   // mid-round the left column belongs to the round and the task
	}
	UFont* Font = ZSFonts::Condensed();
	const float X = 46.f * Scale;
	float Y = 262.f * Scale;
	DrawText(TEXT("CHALLENGES"), LabelColor * FLinearColor(1, 1, 1, 0.7f), X, Y, Font, 0.9f * Scale);
	Y += 24.f * Scale;
	int32 Shown = 0;
	for (const FZSMissionStatus& St : Missions->GetActive())
	{
		if (St.bComplete || Shown >= 3)
		{
			continue;
		}
		const bool bDoneThisRun = St.Total() >= St.Mission.Target;
		const FString Line = FString::Printf(TEXT("%s  %d/%d"), *St.Mission.Title.ToString(), St.Total(), St.Mission.Target);
		const FLinearColor C = bDoneThisRun ? HeadGold : FLinearColor(0.85f, 0.85f, 0.85f, 0.75f);
		DrawText(Line, HudShadow, X + 1.f, Y + 1.f, Font, 0.95f * Scale);
		DrawText(Line, C, X, Y, Font, 0.95f * Scale);
		Y += 24.f * Scale;
		++Shown;
	}
}

void AZSHUD::DrawRunEconomy(const AZSGameState_Survival* GS, float Scale)
{
	UFont* Small = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	const float Right = Canvas->ClipX - 70.f * Scale;

	// Run earnings, top right - lost on a fail until the run is won.
	auto RightText = [&](const FString& Text, float Y, float TextScale, const FLinearColor& Color)
	{
		float TW, TH;
		GetTextSize(Text, TW, TH, Small, TextScale);
		DrawText(Text, HudShadow, Right - TW + 2.f, Y + 2.f, Small, TextScale);
		DrawText(Text, Color, Right - TW, Y, Small, TextScale);
	};
	// Above the weapon card (bottom right): cash big, XP under it.
	const float EY = Canvas->ClipY - 36.f * Scale - 112.f * Scale - 10.f * Scale - 62.f * Scale;
	DrawPlate(Right - 200.f * Scale, EY, 230.f * Scale, 62.f * Scale, PlateTint * FLinearColor(1, 1, 1, 0.85f));
	RightText(FString::Printf(TEXT("$%d"), GS->RunCash), EY + 6.f * Scale, 1.6f * Scale, FLinearColor(0.55f, 0.95f, 0.45f, 0.95f));
	// Hit cash ticking up to the left of the readout, as in the classic round-based games.
	if (const float Age = Now - GS->CashTickAt; Age < 1.4f && GS->CashTick > 0)
	{
		const FString Tick = FString::Printf(TEXT("+%d"), GS->CashTick);
		float TW, TH;
		GetTextSize(FString::Printf(TEXT("$%d"), GS->RunCash), TW, TH, Small, 1.6f * Scale);
		float KW, KH;
		GetTextSize(Tick, KW, KH, Small, 1.25f * Scale);
		const float A = Age < 1.f ? 1.f : 1.f - (Age - 1.f) / 0.4f;
		const float X = Right - TW - KW - 14.f * Scale;
		const float Y = EY + 10.f * Scale - Age * 10.f * Scale;
		DrawText(Tick, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), X + 2.f, Y + 2.f, Small, 1.25f * Scale);
		DrawText(Tick, FLinearColor(1.f, 0.86f, 0.25f, A), X, Y, Small, 1.25f * Scale);
	}
	RightText(FString::Printf(TEXT("%d XP  -  AT RISK"), GS->RunXP), EY + 38.f * Scale, 0.95f * Scale, FLinearColor(0.9f, 0.75f, 0.65f, 0.85f));
	// Loot carried (banked if the run is survived), best rarity's colour.
	if (GS->RunLoot.Num() > 0)
	{
		EZSRarity Best = EZSRarity::Common;
		for (const FZSInventoryWeapon& L : GS->RunLoot) { Best = FMath::Max(Best, L.Rarity); }
		const float LY = EY - 32.f * Scale;
		DrawPlate(Right - 200.f * Scale, LY, 230.f * Scale, 28.f * Scale, PlateTint * FLinearColor(1, 1, 1, 0.85f));
		RightText(FString::Printf(TEXT("LOOT x%d  -  AT RISK"), GS->RunLoot.Num()), LY + 5.f * Scale, 1.f * Scale, ZSLoot::RarityColor(Best));
	}

	// Reward popups, right of the crosshair, drifting up.
	float Y = Canvas->ClipY * 0.5f - 20.f * Scale;
	for (int32 i = GS->Popups.Num() - 1; i >= 0; --i)
	{
		const FZSRewardPopup& P = GS->Popups[i];
		const float Age = Now - P.Time;
		const float Life = P.bBig ? 3.f : 1.4f;
		if (Age > Life)
		{
			continue;
		}
		FLinearColor C = P.bBig ? HeadGold : FLinearColor(0.85f, 0.95f, 0.8f, 1.f);
		C.A = FMath::Clamp((Life - Age) / 0.4f, 0.f, 1.f);
		const float S = (P.bBig ? 1.5f : 1.1f) * Scale;
		const float X = Canvas->ClipX * 0.5f + 60.f * Scale;
		const float PY = Y - Age * 18.f * Scale;
		DrawText(P.Text.ToString(), HudShadow * FLinearColor(1, 1, 1, C.A), X + 2.f, PY + 2.f, Small, S);
		DrawText(P.Text.ToString(), C, X, PY, Small, S);
		Y -= 26.f * Scale;
	}

	// Deploy: what a fail would cost, plus any one-off notice.
	if (GS->Phase == EZSRoundPhase::PreGame)
	{
		FString Risk;
		for (const FText& T : GS->AtRisk)
		{
			Risk += (Risk.IsEmpty() ? TEXT("") : TEXT(",  ")) + T.ToString();
		}
		// One compact card low on the screen, clear of the crosshair, the reload bar and the message slot above it.
		float CY = Canvas->ClipY * 0.8f;
		if (!Risk.IsEmpty())
		{
			const FString Line1 = FString::Printf(TEXT("AT RISK:  %s"), *Risk);
			const FString Line2 = TEXT("Die or abandon and you lose this gear and everything you earn this run.");
			float W1, H1, W2, H2;
			GetTextSize(Line1, W1, H1, Small, 1.15f * Scale);
			GetTextSize(Line2, W2, H2, Small, 0.9f * Scale);
			const float CW = FMath::Max(W1, W2) + 48.f * Scale;
			const float CX = Canvas->ClipX * 0.5f - CW * 0.5f;
			DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.72f), CX, CY - 8.f * Scale, CW, H1 + H2 + 22.f * Scale);
			DrawRect(FLinearColor(0.75f, 0.12f, 0.08f, 0.9f), CX, CY - 8.f * Scale, 4.f * Scale, H1 + H2 + 22.f * Scale);
			DrawCentered(Line1, CY, Small, 1.15f * Scale, FLinearColor(0.95f, 0.45f, 0.35f, 1.f));
			DrawCentered(Line2, CY + H1 + 4.f * Scale, Small, 0.9f * Scale, FLinearColor(0.8f, 0.8f, 0.8f, 0.9f));
			CY += H1 + H2 + 30.f * Scale;
		}
		if (!GS->Notice.IsEmpty())
		{
			DrawCentered(GS->Notice.ToString(), CY, Small, 1.0f * Scale, HeadGold);
		}
	}
}

float AZSHUD::DrawPanel(float X, float Y, float W, float H, const FString& Title, const FLinearColor& Accent, float Scale)
{
	DrawRect(FLinearColor(0.02f, 0.02f, 0.025f, 0.82f), X, Y, W, H);
	DrawRect(Accent, X, Y, W, 3.f * Scale);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.06f), X, Y + H - 1.f, W, 1.f);
	if (!Title.IsEmpty())
	{
		DrawText(Title, FLinearColor(Accent.R, Accent.G, Accent.B, 0.95f), X + 16.f * Scale, Y + 12.f * Scale, ZSFonts::Condensed(), 1.05f * Scale);
		return Y + 42.f * Scale;
	}
	return Y + 14.f * Scale;
}

void AZSHUD::DrawExpeditionResults(const AZSGameState_Survival* GS, float Scale)
{
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const FZSRunResult& R = GS->Result;
	const bool bWon = R.Outcome == EZSRunOutcome::Won;
	const float T = GetWorld()->GetRealTimeSeconds() - ResultsShownAt;
	const FLinearColor Good(0.45f, 1.f, 0.55f, 1.f), Bad(1.f, 0.33f, 0.28f, 1.f), Gold(1.f, 0.78f, 0.3f, 1.f), Dim(0.72f, 0.72f, 0.7f, 1.f);
	const FLinearColor Accent = bWon ? Good : Bad;

	// Dim the world, darker toward the bottom.
	DrawRect(bWon ? FLinearColor(0.f, 0.03f, 0.015f, 0.72f) : FLinearColor(0.06f, 0.f, 0.f, 0.74f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	for (int32 i = 0; i < 12; ++i)   // darker toward the bottom, in soft steps
	{
		const float Y0 = Canvas->ClipY * (0.5f + 0.5f * i / 12.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.03f * i), 0.f, Y0, Canvas->ClipX, Canvas->ClipY / 24.f + 1.f);
	}

	// Title.
	float Y = Canvas->ClipY * 0.08f;
	const FString Op = GS->OperationName.IsEmpty() ? FString(TEXT("OPERATION")) : GS->OperationName.ToString();
	if (bWon)
	{
		DrawCentered(Op + TEXT("  -  DEBRIEF"), Y - 18.f * Scale, Small, 1.2f * Scale, Dim);
		DrawPunchText(TEXT("EXTRACTED"), Canvas->ClipX * 0.5f, Y + 52.f * Scale, Big, 3.6f * Scale, Good);
		Y += 128.f * Scale;
	}
	else
	{
		DrawBloodText(R.Outcome == EZSRunOutcome::Abandoned ? TEXT("ABANDONED") : TEXT("YOU DIED"), Canvas->ClipX * 0.5f, Y - 10.f * Scale, 130.f * Scale, 1.f);
		DrawCentered(Op + TEXT("  -  MISSING IN ACTION"), Y + 118.f * Scale, Small, 1.2f * Scale, Dim);
		Y += 160.f * Scale;
	}

	// Stat tiles (deal in one after another).
	const int32 Minutes = FMath::FloorToInt(R.RunTime / 60.f);
	const int32 Seconds = FMath::FloorToInt(R.RunTime) % 60;
	const FString Values[] = { FString::Printf(TEXT("%d:%02d"), Minutes, Seconds), FText::AsNumber(R.Kills).ToString(),
		FText::AsNumber(R.Headshots).ToString(), FString::FromInt(R.RoundReached), FString::Printf(TEXT("$%s"), *FText::AsNumber(R.HaulValue).ToString()) };
	const TCHAR* Labels[] = { TEXT("TIME"), TEXT("KILLS"), TEXT("HEADSHOTS"), TEXT("THREAT"), TEXT("HAUL") };
	const int32 NumTiles = 5;
	const float TileW = 170.f * Scale, TileH = 78.f * Scale, Gap = 14.f * Scale;
	const float RowW = NumTiles * TileW + (NumTiles - 1) * Gap;
	for (int32 i = 0; i < NumTiles; ++i)
	{
		const float A = FMath::SmoothStep(0.15f + i * 0.08f, 0.4f + i * 0.08f, T);
		if (A <= 0.f) { continue; }
		const float X = Canvas->ClipX * 0.5f - RowW * 0.5f + i * (TileW + Gap);
		const float TY = Y + (1.f - A) * 18.f * Scale;
		DrawRect(FLinearColor(0.02f, 0.02f, 0.025f, 0.85f * A), X, TY, TileW, TileH);
		DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.8f * A), X, TY + TileH - 3.f * Scale, TileW, 3.f * Scale);
		float TW, TH;
		GetTextSize(Labels[i], TW, TH, Small, 0.9f * Scale);
		DrawText(Labels[i], FLinearColor(Dim.R, Dim.G, Dim.B, A), X + (TileW - TW) * 0.5f, TY + 8.f * Scale, Small, 0.9f * Scale);
		const bool bHaulLost = i == 4 && !bWon && R.HaulValue > 0;
		const FLinearColor VC = i == 4 ? (bHaulLost ? Bad : Gold) : HudWhite;
		GetTextSize(Values[i], TW, TH, Big, 1.25f * Scale);
		DrawText(Values[i], FLinearColor(VC.R, VC.G, VC.B, A), X + (TileW - TW) * 0.5f, TY + 28.f * Scale, Big, 1.25f * Scale);
		if (bHaulLost)
		{
			DrawRect(FLinearColor(Bad.R, Bad.G, Bad.B, 0.9f * A), X + (TileW - TW) * 0.5f - 4.f, TY + 28.f * Scale + TH * 0.52f, TW + 8.f, 3.f * Scale);   // struck out
		}
	}
	Y += TileH + 26.f * Scale;

	// Two columns: the haul (left), earnings and gear (right).
	const float ColW = 470.f * Scale, ColGap = 24.f * Scale, ColH = 300.f * Scale;
	const float LX = Canvas->ClipX * 0.5f - ColW - ColGap * 0.5f, RX = Canvas->ClipX * 0.5f + ColGap * 0.5f;
	const float ColA = FMath::SmoothStep(0.55f, 0.85f, T);
	if (ColA > 0.f)
	{
		// ---- Haul ----
		float HY = DrawPanel(LX, Y, ColW, ColH, bWon ? TEXT("HAUL  -  TO YOUR STASH") : TEXT("HAUL  -  LEFT BEHIND"), bWon ? Gold : Bad, Scale);
		TArray<FZSValuable> Sorted = R.Haul;
		Sorted.Sort([](const FZSValuable& A, const FZSValuable& B) { return A.Value > B.Value; });
		const int32 Shown = FMath::Min(Sorted.Num(), 7);
		if (Sorted.Num() == 0)
		{
			DrawText(TEXT("No valuables recovered."), Dim, LX + 16.f * Scale, HY, Small, 1.1f * Scale);
		}
		for (int32 i = 0; i < Shown; ++i)
		{
			const FZSValuable& V = Sorted[i];
			const FLinearColor TC = ZSValuableCatalog::TierColor(V.Tier);
			const float RowY = HY + i * 28.f * Scale;
			DrawRect(FLinearColor(TC.R, TC.G, TC.B, 0.9f), LX + 16.f * Scale, RowY + 7.f * Scale, 6.f * Scale, 6.f * Scale);
			DrawText(V.Name.ToUpper(), bWon ? HudWhite : Dim, LX + 30.f * Scale, RowY, Small, 1.05f * Scale);
			const FString Val = FString::Printf(TEXT("$%s"), *FText::AsNumber(V.Value).ToString());
			float TW, TH;
			GetTextSize(Val, TW, TH, Small, 1.05f * Scale);
			DrawText(Val, bWon ? TC : Dim, LX + ColW - 16.f * Scale - TW, RowY, Small, 1.05f * Scale);
		}
		if (Sorted.Num() > Shown)
		{
			DrawText(FString::Printf(TEXT("+ %d more"), Sorted.Num() - Shown), Dim, LX + 30.f * Scale, HY + Shown * 28.f * Scale, Small, 1.f * Scale);
		}
		if (Sorted.Num() > 0)
		{
			const float TotY = Y + ColH - 40.f * Scale;
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), LX + 16.f * Scale, TotY - 6.f * Scale, ColW - 32.f * Scale, 1.f);
			DrawText(FString::Printf(TEXT("%d %s"), R.HaulItems, R.HaulItems == 1 ? TEXT("ITEM") : TEXT("ITEMS")), Dim, LX + 16.f * Scale, TotY, Small, 1.1f * Scale);
			const FString Tot = FString::Printf(TEXT("$%s%s"), *FText::AsNumber(R.HaulValue).ToString(), bWon ? TEXT("") : TEXT("  LOST"));
			float TW, TH;
			GetTextSize(Tot, TW, TH, Big, 0.95f * Scale);
			DrawText(Tot, bWon ? Gold : Bad, LX + ColW - 16.f * Scale - TW, TotY - 4.f * Scale, Big, 0.95f * Scale);
		}

		// ---- Earnings ----
		float EY = DrawPanel(RX, Y, ColW, ColH, bWon ? TEXT("EARNINGS  -  BANKED") : TEXT("EARNINGS  -  LOST"), Accent, Scale);
		auto Line = [&](const FString& L, const FString& V, const FLinearColor& C)
		{
			DrawText(L, Dim, RX + 16.f * Scale, EY, Small, 1.1f * Scale);
			float TW, TH;
			GetTextSize(V, TW, TH, Small, 1.25f * Scale);
			DrawText(V, C, RX + ColW - 16.f * Scale - TW, EY - 2.f * Scale, Small, 1.25f * Scale);
			EY += 32.f * Scale;
		};
		Line(TEXT("XP"), bWon ? FText::AsNumber(R.XPKept).ToString() : FString::Printf(TEXT("%s  LOST"), *FText::AsNumber(R.XPEarned).ToString()), bWon ? Good : Bad);
		Line(TEXT("CASH"), bWon ? FString::Printf(TEXT("$%s"), *FText::AsNumber(R.CashKept).ToString())
			: FString::Printf(TEXT("$%s  LOST"), *FText::AsNumber(R.CashEarned).ToString()), bWon ? Good : Bad);
		if (bWon)
		{
			const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
			if (R.bObjectiveDone && GM)
			{
				Line(TEXT("OPERATION BONUS (INCLUDED)"), FString::Printf(TEXT("+%s XP  +$%s"), *FText::AsNumber(GM->CompletionXP).ToString(),
					*FText::AsNumber(GM->CompletionCash).ToString()), Gold);
			}
			else
			{
				DrawText(TEXT("Extracted early: no operation bonus."), Dim, RX + 16.f * Scale, EY, Small, 1.f * Scale);
				EY += 30.f * Scale;
			}
			EY += 8.f * Scale;
			DrawText(TEXT("Loadout and gear kept."), Good, RX + 16.f * Scale, EY, Small, 1.05f * Scale);
		}
		else
		{
			EY += 8.f * Scale;
			DrawText(TEXT("LOST WITH YOU"), Bad, RX + 16.f * Scale, EY, Small, 1.f * Scale);
			EY += 28.f * Scale;
			int32 Shown2 = 0;
			for (const FText& L : R.LostItems)
			{
				const FString S = L.ToString();
				if (S.StartsWith(TEXT("Haul left behind"))) { continue; }   // the haul panel shows it
				if (++Shown2 > 5) { break; }
				// Clipped to the column (a gun's name with its attachments can run long).
				FString Clip = FString::Printf(TEXT("-  %s"), *S);
				float CW, CH;
				GetTextSize(Clip, CW, CH, Small, 1.0f * Scale);
				while (CW > ColW - 32.f * Scale && Clip.Len() > 8)
				{
					Clip = Clip.LeftChop(4) + TEXT("...");
					GetTextSize(Clip, CW, CH, Small, 1.0f * Scale);
				}
				DrawText(Clip, FLinearColor(0.9f, 0.6f, 0.55f, 1.f), RX + 16.f * Scale, EY, Small, 1.0f * Scale);
				EY += 26.f * Scale;
			}
			if (Shown2 == 0)
			{
				DrawText(TEXT("No gear lost."), Dim, RX + 16.f * Scale, EY, Small, 1.0f * Scale);
			}
		}
	}
	Y += ColH + 26.f * Scale;

	// Level bar.
	const float BarW = RowW, BarH = 10.f * Scale;
	const float BX = Canvas->ClipX * 0.5f - BarW * 0.5f;
	const float Frac = FMath::Clamp(static_cast<float>(R.LevelXP) / FMath::Max(R.LevelXPNeeded, 1), 0.f, 1.f);
	DrawText(FString::Printf(TEXT("LEVEL %d"), R.LevelAfter), HudWhite, BX, Y, Small, 1.2f * Scale);
	const FString XPText = FString::Printf(TEXT("%s / %s XP"), *FText::AsNumber(R.LevelXP).ToString(), *FText::AsNumber(R.LevelXPNeeded).ToString());
	float TW, TH;
	GetTextSize(XPText, TW, TH, Small, 1.0f * Scale);
	DrawText(XPText, Dim, BX + BarW - TW, Y + 2.f * Scale, Small, 1.0f * Scale);
	Y += 30.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX - 2.f, Y - 2.f, BarW + 4.f, BarH + 4.f);
	DrawRect(FLinearColor(0.95f, 0.8f, 0.25f, 0.95f), BX, Y, BarW * Frac * FMath::SmoothStep(0.8f, 1.6f, T), BarH);
	Y += BarH + 16.f * Scale;
	if (R.LevelAfter > R.LevelBefore)
	{
		DrawCentered(FString::Printf(TEXT("LEVEL UP!  %d  ->  %d"), R.LevelBefore, R.LevelAfter), Y, Big, 1.4f * Scale, HeadGold);
		Y += 44.f * Scale;
	}
	DrawCentered(FString::Printf(TEXT("Profile cash $%s%s"), *FText::AsNumber(GS->ProfileCash).ToString(),
		bWon && R.HaulItems > 0 ? TEXT("    -    sell the haul at the camp's MARKET (or keep it)") : TEXT("")), Y, Small, 1.05f * Scale, Dim);

	DrawCentered(FString::Printf(TEXT("Press A / Enter to continue   (%d)"), FMath::CeilToInt(GS->RestartIn)), Canvas->ClipY * 0.92f, Small, 1.25f * Scale, HeadGold);
}

void AZSHUD::DrawResults(const AZSGameState_Survival* GS, float Scale)
{
	if (GS->Result.bExpedition)
	{
		if (ResultsShownAt < 0.f) { ResultsShownAt = GetWorld()->GetRealTimeSeconds(); }
		DrawExpeditionResults(GS, Scale);
		return;
	}
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const FZSRunResult& R = GS->Result;
	const bool bWon = R.Outcome == EZSRunOutcome::Won;

	DrawRect(bWon ? FLinearColor(0.f, 0.05f, 0.02f, 0.78f) : FLinearColor(0.07f, 0.f, 0.f, 0.8f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	const FString Title = R.bExpedition ? (bWon ? TEXT("EXTRACTED") : TEXT("MISSING IN ACTION"))
		: (bWon ? TEXT("RUN COMPLETE") : (R.Outcome == EZSRunOutcome::Abandoned ? TEXT("RUN ABANDONED") : TEXT("RUN FAILED")));
	float Y = Canvas->ClipY * 0.14f;
	if (bWon)
	{
		DrawCentered(Title, Y, Big, 4.f * Scale, FLinearColor(0.45f, 1.f, 0.5f, 1.f));
	}
	else
	{
		// A lost run is painted in blood.
		DrawBloodText(R.Outcome == EZSRunOutcome::Abandoned ? TEXT("RUN ABANDONED") : TEXT("YOU DIED"), Canvas->ClipX * 0.5f, Y - 40.f * Scale, 150.f * Scale, 1.f);
		Y += 40.f * Scale;
	}
	Y += 110.f * Scale;

	const int32 Minutes = FMath::FloorToInt(R.RunTime / 60.f);
	const int32 Seconds = FMath::FloorToInt(R.RunTime) % 60;
	if (R.bExpedition)
	{
		DrawCentered(FString::Printf(TEXT("Threat %d      Kills %d      Headshots %d      Time %d:%02d"), R.RoundReached, R.Kills, R.Headshots, Minutes, Seconds),
			Y, Small, 1.5f * Scale, HudWhite);
		Y += 44.f * Scale;
		// The haul: banked into the stash, or left behind.
		const FString Haul = R.HaulItems == 0 ? FString(TEXT("No valuables recovered"))
			: (bWon ? FString::Printf(TEXT("HAUL  %d VALUABLES  -  $%s  (in your stash: sell at the MARKET)"), R.HaulItems, *FText::AsNumber(R.HaulValue).ToString())
				: FString::Printf(TEXT("HAUL  %d VALUABLES  -  $%s   LOST"), R.HaulItems, *FText::AsNumber(R.HaulValue).ToString()));
		DrawCentered(Haul, Y, Small, 1.5f * Scale, R.HaulItems == 0 ? HudWhite : (bWon ? FLinearColor(1.f, 0.8f, 0.3f, 1.f) : FLinearColor(1.f, 0.35f, 0.3f, 1.f)));
		Y += 40.f * Scale;
		if (bWon)
		{
			DrawCentered(R.bObjectiveDone ? TEXT("OBJECTIVE COMPLETE") : TEXT("Extracted early - objective not met, no completion bonus"), Y, Small, 1.2f * Scale,
				R.bObjectiveDone ? FLinearColor(0.45f, 1.f, 0.5f, 1.f) : FLinearColor(0.8f, 0.78f, 0.7f, 1.f));
		}
		Y += 50.f * Scale;
	}
	else
	{
		DrawCentered(FString::Printf(TEXT("Round %d      Kills %d      Headshots %d      Time %d:%02d"), R.RoundReached, R.Kills, R.Headshots, Minutes, Seconds),
			Y, Small, 1.5f * Scale, HudWhite);
		Y += 60.f * Scale;
	}

	// Earnings: kept (green) or lost (red, "LOST").
	const FLinearColor Kept(0.5f, 1.f, 0.5f, 1.f);
	const FLinearColor Lost(1.f, 0.35f, 0.3f, 1.f);
	if (bWon)
	{
		DrawCentered(FString::Printf(TEXT("XP  %d  + %d win bonus  =  %d"), R.XPEarned, R.XPBonus, R.XPKept), Y, Small, 1.5f * Scale, Kept);
		Y += 36.f * Scale;
		DrawCentered(FString::Printf(TEXT("CASH  $%d  + $%d win bonus  =  $%d"), R.CashEarned, R.CashBonus, R.CashKept), Y, Small, 1.5f * Scale, Kept);
		Y += 36.f * Scale;
		DrawCentered(TEXT("Loadout kept"), Y, Small, 1.2f * Scale, Kept);
	}
	else
	{
		DrawCentered(FString::Printf(TEXT("XP  %d   LOST"), R.XPEarned), Y, Small, 1.5f * Scale, Lost);
		Y += 36.f * Scale;
		DrawCentered(FString::Printf(TEXT("CASH  $%d   LOST"), R.CashEarned), Y, Small, 1.5f * Scale, Lost);
		Y += 36.f * Scale;
		FString Items;
		for (const FText& T : R.LostItems)
		{
			Items += (Items.IsEmpty() ? TEXT("") : TEXT(",  ")) + T.ToString();
		}
		DrawCentered(Items.IsEmpty() ? FString(TEXT("No gear lost")) : FString::Printf(TEXT("GEAR LOST:  %s"), *Items), Y, Small, 1.2f * Scale, Lost);
	}
	Y += 60.f * Scale;

	// Level bar.
	const float BarW = 600.f * Scale, BarH = 14.f * Scale;
	const float BX = Canvas->ClipX * 0.5f - BarW * 0.5f;
	const float Frac = FMath::Clamp(static_cast<float>(R.LevelXP) / FMath::Max(R.LevelXPNeeded, 1), 0.f, 1.f);
	DrawCentered(FString::Printf(TEXT("LEVEL %d"), R.LevelAfter), Y, Small, 1.6f * Scale, HudWhite);
	Y += 40.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX - 2.f, Y - 2.f, BarW + 4.f, BarH + 4.f);
	DrawRect(FLinearColor(0.95f, 0.8f, 0.25f, 0.95f), BX, Y, BarW * Frac, BarH);
	Y += BarH + 10.f * Scale;
	DrawCentered(FString::Printf(TEXT("%d / %d XP"), R.LevelXP, R.LevelXPNeeded), Y, Small, 1.1f * Scale, FLinearColor(0.8f, 0.8f, 0.8f, 1.f));
	Y += 34.f * Scale;
	if (R.LevelAfter > R.LevelBefore)
	{
		DrawCentered(FString::Printf(TEXT("LEVEL UP!  %d  ->  %d"), R.LevelBefore, R.LevelAfter), Y, Big, 1.6f * Scale, HeadGold);
		Y += 50.f * Scale;
	}
	DrawCentered(FString::Printf(TEXT("Cash in your profile: $%lld"), GS->ProfileCash), Y, Small, 1.2f * Scale, HudWhite);
	Y += 40.f * Scale;
	// Unlocks and missions (skip the plain "Level N reached" lines - the level-up line covers them).
	for (const FText& T : R.Unlocks)
	{
		const FString S = T.ToString();
		if (S.StartsWith(TEXT("Level "))) { continue; }
		const bool bLost = S.Contains(TEXT("lost"));
		DrawCentered(S, Y, Small, 1.05f * Scale, bLost ? FLinearColor(0.95f, 0.45f, 0.35f, 1.f) : FLinearColor(0.7f, 0.95f, 0.6f, 1.f));
		Y += 28.f * Scale;
	}

	DrawCentered(FString::Printf(TEXT("Press A / Enter to continue   (%d)"), FMath::CeilToInt(GS->RestartIn)), Canvas->ClipY * 0.88f, Small, 1.3f * Scale, HeadGold);
}

void AZSHUD::DrawStroke(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	EnsureMenuTextures();
	if (MenuStrokeTex)
	{
		DrawTexture(MenuStrokeTex, X, Y, W, H, 0.f, 0.f, 1.f, 1.f, Tint);
	}
	else
	{
		const float K = H * 0.3f;
		DrawQuad(FVector2D(X + K, Y), FVector2D(X + W + K, Y), FVector2D(X + W, Y + H), FVector2D(X, Y + H), Tint);
	}
}

UTexture2D* AZSHUD::GetMenuImage(const FString& Path)
{
	if (Path.IsEmpty())
	{
		return nullptr;
	}
	if (const TObjectPtr<UTexture2D>* Found = MenuImages.Find(Path))
	{
		return Found->Get();
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	MenuImages.Add(Path, Tex);   // a missing picture is remembered too (no reload every frame)
	return Tex;
}

float AZSHUD::DrawWrapped(const FString& Text, float X, float Y, float MaxW, UFont* Font, float TextScale, float LineH, const FLinearColor& Color)
{
	const float Y0 = Y;
	TArray<FString> Paras;
	Text.ParseIntoArrayLines(Paras);
	for (const FString& Para : Paras)
	{
		TArray<FString> Words;
		Para.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& W : Words)
		{
			const FString Test = Line.IsEmpty() ? W : Line + TEXT(" ") + W;
			float TW, TH;
			GetTextSize(Test, TW, TH, Font, TextScale);
			if (TW > MaxW && !Line.IsEmpty())
			{
				DrawText(Line, Color, X, Y, Font, TextScale);
				Y += LineH;
				Line = W;
			}
			else
			{
				Line = Test;
			}
		}
		DrawText(Line, Color, X, Y, Font, TextScale);
		Y += LineH * 1.3f;
	}
	return Y - Y0;
}

void AZSHUD::DrawPauseMenu(float Scale)
{
	const AZSPlayerController* PC = Cast<AZSPlayerController>(GetOwningPlayerController());
	const FZSMenuPage* Page = PC ? PC->GetTopMenu() : nullptr;
	if (!Page)
	{
		return;
	}
	// Survival front-end look: a dark slab on the left with a blood-red spine, a big slanted title, slanted red
	// selection bars, and a picture card on the right (map thumbnails on the map table).
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const FLinearColor Blood(0.62f, 0.04f, 0.03f, 1.f), BloodDim(0.35f, 0.02f, 0.02f, 1.f);
	const FLinearColor Bone(0.88f, 0.86f, 0.8f, 1.f), Dim(0.55f, 0.55f, 0.55f, 1.f);

	// Animation clock (real time: the pause menu stops game time). A new page slides in; the highlight glides.
	const double RealNow = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	// A new page, or the same page opened again: the controller bumps its generation on every push / pop / close,
	// so neither hitches, skipped draws nor screenshots replay the slide-in.
	const FString PageKey = FString::Printf(TEXT("%d|%u|%s"), PC->GetMenuDepth(), PC->GetMenuGeneration(), *Page->Title.ToString());
	if (PageKey != MenuPageKey)
	{
		MenuPageKey = PageKey;
		MenuOpenTime = RealNow;
		MenuSelY = -1.f;
	}
	const float MenuDt = FMath::Clamp(static_cast<float>(RealNow - MenuLastDraw), 0.f, 0.1f);
	MenuLastDraw = RealNow;
	const float Age = static_cast<float>(RealNow - MenuOpenTime);
	auto EaseOut = [](float T) { T = FMath::Clamp(T, 0.f, 1.f); return 1.f - (1.f - T) * (1.f - T) * (1.f - T); };
	const float In = EaseOut(Age / 0.3f);

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.66f), 0.f, 0.f, W, H);
	const float PanelR = W * 0.52f;
	DrawQuad(FVector2D(0.f, 0.f), FVector2D(PanelR + 60.f * Scale, 0.f), FVector2D(PanelR, H), FVector2D(0.f, H), FLinearColor(0.01f, 0.01f, 0.012f, 0.9f));
	EnsureMenuTextures();
	if (MenuGrungeTex)
	{
		// Worn, scratched slab: the grunge tiles faintly over the panel.
		DrawTexture(MenuGrungeTex, 0.f, 0.f, PanelR, H, 0.f, 0.f, PanelR / (512.f * Scale), H / (512.f * Scale), FLinearColor(0.9f, 0.85f, 0.78f, 0.07f));
	}
	DrawQuad(FVector2D(PanelR + 60.f * Scale, 0.f), FVector2D(PanelR + 66.f * Scale, 0.f), FVector2D(PanelR + 6.f * Scale, H), FVector2D(PanelR, H), Blood);
	DrawRect(Blood, W * 0.06f, H * 0.1f, 6.f * Scale, H * 0.78f * In);

	const float ListX = W * 0.09f;
	const float ListW = W * 0.38f;
	float Y = H * 0.1f;
	// Title: a blood splatter behind it, a painted stroke under it, sliding in from the left.
	const FString Title = Page->Title.ToString();
	float TW, TH;
	GetTextSize(Title, TW, TH, Big, 2.9f * Scale);
	const float TX = ListX - (1.f - In) * 70.f * Scale;
	if (MenuSplatterTex)
	{
		const float SS = 420.f * Scale;
		DrawTexture(MenuSplatterTex, ListX + TW * 0.55f - SS * 0.5f, Y + TH * 0.5f - SS * 0.5f, SS, SS, 0.f, 0.f, 1.f, 1.f,
			FLinearColor(0.42f, 0.02f, 0.02f, 0.55f * In));
	}
	DrawStroke(TX - 34.f * Scale, Y + TH * 0.56f, (TW + 110.f * Scale) * In, TH * 0.5f, FLinearColor(0.5f, 0.03f, 0.02f, 0.95f));
	DrawText(Title, FLinearColor(0.f, 0.f, 0.f, 0.8f * In), TX + 4.f * Scale, Y + 4.f * Scale, Big, 2.9f * Scale);
	DrawText(Title, FLinearColor(Bone.R, Bone.G, Bone.B, In), TX, Y, Big, 2.9f * Scale);
	Y += TH + 14.f * Scale;
	if (!Page->Subtitle.IsEmpty())
	{
		Y += DrawWrapped(Page->Subtitle.ToString(), ListX, Y, ListW, Small, 1.3f * Scale, 32.f * Scale, FLinearColor(0.78f, 0.75f, 0.7f, 1.f));
	}
	Y += 10.f * Scale;

	// Rows (scroll so the selection stays visible).
	const float RowH = 48.f * Scale;
	const int32 MaxRows = FMath::Max(4, FMath::FloorToInt((H * 0.86f - Y) / RowH));
	const int32 First = FMath::Clamp(Page->Index - MaxRows / 2, 0, FMath::Max(0, Page->Items.Num() - MaxRows));
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	// The highlight is a painted stroke that glides to the selected row (eased, so moving through a list reads as motion).
	{
		const int32 SelRow = Page->Index - First;
		if (SelRow >= 0 && SelRow < MaxRows)
		{
			const float TargetY = Y + SelRow * RowH;
			MenuSelY = MenuSelY < 0.f ? TargetY : MenuSelY + (TargetY - MenuSelY) * FMath::Min(1.f, MenuDt * 20.f);
			const float Pulse = 0.88f + 0.12f * FMath::Sin(Now * 5.0);
			const float SelIn = EaseOut((Age - 0.05f) / 0.25f);
			const float L = ListX - 30.f * Scale, SW = (ListW + 80.f * Scale) * SelIn, SH = RowH * 1.12f;
			DrawStroke(L, MenuSelY - RowH * 0.1f, SW, SH, FLinearColor(Blood.R * Pulse, Blood.G, Blood.B, 0.95f));
			// Gold notch at the left edge, like a tab on a file.
			DrawQuad(FVector2D(L - 4.f * Scale, MenuSelY + 4.f * Scale), FVector2D(L + 4.f * Scale, MenuSelY + 4.f * Scale),
				FVector2D(L, MenuSelY + RowH - 10.f * Scale), FVector2D(L - 8.f * Scale, MenuSelY + RowH - 10.f * Scale), FLinearColor(1.f, 0.78f, 0.25f, SelIn));
		}
	}
	for (int32 i = First; i < FMath::Min(Page->Items.Num(), First + MaxRows); ++i)
	{
		const FZSMenuItem& Item = Page->Items[i];
		const bool bSel = i == Page->Index;
		const float Top = Y;
		// Rows deal in one after another from the left.
		const float RowIn = EaseOut((Age - 0.04f - (i - First) * 0.035f) / 0.22f);
		const float RX = ListX - (1.f - RowIn) * 48.f * Scale;
		if (!bSel)
		{
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.035f * RowIn), RX - 18.f * Scale, Top, ListW + 36.f * Scale, RowH - 6.f * Scale);
		}
		FLinearColor C = !Item.bEnabled ? FLinearColor(0.4f, 0.4f, 0.4f, 1.f) : (bSel ? FLinearColor::White : Bone);
		C.A *= RowIn;
		DrawText(Item.Label.ToString().ToUpper(), C, RX + (bSel ? 8.f * Scale : 0.f), Top + 6.f * Scale, Small, 1.45f * Scale);
		if (!Item.Value.IsEmpty())
		{
			float VW, VH;
			GetTextSize(Item.Value.ToString(), VW, VH, Small, 1.2f * Scale);
			FLinearColor VC = bSel ? FLinearColor(1.f, 0.85f, 0.45f, 1.f) : (Item.bEnabled ? FLinearColor(0.72f, 0.85f, 0.62f, 1.f) : Dim);
			VC.A *= RowIn;
			DrawText(Item.Value.ToString(), VC, RX + ListW - VW, Top + 9.f * Scale, Small, 1.2f * Scale);
		}
		Y += RowH;
	}
	if (Page->Items.Num() > MaxRows)
	{
		DrawText(FString::Printf(TEXT("%d / %d"), Page->Index + 1, Page->Items.Num()), Dim, ListX, Y + 4.f * Scale, Small, 1.f * Scale);
	}

	// Detail card: picture (if any), the highlighted item's name, then its text.
	if (!Page->bHideDetail && Page->Items.IsValidIndex(Page->Index))
	{
		const FZSMenuItem& Item = Page->Items[Page->Index];
		UTexture2D* Img = GetMenuImage(Item.Image);
		if (Img || !Item.Detail.IsEmpty())
		{
			const float CX = W * 0.58f + (1.f - In) * 80.f * Scale, CW = W * 0.36f;
			float CY = H * 0.16f;
			if (Img)
			{
				const float IH = CW * 9.f / 16.f;
				// Picture in a dark frame with a bone-white border (a print), grunge over it and a stroke name banner.
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), CX - 8.f * Scale, CY - 8.f * Scale, CW + 16.f * Scale, IH + 16.f * Scale);
				DrawRect(FLinearColor(0.88f, 0.86f, 0.8f, 0.85f), CX - 3.f * Scale, CY - 3.f * Scale, CW + 6.f * Scale, IH + 6.f * Scale);
				DrawTexture(Img, CX, CY, CW, IH, 0.f, 0.f, 1.f, 1.f, Item.bEnabled ? FLinearColor::White : FLinearColor(0.35f, 0.35f, 0.35f, 1.f));
				if (MenuGrungeTex)
				{
					DrawTexture(MenuGrungeTex, CX, CY, CW, IH, 0.3f, 0.1f, CW / (700.f * Scale), IH / (700.f * Scale), FLinearColor(0.1f, 0.08f, 0.06f, 0.35f));
				}
				float LW, LH;
				GetTextSize(Item.Label.ToString().ToUpper(), LW, LH, Big, 1.3f * Scale);
				DrawStroke(CX - 26.f * Scale, CY + IH - 44.f * Scale, FMath::Min(LW + 90.f * Scale, CW + 26.f * Scale), 70.f * Scale, FLinearColor(0.5f, 0.03f, 0.02f, 0.97f));
				DrawText(Item.Label.ToString().ToUpper(), FLinearColor(0.f, 0.f, 0.f, 0.7f), CX + 2.f * Scale + 3.f * Scale, CY + IH - 36.f * Scale + 3.f * Scale, Big, 1.3f * Scale);
				DrawText(Item.Label.ToString().ToUpper(), Bone, CX + 2.f * Scale, CY + IH - 36.f * Scale, Big, 1.3f * Scale);
				CY += IH + 46.f * Scale;
			}
			else
			{
				DrawRect(FLinearColor(0.01f, 0.01f, 0.012f, 0.88f), CX - 20.f * Scale, CY - 20.f * Scale, CW + 40.f * Scale, H * 0.5f);
				if (MenuGrungeTex)
				{
					DrawTexture(MenuGrungeTex, CX - 20.f * Scale, CY - 20.f * Scale, CW + 40.f * Scale, H * 0.5f, 0.5f, 0.2f,
						(CW + 40.f * Scale) / (512.f * Scale), H * 0.5f / (512.f * Scale), FLinearColor(0.9f, 0.85f, 0.78f, 0.06f));
				}
				DrawRect(Blood, CX - 20.f * Scale, CY - 20.f * Scale, 6.f * Scale, H * 0.5f);
				float LW, LH;
				GetTextSize(Item.Label.ToString().ToUpper(), LW, LH, Big, 1.5f * Scale);
				DrawStroke(CX - 12.f * Scale, CY + LH * 0.55f, FMath::Min(LW + 70.f * Scale, CW), LH * 0.55f, FLinearColor(0.5f, 0.03f, 0.02f, 0.9f));
				DrawText(Item.Label.ToString().ToUpper(), Bone, CX, CY, Big, 1.5f * Scale);
				CY += 66.f * Scale;
			}
			if (!Item.Detail.IsEmpty())
			{
				DrawWrapped(Item.Detail.ToString(), CX, CY, CW, Small, 1.35f * Scale, 34.f * Scale, FLinearColor(0.88f, 0.86f, 0.82f, 1.f));
			}
		}
	}

	// Survivor chip, top right: level badge and cash, so prices always have something to compare against.
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		const FString Lv = FString::Printf(TEXT("LV %d"), Profile->GetLevel());
		const FString Cash = FString::Printf(TEXT("$%s"), *FText::AsNumber(Profile->GetCash()).ToString());
		float LW, LH, CW2, CH2;
		GetTextSize(Lv, LW, LH, Big, 1.05f * Scale);
		GetTextSize(Cash, CW2, CH2, Big, 1.25f * Scale);
		const float CY0 = H * 0.045f, Pad = 12.f * Scale;
		const float Right = W - 48.f * Scale + (1.f - In) * 60.f * Scale;
		const float CashX = Right - CW2;
		DrawText(Cash, FLinearColor(0.f, 0.f, 0.f, 0.7f * In), CashX + 3.f * Scale, CY0 + 3.f * Scale, Big, 1.25f * Scale);
		DrawText(Cash, FLinearColor(0.55f, 0.95f, 0.45f, In), CashX, CY0, Big, 1.25f * Scale);
		const float BX = CashX - LW - Pad * 2.f - 22.f * Scale;
		DrawQuad(FVector2D(BX, CY0 + 4.f * Scale), FVector2D(BX + LW + Pad * 2.f + 6.f * Scale, CY0 + 4.f * Scale),
			FVector2D(BX + LW + Pad * 2.f, CY0 + LH + 8.f * Scale), FVector2D(BX - 6.f * Scale, CY0 + LH + 8.f * Scale), FLinearColor(0.95f, 0.72f, 0.2f, 0.95f * In));
		DrawText(Lv, FLinearColor(0.08f, 0.06f, 0.03f, In), BX + Pad, CY0 + 6.f * Scale, Big, 1.05f * Scale);
	}

	// Button hints in a bar at the bottom.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), 0.f, H * 0.93f, W, H * 0.07f);
	DrawRect(BloodDim, 0.f, H * 0.93f, W, 2.f * Scale);
	{
		// Key chips: the button in a light box, then what it does.
		struct FHint { const TCHAR* Key; const TCHAR* Action; };
		const FHint Hints[] = { { TEXT("D-PAD / ARROWS"), TEXT("CHOOSE") }, { TEXT("A / ENTER"), TEXT("SELECT") }, { TEXT("B / BACKSPACE"), TEXT("BACK") } };
		const float TS = 1.25f * Scale, Pad = 10.f * Scale, Gap = 46.f * Scale;
		float Total = 0.f, KH = 0.f;
		for (const FHint& Hn : Hints)
		{
			float KW, AW, AH;
			GetTextSize(Hn.Key, KW, KH, Small, TS);
			GetTextSize(Hn.Action, AW, AH, Small, TS);
			Total += KW + Pad * 2.f + 12.f * Scale + AW + Gap;
		}
		float HX = W * 0.5f - (Total - Gap) * 0.5f;
		const float HY = H * 0.965f - KH * 0.5f;
		for (const FHint& Hn : Hints)
		{
			float KW, AW, AH;
			GetTextSize(Hn.Key, KW, KH, Small, TS);
			GetTextSize(Hn.Action, AW, AH, Small, TS);
			DrawRect(FLinearColor(0.88f, 0.86f, 0.8f, 0.92f), HX, HY - 3.f * Scale, KW + Pad * 2.f, KH + 6.f * Scale);
			DrawText(Hn.Key, FLinearColor(0.06f, 0.05f, 0.04f, 1.f), HX + Pad, HY, Small, TS);
			HX += KW + Pad * 2.f + 12.f * Scale;
			DrawText(Hn.Action, FLinearColor(0.85f, 0.82f, 0.78f, 1.f), HX, HY, Small, TS);
			HX += AW + Gap;
		}
	}
}

void AZSHUD::BeginPlay()
{
	Super::BeginPlay();
	EnsureMenuTextures();
}

void AZSHUD::EnsureMenuTextures()
{
	if (bTriedMenuTextures)
	{
		return;
	}
	bTriedMenuTextures = true;
	MenuStrokeTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/ZS/Textures/UI/T_ZS_MenuStroke.T_ZS_MenuStroke"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	MenuGrungeTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/ZS/Textures/UI/T_ZS_MenuGrunge.T_ZS_MenuGrunge"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	MenuSplatterTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/ZS/Textures/UI/T_ZS_MenuSplatter.T_ZS_MenuSplatter"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}
