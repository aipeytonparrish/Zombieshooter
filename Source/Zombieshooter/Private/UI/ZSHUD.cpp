#include "UI/ZSHUD.h"
#include "Input/ZSInputSet.h"
#include "Core/ZSCost.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Profile/ZSSaveGame.h"
#include "UI/ZSIcons.h"
#include "Profile/ZSLoot.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerCharacter.h"
#include "Movement/ZSMovementComponent.h"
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
#include "Zombies/ZSPackSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Bunker/ZSStation.h"
#include "Dev/ZSIconStudio.h"
#include "Bunker/ZSBunkerMenus.h"
#include "War/ZSWar.h"
#include "War/ZSWarProgress.h"
#include "War/ZSWarMarket.h"
#include "War/ZSGameMode_War.h"
#include "Raid/ZSRaidTerrain.h"
#include "Profile/ZSProfileTypes.h"
#include "UI/ZSFonts.h"
#include "World/ZSLootItem.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Core/ZSValuableCatalog.h"
#include "Core/ZSGearCatalog.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "World/ZSFireSpot.h"
#include "World/ZSLootCrate.h"
#include "World/ZSLootHouse.h"
#include "World/ZSPickup.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DynamicRHI.h"
#include "Zombieshooter.h"

// (Round 5: where a mounted scope's glass ended on screen this frame - DrawOpticPIP - so the breath hint goes under it.)
static float GOpticGlassBottom = 0.f;
static uint64 GOpticGlassFrame = 0;
static FVector2D GOpticGlassCentre = FVector2D::ZeroVector;   // (the reticle: where the shots go, in the glass)

static TAutoConsoleVariable<int32> CVarHudHolo(TEXT("zs.Hud.Holo"), 1,
	TEXT("1947: 1 = the war's HUD look (dark glass panels with corner brackets and scanlines, the side's colour on them); 0 = the plain dark bands."));
static TAutoConsoleVariable<float> CVarHudGlass(TEXT("zs.Hud.Glass"), 0.72f,
	TEXT("1947: how dark the HUD's glass panels are (0-1; 0.72: at 0.62 a bright sky still washed out the squad's words)."));
static TAutoConsoleVariable<int32> CVarHudVisor(TEXT("zs.Hud.Visor"), 1,
	TEXT("1947: 1 = the visor's frame round the screen (faint corner brackets, a read-out along the foot); 0 = none."));
static TAutoConsoleVariable<int32> CVarHudSightHolo(TEXT("zs.Hud.SightHolo"), 1,
	TEXT("1947: 1 = a gun whose sight is a solid lump and does not magnify much (all but the captured G41) shows a holographic sight from behind - a steel hood, the street round it, a ring-and-dot reticle; 0 = the old scope picture."));
static TAutoConsoleVariable<int32> CVarHudSightScope(TEXT("zs.Hud.SightScope"), 1,
	TEXT("1947: 1 = the tapped sight view on a gun whose sight is a solid lump draws a scope (ring, dark surround, reticle in the gun's colour); 0 = a plain dot."));

namespace
{
	const FLinearColor HudWhite(0.95f, 0.95f, 0.95f, 0.9f);
	const FLinearColor HudShadow(0.f, 0.f, 0.f, 0.6f);
	const FLinearColor KillRed(1.f, 0.15f, 0.1f, 1.f);
	const FLinearColor HeadGold(1.f, 0.8f, 0.2f, 1.f);

	// Left 4 Dead health colours.
	FLinearColor HealthColor(float Frac)
	{
		// Bone while you're fine; amber, then red, as it runs out.
		if (Frac > 0.4f) { return FLinearColor(FColor(232, 226, 214)); }
		if (Frac > 0.24f) { return FLinearColor(FColor(255, 160, 60)); }
		return FLinearColor(FColor(216, 50, 42));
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

void AZSHUD::ShowDeployCard(const FString& InTitle, const FString& InPlace, const FString& InLine)
{
	DeployTitle = InTitle;
	DeployPlace = InPlace;
	DeployLine = InLine;
	DeployCardAt = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
}

void AZSHUD::DrawDeployCard()
{
	const float W = Canvas->ClipX, H = Canvas->ClipY, K = H / 720.f;
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	auto TS = [this, K](UFont* F, float Px) { float TW = 0.f, TH = 0.f; GetTextSize(TEXT("Ag"), TW, TH, F, 1.f); return Px * 1.2f * K / FMath::Max(1.f, TH); };
	auto Spaced = [](const FString& S) { FString O; for (const TCHAR C : S) { if (C == TEXT(' ')) { O += TEXT("   "); continue; } if (!O.IsEmpty()) { O.AppendChar(TEXT(' ')); } O.AppendChar(C); } return O; };
	const float In = 0.45f + 0.55f * FMath::Clamp(static_cast<float>((GetWorld()->GetRealTimeSeconds() - DeployCardAt) / 0.3), 0.f, 1.f);
	const FLinearColor Sand(FColor(226, 186, 102)), White(FColor(228, 230, 223)), Grey(FColor(152, 158, 146));
	DrawRect(FLinearColor(0.008f, 0.009f, 0.007f, In), 0.f, 0.f, W, H);
	const float X0 = 96.f * K;
	float Y = H * 0.56f;
	const float KS = TS(Cond, 14.f), TSz = TS(Cond, 60.f), PS = TS(Cond, 16.f), LS = TS(Body, 14.f);
	float TW = 0.f, KH = 0.f, TH = 0.f, PH = 0.f, LW = 0.f, LH = 0.f;
	GetTextSize(TEXT("A"), TW, KH, Cond, KS);
	GetTextSize(DeployTitle, TW, TH, Cond, TSz);
	GetTextSize(TEXT("A"), LW, PH, Cond, PS);
	DrawText(Spaced(TEXT("DEPLOYING")), FLinearColor(Sand.R, Sand.G, Sand.B, In), X0, Y - KH - TH - 10.f * K, Cond, KS);
	DrawText(DeployTitle, FLinearColor(White.R, White.G, White.B, In), X0, Y - TH - 4.f * K, Cond, TSz);
	DrawRect(FLinearColor(Sand.R, Sand.G, Sand.B, In), X0, Y + 4.f * K, 48.f * K, 2.f * K);
	DrawText(Spaced(DeployPlace), FLinearColor(Grey.R, Grey.G, Grey.B, In), X0 + 62.f * K, Y - PH * 0.5f + 5.f * K, Cond, PS);
	GetTextSize(TEXT("A"), LW, LH, Body, LS);
	DrawText(DeployLine, FLinearColor(Grey.R, Grey.G, Grey.B, In * 0.9f), X0, Y + 26.f * K, Body, LS);
	// A thin bar that fills while it loads (it stops while the game is busy loading: the last frame stays up).
	const float Fill = FMath::Clamp(static_cast<float>((GetWorld()->GetRealTimeSeconds() - DeployCardAt) / 1.2), 0.f, 1.f);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f * In), X0, H - 72.f * K, W - X0 * 2.f, 2.f * K);
	DrawRect(FLinearColor(Sand.R, Sand.G, Sand.B, In), X0, H - 72.f * K, (W - X0 * 2.f) * (0.15f + 0.85f * Fill), 2.f * K);
}

void AZSHUD::DrawHUD()
{
	const FZSCost CostHere(TEXT("screen"));
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	if (DeployCardAt >= 0.0 && GetWorld() && GetWorld()->GetRealTimeSeconds() - DeployCardAt > 8.0)
	{
		DeployCardAt = -1.0;   // the level never opened: show the menu again
	}
	if (DeployCardAt >= 0.0)
	{
		DrawDeployCard();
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
	if (bFullMap)
	{
		// The map closes itself for anything that needs the screen: a menu, the end of the run, death, or the exfil
		// being called (the hold countdown matters more).
		const AZSPlayerController* MPC = Cast<AZSPlayerController>(GetOwningPlayerController());
		const bool bDead = !Char || (Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead());
		if (bDead || (MPC && MPC->IsMenuOpen()) || !GS || GS->bShowResults || GS->Phase == EZSRoundPhase::GameOver
			|| (LastExfilState == 0 && GS->ExfilState != 0))
		{
			bFullMap = false;
		}
	}
	LastExfilState = GS ? GS->ExfilState : 0;
	AZSBunkerGameMode* Bunker = GetWorld()->GetAuthGameMode<AZSBunkerGameMode>();
	// While the insertion's cinematic bars are down, only the title card shows (no panels peeking under the bars).
	const float SinceInsertion = GS ? GetWorld()->GetTimeSeconds() - GS->InsertionTime : -1.f;
	const bool bInsertionBars = GS && GS->bExpedition && SinceInsertion >= 0.f && SinceInsertion < 4.5f;
	const AZSGameState_Raid* RaidState = GetWorld()->GetGameState<AZSGameState_Raid>();
	// (The briefing, the ride in and the ride out: a picture, not a game. None of the game's own panels.)
	const bool bRaidIntro = RaidState && (RaidState->bIntroPending || RaidState->Phase == EZSRaidPhase::Briefing || RaidState->Phase == EZSRaidPhase::Insertion || RaidState->OutroTime > 0.f);
	if (RaidState && Canvas && (RaidState->bIntroPending || RaidState->Phase == EZSRaidPhase::Briefing))
	{
		// (The briefing's black, drawn here so it is also behind the pause menu.)
		DrawRect(FLinearColor(0.003f, 0.003f, 0.004f, 1.f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	}
	const bool bRaidOver = bRaidIntro || (RaidState && (RaidState->Phase == EZSRaidPhase::Success || RaidState->Phase == EZSRaidPhase::Failed
		|| RaidState->IsRetrying(GetWorld()->GetTimeSeconds())));
	// (Nor in the set shot over the Broker: it sat in the letterbox bar.)
	if (Char && !Bunker && !(GS && GS->bShowResults) && !bInsertionBars && !bRaidOver && !Char->IsInConfirmShot())   // the debrief owns the screen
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
			if (!bFullMap && !bInsertionBars) { DrawRunnerWarning(Scale); }
		}
		BandMsgs.Reset();
	}
	else
	{
		DrawPauseMenu(Scale);
	}
	if (const AZSGameState_Raid* RaidGS = GetWorld()->GetGameState<AZSGameState_Raid>())
	{
		bGlassUp = GOpticGlassFrame + 1 >= GFrameCounter && GFrameCounter > 2;
		DrawRaid(RaidGS, Char, Scale);
		if (!bGlassUp) { DrawOps(RaidGS, Char, Scale); DrawXP(RaidGS, Scale); }
		const bool bGogglesComing = AZSRaidTerrain::IsSealNight() && RaidGS->InsertionOutTime > 0.f && GetWorld()->GetTimeSeconds() - RaidGS->InsertionOutTime < 0.7f;   // (black after the swim: no sight or rounds on it)
		if (RaidGS->Phase == EZSRaidPhase::Success || RaidGS->Phase == EZSRaidPhase::Failed || bRaidIntro || bGogglesComing || RaidGS->IsRetrying(GetWorld()->GetTimeSeconds()))
		{
			return;   // the end screen / the briefing / the way back to a checkpoint has it
		}
	}
	UZSWeaponComponent* Weapons = Char ? Char->GetWeaponComponent() : nullptr;
	if (!Weapons || !Weapons->GetCurrentWeapon() || (Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead()) || (GS && GS->bShowResults))
	{
		return;
	}
	if (bFullMap || bInsertionBars)
	{
		return;   // a clean map / the insertion card
	}
	if (const AZSPlayerController* MenuPC = Cast<AZSPlayerController>(PlayerOwner); MenuPC && MenuPC->IsMenuOpen())
	{
		return;   // the pause menu has the screen: no crosshair or ammo over it
	}
	// (The mission's set shots - the confirm over the Broker - are film: no crosshair or ammo over them.)
	const bool bSetShot = Char && Char->IsRaid() && Char->GetConfirmCam() > 0.2f;
	CrossBottom = 0.f;   // (set again by the crosshair when it is drawn: none drawn, none to keep clear of)
	if (!Weapons->IsInspecting() && !bSetShot)   // a clean view of the gun
	{
		DrawCrosshair(Weapons, Scale);
		DrawBreath(Weapons, Scale);
	}
	if (bGlassUp && RaidState)      // (what he needs while he looks through it, on the dark round the glass)
	{
		DrawOps(RaidState, Char, Scale);
		DrawXP(RaidState, Scale);
		DrawRadioLine(RaidState, Scale, 0.95f);
	}
	DrawStamina(Char, Scale);
	DrawGrab(Char, Scale);
	DrawMomentum(Char, Scale);
	DrawHitMarkers(Weapons, Scale);
	DrawDamageDirections(Scale);
	if (!RaidState)   // (no arcade numbers over a man you have shot in the SEAL mission)
	{
		DrawDamageNumbers(Weapons, Scale);
	}
	if (!bSetShot)
	{
		DrawAmmo(Weapons, Scale);
	}
}

void AZSHUD::NotifyDamageFrom(const APawn* Player, const FVector& From, float Damage)
{
	if (const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr)
	{
		if (AZSHUD* HUD = Cast<AZSHUD>(PC->GetHUD()))
		{
			HUD->AddDamageDirection(From, Damage);
		}
	}
}

void AZSHUD::AddDamageDirection(const FVector& From, float Damage)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Strength = FMath::Clamp(Damage / 25.f, 0.35f, 1.f);
	// Another hit from (nearly) the same side refreshes that arc instead of stacking a second one.
	const APawn* P = GetOwningPawn();
	for (FDamageDir& D : DamageDirs)
	{
		if (P && FVector::DotProduct((D.From - P->GetActorLocation()).GetSafeNormal2D(), (From - P->GetActorLocation()).GetSafeNormal2D()) > 0.94f)
		{
			D.From = From;
			D.Time = Now;
			D.Strength = FMath::Max(D.Strength, Strength);
			return;
		}
	}
	if (DamageDirs.Num() >= 6)
	{
		DamageDirs.RemoveAt(0);
	}
	DamageDirs.Add({ From, Now, Strength });
}

void AZSHUD::DrawDamageDirections(float Scale)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager || DamageDirs.Num() == 0)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const float CamYaw = PC->PlayerCameraManager->GetCameraRotation().Yaw;
	const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.5f;
	for (int32 i = DamageDirs.Num() - 1; i >= 0; --i)
	{
		const FDamageDir& D = DamageDirs[i];
		const float Age = Now - D.Time;
		const float Life = 1.25f;
		if (Age < 0.f || Age > Life)
		{
			DamageDirs.RemoveAt(i);
			continue;
		}
		// Screen angle: 0 = ahead (top of the ring), +90 = right.
		const FVector To = D.From - Cam;
		if (To.SizeSquared2D() < 1.f)
		{
			continue;
		}
		const float Ang = FMath::FindDeltaAngleDegrees(CamYaw, To.Rotation().Yaw);
		const float Hold = 0.3f;
		const float Fade = Age < Hold ? 1.f : 1.f - FMath::Square((Age - Hold) / (Life - Hold));
		const float Pop = 1.f + 0.35f * FMath::Square(FMath::Clamp(1.f - Age / 0.1f, 0.f, 1.f));
		const float Alpha = Fade * (0.55f + 0.45f * D.Strength);
		const float R = (92.f + 10.f * D.Strength) * Scale * Pop;
		const float Half = (18.f + 10.f * D.Strength);                   // degrees either side
		const float Thick = (5.f + 4.f * D.Strength) * Scale;
		const int32 Segs = 10;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FLinearColor Col = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.6f * Alpha) : FLinearColor(0.95f, 0.08f, 0.05f, Alpha);
			const float T = Pass == 0 ? Thick + 3.f * Scale : Thick;
			for (int32 s = 0; s < Segs; ++s)
			{
				// Thickest in the middle of the arc, tapering to the ends.
				const float F0 = float(s) / Segs, F1 = float(s + 1) / Segs;
				const float A0 = FMath::DegreesToRadians(Ang - Half + 2.f * Half * F0 - 90.f);
				const float A1 = FMath::DegreesToRadians(Ang - Half + 2.f * Half * F1 - 90.f);
				const float Taper = 0.45f + 0.55f * FMath::Sin(PI * (F0 + F1) * 0.5f);
				DrawThickLine(CX + FMath::Cos(A0) * R, CY + FMath::Sin(A0) * R, CX + FMath::Cos(A1) * R, CY + FMath::Sin(A1) * R, T * Taper, Col);
			}
		}
	}
}

void AZSHUD::DrawRunnerWarning(float Scale)
{
	const APlayerController* PC = GetOwningPlayerController();
	const UZSPackSubsystem* Pack = GetWorld()->GetSubsystem<UZSPackSubsystem>();
	if (!PC || !PC->PlayerCameraManager || !PC->GetPawn() || !Pack)
	{
		return;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
	const float Now = GetWorld()->GetRealTimeSeconds();
	UFont* Font = ZSFonts::Condensed();
	const float M = 70.f * Scale;
	int32 Shown = 0;
	for (const UZSPackSubsystem::FIncoming& In : Pack->GetIncoming())
	{
		const AZSZombieBase* Z = In.Zombie.Get();
		if (!Z || Z->IsDead() || Shown >= 3)
		{
			continue;
		}
		const FVector At = Z->GetActorLocation();
		const float Dist = FVector::Dist2D(At, PC->GetPawn()->GetActorLocation());
		if (Dist > 3200.f || Dist < 150.f)
		{
			continue;
		}
		// On screen already: you can see it coming, no warning.
		FVector2D P;
		const bool bOnScreen = PC->ProjectWorldLocationToScreen(At, P, false) && P.X > M && P.X < Canvas->ClipX - M && P.Y > M && P.Y < Canvas->ClipY - M
			&& FVector::DotProduct(At - Cam, CamRot.Vector()) > 0.f;
		if (bOnScreen)
		{
			continue;
		}
		// A chevron on an ellipse inside the screen edge, on the side to turn to (ahead = top, behind = bottom).
		const FVector Local = FRotator(0.f, CamRot.Yaw, 0.f).UnrotateVector(At - Cam);
		const float Ang = FMath::Atan2(Local.Y, Local.X);   // 0 ahead, +right
		if (FMath::Abs(Ang) < FMath::DegreesToRadians(42.f))
		{
			continue;   // ahead of you (behind cover, or you are looking at your feet): the warning is for your flanks and back
		}
		const FVector2D Mid(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		const FVector2D Dir(FMath::Sin(Ang), -FMath::Cos(Ang));
		const FVector2D Pos = Mid + FVector2D(Dir.X * (Canvas->ClipX * 0.5f - M), Dir.Y * (Canvas->ClipY * 0.5f - M * 1.3f));
		const float Urgency = FMath::Clamp(1.f - Dist / 3200.f, 0.f, 1.f);
		const float Pulse = 0.55f + 0.45f * FMath::Sin(Now * (6.f + 8.f * Urgency));
		const float A = 0.55f + 0.45f * Pulse;
		const float S = (14.f + 10.f * Urgency) * Scale;
		const FVector2D Out = Dir, Side(-Dir.Y, Dir.X);
		const FLinearColor Red(1.f, 0.14f, 0.1f, A);
		const FLinearColor Dark(0.f, 0.f, 0.f, 0.7f * A);
		// Outline, then the chevron: a wedge pointing outward.
		DrawTri(Pos + Out * (S * 1.25f), Pos - Out * (S * 0.35f) + Side * (S * 1.2f), Pos - Out * (S * 0.35f) - Side * (S * 1.2f), Dark);
		DrawTri(Pos + Out * S, Pos - Out * (S * 0.2f) + Side * (S * 0.9f), Pos - Out * (S * 0.2f) - Side * (S * 0.9f), Red);
		DrawTri(Pos - Out * (S * 0.15f), Pos - Out * (S * 0.2f) + Side * (S * 0.9f), Pos - Out * (S * 0.2f) - Side * (S * 0.9f), Dark);
		// Label inward of the chevron.
		const FString Text = FString::Printf(TEXT("RUNNER  %.0f m"), Dist / 100.f);
		float TW, TH;
		GetTextSize(Text, TW, TH, Font, 1.f * Scale);
		const FVector2D TP = Pos - Out * (S + 10.f * Scale + (FMath::Abs(Dir.Y) > 0.5f ? TH * 0.5f : 0.f)) - FVector2D(TW * 0.5f, TH * 0.5f);
		const float TX = FMath::Clamp(TP.X, 8.f, Canvas->ClipX - TW - 8.f), TY = FMath::Clamp(TP.Y, 8.f, Canvas->ClipY - TH - 8.f);
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), TX + 2.f, TY + 2.f, Font, 1.f * Scale);
		DrawText(Text, FLinearColor(1.f, 0.35f, 0.3f, A), TX, TY, Font, 1.f * Scale);
		++Shown;
	}
}

void AZSHUD::DrawStamina(const AZSPlayerCharacter* Char, float Scale)
{
	const UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
	if (!Move)
	{
		return;
	}
	const float Exertion = Move->GetExertion();
	const float Ready = Move->GetTacSprintReady();
	const bool bTac = Move->IsTacSprinting();
	// Out of the way at rest: it shows while you are winded, sprinting flat out, or the tactical sprint is recharging.
	const float Dt = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.1f);
	StaminaShow = FMath::FInterpTo(StaminaShow, (Exertion > 0.08f || Ready < 1.f || bTac) ? 1.f : 0.f, Dt, 5.f);
	if (StaminaShow < 0.02f)
	{
		return;
	}
	const float A = StaminaShow;
	UFont* Small = ZSFonts::Condensed();
	// Sits over the top edge of the health card (440 x 118 at 40, bottom - 36), above the perk badges when there are any.
	bool bPerks = false;
	if (const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
	{
		for (int32 i = 0; i < (int32)EZSPerk::MAX && !bPerks; ++i) { bPerks = GS->HasPerk((EZSPerk)i); }
	}
	const float X = 40.f * Scale + 22.f * Scale, Y = Canvas->ClipY - 36.f * Scale - 118.f * Scale - (bPerks ? 68.f : 20.f) * Scale;
	const float W = 210.f * Scale, H = 5.f * Scale;
	const FString Label = TEXT("BREATH");
	float LW, LH;
	GetTextSize(Label, LW, LH, Small, 0.85f * Scale);
	DrawText(Label, HudShadow * FLinearColor(1.f, 1.f, 1.f, A), X + 1.f, Y - LH * 0.5f + H * 0.5f + 1.f, Small, 0.85f * Scale);
	DrawText(Label, LabelColor * FLinearColor(1.f, 1.f, 1.f, A), X, Y - LH * 0.5f + H * 0.5f, Small, 0.85f * Scale);
	const float BX = X + LW + 10.f * Scale;
	const float Left = 1.f - Exertion;
	const float Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Fill = Exertion > 0.85f ? FLinearColor(0.95f, 0.2f, 0.12f, 0.75f + 0.25f * FMath::Sin(Now * 9.f))
		: (Exertion > 0.6f ? FLinearColor(0.95f, 0.66f, 0.2f, 1.f) : FLinearColor(0.9f, 0.88f, 0.82f, 1.f));
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f * A), BX - 1.f, Y - 1.f, W + 2.f, H + 2.f);
	DrawRect(FLinearColor(0.1f, 0.09f, 0.08f, 0.85f * A), BX, Y, W, H);
	DrawRect(Fill * FLinearColor(1.f, 1.f, 1.f, A), BX, Y, W * Left, H);
	// Tactical sprint: three chevrons, burning while you are flat out, refilling one by one after, lit when it is ready.
	const float CX0 = BX + W + 12.f * Scale, CH = 11.f * Scale, CW = 7.f * Scale, CY = Y + H * 0.5f;
	for (int32 i = 0; i < 3; ++i)
	{
		const float Lit = bTac ? 1.f : FMath::Clamp(Ready * 3.f - i, 0.f, 1.f);
		const FLinearColor Col = bTac ? FLinearColor(1.f, 0.42f, 0.07f, (0.7f + 0.3f * FMath::Sin(Now * 14.f - i * 1.2f)) * A)
			: FMath::Lerp(FLinearColor(0.25f, 0.24f, 0.22f, 0.8f * A), Ready >= 1.f ? FLinearColor(1.f, 0.42f, 0.07f, A) : FLinearColor(0.85f, 0.83f, 0.78f, A), Lit);
		const float CX = CX0 + i * (CW + 3.f * Scale);
		DrawThickLine(CX, CY - CH * 0.5f, CX + CW, CY, 2.f * Scale, Col);
		DrawThickLine(CX + CW, CY, CX, CY + CH * 0.5f, 2.f * Scale, Col);
	}
}

void AZSHUD::DrawMomentum(const AZSPlayerCharacter* Char, float Scale)
{
	if (!Char || Char->GetBodyHitKind() == 0 || Char->IsGrabbed())
	{
		return;
	}
	const float Age = GetWorld()->GetTimeSeconds() - static_cast<float>(Char->GetBodyHitTime());
	if (Age < 0.f || Age > 1.1f)
	{
		return;
	}
	const int32 Kind = Char->GetBodyHitKind();
	FString Word = Kind == 1 ? TEXT("TACKLE") : (Kind == 2 ? TEXT("BARGE") : TEXT("SLAM"));
	if (Char->GetBodyHitCount() > 1) { Word += FString::Printf(TEXT("  x%d"), Char->GetBodyHitCount()); }
	// Slams in big and settles; fades out over the last third.
	const float Pop = 1.f + 0.55f * FMath::Square(FMath::Clamp(1.f - Age / 0.12f, 0.f, 1.f));
	const float A = FMath::Clamp((1.1f - Age) / 0.35f, 0.f, 1.f);
	// Above the crosshair: under it sit the reload bar, the interact prompt, the breath bar and the toasts.
	const float CX = Canvas->ClipX * 0.5f, Y = Canvas->ClipY * 0.5f - 150.f * Scale;
	// A hard orange bar slashes out from the centre under the word.
	const float BarW = (150.f + 60.f * FMath::Min(Char->GetBodyHitCount(), 4)) * Scale * FMath::Clamp(Age / 0.1f, 0.f, 1.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), CX - BarW * 0.5f - 1.f, Y + 21.f * Scale - 1.f, BarW + 2.f, 3.f * Scale + 2.f);
	DrawRect(FLinearColor(1.f, 0.46f, 0.08f, A), CX - BarW * 0.5f, Y + 21.f * Scale, BarW, 3.f * Scale);
	DrawPunchText(Word, CX, Y, ZSFonts::Display(), 2.1f * Scale * Pop, FLinearColor(0.97f, 0.95f, 0.9f, A));
	// (Not when you are too winded to use it.)
	if (const UZSMovementComponent* Move = Char->GetZSMovement(); Move && Move->GetExertion() <= 0.9f)
	{
		DrawPunchText(TEXT("SPRINT BURST RECHARGED"), CX, Y + 38.f * Scale, ZSFonts::Condensed(), 1.05f * Scale, FLinearColor(1.f, 0.46f, 0.08f, A));
	}
}

void AZSHUD::DrawGrab(const AZSPlayerCharacter* Char, float Scale)
{
	if (!Char)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.5f;
	auto Centered = [this, CX](const FString& T, float Y, UFont* F, float S, const FLinearColor& C)
	{
		float TW, TH;
		GetTextSize(T, TW, TH, F, S);
		DrawText(T, HudShadow * FLinearColor(1.f, 1.f, 1.f, C.A), CX - TW * 0.5f + 2.f, Y + 2.f, F, S);
		DrawText(T, C, CX - TW * 0.5f, Y, F, S);
		return TH;
	};
	if (Char->IsGrabbed())
	{
		const float Held = Now - static_cast<float>(Char->GetGrabStart());
		const float Pulse = 0.6f + 0.4f * FMath::Sin(Now * 11.f);
		// Its arms are round you: the edges of the view close in, red.
		const int32 Steps = 28;
		const float Band = Canvas->ClipX * 0.22f / Steps;
		for (int32 i = 0; i < Steps; ++i)
		{
			const FLinearColor C(0.5f, 0.f, 0.f, (0.3f + 0.2f * Pulse) * FMath::Square(1.f - float(i) / Steps));
			DrawRect(C, i * Band, 0.f, Band, Canvas->ClipY);
			DrawRect(C, Canvas->ClipX - (i + 1) * Band, 0.f, Band, Canvas->ClipY);
		}
		float Y = CY + 168.f * Scale;   // under the interact prompt, the search bar and the breath label
		Y += Centered(TEXT("GRABBED"), Y, Big, 2.8f * Scale, FLinearColor(0.95f, 0.16f, 0.1f, 0.75f + 0.25f * Pulse)) + 2.f * Scale;
		Y += Centered(TEXT("MELEE OR DASH TO BREAK FREE"), Y, Small, 1.4f * Scale, HudWhite) + 8.f * Scale;
		// How much longer it has you (2.6 s at most).
		const float Left = FMath::Clamp(1.f - Held / 2.6f, 0.f, 1.f);
		const float BW = 180.f * Scale, BH = 5.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CX - BW * 0.5f - 1.f, Y - 1.f, BW + 2.f, BH + 2.f);
		DrawRect(FLinearColor(0.95f, 0.16f, 0.1f, 0.95f), CX - BW * 0.5f * Left, Y, BW * Left, BH);
	}
	else if (const float Since = Now - static_cast<float>(Char->GetGrabBrokenTime()); Since >= 0.f && Since < 0.9f)
	{
		Centered(TEXT("BROKE FREE"), CY + 168.f * Scale, Big, 1.7f * Scale, FLinearColor(0.95f, 0.93f, 0.88f, FMath::Clamp(1.f - Since / 0.9f, 0.f, 1.f)));
	}
}

void AZSHUD::DrawBreath(UZSWeaponComponent* Weapons, float Scale)
{
	if (Weapons->GetADSAlpha() < 0.6f)
	{
		return;
	}
	UFont* Small = ZSFonts::Condensed();
	// Under the crosshair; beside the lower hair when a scope's overlay is up (its range ticks own the centre line).
	const AZSWeaponBase* Cur = Weapons->GetCurrentWeapon();
	const bool bOverlay = Cur && Cur->bScopeOverlay && Cur->IsScopedView();
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const bool bPrompt = Char && Char->GetInteraction() && Char->GetInteraction()->GetFocused();   // the interact plate has that spot
	const float CX = Canvas->ClipX * 0.5f + (bOverlay ? 90.f * Scale : 0.f);
	float Y = Canvas->ClipY * 0.5f + (bPrompt ? 70.f : 96.f) * Scale;
	if (GOpticGlassFrame == GFrameCounter)
	{
		// (In a mounted scope's glass: under the eyepiece, not across the picture.)
		Y = FMath::Min(GOpticGlassBottom + 14.f * Scale, Canvas->ClipY - 150.f * Scale);
	}
	const float W = 110.f * Scale, H = 4.f * Scale;
	const float Left = Weapons->GetBreathLeft();
	auto Label = [this, Small, Scale, CX, Y, H, bPrompt](const FString& T, const FLinearColor& C)
	{
		if (bPrompt) { return; }   // the bar alone: the words would sit on the prompt
		float LW, LH;
		GetTextSize(T, LW, LH, Small, 0.95f * Scale);
		DrawText(T, HudShadow * FLinearColor(1.f, 1.f, 1.f, C.A), CX - LW * 0.5f + 1.f, Y + H + 4.f * Scale + 1.f, Small, 0.95f * Scale);
		DrawText(T, C, CX - LW * 0.5f, Y + H + 4.f * Scale, Small, 0.95f * Scale);
	};
	if (Weapons->IsGasping())
	{
		Label(TEXT("WINDED"), FLinearColor(0.95f, 0.2f, 0.12f, 0.7f + 0.3f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f)));
	}
	else if (Weapons->IsHoldingBreath() || Left < 0.98f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), CX - W * 0.5f - 1.f, Y - 1.f, W + 2.f, H + 2.f);
		DrawRect(Left < 0.3f ? FLinearColor(0.95f, 0.66f, 0.2f, 1.f) : HudWhite, CX - W * 0.5f * Left, Y, W * Left, H);
		if (Weapons->IsHoldingBreath()) { Label(TEXT("STEADY"), HudWhite); }
	}
	else if (Weapons->CanHoldBreath())
	{
		// The sights are swinging and there is air to hold: say how.
		Label(TEXT("HOLD BREATH  (SPRINT KEY)"), FLinearColor(0.9f, 0.88f, 0.82f, 0.75f));   // (it read as an order to sprint; then "hold sprint to steady" read as a riddle)
	}
}

void AZSHUD::DrawMenuAir(float W, float H, float K, double RealNow, float Alpha)
{
	// Fifty-odd motes, each on its own loop from a hash of its index: no state, nothing to tick. Ash is grey and falls
	// slowly with a sideways sway; embers are orange, rise from the bottom right (the fire off screen) and flicker out.
	auto Hash = [](int32 I, float Salt) { return FMath::Frac(FMath::Sin(I * 127.1f + Salt * 311.7f) * 43758.547f); };
	const float T = static_cast<float>(FMath::Fmod(RealNow, 3600.0));
	for (int32 i = 0; i < 46; ++i)
	{
		const float Speed = 0.018f + 0.03f * Hash(i, 1.f);
		const float Life = FMath::Frac(Hash(i, 2.f) + T * Speed);
		const float X = (Hash(i, 3.f) + 0.035f * FMath::Sin(T * (0.3f + Hash(i, 4.f)) + i)) * W + Life * 60.f * K;
		const float Y = Life * (H + 20.f * K) - 10.f * K;
		const float Size = (2.f + 3.5f * Hash(i, 5.f)) * K;
		const float A = Alpha * (0.22f + 0.4f * Hash(i, 6.f)) * FMath::Sin(Life * PI);
		DrawRect(FLinearColor(0.72f, 0.7f, 0.66f, A), X, Y, Size, Size * (0.5f + 0.5f * FMath::Abs(FMath::Sin(T * 1.3f + i))));
	}
	for (int32 i = 0; i < 40; ++i)
	{
		const float Speed = 0.05f + 0.07f * Hash(i, 11.f);
		const float Life = FMath::Frac(Hash(i, 12.f) + T * Speed);
		const float X = (0.42f + 0.6f * Hash(i, 13.f)) * W - Life * (40.f + 120.f * Hash(i, 14.f)) * K + 14.f * K * FMath::Sin(T * 1.7f + i * 2.1f);
		const float Y = H - Life * H * (0.45f + 0.5f * Hash(i, 15.f));
		const float Size = (2.f + 2.6f * Hash(i, 16.f)) * K;
		const float Flicker = 0.7f + 0.3f * FMath::Sin(T * (7.f + 9.f * Hash(i, 17.f)) + i);
		const float A = Alpha * FMath::Pow(1.f - Life, 0.8f) * FMath::Min(1.f, Life * 12.f) * Flicker;
		// A soft round glow from crossed bars (a square halo reads as a pixel), then the hot core.
		const float CXe = X + Size * 0.5f, CYe = Y + Size * 0.5f;
		for (int32 Ring = 3; Ring >= 1; --Ring)
		{
			const float L = Size * (1.f + 1.5f * Ring), Th = Size * (0.5f + 0.42f * Ring);
			const FLinearColor Glow(1.f, 0.42f, 0.07f, 0.11f * A * (4 - Ring));
			DrawRect(Glow, CXe - L * 0.5f, CYe - Th * 0.5f, L, Th);
			DrawRect(Glow, CXe - Th * 0.5f, CYe - L * 0.5f, Th, L);
		}
		DrawRect(FLinearColor(1.f, 0.78f, 0.36f, A), X + Size * 0.15f, Y + Size * 0.15f, Size * 0.7f, Size * 0.7f);
	}
}

void AZSHUD::DrawText(const FString& Text, FLinearColor TextColor, float ScreenX, float ScreenY, UFont* Font, float Scale, bool bScalePosition)
{
	// (The words' shadow: black, drawn first, two or three pixels off. In the SEAL game it sits closer and lighter - at two
	// pixels the small capitals looked printed twice.)
	if (TextColor.R == 0.f && TextColor.G == 0.f && TextColor.B == 0.f && AZSRaidTerrain::IsSealTheatre())
	{
		ScreenX -= 1.f; ScreenY -= 1.f; TextColor.A *= 0.75f;
	}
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
	// The menus' panel: near-black, a hairline steel border (the grunge texture read as dirty white blotches
	// against a bright sky).
	DrawRect(FLinearColor(0.0062f, 0.007f, 0.008f, Tint.A), X, Y, W, H);
	const FLinearColor Edge(0.023f, 0.027f, 0.032f, Tint.A);
	DrawRect(Edge, X, Y, W, 1.f);
	DrawRect(Edge, X, Y + H - 1.f, W, 1.f);
	DrawRect(Edge, X, Y, 1.f, H);
	DrawRect(Edge, X + W - 1.f, Y, 1.f, H);
}

bool AZSHUD::IsWarHud() const
{
	const AZSGameState_Raid* GS = GetWorld() ? GetWorld()->GetGameState<AZSGameState_Raid>() : nullptr;
	return GS && GS->bWar && CVarHudHolo.GetValueOnGameThread() != 0;
}

void AZSHUD::DrawHolo(float X, float Y, float W, float H, const FLinearColor& Accent, float Alpha, float Scale)
{
	if (Alpha <= 0.f || W <= 0.f || H <= 0.f)
	{
		return;
	}
	if (IsB47Hud())
	{
		// Bionic 47: a riveted plate - dark canvas in a steel frame with brass corners - and a short tab of the accent.
		DrawNine(B47(TEXT("T_B47_Panel_Dialog")), X - 5.f * Scale, Y - 5.f * Scale, W + 10.f * Scale, H + 10.f * Scale, 118.f, 118.f, 118.f, 118.f, 0.085f * Scale, FLinearColor(1.f, 1.f, 1.f, 0.93f * Alpha));
		DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.8f * Alpha), X + 16.f * Scale, Y + 2.f * Scale, FMath::Min(40.f * Scale, W * 0.25f), 2.f * Scale);
		return;
	}
	// The glass: deep blue-black, darker at the foot (a soft step down in four bands).
	const float Glass = FMath::Clamp(CVarHudGlass.GetValueOnGameThread(), 0.f, 1.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Y0 = Y + H * i / 4.f;
		DrawRect(FLinearColor(0.010f, 0.017f, 0.025f, Glass * Alpha * (0.86f + 0.05f * i)), X, Y0, W, H / 4.f + (i < 3 ? 0.f : 0.5f));
	}
	// A wash of the accent along the top, fading down.
	for (int32 i = 0; i < 5; ++i)
	{
		DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.07f * Alpha * (1.f - i / 5.f)), X, Y + i * 3.f * Scale, W, 3.f * Scale);
	}
	// Scanlines.
	const float Step = FMath::Max(3.f, 4.f * Scale);
	for (float SY = Y + Step; SY < Y + H - 1.f; SY += Step)
	{
		DrawRect(FLinearColor(0.6f, 0.75f, 0.9f, 0.028f * Alpha), X, SY, W, 1.f);
	}
	// The edge, a hairline; the corners, brackets.
	const FLinearColor Edge(Accent.R, Accent.G, Accent.B, 0.28f * Alpha);
	DrawRect(Edge, X, Y, W, 1.f);
	DrawRect(Edge, X, Y + H - 1.f, W, 1.f);
	DrawRect(Edge, X, Y, 1.f, H);
	DrawRect(Edge, X + W - 1.f, Y, 1.f, H);
	const FLinearColor Br(Accent.R, Accent.G, Accent.B, 0.92f * Alpha);
	const float L = FMath::Min(14.f * Scale, FMath::Min(W, H) * 0.35f), T = FMath::Max(1.5f, 2.f * Scale);
	DrawRect(Br, X, Y, L, T);                 DrawRect(Br, X, Y, T, L);
	DrawRect(Br, X + W - L, Y, L, T);         DrawRect(Br, X + W - T, Y, T, L);
	DrawRect(Br, X, Y + H - T, L, T);         DrawRect(Br, X, Y + H - L, T, L);
	DrawRect(Br, X + W - L, Y + H - T, L, T); DrawRect(Br, X + W - T, Y + H - L, T, L);
	// The tab on the top edge, and three small ticks beside it.
	DrawRect(Br, X + 22.f * Scale, Y - 2.f * Scale, FMath::Min(46.f * Scale, W * 0.3f), 3.f * Scale);
	for (int32 i = 0; i < 3; ++i)
	{
		DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.55f * Alpha), X + 74.f * Scale + i * 6.f * Scale, Y - 1.f * Scale, 3.f * Scale, 2.f * Scale);
	}
}

void AZSHUD::DrawVisorFrame(const AZSGameState_Raid* GS, float Scale)
{
	if (!Canvas || !GS || CVarHudVisor.GetValueOnGameThread() == 0)
	{
		return;
	}
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const FLinearColor Accent = ZSWar::SideColor(EZSWarSide(GS->WarSide));
	const FLinearColor C(Accent.R * 0.6f + 0.4f, Accent.G * 0.6f + 0.4f, Accent.B * 0.6f + 0.4f, 0.22f);
	const float M = 20.f * Scale, L = 46.f * Scale, T = FMath::Max(1.f, 1.5f * Scale);
	DrawRect(C, M, M, L, T);                 DrawRect(C, M, M, T, L);
	DrawRect(C, W - M - L, M, L, T);         DrawRect(C, W - M - T, M, T, L);
	DrawRect(C, M, H - M - T, L, T);         DrawRect(C, M, H - M - L, T, L);
	DrawRect(C, W - M - L, H - M - T, L, T); DrawRect(C, W - M - T, H - M - L, T, L);
	// A read-out along the foot, left: the unit's net, the clock of the mission, the link up to command.
	const int32 Clock = FMath::FloorToInt32(GS->MissionTime);
	const FString Line = FString::Printf(TEXT("%s NET  //  T+%02d:%02d  //  UPLINK %s"), GS->TeamName.IsEmpty() ? TEXT("SQUAD") : *GS->TeamName.ToUpper(), Clock / 60, Clock % 60,
		FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 2.f) < 1.6f ? TEXT("OK") : TEXT("--"));
	DrawText(Line, FLinearColor(C.R, C.G, C.B, 0.42f), M + 12.f * Scale, H - M - 22.f * Scale, ZSFonts::Condensed(), 0.72f * Scale);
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

FVector2D AZSHUD::GetAimScreenPoint() const
{
	// The middle of the screen - except in the SEAL mission, where the body cam moves the frame and not the aim: there
	// it is where the shots will go.
	FVector2D Out(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const APlayerController* PC = GetOwningPlayerController();
	if (const AZSPlayerCharacter* RaidChar = Cast<AZSPlayerCharacter>(GetOwningPawn()); RaidChar && RaidChar->IsRaid() && PC)
	{
		const FVector Dir = RaidChar->GetControlRotation().Vector();
		FVector2D S;
		if (PC->ProjectWorldLocationToScreen(RaidChar->GetAimRayStart(Dir) + Dir * 30000.f, S, false))
		{
			Out = S;
		}
	}
	// (In a mounted scope's glass: its middle, the reticle - the scope rides the gun's kick and sway over the screen.)
	if (GOpticGlassFrame == GFrameCounter)
	{
		Out = GOpticGlassCentre;
	}
	return Out;
}

float AZSHUD::ReloadBarDrop(float Scale) const
{
	// (The mission: lower, clear of the crosshair's bottom tick when it opens up on the move - it cut through RELOADING;
	// and always under that tick, however far it has opened: walking it still cut the bar.)
	const AZSPlayerCharacter* BarChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const float BarDrop = BarChar && BarChar->IsRaid() ? 84.f : 60.f;
	return FMath::Max(BarDrop * Scale, CrossBottom + 14.f * Scale);
}

void AZSHUD::DrawSightHolo(const AZSWeaponBase* Gun, float Alpha, float Scale)
{
	// The 1947 guns' sights are solid lumps in one mesh, so the eye sits just ahead of the lump and the HUD draws the
	// sight: a holographic sight seen from behind - a steel hood round a clear window on a riveted base, the street in
	// full round it (no dark surround, no scope), and the reticle - a ring with a dot, as on a real holographic sight -
	// lit in the colour of the side whose gun it is.
	const float A = FMath::SmoothStep(0.05f, 1.f, Alpha);
	if (A <= 0.f)
	{
		return;
	}
	auto WithA = [](FLinearColor Col, float Al) { Col.A *= Al; return Col; };
	const EZSWarSide Side = ZSWar::GunSide(Gun->ItemId);
	const AZSGameState_Raid* GS = GetWorld()->GetGameState<AZSGameState_Raid>();
	const EZSWarSide Use = Side != EZSWarSide::None ? Side : (GS ? EZSWarSide(GS->WarSide) : EZSWarSide::US);
	const FLinearColor Glow = FMath::Lerp(ZSWar::SideColor(Use == EZSWarSide::None ? EZSWarSide::US : Use), FLinearColor::White, 0.3f);
	const float H = Canvas->ClipY;
	const FVector2D Aim = GetAimScreenPoint();
	const FVector2D C = Aim + FVector2D(0.f, FMath::Square(1.f - A) * H * 0.55f);   // (it comes up into the eye)
	// (Sized as a real one looks at the cheek: the window a third of the screen's height across.)
	const float WW = 0.34f * H, WH = 0.23f * H;   // the window
	const float WX = C.X - WW * 0.5f, WY = C.Y - WH * 0.46f;
	const float Fr = 0.027f * H, Px = FMath::Max(1.f, 0.0022f * H);   // the hood's frame (0.036: a review found the riveted border heavier than the sight in it), a pixel
	const float BaseW = WW * 0.72f, BaseT = 0.06f * H, BaseY = WY + WH + Fr;
	SightHoloRect = FBox2D(FVector2D(WX - Fr - 4.f, WY - Fr - 4.f), FVector2D(WX + WW + Fr + 4.f, BaseY + BaseT));
	SightHoloFrame = GFrameCounter;
	const FLinearColor SteelLo(0.012f, 0.012f, 0.014f, 0.98f * A), SteelHi(0.13f, 0.13f, 0.12f, 0.9f * A);
	// The glass: the faintest tint of the emitter and a sheen at the top.
	DrawRect(WithA(Glow, 0.03f * A), WX, WY, WW, WH);
	for (int32 b = 0; b < 6; ++b)
	{
		DrawRect(FLinearColor(0.8f, 0.85f, 0.9f, 0.016f * A * (6 - b) / 6.f), WX, WY + b * WH * 0.03f, WW, WH * 0.03f);
	}
	// The base under it: a mount going down onto the gun (fading out well above the subtitles) and on it a riveted
	// plate with the gun's name - the pack's steel where it is loaded, plain dark steel where not.
	UTexture2D* const Plate = IsB47Hud() ? B47(TEXT("T_B47_Panel_Dialog")) : nullptr;
	for (int32 b = 0; b < 6; ++b)
	{
		const float T0 = b / 6.f, BW2 = FMath::Lerp(BaseW * 0.55f, BaseW * 0.8f, T0);
		DrawRect(FLinearColor(0.012f, 0.012f, 0.014f, 0.9f * A * (1.f - T0)), C.X - BW2 * 0.5f, BaseY + BaseT - 2.f * Px + b * 0.01f * H, BW2, 0.01f * H);
	}
	if (Plate)
	{
		DrawNine(Plate, C.X - BaseW * 0.5f, BaseY - 3.f * Px, BaseW, BaseT, 118.f, 118.f, 118.f, 118.f, BaseT * 0.45f / 118.f, FLinearColor(0.8f, 0.8f, 0.8f, A));
	}
	else
	{
		DrawRect(SteelLo, C.X - BaseW * 0.5f, BaseY - 2.f * Px, BaseW, BaseT);
		DrawRect(WithA(SteelHi, 0.5f), C.X - BaseW * 0.5f, BaseY - 2.f * Px, BaseW, Px);
	}
	// The hood: the pack's riveted steel frame round the window (its canvas left out: that is the glass); without the
	// pack, a plain steel one.
	if (UTexture2D* const Frame = IsB47Hud() ? B47(TEXT("T_B47_Panel_Dialog")) : nullptr)
	{
		DrawRect(SteelLo, WX - Fr * 0.4f, WY - Fr * 0.4f, Fr * 0.4f, WH + Fr * 0.8f);   // (no light through the frame's edge)
		DrawRect(SteelLo, WX + WW, WY - Fr * 0.4f, Fr * 0.4f, WH + Fr * 0.8f);
		DrawNine(Frame, WX - Fr, WY - Fr, WW + 2.f * Fr, WH + 2.f * Fr, 118.f, 118.f, 118.f, 118.f, Fr / 118.f, FLinearColor(0.78f, 0.78f, 0.78f, A), true);
	}
	else
	{
		const FLinearColor Steel(0.032f, 0.034f, 0.036f, 0.98f * A);
		DrawRect(Steel, WX - Fr, WY - Fr, WW + 2.f * Fr, Fr);
		DrawRect(Steel, WX - Fr, WY + WH, WW + 2.f * Fr, Fr);
		DrawRect(Steel, WX - Fr, WY, Fr, WH);
		DrawRect(Steel, WX + WW, WY, Fr, WH);
		DrawRect(SteelHi, WX - Fr, WY - Fr, WW + 2.f * Fr, Px);
	}
	// A dark lip just inside the window.
	DrawRect(SteelLo, WX, WY, WW, 2.f * Px);
	DrawRect(SteelLo, WX, WY, 2.f * Px, WH);
	DrawRect(SteelLo, WX + WW - 2.f * Px, WY, 2.f * Px, WH);
	// The gun's name stamped on the base, and the glass's power.
	{
		const float FOVNow = GetOwningPlayerController() && GetOwningPlayerController()->PlayerCameraManager ? GetOwningPlayerController()->PlayerCameraManager->GetFOVAngle() : 70.f;
		const FString Info = FString::Printf(TEXT("%s   x%.1f"), *Gun->Stats.DisplayName.ToString().ToUpper(), 80.f / FMath::Max(10.f, FOVNow));
		float TW = 0.f, TH = 0.f;
		GetTextSize(Info, TW, TH, ZSFonts::Condensed(), 0.7f * Scale);
		DrawText(Info, Plate ? FLinearColor(0.93f, 0.8f, 0.52f, 0.9f * A) : FLinearColor(0.55f, 0.53f, 0.48f, 0.75f * A), C.X - TW * 0.5f, BaseY + (BaseT - TH) * 0.5f - 3.f * Px, ZSFonts::Condensed(), 0.7f * Scale);
	}
	// The reticle, on the point of aim: a soft bloom, a thin ring with four short ticks, the dot.
	const float RR = 0.025f * H, RT = FMath::Max(1.5f, 0.0022f * H);
	constexpr int32 Seg = 48;
	auto RingAt = [&](float R0, float R1, const FLinearColor& Col)
	{
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			DrawQuad(Aim + D0 * R0, Aim + D0 * R1, Aim + D1 * R1, Aim + D1 * R0, Col);
		}
	};
	auto Disc = [&](const FVector2D& P, float R, const FLinearColor& Col)
	{
		for (int32 i = 0; i < 20; ++i)
		{
			const float A0 = 2.f * PI * i / 20, A1 = 2.f * PI * (i + 1) / 20;
			DrawTri(P, P + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R, P + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R, Col);
		}
	};
	const float RA = FMath::Clamp((A - 0.6f) / 0.4f, 0.f, 1.f);   // (lit once the sight is up)
	if (RA > 0.f)
	{
		RingAt(RR - RT * 2.5f, RR + RT * 2.5f, WithA(Glow, 0.12f * RA));
		RingAt(RR - RT * 0.5f, RR + RT * 0.5f, WithA(Glow, 0.95f * RA));
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector2D D(k == 0 ? 1.f : (k == 1 ? -1.f : 0.f), k == 2 ? 1.f : (k == 3 ? -1.f : 0.f));
			const FVector2D P0 = Aim + D * (RR + RT * 0.5f), P1 = Aim + D * (RR + RT * 0.5f + 0.008f * H);
			DrawThickLine(P0.X, P0.Y, P1.X, P1.Y, RT, WithA(Glow, 0.9f * RA));
		}
		Disc(Aim, RT * 2.2f, WithA(Glow, 0.25f * RA));
		Disc(Aim, RT * 1.1f, WithA(FMath::Lerp(Glow, FLinearColor::White, 0.5f), RA));
	}
	CrossBottom = (Aim.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
}

// ---- Round 4: sights drawn crisp at the screen's own resolution, and moving with the gun ----
static TAutoConsoleVariable<int32> CVarHudScopeLook(TEXT("zs.Hud.ScopeLook"), 1,
	TEXT("Round 4 scope (the captured G41's x3): 1 = a real glass - a German post reticle drawn crisp (anti-aliased) with its tip lit in the gun's colour, the lens's tint, vignette and glare, the eye-relief shadow, the tube kicking with each round and swaying with the breath; 0 = the scope as before (A/B)."));
static TAutoConsoleVariable<float> CVarHudSightKick(TEXT("zs.Hud.SightKick"), 1.f,
	TEXT("Round 4: how far the drawn sight (the scope's tube, a reflex sight's housing) kicks with each round and sways with the breath and the walk (0 = held still as before)."));

namespace ZSSight
{
	/** Triangles with a colour at each corner, drawn in one go: soft (anti-aliased) edges and smooth shading. */
	struct FTris
	{
		TArray<FCanvasUVTri> T;
		void Tri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& CA, const FLinearColor& CB, const FLinearColor& CC)
		{
			FCanvasUVTri& X = T.AddDefaulted_GetRef();
			X.V0_Pos = A; X.V1_Pos = B; X.V2_Pos = C;
			X.V0_UV = X.V1_UV = X.V2_UV = FVector2D::ZeroVector;
			X.V0_Color = CA; X.V1_Color = CB; X.V2_Color = CC;
		}
		void Quad(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, const FLinearColor& CA, const FLinearColor& CB, const FLinearColor& CC, const FLinearColor& CD)
		{
			Tri(A, B, C, CA, CB, CC);
			Tri(A, C, D, CA, CC, CD);
		}
		void Flush(UCanvas* Canvas)
		{
			if (T.Num() > 0 && Canvas)
			{
				FCanvasTriangleItem Item(T, GWhiteTexture);
				Item.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Item);
			}
			T.Reset();
		}
	};

	FLinearColor Clear(FLinearColor C) { C.A = 0.f; return C; }

	/** A ring round C from R0 (colour C0) to R1 (colour C1). */
	void Ring(FTris& Out, const FVector2D& C, float R0, float R1, const FLinearColor& C0, const FLinearColor& C1, int32 Seg = 128)
	{
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			Out.Quad(C + D0 * R0, C + D0 * R1, C + D1 * R1, C + D1 * R0, C0, C1, C1, C0);
		}
	}

	/** A ring with soft edges: solid from R0 to R1, fading to nothing over Feather px either side. */
	void SoftRing(FTris& Out, const FVector2D& C, float R0, float R1, const FLinearColor& Col, float Feather = 1.f, int32 Seg = 96)
	{
		Ring(Out, C, FMath::Max(0.f, R0 - Feather), R0, Clear(Col), Col, Seg);
		Ring(Out, C, R0, R1, Col, Col, Seg);
		Ring(Out, C, R1, R1 + Feather, Col, Clear(Col), Seg);
	}

	/** A disc with soft edges. */
	void SoftDisc(FTris& Out, const FVector2D& C, float R, const FLinearColor& Col, float Feather = 1.f, int32 Seg = 32)
	{
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			Out.Tri(C, C + D0 * R, C + D1 * R, Col, Col, Col);
			Out.Quad(C + D0 * R, C + D0 * (R + Feather), C + D1 * (R + Feather), C + D1 * R, Col, Clear(Col), Clear(Col), Col);
		}
	}

	/** A line Thick px wide with Feather px of soft edge all round (ends too). */
	void SoftLine(FTris& Out, const FVector2D& P0, const FVector2D& P1, float Thick, const FLinearColor& Col, float Feather = 1.f)
	{
		const FVector2D D = (P1 - P0).GetSafeNormal();
		const FVector2D N(-D.Y, D.X);
		const float H = Thick * 0.5f;
		const FVector2D A = P0 + N * H, B = P1 + N * H, C = P1 - N * H, E = P0 - N * H;
		const FLinearColor Z = Clear(Col);
		Out.Quad(A, B, C, E, Col, Col, Col, Col);
		Out.Quad(A + N * Feather, B + N * Feather, B, A, Z, Z, Col, Col);
		Out.Quad(E, C, C - N * Feather, E - N * Feather, Col, Col, Z, Z);
		Out.Quad(B, B + D * Feather, C + D * Feather, C, Col, Z, Z, Col);
		Out.Quad(E, E - D * Feather, A - D * Feather, A, Col, Z, Z, Col);
	}

	/** Where the drawn sight is against the eye this frame: kicked by the round just fired (a damped spring), swaying with
	 *  the breath and stepping with the walk. Off in screen heights; Zoom > 1 when the kick brings it to the eye. */
	struct FMotion
	{
		FVector2D Off = FVector2D::ZeroVector;
		float Zoom = 1.f;
		float Shade = 0.f;   // 0..1: how far off the eye is from the glass's axis (the scope's shadow)
	};
	struct FSpring
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		double LastShot = -100.0;
		double LastTime = -1.0;
		float Breath = 0.f;
		float Walk = 0.f;
	};
	FSpring GSpring;

	FMotion Step(const UZSWeaponComponent* WC, const AZSWeaponBase* Gun, const APawn* Pawn, double Now)
	{
		FMotion M;
		const float Dt = GSpring.LastTime < 0.0 || Now < GSpring.LastTime ? 0.f : FMath::Clamp(float(Now - GSpring.LastTime), 0.f, 0.05f);
		GSpring.LastTime = Now;
		const float K = FMath::Clamp(CVarHudSightKick.GetValueOnGameThread(), 0.f, 3.f);
		if (!WC || !Gun || K <= 0.f)
		{
			GSpring.Pos = GSpring.Vel = FVector::ZeroVector;
			return M;
		}
		// A new round: the tube jumps up (a little to the side) and back at the eye, by the gun's own kick.
		const float Since = WC->GetTimeSinceShot();
		const double ShotAt = Now - Since;
		if (ShotAt > GSpring.LastShot + 0.002)
		{
			GSpring.LastShot = ShotAt;
			if (Since < 0.1f)
			{
				const float KP = FMath::Clamp(Gun->Stats.VisualKickPitch / 3.2f, 0.2f, 1.5f), KB = FMath::Clamp(Gun->Stats.VisualKickBack / 3.8f, 0.2f, 1.5f);
				GSpring.Vel.Y -= 0.04f * 26.f * KP * K;
				GSpring.Vel.X += FMath::FRandRange(-0.4f, 0.4f) * 0.04f * 26.f * KP * K;
				GSpring.Vel.Z += 0.06f * 30.f * KB * K;
			}
		}
		for (float Left = Dt; Left > 0.f; Left -= 1.f / 240.f)
		{
			const float S = FMath::Min(Left, 1.f / 240.f);
			auto Spring = [S](double& X, double& V, float W, float Z) { V += (-W * W * X - 2.f * Z * W * V) * S; X += V * S; };
			Spring(GSpring.Pos.X, GSpring.Vel.X, 22.f, 0.42f);
			Spring(GSpring.Pos.Y, GSpring.Vel.Y, 24.f, 0.4f);
			Spring(GSpring.Pos.Z, GSpring.Vel.Z, 30.f, 0.55f);
		}
		// The breath (slow, a little figure-eight; nearly still while it is held) and the step of the walk.
		GSpring.Breath = FMath::Fmod(GSpring.Breath + Dt * 2.f * PI * 0.23f, 4.f * PI);
		const float Speed = Pawn ? Pawn->GetVelocity().Size2D() : 0.f;
		GSpring.Walk = FMath::Fmod(GSpring.Walk + Dt * 2.f * PI * FMath::Lerp(1.5f, 2.1f, FMath::Clamp(Speed / 400.f, 0.f, 1.f)), 4.f * PI);
		const float Breath = (WC->IsHoldingBreath() ? 0.15f : 1.f) * (0.0014f + FMath::Min(WC->GetAimSwayAmount(), 0.6f) * 0.006f) * K;
		const float Walk = FMath::Clamp(Speed / 350.f, 0.f, 1.f) * 0.005f * K;
		M.Off = FVector2D(GSpring.Pos.X + FMath::Sin(GSpring.Breath * 0.5f + 1.3f) * Breath * 0.7f + FMath::Sin(GSpring.Walk * 0.5f) * Walk * 0.8f,
			GSpring.Pos.Y + FMath::Sin(GSpring.Breath) * Breath + FMath::Abs(FMath::Sin(GSpring.Walk * 0.5f)) * Walk);
		M.Zoom = 1.f + FMath::Clamp(float(GSpring.Pos.Z), -0.05f, 0.12f);
		M.Shade = FMath::Clamp(float(M.Off.Size()) * 10.f + FMath::Abs(float(GSpring.Pos.Z)) * 3.f, 0.f, 1.f);
		return M;
	}
}

// The reticle a gun shows in the sight view (its gun level's choice, once the campaign keeps one).
static int32 ReticleStyleFor(const AZSWeaponBase* Gun)
{
	return Gun ? ZSWarProgress::ReticleFor(Gun, Gun->ItemId) : 0;   // (the style picked on the gun's record, if its level has it)
}

static TAutoConsoleVariable<float> CVarHudWindowSize(TEXT("zs.Hud.WindowSize"), 1.f,
	TEXT("The sight view through a reflex / frame sight (Stats.bSightWindow): the drawn window's size, times the usual (about a third of the screen's height tall; 0.5-2)."));

static TAutoConsoleVariable<int32> CVarHudReticle(TEXT("zs.Hud.Reticle"), -1,
	TEXT("The sight view's reticle over a reflex-sighted 1947 gun: -1 the gun's own (its level's choice), 0 ring and dot, 1 dot, 2 chevron, 3 ring with a cross."));

void AZSHUD::DrawSightReticle(const AZSWeaponBase* Gun, float Alpha, float Scale)
{
	// A holographic reticle seen over the top of the sight, lit in the colour of the side whose gun it is: no hood, no
	// frame, so the sight, the receiver and the barrel stay in view under it.
	// (bSightWindow - since 20 Dec 15:00, the owner: "we have to be able to actually see through the scopes": the eye is on
	// the sight's own axis, just past its solid glass, the gun ahead of it in view; this draws the sight round the eye - its
	// steel housing round a clear window, the faintest tint of the glass - and the reticle in the window's middle.)
	const bool bWindow = Gun->Stats.bSightWindow;
	float A = FMath::SmoothStep(0.35f, 1.f, Alpha);
	const float FA = FMath::SmoothStep(0.05f, 1.f, Alpha);   // (the housing: in from the start of the move to the eye)
	if (bWindow ? FA <= 0.f : A <= 0.f)
	{
		return;
	}
	auto WithA = [](FLinearColor Col, float Al) { Col.A *= Al; return Col; };
	const EZSWarSide Side = ZSWar::GunSide(Gun->ItemId);
	const AZSGameState_Raid* GS = GetWorld()->GetGameState<AZSGameState_Raid>();
	const EZSWarSide Use = Side != EZSWarSide::None ? Side : (GS ? EZSWarSide(GS->WarSide) : EZSWarSide::US);
	const FLinearColor Glow = FMath::Lerp(ZSWar::SideColor(Use == EZSWarSide::None ? EZSWarSide::US : Use), FLinearColor::White, 0.35f);
	const float H = Canvas->ClipY;
	const FVector2D Aim = GetAimScreenPoint();
	if (bWindow)
	{
		// The sight round the eye (it comes up into the eye with the gun): a window - a superellipse, square-cornered on the
		// Gewehr 41's open frame sight, rounder and narrowing to its hood on a mini reflex sight - the housing's steel band
		// round it, a short body under it (the gun ahead of the sight stays in view round all of it).
		const bool bFrame = Gun->Stats.SightWindowStyle == 1;
		// (Round 4: the housing kicks with each round and sways with the breath and the walk; the reticle, collimated,
		// stays on the point of aim.)
		const APawn* SightPawn = GetOwningPawn();
		const AZSPlayerCharacter* SightChar = Cast<AZSPlayerCharacter>(SightPawn);
		const ZSSight::FMotion Mo = ZSSight::Step(SightChar ? SightChar->GetWeaponComponent() : nullptr, Gun, SightPawn, GetWorld()->GetTimeSeconds());
		const FVector2D C = Aim + FVector2D(0.f, FMath::Square(1.f - FA) * H * 0.55f + 0.012f * H) + Mo.Off * H;   // (the dot a hair over the window's middle)
		const float WS = FMath::Clamp(CVarHudWindowSize.GetValueOnGameThread(), 0.5f, 2.f) * Mo.Zoom;
		const float WA = WS * (bFrame ? 0.215f : 0.235f) * H;   // the window's half width
		const float WB = WS * (bFrame ? 0.17f : 0.162f) * H;    // ...and half height
		const float Fr = (bFrame ? 0.013f : 0.03f) * H * Mo.Zoom, FrUp = Fr * (bFrame ? 1.6f : 1.3f);   // the housing's band (the hood a little heavier)
		const float Px = FMath::Max(1.f, 0.0022f * H);
		const float N = bFrame ? 10.f : 5.f;          // (how square the corners)
		const float Taper = bFrame ? 0.f : 0.09f;     // (a mini reflex narrows toward its hood)
		constexpr int32 WSeg = 96;
		auto Edge = [&](float Ang, float Ax, float By) -> FVector2D
		{
			const float Cs = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
			const float X = Ax * FMath::Sign(Cs) * FMath::Pow(FMath::Abs(Cs), 2.f / N);
			const float Y = By * FMath::Sign(Sn) * FMath::Pow(FMath::Abs(Sn), 2.f / N);
			return C + FVector2D(X * (1.f - Taper * FMath::Max(0.f, -Y / FMath::Max(By, 1.f))), Y);
		};
		// Steel lit from above: dark under, a little light on the hood; a dark lip just inside, the hood's shadow down the
		// window's upper rim, a light line along the top and a dark edge round the outside (it reads against the sky).
		const FLinearColor SteelDark(0.007f, 0.0075f, 0.009f, 0.99f * FA), SteelLit(0.055f, 0.056f, 0.058f, 0.99f * FA);
		const FLinearColor SteelHi(0.2f, 0.2f, 0.19f, 0.7f * FA), SteelLo(0.004f, 0.004f, 0.005f, 0.95f * FA);
		auto SteelAt = [&](float Ang) { const float K = 0.5f - 0.5f * FMath::Sin(Ang); return FMath::Lerp(SteelDark, SteelLit, K * K); };
		const float Coat = 0.011f * H, Hood = 0.02f * H;
		for (int32 i = 0; i < WSeg; ++i)
		{
			const float A0 = 2.f * PI * i / WSeg, A1 = 2.f * PI * (i + 1) / WSeg, AM = (A0 + A1) * 0.5f;
			const FVector2D I0 = Edge(A0, WA, WB), I1 = Edge(A1, WA, WB);
			// The glass: the faintest tint of the emitter, and the coating's blue-amber cast at its rim.
			DrawTri(C, I0, I1, WithA(Glow, 0.02f * FA));
			const FLinearColor Tint = FMath::Lerp(FLinearColor(0.3f, 0.6f, 1.f, 0.11f * FA), FLinearColor(1.f, 0.65f, 0.3f, 0.07f * FA), 0.5f + 0.5f * FMath::Sin(A0));
			DrawQuad(I0, Edge(A0, WA - Coat, WB - Coat), Edge(A1, WA - Coat, WB - Coat), I1, Tint);
			if (!bFrame && FMath::Sin(AM) < 0.f)
			{
				DrawQuad(I0, Edge(A0, WA - Hood, WB - Hood), Edge(A1, WA - Hood, WB - Hood), I1, FLinearColor(0.f, 0.f, 0.f, 0.28f * FA * -FMath::Sin(AM)));
			}
			// The housing's band.
			const FVector2D O0 = Edge(A0, WA + Fr, WB + FrUp), O1 = Edge(A1, WA + Fr, WB + FrUp);
			DrawQuad(I0, O0, O1, I1, SteelAt(AM));
			DrawQuad(I0, Edge(A0, WA - 2.f * Px, WB - 2.f * Px), Edge(A1, WA - 2.f * Px, WB - 2.f * Px), I1, SteelLo);
			DrawQuad(O0, Edge(A0, WA + Fr + 1.5f * Px, WB + FrUp + 1.5f * Px), Edge(A1, WA + Fr + 1.5f * Px, WB + FrUp + 1.5f * Px), O1, FLinearColor(0.f, 0.f, 0.f, 0.55f * FA));
			if (FMath::Sin(AM) < -0.15f)
			{
				DrawQuad(O0, Edge(A0, WA + Fr - 1.5f * Px, WB + FrUp - 1.5f * Px), Edge(A1, WA + Fr - 1.5f * Px, WB + FrUp - 1.5f * Px), O1, WithA(SteelHi, FMath::Min(1.f, -FMath::Sin(AM) * 1.3f)));
			}
		}
		// (Round 4: soft edges, a pixel and a half, inside the glass and round the outside - no stair-steps on the curves.)
		{
			ZSSight::FTris Soft;
			const float F = 1.5f;
			const FLinearColor Lip = SteelLo, Rim(0.f, 0.f, 0.f, 0.55f * FA);
			for (int32 i = 0; i < WSeg; ++i)
			{
				const float A0 = 2.f * PI * i / WSeg, A1 = 2.f * PI * (i + 1) / WSeg;
				Soft.Quad(Edge(A0, WA - 2.f * Px, WB - 2.f * Px), Edge(A0, WA - 2.f * Px - F, WB - 2.f * Px - F), Edge(A1, WA - 2.f * Px - F, WB - 2.f * Px - F), Edge(A1, WA - 2.f * Px, WB - 2.f * Px),
					Lip, ZSSight::Clear(Lip), ZSSight::Clear(Lip), Lip);
				const float RO = 1.5f * Px;
				Soft.Quad(Edge(A0, WA + Fr + RO, WB + FrUp + RO), Edge(A0, WA + Fr + RO + F, WB + FrUp + RO + F), Edge(A1, WA + Fr + RO + F, WB + FrUp + RO + F), Edge(A1, WA + Fr + RO, WB + FrUp + RO),
					Rim, ZSSight::Clear(Rim), ZSSight::Clear(Rim), Rim);
			}
			Soft.Flush(Canvas);
		}
		// A sheen across the glass's upper left.
		DrawQuad(C + FVector2D(-0.8f * WA, -0.05f * WB), C + FVector2D(-0.5f * WA, -0.82f * WB), C + FVector2D(-0.36f * WA, -0.82f * WB), C + FVector2D(-0.66f * WA, -0.05f * WB),
			FLinearColor(0.85f, 0.9f, 1.f, 0.035f * FA));
		DrawQuad(C + FVector2D(-0.6f * WA, -0.05f * WB), C + FVector2D(-0.3f * WA, -0.82f * WB), C + FVector2D(-0.26f * WA, -0.82f * WB), C + FVector2D(-0.56f * WA, -0.05f * WB),
			FLinearColor(0.85f, 0.9f, 1.f, 0.025f * FA));
		// Under the window, short and fading onto the gun (the gun ahead of the sight stays in view under it): a mini
		// reflex's body, narrowing; the frame sight's two posts on a thin base.
		const float Bot = C.Y + WB + FrUp * 0.7f;
		float Low = Bot;
		constexpr int32 Bands = 8;
		if (bFrame)
		{
			const float PostW = Fr * 1.4f, PostH = 0.045f * H, BaseH = 0.022f * H;
			for (int32 b = 0; b < Bands; ++b)
			{
				const float T0 = b / float(Bands), Y0 = Bot + T0 * PostH, BH = PostH / Bands + 0.5f;
				const FLinearColor Col = WithA(FMath::Lerp(SteelLit, SteelDark, T0), 1.f);
				DrawRect(Col, C.X - WA * 0.82f - PostW * 0.5f, Y0, PostW, BH);
				DrawRect(Col, C.X + WA * 0.82f - PostW * 0.5f, Y0, PostW, BH);
			}
			for (int32 b = 0; b < Bands; ++b)
			{
				const float T0 = b / float(Bands);
				DrawRect(WithA(SteelDark, 1.f - T0 * T0), C.X - WA * 0.98f, Bot + PostH + T0 * BaseH, WA * 1.96f, BaseH / Bands + 0.5f);
			}
			DrawRect(WithA(SteelHi, 0.4f), C.X - WA * 0.98f, Bot + PostH, WA * 1.96f, Px);
			Low = Bot + PostH + BaseH;
		}
		else
		{
			const float BodyW = (WA + Fr) * 1.9f, BodyH = 0.05f * H;
			for (int32 b = 0; b < Bands; ++b)
			{
				const float T0 = b / float(Bands), T1 = (b + 1) / float(Bands);
				const float W0 = BodyW * FMath::Lerp(1.f, 0.82f, T0) * 0.5f, W1 = BodyW * FMath::Lerp(1.f, 0.82f, T1) * 0.5f;
				const float Y0 = Bot + T0 * BodyH, Y1 = Bot + T1 * BodyH + 0.5f;
				const FLinearColor Col = WithA(FMath::Lerp(SteelLit, SteelDark, FMath::Min(1.f, T0 * 1.6f)), T0 < 0.55f ? 1.f : 1.f - (T0 - 0.55f) / 0.45f);
				DrawQuad(FVector2D(C.X - W0, Y0), FVector2D(C.X - W1, Y1), FVector2D(C.X + W1, Y1), FVector2D(C.X + W0, Y0), Col);
			}
			DrawRect(WithA(SteelHi, 0.3f), C.X - BodyW * 0.47f, Bot + BodyH * 0.18f, BodyW * 0.94f, Px);   // (a seam)
			Low = Bot + BodyH;
		}
		SightHoloRect = FBox2D(FVector2D(C.X - WA - Fr - 4.f, C.Y - WB - FrUp - 4.f), FVector2D(C.X + WA + Fr + 4.f, Low + 4.f));
		SightHoloFrame = GFrameCounter;
		A = FMath::Clamp((FA - 0.6f) / 0.4f, 0.f, 1.f);   // (the reticle lit once the sight is up)
		if (A <= 0.f)
		{
			return;
		}
	}
	int32 Style = CVarHudReticle.GetValueOnGameThread();
	if (Style < 0)
	{
		Style = ReticleStyleFor(Gun);
	}
	const float RR = 0.021f * H, RT = FMath::Max(1.4f, 0.0019f * H);
	// (Round 4: drawn with soft edges at the screen's own resolution - a clean ring and dot, no stair-steps - and a glow
	// that falls off smoothly round them, as an emitter's light does on the glass.)
	ZSSight::FTris Ret;
	const FLinearColor Core = WithA(Glow, 0.9f * A), Halo = WithA(Glow, 0.16f * A);
	if (Style == 0 || Style == 3)
	{
		ZSSight::Ring(Ret, Aim, RR - RT * 3.f, RR, ZSSight::Clear(Halo), Halo, 64);
		ZSSight::Ring(Ret, Aim, RR, RR + RT * 3.f, Halo, ZSSight::Clear(Halo), 64);
		ZSSight::SoftRing(Ret, Aim, RR - RT * 0.5f, RR + RT * 0.5f, Core, 1.f, 96);
	}
	if (Style == 3)
	{
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector2D D(k == 0 ? 1.f : (k == 1 ? -1.f : 0.f), k == 2 ? 1.f : (k == 3 ? -1.f : 0.f));
			ZSSight::SoftLine(Ret, Aim + D * (RR * 0.35f), Aim + D * (RR * 0.85f), RT, WithA(Glow, 0.85f * A));
		}
	}
	if (Style == 2)
	{
		// A chevron: its point on the point of aim.
		const float W2 = 0.012f * H;
		ZSSight::SoftLine(Ret, FVector2D(Aim.X - W2, Aim.Y + W2 * 0.9f), Aim, RT * 1.2f, WithA(Glow, 0.92f * A));
		ZSSight::SoftLine(Ret, Aim, FVector2D(Aim.X + W2, Aim.Y + W2 * 0.9f), RT * 1.2f, WithA(Glow, 0.92f * A));
	}
	else
	{
		const float DotR = RT * (Style == 1 ? 1.6f : 1.1f);
		ZSSight::Ring(Ret, Aim, DotR, DotR + RT * (Style == 1 ? 3.f : 2.2f), WithA(Glow, 0.3f * A), ZSSight::Clear(Glow), 32);
		ZSSight::SoftDisc(Ret, Aim, DotR, WithA(FMath::Lerp(Glow, FLinearColor::White, 0.5f), A), 1.f, 32);
	}
	Ret.Flush(Canvas);
	CrossBottom = (Aim.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
}

void AZSHUD::DrawSightScope(const AZSWeaponBase* Gun, float Alpha, float Scale)
{
	// The 1947 guns' sights are solid lumps in one mesh: the eye sits just ahead of the lump and this is the sight - a
	// round field, the rest of the screen dark glass, a ring and a reticle lit in the colour of the side whose gun it is.
	const float A = FMath::SmoothStep(0.05f, 1.f, Alpha);
	auto WithA = [](FLinearColor Col, float Al) { Col.A *= Al; return Col; };
	const EZSWarSide Side = ZSWar::GunSide(Gun->ItemId);
	const AZSGameState_Raid* GS = GetWorld()->GetGameState<AZSGameState_Raid>();
	const EZSWarSide Use = Side != EZSWarSide::None ? Side : (GS ? EZSWarSide(GS->WarSide) : EZSWarSide::US);
	const FLinearColor Glow = FMath::Lerp(ZSWar::SideColor(Use == EZSWarSide::None ? EZSWarSide::US : Use), FLinearColor::White, 0.18f);
	const FVector2D C = GetAimScreenPoint();
	const float R = Canvas->ClipY * 0.41f;
	const float Far = FMath::Sqrt(FMath::Square(Canvas->ClipX) + FMath::Square(Canvas->ClipY));
	if (CVarHudScopeLook.GetValueOnGameThread() != 0)
	{
		// ---- Round 4: a real glass, drawn crisp at the screen's own resolution ----
		// (The picture in the glass is the game's own view at full resolution - no render target, 100% screen percentage -
		// sharpened while the eye is on the sights: zs.Aim.SightSharpen.) The tube kicks with each round and sways with the
		// breath; the reticle, in the glass's focal plane and free of parallax, stays on the point of aim; an eye off the
		// glass's axis throws the eye-relief shadow in from the far side.
		const float H = Canvas->ClipY;
		const APawn* SightPawn = GetOwningPawn();
		const AZSPlayerCharacter* SightChar = Cast<AZSPlayerCharacter>(SightPawn);
		const ZSSight::FMotion Mo = ZSSight::Step(SightChar ? SightChar->GetWeaponComponent() : nullptr, Gun, SightPawn, GetWorld()->GetTimeSeconds());
		const FVector2D Ct = C + Mo.Off * H;          // the tube's middle
		const float RT = H * 0.425f * Mo.Zoom;         // the field's radius
		const float Px = FMath::Max(1.f, H / 1080.f);
		const FLinearColor Black(0.f, 0.f, 0.f, A);
		ZSSight::FTris G;
		// The lens: a faint cool cast of a 1940s coated glass over the field.
		ZSSight::SoftDisc(G, Ct, RT, FLinearColor(0.78f, 0.86f, 0.9f, 0.045f * A), 0.f, 96);
		// The reticle (Absehen 1, the German post): a thick post up from below to a fine point on the aim, two heavy bars
		// in from the sides that stop short of it. Black, with soft edges; the post's tip lit faintly in the gun's colour.
		{
			const FLinearColor Ink(0.012f, 0.012f, 0.012f, 0.96f * A);
			const float PostW = 0.0105f * H, BarW = 0.0125f * H, Gap = 0.105f * RT, TipLen = 0.06f * RT, F = 1.1f * Px;
			const float Reach = RT * 1.25f + Mo.Off.Size() * H;
			// Side bars.
			for (int32 Sgn = -1; Sgn <= 1; Sgn += 2)
			{
				ZSSight::SoftLine(G, FVector2D(C.X + Sgn * Reach, C.Y), FVector2D(C.X + Sgn * Gap, C.Y), BarW, Ink, F);
			}
			// The post: its shaft, then the taper to the point.
			const FVector2D Base(C.X, C.Y + Reach), Shoulder(C.X, C.Y + TipLen);
			ZSSight::SoftLine(G, Base, Shoulder, PostW, Ink, F);
			const FVector2D L(C.X - PostW * 0.5f, Shoulder.Y), Rr(C.X + PostW * 0.5f, Shoulder.Y), Tip(C.X, C.Y);
			G.Tri(L, Rr, Tip, Ink, Ink, Ink);
			const FVector2D NL = FVector2D(-(Tip - L).Y, (Tip - L).X).GetSafeNormal() * -F, NR = FVector2D(-(Rr - Tip).Y, (Rr - Tip).X).GetSafeNormal() * -F;
			G.Quad(L, Tip, Tip + NL, L + NL, Ink, Ink, ZSSight::Clear(Ink), ZSSight::Clear(Ink));
			G.Quad(Tip, Rr, Rr + NR, Tip + NR, Ink, Ink, ZSSight::Clear(Ink), ZSSight::Clear(Ink));
			// The lit tip (the 1947 Reich's tritium dot, or the side's colour on a captured gun).
			const FLinearColor TipGlow = WithA(Glow, 0.95f * A);
			ZSSight::Ring(G, Tip + FVector2D(0.f, 1.2f * Px), 0.f, 5.5f * Px, WithA(Glow, 0.35f * A), ZSSight::Clear(Glow), 24);
			ZSSight::SoftDisc(G, Tip + FVector2D(0.f, 1.2f * Px), 1.3f * Px, TipGlow, 0.8f * Px, 16);
		}
		// Glare: a soft arc of light on the eyepiece's upper left and a faint streak across it.
		for (int32 i = 0; i < 24; ++i)
		{
			const float A0 = FMath::DegreesToRadians(198.f + 70.f * i / 24.f), A1 = FMath::DegreesToRadians(198.f + 70.f * (i + 1) / 24.f);
			const float W0 = FMath::Sin(PI * i / 24.f), W1 = FMath::Sin(PI * (i + 1) / 24.f);
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			const FLinearColor G0(0.9f, 0.95f, 1.f, 0.075f * W0 * A), G1(0.9f, 0.95f, 1.f, 0.075f * W1 * A);
			G.Quad(Ct + D0 * RT * 0.8f, Ct + D0 * RT * 0.955f, Ct + D1 * RT * 0.955f, Ct + D1 * RT * 0.8f, ZSSight::Clear(G0), G0, G1, ZSSight::Clear(G1));
		}
		{
			const FLinearColor S0(1.f, 1.f, 1.f, 0.f), S1(1.f, 1.f, 1.f, 0.022f * A);
			const FVector2D U = FVector2D(1.f, 1.f).GetSafeNormal(), N(-U.Y, U.X);
			const FVector2D P = Ct - U * RT * 0.5f + N * RT * 0.18f;
			G.Quad(P - N * RT * 0.06f, P + U * RT * 0.55f - N * RT * 0.06f, P + U * RT * 0.55f, P, S0, S0, S1, S1);
			G.Quad(P, P + U * RT * 0.55f, P + U * RT * 0.55f + N * RT * 0.06f, P + N * RT * 0.06f, S1, S1, S0, S0);
		}
		// The vignette: the field darkens smoothly toward the tube's edge, then a coloured fringe right on it.
		ZSSight::Ring(G, Ct, RT * 0.62f, RT * 0.86f, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.16f * A), 128);
		ZSSight::Ring(G, Ct, RT * 0.86f, RT * 0.975f, FLinearColor(0.f, 0.f, 0.f, 0.16f * A), FLinearColor(0.f, 0.f, 0.f, 0.62f * A), 128);
		ZSSight::Ring(G, Ct, RT * 0.975f, RT - 1.5f * Px, FLinearColor(0.f, 0.f, 0.f, 0.62f * A), FLinearColor(0.f, 0.f, 0.f, 0.9f * A), 128);
		ZSSight::Ring(G, Ct, RT * 0.968f, RT * 0.982f, FLinearColor(0.2f, 0.5f, 1.f, 0.f), FLinearColor(0.2f, 0.5f, 1.f, 0.07f * A), 128);
		ZSSight::Ring(G, Ct, RT * 0.982f, RT * 0.994f, FLinearColor(1.f, 0.45f, 0.15f, 0.08f * A), FLinearColor(1.f, 0.45f, 0.15f, 0.f), 128);
		ZSSight::Ring(G, Ct, RT - 1.5f * Px, RT + 0.5f * Px, FLinearColor(0.f, 0.f, 0.f, 0.9f * A), Black, 128);
		// The eye-relief shadow: a soft dark crescent in from the side away from where the tube has moved.
		{
			const float Sh = FMath::Clamp(0.12f + Mo.Shade, 0.f, 1.f);
			const FVector2D Dir = Mo.Off.IsNearlyZero(1e-5f) ? FVector2D(0.f, -1.f) : Mo.Off.GetSafeNormal();
			const FVector2D Cs = Ct + Dir * RT * 0.09f * Sh;
			ZSSight::Ring(G, Cs, RT * 0.86f, RT, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.85f * Sh * A), 128);
			ZSSight::Ring(G, Cs, RT, RT * 1.12f, FLinearColor(0.f, 0.f, 0.f, 0.85f * Sh * A), FLinearColor(0.f, 0.f, 0.f, 0.85f * Sh * A), 128);
		}
		// The housing: black out to the screen's corners, a dull steel lip on the eyepiece catching the light from above.
		ZSSight::Ring(G, Ct, RT + 0.5f * Px, RT * 1.045f, FLinearColor(0.035f, 0.036f, 0.04f, A), FLinearColor(0.004f, 0.004f, 0.005f, A), 128);
		for (int32 i = 0; i < 32; ++i)
		{
			const float A0 = FMath::DegreesToRadians(220.f + 100.f * i / 32.f), A1 = FMath::DegreesToRadians(220.f + 100.f * (i + 1) / 32.f);
			const float W0 = FMath::Sin(PI * i / 32.f), W1 = FMath::Sin(PI * (i + 1) / 32.f);
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			const FLinearColor L0(0.5f, 0.52f, 0.56f, 0.11f * W0 * A), L1(0.5f, 0.52f, 0.56f, 0.11f * W1 * A);
			G.Quad(Ct + D0 * (RT + 1.f * Px), Ct + D0 * RT * 1.022f, Ct + D1 * RT * 1.022f, Ct + D1 * (RT + 1.f * Px), L0, ZSSight::Clear(L0), ZSSight::Clear(L1), L1);
		}
		ZSSight::Ring(G, Ct, RT * 1.045f, Far * 1.5f, FLinearColor(0.004f, 0.004f, 0.005f, A), FLinearColor(0.002f, 0.002f, 0.003f, A), 64);
		G.Flush(Canvas);
		// (The tank bars keep out of the glass, as out of the reflex sights' windows.)
		SightHoloRect = FBox2D(Ct - FVector2D(RT + 4.f), Ct + FVector2D(RT + 4.f));
		SightHoloFrame = GFrameCounter;
		// A read-out under the field, small and dim: the gun, and the glass's power.
		if (A > 0.5f)
		{
			const float FOVNow = GetOwningPlayerController() && GetOwningPlayerController()->PlayerCameraManager ? GetOwningPlayerController()->PlayerCameraManager->GetFOVAngle() : 70.f;
			const FString Info = FString::Printf(TEXT("%s  //  x%.1f"), *Gun->Stats.DisplayName.ToString().ToUpper(), 80.f / FMath::Max(10.f, FOVNow));
			float TW = 0.f, TH = 0.f;
			GetTextSize(Info, TW, TH, ZSFonts::Condensed(), 0.62f * Scale);
			DrawText(Info, WithA(Glow, 0.5f * A), C.X - TW * 0.5f, C.Y + RT + 14.f * Scale, ZSFonts::Condensed(), 0.62f * Scale);
		}
		CrossBottom = (C.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
		return;
	}
	constexpr int32 Seg = 64;
	auto At = [&C](float Rad, float Ang) { return C + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rad; };
	auto Ring = [&](float R0, float R1, const FLinearColor& Col)
	{
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			DrawQuad(At(R0, A0), At(R1, A0), At(R1, A1), At(R0, A1), Col);
		}
	};
	// The housing: a soft inner shadow, then black out to the screen's corners - a real scope's picture, the world clear
	// only in the glass (20 Dec 15:00: it was a see-through dark grey, 0.84, and the scope did not read as one).
	Ring(R * 0.84f, R * 0.92f, FLinearColor(0.f, 0.f, 0.f, 0.08f * A));
	Ring(R * 0.92f, R * 0.97f, FLinearColor(0.f, 0.f, 0.f, 0.24f * A));
	Ring(R * 0.97f, R, FLinearColor(0.f, 0.f, 0.f, 0.6f * A));
	Ring(R, R * 1.06f, FLinearColor(0.f, 0.f, 0.f, 0.99f * A));
	Ring(R * 1.06f, Far, FLinearColor(0.002f, 0.002f, 0.003f, 0.985f * A));
	// The lit ring and its ticks (every 15 degrees, long at the quarters).
	const float T = FMath::Max(1.5f, 2.f * Scale);
	Ring(R - T, R, WithA(Glow, 0.75f * A));
	for (int32 k = 0; k < 24; ++k)
	{
		const float Ang = 2.f * PI * k / 24.f;
		const float L = (k % 6 == 0 ? 22.f : 9.f) * Scale;
		const FVector2D P0 = At(R - T, Ang), P1 = At(R - T - L, Ang);
		DrawThickLine(P0.X, P0.Y, P1.X, P1.Y, k % 6 == 0 ? T : T * 0.6f, WithA(Glow, (k % 6 == 0 ? 0.8f : 0.45f) * A));
	}
	// The reticle: a chevron under the point of aim, a pip on it, stadia lines out to the sides and down.
	const float Gap = 16.f * Scale, Th = FMath::Max(1.f, 1.4f * Scale);
	const FLinearColor Line = WithA(Glow, 0.7f * A);
	DrawThickLine(C.X - R * 0.88f, C.Y, C.X - Gap * 2.f, C.Y, Th, Line);
	DrawThickLine(C.X + Gap * 2.f, C.Y, C.X + R * 0.88f, C.Y, Th, Line);
	DrawThickLine(C.X, C.Y + Gap * 2.2f, C.X, C.Y + R * 0.88f, Th, Line);
	for (int32 k = 1; k <= 4; ++k)
	{
		const float Y = C.Y + Gap * 2.2f + k * R * 0.14f;
		const float Half = (k % 2 ? 7.f : 12.f) * Scale;
		DrawThickLine(C.X - Half, Y, C.X + Half, Y, Th, WithA(Glow, 0.55f * A));
	}
	const float Ch = 11.f * Scale;
	DrawThickLine(C.X - Ch, C.Y + Ch * 1.1f, C.X, C.Y + 1.f * Scale, Th * 1.4f, WithA(Glow, 0.95f * A));
	DrawThickLine(C.X, C.Y + 1.f * Scale, C.X + Ch, C.Y + Ch * 1.1f, Th * 1.4f, WithA(Glow, 0.95f * A));
	const float Dot = FMath::Max(2.f, 3.f * Scale);
	FCanvasTileItem Pin(C - FVector2D(Dot * 0.5f), FVector2D(Dot), WithA(FLinearColor(1.f, 0.96f, 0.9f), 0.9f * A));
	Pin.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Pin);
	// A read-out under the field: the gun, and the glass's power.
	if (A > 0.5f)
	{
		const float FOVNow = GetOwningPlayerController() && GetOwningPlayerController()->PlayerCameraManager ? GetOwningPlayerController()->PlayerCameraManager->GetFOVAngle() : 70.f;
		const FString Info = FString::Printf(TEXT("%s  //  x%.1f"), *Gun->Stats.DisplayName.ToString().ToUpper(), 80.f / FMath::Max(10.f, FOVNow));
		float TW = 0.f, TH = 0.f;
		GetTextSize(Info, TW, TH, ZSFonts::Condensed(), 0.72f * Scale);
		DrawText(Info, WithA(Glow, 0.8f * A), C.X - TW * 0.5f, C.Y + R + 12.f * Scale, ZSFonts::Condensed(), 0.72f * Scale);
	}
	CrossBottom = (C.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
}

// ---- Round 5: the picture in a mounted 3D scope's glass ----
static TAutoConsoleVariable<int32> CVarOpticPIPRes(TEXT("zs.Optic.PIPRes"), 640,
	TEXT("Round 5: the size (pixels, square) the picture in a mounted 3D scope's glass is rendered at, only while on the sights (256-1536; the glass is about 500 px across at 1080p)."));
static TAutoConsoleVariable<float> CVarOpticGlassScale(TEXT("zs.Optic.GlassScale"), 1.f,
	TEXT("Round 5: the drawn picture's radius against the scope's measured eyepiece glass (0.5-1.5; live)."));
static TAutoConsoleVariable<int32> CVarOpticPIPLumen(TEXT("zs.Optic.PIPLumen"), 1,
	TEXT("Round 5: the scope's picture keeps the main view's lighting (Lumen, with its own history); 0 = a cheaper capture without the global illumination (darker shade)."));
static TAutoConsoleVariable<int32> CVarOpticPIPLite(TEXT("zs.Optic.PIPLite"), 1,
	TEXT("Round 5: the picture in a mounted scope's glass is rendered lite - no Lumen GI or reflections (screen-space ones instead), volumetric fog, AO, contact or capsule shadows, bloom, local exposure or grass, coarser level of detail (0 = everything the main view has)."));
static TAutoConsoleVariable<int32> CVarOpticPIPShadows(TEXT("zs.Optic.PIPShadows"), 1,
	TEXT("Round 5: the picture in a mounted scope's glass renders its own shadows (1, main 01:25: without them the ground in the glass is flat-lit and a tank turns to black speckle; 0 = none, about 3 ms less GPU on a picture frame)."));
static TAutoConsoleVariable<int32> CVarOpticPIPLocal(TEXT("zs.Optic.PIPLocal"), 1,
	TEXT("The scope's picture has the main view's local exposure, which lifts the shade against a bright sky, even when it is rendered lite (0 = not: a man in shade was solid black in the glass)."));
static TAutoConsoleVariable<float> CVarHudRadium(TEXT("zs.Hud.Radium"), 1.f,
	TEXT("The dot of radium paint on the front post of your iron sights in first person (0 = none, 1 = a faint green by day, glowing by night)."));
static TAutoConsoleVariable<float> CVarOpticNight(TEXT("zs.Optic.Night"), 2.2f,
	TEXT("How much brighter the scope's picture is on a night mission: a big objective gathers light (1 = as the eye sees it)."));
static TAutoConsoleVariable<float> CVarOpticShade(TEXT("zs.Optic.Shade"), 1.25f,
	TEXT("The scope's picture rendered lite has no bounced light: how far its shadows are lifted for it (1 = not at all, 2 = a lot)."));
static TAutoConsoleVariable<int32> CVarOpticPIPEvery(TEXT("zs.Optic.PIPEvery"), 2,
	TEXT("Round 5: the scope's picture is rendered every Nth frame (1-4; the glass itself still follows the gun every frame)."));
static TAutoConsoleVariable<int32> CVarOpticLog(TEXT("zs.Optic.Log"), 0,
	TEXT("Round 5: log the scope picture each second while on the sights - its size, field of view and the frame's GPU time."));
static TAutoConsoleVariable<float> CVarOpticOuterDim(TEXT("zs.Optic.OuterDim"), 0.22f,
	TEXT("Round 5: how much the world round a mounted scope darkens while the eye is in it (0-0.6): the eye on the glass, the rest out of focus."));
static TAutoConsoleVariable<float> CVarOpticRimShade(TEXT("zs.Optic.RimShade"), 0.8f,
	TEXT("Round 5: the mounted scope's eyepiece housing round the glass, out of focus and in the shade of the brow - how dark (0 = the 3D rim as lit, a bright ring)."));
static TAutoConsoleVariable<float> CVarOpticPictureKick(TEXT("zs.Optic.PictureKick"), 0.6f,
	TEXT("Round 5: the share of the gun's quick movement (a shot's kick, a jolt) the picture in a mounted scope follows - the sight picture jumps with the shot and settles back (0 = the picture stays on the aim)."));
static TAutoConsoleVariable<int32> CVarHudGlassClear(TEXT("zs.Hud.GlassClear"), 1,
	TEXT("Round 5: the compass at the top (and the word under it) steps aside while a sight's glass or window is up under it - it showed through the scope's glass. 0 = drawn as before."));

bool AZSHUD::DrawOpticPIP(const AZSWeaponBase* Gun, float Alpha, float Scale)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!Gun || !Canvas || !PC || !PC->PlayerCameraManager || Gun->Stats.OpticPower <= 0.f || Gun->IsHidden())
	{
		return false;
	}
	// The eyepiece's glass where it is on screen this frame: the scope is a real part of the gun, kicking and swaying with it.
	const FTransform ToWorld = Gun->GetWeaponSpaceToWorld();
	const FVector Glass = ToWorld.TransformPosition(Gun->Stats.OpticEyepiece);
	const FVector Front = ToWorld.TransformPosition(Gun->Stats.OpticObjective);
	const float Rg = Gun->Stats.OpticGlassRadius * FMath::Clamp(CVarOpticGlassScale.GetValueOnGameThread(), 0.5f, 1.5f);
	const FVector Up = ToWorld.TransformVectorNoScale(FVector::UpVector), Side = ToWorld.TransformVectorNoScale(FVector::RightVector);
	// (First person: the gun is drawn with its own field of view, squashed toward the lens - the glass is where it is seen.)
	const AZSPlayerCharacter* GlassChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	auto Seen = [GlassChar](const FVector& P) { return GlassChar ? GlassChar->ViewModelDrawnLocation(P) : P; };
	const FVector Pc = Canvas->Project(Seen(Glass)), Pu = Canvas->Project(Seen(Glass + Up * Rg)), Pr = Canvas->Project(Seen(Glass + Side * Rg)), Pf = Canvas->Project(Seen(Front));
	if (Pc.Z <= 0.f || Pu.Z <= 0.f || Pr.Z <= 0.f)
	{
		return false;
	}
	const FVector2D Ct(Pc.X, Pc.Y);
	const float R = 0.5f * (FVector2D(Pu.X, Pu.Y) - Ct).Size() + 0.5f * (FVector2D(Pr.X, Pr.Y) - Ct).Size();
	if (R < 6.f || R > Canvas->ClipY)
	{
		return false;
	}
	const float H = Canvas->ClipY;
	const float Px = FMath::Max(1.f, H / 1080.f);
	const float A = FMath::SmoothStep(0.35f, 0.95f, Alpha);

	// The capture: from the eye along the aim (where the rounds go), the field of view that makes the picture in the glass
	// the scope's power times the plain (80 degree) view, at a reduced size, only while the eye is on the glass.
	if (!OpticCapture)
	{
		OpticCapture = NewObject<USceneCaptureComponent2D>(this, TEXT("OpticCapture"));
		OpticCapture->bCaptureEveryFrame = false;
		OpticCapture->bCaptureOnMovement = false;
		OpticCapture->bAlwaysPersistRenderingState = true;   // (TSR / Lumen / exposure keep a history between frames)
		OpticCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		OpticCapture->ShowFlags.SetMotionBlur(false);
		OpticCapture->ShowFlags.SetDepthOfField(false);
		// (Nothing nearer than two metres: his own muzzle flash and its embers, half a metre from the eye, crossed the
		// magnified picture as white bars as thick as the reticle's ring on every shot.)
		OpticCapture->bOverride_CustomNearClippingPlane = true;
		OpticCapture->CustomNearClippingPlane = 200.f;
		OpticCapture->RegisterComponent();
	}
	const int32 Res = FMath::Clamp(CVarOpticPIPRes.GetValueOnGameThread(), 256, 1536);
	UTextureRenderTarget2D* RT = OpticCapture->TextureTarget;
	if (!RT || RT->SizeX != Res)
	{
		RT = NewObject<UTextureRenderTarget2D>(OpticCapture);
		RT->RenderTargetFormat = RTF_RGBA8;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(Res, Res);
		RT->UpdateResourceImmediate(true);
		OpticCapture->TextureTarget = RT;
	}
	// (Lite: what a small magnified picture does not show is not rendered - its Lumen GI and reflections, volumetric fog,
	// AO, contact and capsule shadows, bloom, local exposure, grass - and its level of detail is coarser. The capture never
	// sizes the main view's scene textures.)
	const bool bLite = CVarOpticPIPLite.GetValueOnGameThread() != 0;
	{
		FEngineShowFlags& SF = OpticCapture->ShowFlags;
		SF.SetLumenGlobalIllumination(!bLite);
		SF.SetLumenReflections(!bLite);
		SF.SetVolumetricFog(!bLite);
		SF.SetAmbientOcclusion(!bLite);
		SF.SetDistanceFieldAO(!bLite);
		SF.SetContactShadows(!bLite);
		SF.SetCapsuleShadows(!bLite);
		SF.SetBloom(!bLite);
		SF.SetLocalExposure(!bLite || CVarOpticPIPLocal.GetValueOnGameThread() != 0);
		SF.SetInstancedGrass(!bLite);
		OpticCapture->LODDistanceFactor = bLite ? 2.f : 1.f;
		OpticCapture->bExcludeFromSceneTextureExtents = true;
	}
	const bool bLumen = CVarOpticPIPLumen.GetValueOnGameThread() != 0 && !bLite;
	OpticCapture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = !bLumen;
	OpticCapture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	const float Shade0 = bLumen ? 1.f : FMath::Clamp(CVarOpticShade.GetValueOnGameThread(), 0.5f, 3.f);
	OpticCapture->PostProcessSettings.bOverride_ColorGammaShadows = Shade0 != 1.f;
	OpticCapture->PostProcessSettings.ColorGammaShadows = FVector4(1.f, 1.f, 1.f, Shade0);
	const bool bNight = GetWorld()->GetAuthGameMode<AZSGameMode_War>() && AZSRaidTerrain::GetWarWeather() == 3;
	OpticCapture->PostProcessSettings.bOverride_ColorGain = bNight;
	OpticCapture->PostProcessSettings.ColorGain = FVector4(1.f, 1.f, 1.f, FMath::Clamp(CVarOpticNight.GetValueOnGameThread(), 0.5f, 6.f));
	OpticCapture->PostProcessSettings.bOverride_ReflectionMethod = !bLumen;
	OpticCapture->PostProcessSettings.ReflectionMethod = EReflectionMethod::ScreenSpace;
	const FMinimalViewInfo& POV = PC->PlayerCameraManager->GetCameraCacheView();
	// (The glass spans R px either side of its middle: its half-angle at the plain 80-degree view, divided by the power.)
	const float GlassTan = FMath::Tan(FMath::DegreesToRadians(40.f)) * (R / (0.5f * Canvas->ClipX)) / Gun->Stats.OpticPower;
	OpticCapture->FOVAngle = FMath::Clamp(2.f * FMath::RadiansToDegrees(FMath::Atan(GlassTan)), 1.f, 60.f);
	// (The picture is what the scope points at: the aim, plus a share of the gun's quick movement off it - the kick of a
	// shot throws the picture and the reticle with it, and it settles back onto the mark as the gun does. A slow, steady
	// offset of the tube from the aim (the scope's own mount) is not followed: only the quick part.)
	FRotator Look = PC->GetControlRotation();
	{
		static FRotator Base = FRotator::ZeroRotator;
		static uint64 BaseFrame = 0;
		const FRotator Rel = ((Front - Glass).Rotation() - Look).GetNormalized();
		if (GFrameCounter - BaseFrame > 2)
		{
			Base = Rel;
		}
		BaseFrame = GFrameCounter;
		Base = FMath::RInterpTo(Base, Rel, GetWorld()->GetDeltaSeconds(), 2.5f);
		const float Share = FMath::Clamp(CVarOpticPictureKick.GetValueOnGameThread(), 0.f, 1.f);
		const FRotator Off = (Rel - Base).GetNormalized();
		Look += FRotator(FMath::Clamp(Off.Pitch, -6.f, 6.f), FMath::Clamp(Off.Yaw, -6.f, 6.f), 0.f) * Share;
	}
	OpticCapture->SetWorldLocationAndRotation(POV.Location, Look);
	{
		// (But never past what stands nearer than that: with his face to a wall the glass showed the street behind it.)
		FHitResult Close;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSOpticNear), true, GetOwningPawn());
		Q.AddIgnoredActor(Gun);
		// (A soldier answers the bullets' channel alone: one standing a metre off was not in the glass at all.)
		float Near = 200.f;
		for (const ECollisionChannel Channel : { ECollisionChannel(ECC_Visibility), ECollisionChannel(ZS_TRACE_WEAPON) })
		{
			if (GetWorld()->SweepSingleByChannel(Close, POV.Location, POV.Location + Look.Vector() * 235.f, FQuat::Identity, Channel, FCollisionShape::MakeSphere(8.f), Q))
			{
				Near = FMath::Min(Near, FMath::Clamp(Close.Distance - 25.f, 3.f, 200.f));
			}
		}
		OpticCapture->CustomNearClippingPlane = Near;
	}
	OpticCapture->HiddenActors.Reset();
	OpticCapture->HiddenActors.Add(const_cast<AZSWeaponBase*>(Gun));
	if (APawn* Me = GetOwningPawn()) { OpticCapture->HiddenActors.Add(Me); }
	// (Cost knobs: the capture's own shadows - most of its render-thread time - and a capture every Nth frame, the glass
	// still placed every frame.)
	OpticCapture->ShowFlags.SetDynamicShadows(CVarOpticPIPShadows.GetValueOnGameThread() != 0);
	// (Every Nth frame, and at once when the eye comes back onto the glass - never a stale picture from the last time.)
	static uint64 LastCaptureFrame = 0;
	const int32 Every = FMath::Clamp(CVarOpticPIPEvery.GetValueOnGameThread(), 1, 4);
	const double T0 = FPlatformTime::Seconds();
	if (GFrameCounter - LastCaptureFrame >= (uint64)Every)
	{
		OpticCapture->CaptureScene();
		LastCaptureFrame = GFrameCounter;
	}
	const double CapMs = (FPlatformTime::Seconds() - T0) * 1000.0;
	if (CVarOpticLog.GetValueOnGameThread() != 0)
	{
		static double LastLog = 0.0;
		const double Now = FPlatformTime::Seconds();
		if (Now - LastLog > 1.0)
		{
			LastLog = Now;
			UE_LOG(LogZS, Log, TEXT("Optic PIP: %s x%.0f, glass %.0f px across at %s, capture %d px, FOV %.2f deg (view %.1f), game thread %.2f ms, last GPU frame %.2f ms."),
				*Gun->Stats.DisplayName.ToString(), Gun->Stats.OpticPower, 2.f * R, *Ct.ToString(), Res, OpticCapture->FOVAngle, POV.FOV, CapMs,
				FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		}
	}

	// The world round the scope a little darker: the eye is on the glass.
	const float Dim = FMath::Clamp(CVarOpticOuterDim.GetValueOnGameThread(), 0.f, 0.6f) * A;
	const float Far = FMath::Sqrt(FMath::Square(Canvas->ClipX) + FMath::Square(Canvas->ClipY));
	ZSSight::FTris G;
	if (Dim > 0.f)
	{
		ZSSight::Ring(G, Ct, R * 1.05f, R * 2.4f, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, Dim), 96);
		ZSSight::Ring(G, Ct, R * 2.4f, Far * 1.5f, FLinearColor(0.f, 0.f, 0.f, Dim), FLinearColor(0.f, 0.f, 0.f, Dim), 48);
		G.Flush(Canvas);
	}
	// The sights coming up: the lens darkens first (Veil), then the picture opens out of the black (Open). (22 Dec: it was a solid
	// black disc from the first frame, popping onto a lens that was lit a moment before.)
	const float Veil = FMath::Clamp(A / 0.3f, 0.f, 1.f);
	const float Open = FMath::Clamp((A - 0.3f) / 0.7f, 0.f, 1.f);
	// The picture, in the glass.
	if (Open > 0.f)
	{
		TArray<FCanvasUVTri> Tris;
		constexpr int32 Seg = 96;
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			FCanvasUVTri& T = Tris.AddDefaulted_GetRef();
			T.V0_Pos = Ct; T.V1_Pos = Ct + D0 * R; T.V2_Pos = Ct + D1 * R;
			T.V0_UV = FVector2D(0.5f, 0.5f); T.V1_UV = FVector2D(0.5f, 0.5f) + D0 * 0.5f; T.V2_UV = FVector2D(0.5f, 0.5f) + D1 * 0.5f;
			T.V0_Color = T.V1_Color = T.V2_Color = FLinearColor::White;
		}
		FCanvasTriangleItem Item(Tris, RT->GetResource());
		Item.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Item);
	}
	// The eye coming onto the glass: the picture opens out of black as the scope comes up (a real eyepiece's eye box).
	if (Open < 0.999f)
	{
		ZSSight::SoftDisc(G, Ct, R, FLinearColor(0.f, 0.f, 0.f, Veil * (1.f - Open)), 1.f * Px, 64);
	}
	// The eye off the scope's axis (the kick, the sway, a fast turn): the black crescent comes in from the far side - from
	// how far the front glass sits off the eyepiece's middle on screen.
	const FVector2D Off = Pf.Z > 0.f ? FVector2D(Pf.X, Pf.Y) - Ct : FVector2D::ZeroVector;
	const float Shade = FMath::Clamp(Off.Size() / (0.55f * R) - 0.08f, 0.f, 1.f);
	{
		const FVector2D Dir = Off.IsNearlyZero(0.01f) ? FVector2D(0.f, -1.f) : Off.GetSafeNormal();
		// (Inside the glass only - from the shifted circle's edge out to the glass's own: a whole ring round the shifted
		// middle lay across the housing and the street beside it while the gun came up.)
		const FVector2D Shift = Dir * R * 0.22f * Shade;   // (Ct from the shifted circle's middle)
		const float Inner = R * 0.9f, Soft = R * 0.35f, Dark = 0.92f * Shade * Veil;
		auto Edge = [&Shift, Inner](const FVector2D& D)
		{
			const float B = float(FVector2D::DotProduct(Shift, D));
			return -B + FMath::Sqrt(FMath::Max(0.f, B * B - float(Shift.SizeSquared()) + Inner * Inner));
		};
		constexpr int32 Seg = 96;
		for (int32 i = 0; Dark > 0.01f && i < Seg; ++i)
		{
			const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			const float In0 = FMath::Min(Edge(D0), R), In1 = FMath::Min(Edge(D1), R);
			const FLinearColor C0(0.f, 0.f, 0.f, Dark * FMath::Min(1.f, (R - In0) / Soft)), C1(0.f, 0.f, 0.f, Dark * FMath::Min(1.f, (R - In1) / Soft));
			if (C0.A > 0.f || C1.A > 0.f)
			{
				G.Quad(Ct + D0 * In0, Ct + D0 * R, Ct + D1 * R, Ct + D1 * In1, FLinearColor(0.f, 0.f, 0.f, 0.f), C0, C1, FLinearColor(0.f, 0.f, 0.f, 0.f));
			}
		}
	}
	// The eyepiece's housing round the glass: out of focus to an eye on the glass, and in the shade of the brow - a soft
	// dark ring rather than the bright steel rim the light catches from outside.
	const float RimShade = FMath::Clamp(CVarOpticRimShade.GetValueOnGameThread(), 0.f, 1.f) * A;
	if (RimShade > 0.f)
	{
		ZSSight::Ring(G, Ct, R, R * 1.14f, FLinearColor(0.f, 0.f, 0.f, 0.92f * RimShade), FLinearColor(0.f, 0.f, 0.f, 0.72f * RimShade), 96);
		ZSSight::Ring(G, Ct, R * 1.14f, R * 1.5f, FLinearColor(0.f, 0.f, 0.f, 0.72f * RimShade), FLinearColor(0.f, 0.f, 0.f, 0.f), 96);
	}
	// Vignette and the coated glass's rim.
	ZSSight::Ring(G, Ct, R * 0.68f, R * 0.9f, FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.18f * Veil), 96);
	ZSSight::Ring(G, Ct, R * 0.9f, R, FLinearColor(0.f, 0.f, 0.f, 0.18f * Veil), FLinearColor(0.f, 0.f, 0.f, 0.85f * Veil), 96);
	ZSSight::Ring(G, Ct, R * 0.965f, R * 0.985f, FLinearColor(0.2f, 0.5f, 1.f, 0.f), FLinearColor(0.2f, 0.5f, 1.f, 0.08f * Veil), 96);
	ZSSight::Ring(G, Ct, R * 0.985f, R + 1.2f * Px, FLinearColor(1.f, 0.45f, 0.15f, 0.07f * Veil), FLinearColor(0.f, 0.f, 0.f, 0.f), 96);
	// The reticle, in the scope's focal plane: it moves with the picture (the scope), its middle on the aim.
	const float Fade = Open * (1.f - 0.85f * Shade);
	if (Gun->Stats.OpticReticle == 1)
	{
		// The Reich's post (Absehen 1): a thick post up to a fine point on the aim, two heavy bars in from the sides.
		const FLinearColor Ink(0.012f, 0.012f, 0.012f, 0.95f * Fade);
		const float PostW = FMath::Max(2.f * Px, 0.045f * R), BarW = FMath::Max(2.4f * Px, 0.055f * R), Gap = 0.2f * R, TipLen = 0.12f * R, F = 1.1f * Px;
		for (int32 Sgn = -1; Sgn <= 1; Sgn += 2)
		{
			ZSSight::SoftLine(G, FVector2D(Ct.X + Sgn * R * 1.02f, Ct.Y), FVector2D(Ct.X + Sgn * Gap, Ct.Y), BarW, Ink, F);
		}
		const FVector2D Shoulder(Ct.X, Ct.Y + TipLen);
		ZSSight::SoftLine(G, FVector2D(Ct.X, Ct.Y + R * 1.02f), Shoulder, PostW, Ink, F);
		G.Tri(FVector2D(Ct.X - PostW * 0.5f, Shoulder.Y), FVector2D(Ct.X + PostW * 0.5f, Shoulder.Y), Ct, Ink, Ink, Ink);
		ZSSight::SoftDisc(G, Ct + FVector2D(0.f, 1.2f * Px), 1.3f * Px, FLinearColor(1.f, 0.25f, 0.2f, 0.9f * Fade), 0.8f * Px, 16);
	}
	else
	{
		// The US's fine cross with heavy outer posts (a 1940s Lyman / Weaver duplex) and a small lit blue centre.
		const FLinearColor Ink(0.01f, 0.01f, 0.012f, 0.92f * Fade);
		const float Fine = FMath::Max(1.2f * Px, 0.006f * R), Heavy = FMath::Max(3.f * Px, 0.035f * R), Mid = 0.45f * R, F = 1.f * Px;
		for (int32 Sgn = -1; Sgn <= 1; Sgn += 2)
		{
			ZSSight::SoftLine(G, FVector2D(Ct.X + Sgn * Mid, Ct.Y), FVector2D(Ct.X + Sgn * 0.018f * R, Ct.Y), Fine, Ink, F);
			ZSSight::SoftLine(G, FVector2D(Ct.X, Ct.Y + Sgn * Mid), FVector2D(Ct.X, Ct.Y + Sgn * 0.018f * R), Fine, Ink, F);
			ZSSight::SoftLine(G, FVector2D(Ct.X + Sgn * R * 1.02f, Ct.Y), FVector2D(Ct.X + Sgn * Mid, Ct.Y), Heavy, Ink, F);
			ZSSight::SoftLine(G, FVector2D(Ct.X, Ct.Y + Sgn * R * 1.02f), FVector2D(Ct.X, Ct.Y + Sgn * Mid), Heavy, Ink, F);
		}
		ZSSight::SoftDisc(G, Ct, 1.6f * Px, FLinearColor(0.35f, 0.7f, 1.f, 0.9f * Fade), 0.9f * Px, 16);
		// (Range ticks down the lower fine wire.)
		for (int32 k = 1; k <= 3; ++k)
		{
			const float Y = Ct.Y + k * 0.11f * R, Half = (k == 2 ? 0.05f : 0.03f) * R;
			ZSSight::SoftLine(G, FVector2D(Ct.X - Half, Y), FVector2D(Ct.X + Half, Y), Fine, Ink, F);
		}
	}
	// Glare on the eyepiece's upper left.
	for (int32 i = 0; i < 20; ++i)
	{
		const float A0 = FMath::DegreesToRadians(200.f + 65.f * i / 20.f), A1 = FMath::DegreesToRadians(200.f + 65.f * (i + 1) / 20.f);
		const float W0 = FMath::Sin(PI * i / 20.f), W1 = FMath::Sin(PI * (i + 1) / 20.f);
		const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
		const FLinearColor G0(0.9f, 0.95f, 1.f, 0.07f * W0 * A), G1(0.9f, 0.95f, 1.f, 0.07f * W1 * A);
		G.Quad(Ct + D0 * R * 0.8f, Ct + D0 * R * 0.95f, Ct + D1 * R * 0.95f, Ct + D1 * R * 0.8f, ZSSight::Clear(G0), G0, G1, ZSSight::Clear(G1));
	}
	G.Flush(Canvas);
	// (The tank bars and banners keep out of the glass and its housing; the breath hint goes under it.)
	SightHoloRect = FBox2D(Ct - FVector2D(R * 1.22f + 6.f), Ct + FVector2D(R * 1.22f + 6.f));
	SightHoloFrame = GFrameCounter;
	CrossBottom = (Ct.Y + R - Canvas->ClipY * 0.5f) + 10.f * Scale;
	GOpticGlassBottom = Ct.Y + R * 1.22f;
	GOpticGlassFrame = GFrameCounter;
	GOpticGlassCentre = Ct;
	return true;
}

static TAutoConsoleVariable<float> CVarScopeSize(TEXT("zs.Optic.Size"), 0.435f,
	TEXT("The scope's glass: its radius as a share of the screen's height (0.25-0.49). Round 7's was about 0.24."));

bool AZSHUD::DrawScopeView(const AZSWeaponBase* Gun, float Alpha, float Scale)
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const UZSWeaponComponent* WC = Me ? Me->GetWeaponComponent() : nullptr;
	APlayerController* PC = GetOwningPlayerController();
	if (!Gun || !WC || !PC || !PC->PlayerCameraManager) { return false; }
	const float Through = UZSWeaponComponent::ScopeThrough(Alpha);
	// The eye comes up to the glass: a dark ring closes in, and opens again on the magnified picture.
	const float Shut = FMath::SmoothStep(0.34f, 0.54f, Alpha);
	if (Shut <= 0.f) { return true; }
	const float W = Canvas->ClipX, H = Canvas->ClipY, Px = FMath::Max(1.f, H / 1080.f);
	const float R = H * FMath::Clamp(CVarScopeSize.GetValueOnGameThread(), 0.25f, 0.49f);
	const FVector2D Ct = GetAimScreenPoint();   // (where the rounds go: the reticle's middle is the truth)
	const float Far = FMath::Sqrt(W * W + H * H) * 1.2f;
	const float Open = FMath::Clamp((Through - 0.35f) / 0.65f, 0.f, 1.f);
	const FLinearColor None(0.f, 0.f, 0.f, 0.f);
	auto Black = [](float A) { return FLinearColor(0.002f, 0.002f, 0.0025f, A); };
	ZSSight::FTris G;
	// Inside the glass: black until the eye is through.
	if (Open < 0.999f) { ZSSight::SoftDisc(G, Ct, R * 1.01f, Black(Shut * (1.f - Open)), 1.f * Px, 96); }
	// The housing: the eyepiece's rubber lip, its inner wall catching a little light from above, then the dark round it.
	ZSSight::Ring(G, Ct, R * 0.90f, R * 0.975f, None, Black(0.28f * Shut), 128);
	ZSSight::Ring(G, Ct, R * 0.975f, R, Black(0.28f * Shut), Black(0.97f * Shut), 128);
	ZSSight::Ring(G, Ct, R, R * 1.055f, FLinearColor(0.020f, 0.021f, 0.023f, Shut), FLinearColor(0.006f, 0.006f, 0.007f, Shut), 128);
	ZSSight::Ring(G, Ct, R * 1.055f, R * 1.16f, FLinearColor(0.013f, 0.013f, 0.014f, Shut), FLinearColor(0.004f, 0.004f, 0.004f, Shut), 128);
	ZSSight::Ring(G, Ct, R * 1.16f, Far, Black(0.995f * Shut), Black(Shut), 96);
	for (int32 i = 0; i < 48; ++i)
	{
		const float A0 = FMath::DegreesToRadians(205.f + 130.f * i / 48.f), A1 = FMath::DegreesToRadians(205.f + 130.f * (i + 1) / 48.f);
		const float L0 = FMath::Sin(PI * i / 48.f), L1 = FMath::Sin(PI * (i + 1) / 48.f);
		const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
		const FLinearColor C0(0.42f, 0.44f, 0.48f, 0.10f * L0 * Shut), C1(0.42f, 0.44f, 0.48f, 0.10f * L1 * Shut);
		G.Quad(Ct + D0 * R * 1.048f, Ct + D0 * R * 1.062f, Ct + D1 * R * 1.062f, Ct + D1 * R * 1.048f, ZSSight::Clear(C0), C0, C1, ZSSight::Clear(C1));
	}
	// The coating's thin colour at the very edge.
	ZSSight::Ring(G, Ct, R * 0.968f, R * 0.988f, FLinearColor(0.25f, 0.5f, 1.f, 0.f), FLinearColor(0.25f, 0.5f, 1.f, 0.06f * Open), 128);
	// The shot, a jolt: the eye leaves the axis for a moment and the edge darkens from one side.
	{
		const FTransform ToWorld = Gun->GetWeaponSpaceToWorld();
		const FRotator Lie = (ToWorld.TransformPosition(Gun->Stats.OpticObjective) - ToWorld.TransformPosition(Gun->Stats.OpticEyepiece)).Rotation();
		const FRotator Rel = (Lie - PC->GetControlRotation()).GetNormalized();
		static FRotator Base = FRotator::ZeroRotator;
		static uint64 BaseFrame = 0;
		if (GFrameCounter - BaseFrame > 2) { Base = Rel; }
		BaseFrame = GFrameCounter;
		Base = FMath::RInterpTo(Base, Rel, GetWorld()->GetDeltaSeconds(), 3.f);
		const FRotator Quick = (Rel - Base).GetNormalized();
		const FVector2D Off(Quick.Yaw, -Quick.Pitch);
		const float Shade = FMath::Clamp(float(Off.Size()) * 0.45f, 0.f, 1.f);
		if (Shade > 0.02f)
		{
			const FVector2D Dir = Off.GetSafeNormal();
			constexpr int32 Seg = 96;
			auto In = [&](const FVector2D& D) { return R * (1.f - 0.55f * Shade * FMath::Square(FMath::Max(0.f, float(FVector2D::DotProduct(D, -Dir)) * 0.5f + 0.5f))); };
			for (int32 i = 0; i < Seg; ++i)
			{
				const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
				const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
				G.Quad(Ct + D0 * In(D0), Ct + D0 * R, Ct + D1 * R, Ct + D1 * In(D1), None, Black(0.9f * Shade), Black(0.9f * Shade), None);
			}
		}
	}
	// The reticle: fine lines and marks a thousandth apart (a metre at a kilometre), true at this magnification, so a hold of two
	// marks is a hold of two marks.
	if (Open > 0.01f)
	{
		const float PerMil = 0.001f * (0.5f * W) / FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 1.f, 150.f) * 0.5f));
		const FLinearColor Ink(0.006f, 0.006f, 0.008f, 0.94f * Open);
		const float Fine = FMath::Max(1.3f * Px, 0.0032f * R), F = 0.8f * Px;
		const float Step = PerMil >= 14.f * Px ? 1.f : PerMil >= 6.f * Px ? 2.f : 5.f;   // (mils between marks: what there is room for)
		const float Post = R * 0.72f;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector2D D(Side == 0 ? 1.f : Side == 1 ? -1.f : 0.f, Side == 2 ? 1.f : Side == 3 ? -1.f : 0.f), N(-D.Y, D.X);
			const float Gap = FMath::Max(3.5f * Px, 0.012f * R);
			ZSSight::SoftLine(G, Ct + D * Gap, Ct + D * Post, Fine, Ink, F);
			ZSSight::SoftLine(G, Ct + D * Post, Ct + D * R * 0.99f, FMath::Max(4.f * Px, 0.014f * R), Ink, F);
			if (Side == 3) { continue; }   // (nobody holds under)
			for (int32 k = 1; k < 40; ++k)
			{
				const float At = k * Step * PerMil;
				if (At > Post - 6.f * Px) { break; }
				const float Half = (k % 5 == 0 ? 0.026f : 0.013f) * R;
				ZSSight::SoftLine(G, Ct + D * At - N * Half, Ct + D * At + N * Half, Fine, Ink, F);
			}
		}
		// The lit middle.
		ZSSight::SoftDisc(G, Ct, FMath::Max(1.7f * Px, 0.0042f * R), FLinearColor(1.f, 0.16f, 0.09f, 0.95f * Open), 0.8f * Px, 20);
	}
	G.Flush(Canvas);
	// What the scope is turned to, and how to turn it, beside the glass.
	if (Open > 0.9f)
	{
		UFont* Font = ZSFonts::Condensed();
		const float X = Ct.X + R * 1.2f, Y = Ct.Y - 12.f * Scale;
		DrawText(FString::Printf(TEXT("%.0fx"), WC->GetScopePower()), FLinearColor(0.92f, 0.9f, 0.84f, 0.9f), X, Y, Font, 1.5f * Scale);
		if (WC->CanTurnScope()) { DrawText(WC->IsUsingGamepad() ? TEXT("SWITCH WEAPON BUTTON: TURN THE SCOPE") : TEXT("MOUSE WHEEL: TURN THE SCOPE"), FLinearColor(0.8f, 0.78f, 0.72f, 0.6f), X, Y + 30.f * Scale, Font, 0.85f * Scale); }
	}
	SightHoloRect = FBox2D(Ct - FVector2D(R * 1.06f), Ct + FVector2D(R * 1.06f));
	SightHoloFrame = GFrameCounter;
	CrossBottom = (Ct.Y + R - H * 0.5f) + 10.f * Scale;
	GOpticGlassBottom = FMath::Min(Ct.Y + R * 1.02f, H - 40.f * Scale);
	GOpticGlassFrame = GFrameCounter;
	GOpticGlassCentre = Ct;
	return true;
}

static TAutoConsoleVariable<float> CVarHudIronPin(TEXT("zs.Hud.IronPin"), 0.55f,
	TEXT("Round 6: down real iron sights, how strong the pin-prick at the point of aim is (0 = none: the front post alone; 1 = as on the old sights)."));

void AZSHUD::DrawCrosshair(UZSWeaponComponent* Weapons, float Scale)
{
	const float ADS = Weapons->GetADSAlpha();
	const AZSWeaponBase* Cur = Weapons->GetCurrentWeapon();
	if (Weapons->IsWeaponLowered() || (Cur && Cur->bScopeOverlay && Cur->IsScopedView()))
	{
		return;
	}
	if (Cur && Cur->Stats.OpticPower > 0.f && !Cur->Stats.bSightScope && Weapons->GetSightAlpha() > 0.35f)
	{
		// (Round 5: looking into a mounted 3D scope - the magnified picture in its glass.)
		if (ZSScopeIsView() ? DrawScopeView(Cur, Weapons->GetSightAlpha(), Scale) : DrawOpticPIP(Cur, Weapons->GetSightAlpha(), Scale))
		{
			return;
		}
	}
	if (Cur && (Cur->Stats.bSightOver || Cur->Stats.bSightWindow) && Weapons->GetSightAlpha() > 0.05f)
	{
		// (Looking over the top of the sight: the gun stays in the picture and only the reticle is drawn. Looking through
		// it - bSightWindow: the sight's housing round a clear window, the reticle in it, the gun ahead of it in view.)
		DrawSightReticle(Cur, Weapons->GetSightAlpha(), Scale);
		return;
	}
	if (Cur && Cur->Stats.bSightScope && Weapons->GetSightAlpha() > 0.05f && CVarHudSightScope.GetValueOnGameThread() != 0)
	{
		// (A real scope only on a gun whose glass truly magnifies, the captured G41; the rest have holographic sights.)
		if (CVarHudSightHolo.GetValueOnGameThread() != 0 && Cur->Stats.ADSFOVMultiplier >= 0.65f && Cur->Stats.OpticPower <= 0.f)
		{
			DrawSightHolo(Cur, Weapons->GetSightAlpha(), Scale);
		}
		else
		{
			DrawSightScope(Cur, Weapons->GetSightAlpha(), Scale);
		}
		return;
	}
	// (Round 6: on real iron sights the hip crosshair goes as soon as the eye starts down onto them - it crossed the
	// rising sights for most of the aim-in - and the pin-prick is fainter still, zs.Hud.IronPin: the post is the reticle.)
	const bool bIrons = Cur && Cur->Stats.bIronSights;
	const float PinFrom = bIrons ? 0.12f : 0.6f;
	if (Weapons->GetSightAlpha() > PinFrom)
	{
		// Down the iron sights the sights are the reticle: only a pin-prick where the round goes, faint, for a gun whose
		// sights sit a hair off.
		const FVector2D At = GetAimScreenPoint();
		// (28 December: real iron sights carry a dot of radium paint on the post, which moves with the gun: black on black,
		// the post was lost in Berlin's night.)
		const AZSPlayerCharacter* Eye = Cast<AZSPlayerCharacter>(GetOwningPawn());
		if (const float Radium = CVarHudRadium.GetValueOnGameThread(); bIrons && Radium > 0.f && Eye && Eye->IsFirstPerson())
		{
			const float In = FMath::Clamp((Weapons->GetSightAlpha() - 0.6f) / 0.4f, 0.f, 1.f);
			const FVector Tip = Canvas->Project(Eye->ViewModelDrawnLocation(Cur->GetWeaponSpaceToWorld().TransformPosition(Cur->Stats.IronFront - FVector(0.f, 0.f, 0.1f))));
			const bool bDark = GetWorld()->GetAuthGameMode<AZSGameMode_War>() && AZSRaidTerrain::GetWarWeather() == 3;
			if (Tip.Z > 0.f && In > 0.f)
			{
				const float Px = FMath::Max(1.f, Canvas->ClipY / 1080.f), A = Radium * In * (bDark ? 1.f : 0.7f);
				const FVector2D P(Tip.X, Tip.Y);
				ZSSight::FTris G;
				if (bDark) { ZSSight::SoftDisc(G, P, 1.f * Px, FLinearColor(0.1f, 0.9f, 0.3f, 0.3f * A), 4.5f * Px, 20); }
				ZSSight::SoftDisc(G, P, 1.5f * Px, FLinearColor(0.3f, 1.f, 0.5f, A), 0.8f * Px, 16);
				G.Flush(Canvas);
			}
			CrossBottom = (At.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
			return;
		}
		const float Dot = FMath::Max(2.f, 2.5f * Scale);
		FCanvasTileItem Pin(At - FVector2D(Dot * 0.5f), FVector2D(Dot), FLinearColor(1.f, 1.f, 1.f, 0.45f * (bIrons ? FMath::Clamp(CVarHudIronPin.GetValueOnGameThread(), 0.f, 1.f) : 1.f) * FMath::Max(0.f, Weapons->GetSightAlpha() - 0.6f) / 0.4f));
		Pin.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Pin);
		CrossBottom = (At.Y - Canvas->ClipY * 0.5f) + 10.f * Scale;
		return;
	}

	const APlayerController* PC = GetOwningPlayerController();
	const float FOV = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 80.f;
	const float HalfW = Canvas->ClipX * 0.5f;
	const float HalfH = Canvas->ClipY * 0.5f;
	// The SEAL mission's body cam moves the frame, not the aim: the crosshair stays on where the shots will go.
	const FVector2D AimAt = GetAimScreenPoint();
	const float CX = AimAt.X, CY = AimAt.Y;

	// Spread angle -> pixels on screen.
	const float SpreadPx = FMath::Tan(FMath::DegreesToRadians(Weapons->GetCurrentSpread())) / FMath::Tan(FMath::DegreesToRadians(FOV * 0.5f)) * HalfW;
	const float Gap = FMath::Max(SpreadPx, 3.f * Scale);
	const float Len = FMath::Lerp(9.f, 6.f, ADS) * Scale;
	const float Thick = 2.f * Scale;
	CrossBottom = (CY - HalfH) + Gap + Len;
	FLinearColor Color = HudWhite;
	// Third person: if the gun's own line to the target is blocked (a wall at the shoulder, the lip of cover), go red.
	// (In the mission only with the gun up - aimed or firing: at the low ready the muzzle points at the ground a few
	// metres on, and the red X sat on a wall corner or on Mule's hull, far off the crosshair, for no shot at all.)
	const AZSPlayerCharacter* XChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const bool bGunUp = !XChar || !XChar->IsRaid() || ((Weapons->IsADSHeld() || Weapons->IsTriggerHeld()) && Weapons->GetReloadProgress() <= 0.f);
	if (const AZSPlayerCharacter* Char = XChar; Char && Cur && !Char->IsFirstPerson() && bGunUp)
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

	if (UTexture2D* const XH = (IsB47Hud() ? B47(TEXT("T_B47_XH_Cross_Dot")) : nullptr))
	{
		// Bionic 47: the pack's cross-and-dot, cut into its four ticks and its dot so the ticks still open with the spread.
		// (In the 256 art a tick runs 27 px out from 11 px off the centre, 7 px thick; the dot is about 10 px.)
		const float S = Len / 27.f, T0 = 1.f / 256.f;
		auto Piece = [&](float X, float Y, float U, float V, float UL, float VL, const FLinearColor& C)
		{
			DrawTexture(XH, X + 1.5f, Y + 1.5f, UL * S, VL * S, U * T0, V * T0, UL * T0, VL * T0, FLinearColor(0.f, 0.f, 0.f, 0.55f * C.A), BLEND_Translucent);
			DrawTexture(XH, X, Y, UL * S, VL * S, U * T0, V * T0, UL * T0, VL * T0, C, BLEND_Translucent);
		};
		Piece(CX - Gap - 28.f * S, CY - 4.f * S, 90.f, 124.f, 28.f, 8.f, Color);     // left
		Piece(CX + Gap, CY - 4.f * S, 138.f, 124.f, 28.f, 8.f, Color);               // right
		Piece(CX - 4.f * S, CY - Gap - 28.f * S, 124.f, 90.f, 8.f, 28.f, Color);     // top
		Piece(CX - 4.f * S, CY + Gap, 124.f, 138.f, 8.f, 28.f, Color);               // bottom
		const float DS = S * 0.6f;   // (the dot a little smaller than the art's: it sat heavy at the centre)
		DrawTexture(XH, CX - 6.f * DS, CY - 6.f * DS, 12.f * DS, 12.f * DS, 122.f * T0, 122.f * T0, 12.f * T0, 12.f * T0, Color, BLEND_Translucent);
		return;
	}
	auto Line = [this, Thick](float X1, float Y1, float X2, float Y2, const FLinearColor& C)
	{
		DrawLine(X1 + 1.f, Y1 + 1.f, X2 + 1.f, Y2 + 1.f, HudShadow * FLinearColor(1, 1, 1, C.A), Thick + 1.f);
		DrawLine(X1, Y1, X2, Y2, C, Thick);
	};
	Line(CX - Gap - Len, CY, CX - Gap, CY, Color);
	Line(CX + Gap, CY, CX + Gap + Len, CY, Color);
	Line(CX, CY - Gap - Len, CX, CY - Gap, Color);
	Line(CX, CY + Gap, CX, CY + Gap + Len, Color);
	DrawRect(Color, CX - Thick * 0.5f, CY - Thick * 0.5f, Thick, Thick);
}

void AZSHUD::DrawHitMarkers(UZSWeaponComponent* Weapons, float Scale)
{
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	bool bKill = false, bHead = false, bExposed = false;
	float Newest = -100.f, NewestKill = -100.f;
	for (const FZSHitInfo& H : Weapons->GetRecentHits())
	{
		if (Now - H.Time <= 0.4f)
		{
			bHead |= H.bHeadshot && Now - H.Time <= 0.2f;
			bExposed |= H.bExposed && Now - H.Time <= 0.3f;
			Newest = FMath::Max(Newest, H.Time);
			if (H.bKill) { bKill = true; NewestKill = FMath::Max(NewestKill, H.Time); }
		}
	}
	const float Age = bKill ? Now - NewestKill : Now - Newest;
	if (const AZSPlayerCharacter* Shooter = Cast<AZSPlayerCharacter>(Weapons->GetOwner()); Shooter && Shooter->IsRaid())
	{
		// The SEAL mission: four short ticks, small and brief; a kill is the same mark, tinted red, a moment longer.
		const float Dur = bKill ? 0.2f : 0.14f;
		if (Age < 0.f || Age > Dur)
		{
			return;
		}
		const float A = 0.8f * (1.f - FMath::Square(Age / Dur));
		const FVector2D At = GetAimScreenPoint();
		const float U = Canvas->ClipY;
		const float In = 0.007f * U, Out = 0.019f * U;
		const FLinearColor Tick = bKill ? FLinearColor(1.f, 0.42f, 0.36f, A) : (bHead ? FLinearColor(HeadGold.R, HeadGold.G, HeadGold.B, A) : FLinearColor(1.f, 1.f, 1.f, A));
		if (UTexture2D* const HM = (IsB47Hud() ? B47(bKill ? TEXT("T_B47_XH_KillMarker") : TEXT("T_B47_XH_HitMarker")) : nullptr))
		{
			// Bionic 47: the pack's hit marker (ticks reach 37 px from the centre of the 256 art) and kill marker (43).
			const float Pop = 1.f + 0.25f * FMath::Square(FMath::Clamp(1.f - Age / 0.06f, 0.f, 1.f));
			const float Sz = 256.f * (bKill ? Out * 1.15f / 43.f : Out / 37.f) * Pop;
			DrawTexture(HM, At.X - Sz * 0.5f + 1.5f, At.Y - Sz * 0.5f + 1.5f, Sz, Sz, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.f, 0.f, 0.f, 0.5f * A), BLEND_Translucent);
			DrawTexture(HM, At.X - Sz * 0.5f, At.Y - Sz * 0.5f, Sz, Sz, 0.f, 0.f, 1.f, 1.f, Tick, BLEND_Translucent);
			return;
		}
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				const float SX = (i & 1) ? 1.f : -1.f, SY = (i & 2) ? 1.f : -1.f;
				DrawThickLine(At.X + SX * In, At.Y + SY * In, At.X + SX * Out, At.Y + SY * Out,
					Pass == 0 ? 3.6f * Scale : 1.8f * Scale, Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.5f * A) : Tick);
			}
		}
		return;
	}
	const float Duration = bKill ? 0.4f : 0.2f;
	if (Age < 0.f || Age > Duration)
	{
		return;
	}

	// Four thick outlined bars; a kill is bigger, red, and throws four sparks outward; a headshot is gold.
	const float T = Age / Duration;
	const float Alpha = 1.f - T * T;
	const float Pop = 1.f + (bKill ? 0.7f : 0.45f) * FMath::Square(FMath::Clamp(1.f - Age / 0.08f, 0.f, 1.f));
	const FVector2D AimAt = GetAimScreenPoint();
	const float CX = AimAt.X, CY = AimAt.Y;
	const float Inner = (bKill ? 9.f : 7.f) * Scale * Pop, Outer = (bKill ? 24.f : 17.f) * Scale * Pop;
	// (A round into a body that is off balance: orange, and it says so.)
	const FLinearColor ExposedOrange(1.f, 0.46f, 0.08f, 1.f);
	FLinearColor Color = bKill ? FLinearColor(1.f, 0.12f, 0.08f, 1.f) : (bExposed ? ExposedOrange : (bHead ? HeadGold : FLinearColor(1.f, 1.f, 1.f, 1.f)));
	Color.A = Alpha;
	if (bExposed)
	{
		DrawPunchText(TEXT("EXPOSED"), CX, CY + 40.f * Scale, ZSFonts::Condensed(), 1.05f * Scale, ExposedOrange * FLinearColor(1.f, 1.f, 1.f, Alpha));
	}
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
	if (!UZSGameUserSettings::Get()->bShowDamageNumbers || AZSRaidTerrain::IsSealTheatre())      // (nobody sees a number out there)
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
	// Quiet, right of the crosshair: the multiplier, the count, a draining bar. Bone, then the accent as it climbs.
	const FLinearColor Bone(FColor(232, 226, 214)), Grey(FColor(154, 160, 166)), Orange(FColor(255, 106, 19)), Red(FColor(216, 50, 42));
	const float Bump = FMath::Max(0.f, 1.f - (Now - ComboBumpTime) / 0.15f);
	const float Mul = GS->GetComboMultiplier();
	const FLinearColor Accent = Mul >= 3.f ? Red : Orange;
	const FLinearColor NumCol = Mul >= 2.f ? Accent : Bone;
	const float A = FMath::Clamp(Left / 0.6f, 0.f, 1.f);
	const float X = Canvas->ClipX * 0.5f + 170.f * Scale;
	const float Y = Canvas->ClipY * 0.5f + 26.f * Scale;
	UFont* Cond = ZSFonts::Condensed();
	const FString Num = FString::Printf(TEXT("x%.1f"), Mul);
	const float NS = (1.7f + 0.25f * Bump) * Scale;
	DrawText(Num, FLinearColor(0.f, 0.f, 0.f, 0.6f * A), X + 2.f * Scale, Y + 2.f * Scale, Cond, NS);
	DrawText(Num, FLinearColor(NumCol.R, NumCol.G, NumCol.B, A), X, Y, Cond, NS);
	float TW = 0.f, TH = 0.f;
	GetTextSize(Num, TW, TH, Cond, NS);
	DrawText(FString::Printf(TEXT("C O M B O   %d"), GS->Combo), FLinearColor(Grey.R, Grey.G, Grey.B, 0.95f * A), X + 1.f * Scale, Y + TH - 2.f * Scale, Cond, 0.62f * Scale);
	const float BW = 96.f * Scale, BH = 3.f * Scale, BY = Y + TH + 18.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), X, BY, BW, BH);
	DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.95f * A), X, BY, BW * FMath::Clamp(Left / FMath::Max(0.01f, GS->ComboWindow), 0.f, 1.f), BH);
}

void AZSHUD::DrawAnnouncement(const AZSGameState_Survival* GS, float Scale)
{
	const FZSAnnouncement& A = GS->Announcement;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Age = Now - A.Time;
	const bool bKill = A.Style == 1;
	const bool bHeadshotOnly = bKill && A.Tier <= 1;
	// Event and loot banners stay up 3 s (kill call-outs can't replace them meanwhile: AZSGameMode_Survival::Announce).
	const float Life = bHeadshotOnly ? 1.1f : (!bKill ? 3.f : (A.Tier >= 3 ? 2.4f : 1.9f));
	if (A.Text.IsEmpty() || Age < 0.f || Age > Life)
	{
		return;
	}
	// Grown-up call-outs: no rainbow, no shake. Dark ink, bone text, one accent: orange, red for the big ones,
	// gold / purple for loot.
	const FLinearColor Bone(FColor(232, 226, 214)), Grey(FColor(154, 160, 166)), Ink(FColor(10, 11, 12));
	const FLinearColor Orange(FColor(255, 106, 19)), Red(FColor(216, 50, 42)), Gold(FColor(242, 193, 78)), Purple(FColor(161, 106, 216));
	auto Ease = [](float T) { T = FMath::Clamp(T, 0.f, 1.f); return 1.f - (1.f - T) * (1.f - T) * (1.f - T); };
	auto WithA = [](FLinearColor C, float Al) { C.A *= Al; return C; };
	const float Out = FMath::Clamp((Life - Age) / 0.35f, 0.f, 1.f);
	const float Drift = (1.f - Out) * 14.f * Scale;
	UFont* Cond = ZSFonts::Condensed();
	const FString Text = A.Text.ToString().ToUpper();
	const FString Sub = A.SubText.ToString().ToUpper();
	const float CX = Canvas->ClipX * 0.5f;

	if (bKill)
	{
		// Slash: the call-out on a skewed bar that wipes in from the left, flashes bone and settles to the accent;
		// the reward beside it; a faint skewed rule under both.
		const FLinearColor Accent = A.Tier >= 5 ? Red : Orange;
		const float TS = (bHeadshotOnly ? 1.35f : 2.05f + 0.1f * FMath::Min(A.Tier, 6)) * Scale;
		float TW = 0.f, TH = 0.f;
		GetTextSize(Text, TW, TH, Cond, TS);
		const float SS = (bHeadshotOnly ? 1.05f : 1.6f) * Scale;
		float SW = 0.f, SH = 0.f;
		if (!Sub.IsEmpty()) { GetTextSize(Sub, SW, SH, Cond, SS); }
		const float PadX = 24.f * Scale, BH = TH * 0.86f + 10.f * Scale;
		const float Skew = BH * 0.32f;
		const float BW = TW + PadX * 2.f;
		const float Gap = Sub.IsEmpty() ? 0.f : 18.f * Scale;
		const float Total = BW + Skew + Gap + SW;
		const float X0 = CX - Total * 0.5f - Drift;
		const float Y0 = Canvas->ClipY * (bHeadshotOnly ? 0.3f : 0.255f) - BH * 0.5f;
		const float Wipe = Ease(Age / 0.12f);
		const float Flash = FMath::Clamp(1.f - (Age - 0.1f) / 0.16f, 0.f, 1.f);
		const FLinearColor BarCol = WithA(FMath::Lerp(Accent, Bone, Age < 0.1f ? 1.f : Flash), Out);
		const float W = BW * Wipe;
		// Parallelogram: top edge shifted right by Skew.
		const FVector2D TL(X0 + Skew, Y0), TR(X0 + Skew + W, Y0), BR(X0 + W, Y0 + BH), BL(X0, Y0 + BH);
		DrawTri(FVector2D(TL.X + 4.f * Scale, TL.Y + 4.f * Scale), FVector2D(TR.X + 4.f * Scale, TR.Y + 4.f * Scale), FVector2D(BR.X + 4.f * Scale, BR.Y + 4.f * Scale), FLinearColor(0.f, 0.f, 0.f, 0.35f * Out));
		DrawTri(FVector2D(TL.X + 4.f * Scale, TL.Y + 4.f * Scale), FVector2D(BR.X + 4.f * Scale, BR.Y + 4.f * Scale), FVector2D(BL.X + 4.f * Scale, BL.Y + 4.f * Scale), FLinearColor(0.f, 0.f, 0.f, 0.35f * Out));
		DrawTri(TL, TR, BR, BarCol);
		DrawTri(TL, BR, BL, BarCol);
		const float TextIn = Ease((Age - 0.05f) / 0.14f) * Out;
		DrawText(Text, WithA(Ink, TextIn), X0 + Skew * 0.5f + PadX - (1.f - TextIn) * 12.f * Scale, Y0 + (BH - TH) * 0.5f + 1.f * Scale, Cond, TS);
		if (!Sub.IsEmpty())
		{
			const float SubIn = Ease((Age - 0.12f) / 0.16f) * Out;
			const float SX = X0 + BW + Skew + Gap;
			DrawText(Sub, FLinearColor(0.f, 0.f, 0.f, 0.6f * SubIn), SX + 2.f * Scale, Y0 + (BH - SH) * 0.5f + 2.f * Scale, Cond, SS);
			DrawText(Sub, WithA(Accent, SubIn), SX, Y0 + (BH - SH) * 0.5f, Cond, SS);
		}
		// The rule: from under the bar's left foot, skewed with it.
		const float RY = Y0 + BH + 8.f * Scale, RW = Total * 0.8f * Wipe, RH = 2.f * Scale;
		DrawTri(FVector2D(X0 - 18.f * Scale + RH * 0.32f, RY), FVector2D(X0 - 18.f * Scale + RW + RH * 0.32f, RY), FVector2D(X0 - 18.f * Scale + RW, RY + RH), WithA(Accent, 0.5f * Out));
		DrawTri(FVector2D(X0 - 18.f * Scale + RH * 0.32f, RY), FVector2D(X0 - 18.f * Scale + RW, RY + RH), FVector2D(X0 - 18.f * Scale, RY + RH), WithA(Accent, 0.5f * Out));
		return;
	}

	// Banner: the line letter-spaced between two rules that open out from the middle; the detail under it in grey.
	const FLinearColor Accent = A.Style == 2 ? (A.Tier >= 6 ? Gold : Purple) : (A.Tier >= 4 ? Red : Orange);
	FString Spaced;
	for (const TCHAR C : Text)
	{
		if (C == TEXT(' ')) { Spaced += TEXT("   "); continue; }
		Spaced.AppendChar(C);
		Spaced.AppendChar(TEXT(' '));
	}
	Spaced.TrimEndInline();
	const float TS = (A.Tier >= 4 ? 1.75f : 1.45f) * Scale;
	float TW = 0.f, TH = 0.f;
	GetTextSize(Spaced, TW, TH, Cond, TS);
	const float Y = Canvas->ClipY * 0.2f - Drift * 0.5f;
	const float In = Ease(Age / 0.22f) * Out;
	const float RuleW = 90.f * Scale * Ease(Age / 0.3f);
	const float RuleY = Y + TH * 0.5f;
	// Plate behind, so it reads over a bright sky.
	DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.55f * In), CX - TW * 0.5f - 28.f * Scale, Y - 6.f * Scale, TW + 56.f * Scale, TH + 12.f * Scale);
	DrawRect(WithA(Accent, In), CX - TW * 0.5f - 28.f * Scale, Y - 6.f * Scale, 3.f * Scale, TH + 12.f * Scale);
	DrawRect(WithA(Grey, 0.8f * In), CX - TW * 0.5f - 40.f * Scale - RuleW, RuleY, RuleW, 1.f * Scale);
	DrawRect(WithA(Grey, 0.8f * In), CX + TW * 0.5f + 40.f * Scale, RuleY, RuleW, 1.f * Scale);
	DrawRect(WithA(Accent, In), CX - TW * 0.5f - 40.f * Scale - 6.f * Scale, RuleY - 2.f * Scale, 5.f * Scale, 5.f * Scale);
	DrawRect(WithA(Accent, In), CX + TW * 0.5f + 40.f * Scale + 1.f * Scale, RuleY - 2.f * Scale, 5.f * Scale, 5.f * Scale);
	DrawText(Spaced, FLinearColor(0.f, 0.f, 0.f, 0.6f * In), CX - TW * 0.5f + 2.f * Scale, Y + 2.f * Scale, Cond, TS);
	DrawText(Spaced, WithA(A.Style == 2 ? Accent : Bone, In), CX - TW * 0.5f, Y, Cond, TS);
	if (!Sub.IsEmpty())
	{
		const float SS = 1.1f * Scale;
		float SW = 0.f, SH = 0.f;
		GetTextSize(Sub, SW, SH, Cond, SS);
		DrawText(Sub, FLinearColor(0.f, 0.f, 0.f, 0.6f * In), CX - SW * 0.5f + 1.f * Scale, Y + TH + 12.f * Scale + 1.f * Scale, Cond, SS);
		DrawText(Sub, WithA(Grey, In), CX - SW * 0.5f, Y + TH + 12.f * Scale, Cond, SS);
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
		const bool bSpecial = Z->IsSpecial() || Z->IsAlpha();   // the alpha is drawn like a special: bigger bar, its name
		const bool bPlated = Z->HasArmorLeft();
		const float SinceHit = Now - Z->GetLastHitTime();
		const float Dist = FVector::Dist(Eye, Z->GetActorLocation());
		const bool bRecent = SinceHit < 4.f;
		const USkeletalMeshComponent* Mesh = Z->GetMesh();
		// On screen (not just drawn into a shadow map) in the last moment.
		if ((!bRecent && !((bSpecial || bPlated) && Dist < 2200.f)) || Dist > 3200.f || !Mesh || Now - Mesh->GetLastRenderTimeOnScreen() > 0.2f)
		{
			continue;
		}
		FVector Top = Z->GetActorLocation() + FVector(0.f, 0.f, 110.f);
		if (Mesh->DoesSocketExist(HeadBone))
		{
			Top = Mesh->GetSocketLocation(HeadBone) + FVector(0.f, 0.f, 40.f);
		}
		const FVector S = Project(Top);
		if (S.Z <= 0.f || S.Y < 0.f || S.Y > Canvas->ClipY || S.X < 0.f || S.X > Canvas->ClipX)
		{
			continue;
		}
		if (!bRecent)
		{
			// Passive bars (specials, plated) only for zombies you can actually see: not ones behind a wall or parapet.
			FHitResult Block;
			FCollisionQueryParams BQ(SCENE_QUERY_STAT(ZSBarSight), false, GetOwningPawn());
			BQ.AddIgnoredActor(Z);
			if (GetWorld()->LineTraceSingleByChannel(Block, Eye, Top - FVector(0.f, 0.f, 40.f), ECC_Visibility, BQ))
			{
				continue;
			}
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
		if (Z->IsAlpha())
		{
			DrawPunchText(TEXT("ALPHA"), S.X, Y - H * 2.4f - 8.f * Scale, Small, 1.3f * DistScale * Scale, FLinearColor(1.f, 0.36f, 0.1f, Alpha));
		}
		else if (bSpecial)
		{
			FLinearColor NC(1.f, 0.78f, 0.25f, Alpha);
			DrawPunchText(AZSZombieBase::TypeName(Z->ZombieType).ToString().ToUpper(), S.X, Y - H * 2.4f - 8.f * Scale, Small, 1.15f * DistScale * Scale, NC);
		}
		else if (bPlated)
		{
			DrawPunchText(TEXT("ARMORED"), S.X, Y - H * 2.4f - 8.f * Scale, Small, 0.95f * DistScale * Scale, FLinearColor(0.78f, 0.88f, 1.f, Alpha));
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
	const AZSPlayerCharacter* SealChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	if (SealChar && SealChar->IsRaid() && !IsWarHud() && AZSRaidTerrain::IsSealTheatre()) { if (const AZSGameState_Raid* KneelGS = GetWorld()->GetGameState<AZSGameState_Raid>(); !KneelGS || !KneelGS->Defuse.bOn) { DrawSealAmmo(Weapons, Scale); } }      // (on his knees at the case he has cutters in his hand)
	else
	{

	// Weapon card, bottom right: a grungy plate with the name, a big magazine count, reserve, and a row of rounds.
	const float CardW = 380.f * Scale, CardH = 112.f * Scale;
	const float CardX = Canvas->ClipX - 40.f * Scale - CardW, CardY = Canvas->ClipY - 36.f * Scale - CardH;
	// (1947: the glass card, in the colour of the side whose gun it is - a picked-up gun of theirs shows theirs.)
	const bool bWarCard = IsWarHud();
	FLinearColor GunAccent = FLinearColor(0.18f, 0.48f, 1.f);
	if (bWarCard)
	{
		const AZSGameState_Raid* CardGS = GetWorld()->GetGameState<AZSGameState_Raid>();
		const EZSWarSide GunSide = ZSWar::GunSide(W->ItemId);
		GunAccent = ZSWar::SideColor(GunSide != EZSWarSide::None ? GunSide : EZSWarSide(CardGS->WarSide));
		DrawHolo(CardX, CardY, CardW, CardH, GunAccent, 1.f, Scale);
	}
	else
	{
		DrawPlate(CardX, CardY, CardW, CardH, PlateTint);
	}
	const float Right = CardX + CardW - 22.f * Scale;
	const float Bottom = CardY + CardH - 16.f * Scale;
	// Loot rarity: a coloured edge and name (Common stays plain). The mission has no loot, levels or rarities.
	const AZSPlayerCharacter* CardChar = Cast<AZSPlayerCharacter>(GetOwningPawn());
	const bool bMissionCard = CardChar && CardChar->IsRaid();
	const bool bRare = !bMissionCard && W->Rarity != EZSRarity::Common;
	const FLinearColor RareCol = bRare ? ZSLoot::RarityColor(W->Rarity) : LabelColor;
	if (bRare)
	{
		DrawRect(FLinearColor(RareCol.R, RareCol.G, RareCol.B, 0.95f), CardX, CardY + 6.f * Scale, 4.f * Scale, CardH - 12.f * Scale);
	}

	const int32 Mag = W->GetAmmoInMag();
	const int32 MagSize = FMath::Max(1, W->Stats.MagSize);
	// (Amber at three tenths of a magazine, red at one tenth: the study's thresholds.)
	const FLinearColor MagColor = bMissionCard
		? (Mag <= FMath::Max(MagSize / 10, 1) ? KillRed : (Mag * 10 <= MagSize * 3 ? HeadGold : FLinearColor(0.95f, 0.93f, 0.88f, 1.f)))
		: (Mag == 0 ? KillRed : (Mag <= MagSize / 4 ? HeadGold : FLinearColor(0.95f, 0.93f, 0.88f, 1.f)));
	// Bionic 47: the count on a green CRT, amber and red as it runs down.
	const bool bCrt = bWarCard && IsB47Hud();
	const FLinearColor CrtGreen(0.43f, 1.f, 0.47f, 1.f);
	const FLinearColor ShownMagColor = bCrt ? (MagColor == KillRed ? KillRed : (MagColor == HeadGold ? FLinearColor(1.f, 0.69f, 0.24f, 1.f) : CrtGreen)) : MagColor;
	const FString MagText = FString::Printf(TEXT("%d"), Mag);
	const FString ReserveText = W->HasInfiniteReserve() ? FString(TEXT("∞")) : FString::Printf(TEXT("%d"), W->GetReserveAmmo());

	float MagW, MagH, ResW, ResH;
	GetTextSize(MagText, MagW, MagH, Big, 3.6f * Scale);
	GetTextSize(ReserveText, ResW, ResH, Small, 1.8f * Scale);
	const float ResX = Right - ResW;
	const float MagX = ResX - MagW - 18.f * Scale;
	const float MagY = Bottom - MagH + 10.f * Scale;
	if (bCrt)
	{
		// The screen behind the numbers: dark glass in the pack's CRT bezel, faint scan lines.
		const float SX0 = MagX - 16.f * Scale, SY0 = Bottom - MagH * 0.98f, SW0 = Right + 12.f * Scale - SX0, SH0 = MagH * 0.98f + 8.f * Scale;
		DrawRect(FLinearColor(0.004f, 0.02f, 0.006f, 0.9f), SX0, SY0, SW0, SH0);
		for (float SL = SY0 + 3.f * Scale; SL < SY0 + SH0; SL += 3.f * Scale)
		{
			DrawRect(FLinearColor(0.3f, 1.f, 0.35f, 0.035f), SX0, SL, SW0, 1.f);
		}
		DrawNine(B47(TEXT("T_B47_Frame_CRT")), SX0 - 7.f * Scale, SY0 - 7.f * Scale, SW0 + 14.f * Scale, SH0 + 14.f * Scale, 150.f, 150.f, 150.f, 150.f, 0.07f * Scale, FLinearColor::White);
	}
	DrawText(MagText, bCrt ? FLinearColor(0.f, 0.f, 0.f, 0.f) : HudShadow, MagX + 3.f, MagY + 3.f, Big, 3.6f * Scale);
	DrawText(MagText, ShownMagColor, MagX, MagY, Big, 3.6f * Scale);
	DrawRect(FLinearColor(0.7f, 0.65f, 0.55f, 0.5f), ResX - 10.f * Scale, Bottom - MagH * 0.75f, 2.f * Scale, MagH * 0.6f);   // divider
	DrawText(ReserveText, HudShadow, ResX + 2.f, Bottom - ResH - 4.f * Scale + 2.f, Small, 1.8f * Scale);
	DrawText(ReserveText, bCrt ? FLinearColor(CrtGreen.R, CrtGreen.G, CrtGreen.B, 0.75f) : LabelColor, ResX, Bottom - ResH - 4.f * Scale, Small, 1.8f * Scale);

	FString Name = W->Stats.DisplayName.ToString().ToUpper();
	if (const UZSProfileSubsystem* Pr = UZSProfileSubsystem::Get(this); Pr && !W->ItemId.IsNone() && !bMissionCard)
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
	const bool bTintName = bRare && W->Rarity != EZSRarity::Exotic;   // Exotic's orange would read as the low-ammo warning
	DrawText(Name, bTintName ? FLinearColor(RareCol.R, RareCol.G, RareCol.B, 1.f) : LabelColor, CardX + 22.f * Scale, CardY + 14.f * Scale, Small, 1.25f * Scale);
	const FString Mode = FireModeText(W->GetFireMode()).ToString();
	float ModeW, ModeH;
	GetTextSize(Mode, ModeW, ModeH, Small, 0.95f * Scale);
	DrawRect(FLinearColor(0.75f, 0.1f, 0.06f, 0.85f), Right - ModeW - 12.f * Scale, CardY + 14.f * Scale, ModeW + 12.f * Scale, ModeH + 2.f * Scale);
	DrawText(Mode, FLinearColor(1.f, 0.92f, 0.85f, 1.f), Right - ModeW - 6.f * Scale, CardY + 15.f * Scale, Small, 0.95f * Scale);
	// Pipe charges: little pips left of the fire mode.
	if (const AZSPlayerCharacter* GChar = Cast<AZSPlayerCharacter>(GetOwningPawn()))
	{
		const float GX = Right - ModeW - 22.f * Scale;
		const int32 Pips = bMissionCard ? 2 : AZSPlayerCharacter::MaxGrenades;   // the mission issues two
		for (int32 g = 0; g < Pips; ++g)
		{
			const bool bHave = g < GChar->Grenades;
			const float X = GX - (g + 1) * 11.f * Scale;
			DrawRect(bHave ? FLinearColor(0.95f, 0.65f, 0.2f, 0.95f) : FLinearColor(0.f, 0.f, 0.f, 0.45f), X, CardY + 16.f * Scale, 7.f * Scale, ModeH - 2.f * Scale);
		}
		// The load in the gun (the ammo attachment), left of the pips.
		const TCHAR* Load = W->Stats.bIncendiary ? TEXT("INC") : (W->Stats.ArmorDamageScale > 1.01f ? TEXT("AP") : (W->Stats.ArmorDamageScale < 0.99f ? TEXT("HP") : nullptr));
		if (Load)
		{
			const FLinearColor LoadCol = W->Stats.bIncendiary ? FLinearColor(1.f, 0.55f, 0.15f, 1.f)
				: (W->Stats.ArmorDamageScale > 1.01f ? FLinearColor(0.55f, 0.75f, 1.f, 1.f) : FLinearColor(1.f, 0.35f, 0.3f, 1.f));
			float LW, LH;
			GetTextSize(Load, LW, LH, Small, 0.9f * Scale);
			const float LX = GX - Pips * 11.f * Scale - LW - 18.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), LX - 5.f * Scale, CardY + 14.f * Scale, LW + 10.f * Scale, ModeH + 2.f * Scale);
			DrawRect(LoadCol, LX - 5.f * Scale, CardY + 14.f * Scale + ModeH, LW + 10.f * Scale, 2.f * Scale);
			DrawText(Load, LoadCol, LX, CardY + 15.f * Scale, Small, 0.9f * Scale);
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
			// (1947: the rounds lit in the gun's colour, a pale core over a glow.)
			const FLinearColor Full = bCrt ? FLinearColor(1.f, 0.72f, 0.3f, 0.95f)   // (brass rounds)
				: bWarCard ? FLinearColor(FMath::Lerp(GunAccent.R, 1.f, 0.45f), FMath::Lerp(GunAccent.G, 1.f, 0.45f), FMath::Lerp(GunAccent.B, 1.f, 0.45f), 0.95f)
				: FLinearColor(0.85f, 0.7f, 0.35f, 0.95f);
			DrawRect(bFull ? Full : FLinearColor(0.2f, 0.18f, 0.15f, 0.7f), PX, PipY, PipW, PipH);
		}
	}

	}

	// Reload bar under the crosshair. (Not over the mission's own hold bars - CONFIRMING TARGET sat on top of it.)
	const int32 Mag = W->GetAmmoInMag();
	const float Progress = Weapons->GetReloadProgress();
	const AZSGameState_Raid* BarGS = GetWorld()->GetGameState<AZSGameState_Raid>();
	const bool bHoldBar = BarGS && (BarGS->ConfirmProgress > 0.f || BarGS->HelpProgress > 0.f);
	if (Progress > 0.f && !bHoldBar)
	{
		const bool bThin = AZSRaidTerrain::IsSealTheatre();
		const float BarW = (bThin ? 120.f : 160.f) * Scale, BarH = (bThin ? 3.f : 6.f) * Scale;
		const float X = Canvas->ClipX * 0.5f - BarW * 0.5f, Y = Canvas->ClipY * 0.5f + ReloadBarDrop(Scale);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, Y, BarW, BarH);
		DrawRect(HudWhite, X, Y, BarW * Progress, BarH);
		const FString Label = TEXT("RELOADING");
		float LW, LH;
		GetTextSize(Label, LW, LH, Small, 1.1f * Scale);
		DrawText(Label, HudWhite, Canvas->ClipX * 0.5f - LW * 0.5f, Y + BarH + 4.f * Scale, Small, 1.1f * Scale);
	}
	else if (Mag == 0 && W->GetReserveAmmo() == 0 && !W->HasInfiniteReserve())
	{
		const FString Label = TEXT("NO AMMO");
		float LW, LH;
		GetTextSize(Label, LW, LH, Small, 1.3f * Scale);
		DrawText(Label, KillRed, Canvas->ClipX * 0.5f - LW * 0.5f, Canvas->ClipY * 0.5f + 60.f * Scale, Small, 1.3f * Scale);
	}
}

static TAutoConsoleVariable<int32> CVarHudHealthB47(TEXT("zs.Hud.HealthB47"), 1,
	TEXT("1947 (round 6): 1 = the health bar in the Bionic 47 riveted track with the pack's heart gauge beside it (same fade, trail and colours); 0 = the round-5 slim bar."));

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

	// The SEAL mission keeps the screen clear: the card only shows while he is hurt, or for a few seconds after a hit.
	if (Char->IsRaid() && Frac >= 0.9f && Now - Char->GetLastDamageTime() > 5.f)
	{
		// (The damage trail keeps up while hidden, so the first hit after does not drain from a stale value.)
		HealthTrail = LastHealthSeen = Health->GetHealth();
		HealthTrailHold = 0.f;
		return;
	}

	// The SEAL mission: a slim bar and no number (a review of the frames: the card, 440 px with a number in it, was the
	// heaviest thing on the screen). Full health, it fades four seconds after the last hit.
	if (Char->IsRaid())
	{
		const float Real = Health->GetHealth();
		if (HealthTrail < 0.f) { HealthTrail = Real; LastHealthSeen = Real; }
		if (Real < LastHealthSeen) { HealthTrailHold = 0.5f; }
		LastHealthSeen = Real;
		const float Dt = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.1f);
		if (HealthTrailHold > 0.f) { HealthTrailHold -= Dt; }
		else { HealthTrail = FMath::FInterpConstantTo(HealthTrail, Real, Dt, Health->MaxHealth * 0.6f); }
		HealthTrail = FMath::Max(HealthTrail, Real);
		const float TrailFrac = FMath::Clamp(HealthTrail / FMath::Max(Health->MaxHealth, 1.f), 0.f, 1.f);
		const float A = Frac >= 0.9f ? FMath::Clamp(5.f - (Now - Char->GetLastDamageTime()), 0.f, 1.f) : 1.f;
		// (Amber from half, red under 30%: at 40% - "you're hit bad" - the bar was still white.)
		const FLinearColor HC = Frac > 0.5f ? HealthColor(1.f) : (Frac > 0.3f ? FLinearColor(FColor(255, 160, 60)) : FLinearColor(FColor(216, 50, 42)));
		// (Round 6, zs.Hud.HealthB47: in the 1947 HUD the bar sits in the Bionic 47 riveted track with the pack's heart
		// gauge beside it, as the ammunition's plate on the other side; the same fade, trail and colours.)
		UTexture2D* const TrackTex = CVarHudHealthB47.GetValueOnGameThread() != 0 && IsB47Hud() ? B47(TEXT("T_B47_Slider_Track")) : nullptr;
		if (TrackTex)
		{
			const float PH = 34.f * Scale, PK = PH / 165.f, PW = 330.f * Scale, IS = 46.f * Scale;
			const float IX = 40.f * Scale, PX = IX + IS + 6.f * Scale, PY = Canvas->ClipY - 50.f * Scale - PH;
			if (UTexture2D* Heart = B47(TEXT("T_B47_Stat_Health")))
			{
				DrawTexture(Heart, IX, PY + (PH - IS) * 0.5f, IS, IS, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
			}
			DrawNine(TrackTex, PX, PY, PW, PH, 160.f, 82.5f, 160.f, 82.5f, PK, FLinearColor(1.f, 1.f, 1.f, A));
			// The slot in the plate (62..1538 x 46..121 of 1600 x 165), a pixel in from its edges.
			const float SX = PX + 62.f * PK + 2.f * Scale, SW = PW - 124.f * PK - 4.f * Scale, SY = PY + 47.f * PK, SH = 73.f * PK;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * A), SX, SY, SW, SH);
			DrawRect(FLinearColor(0.93f, 0.88f, 0.78f, 0.7f * A), SX, SY, SW * TrailFrac, SH);
			DrawRect(FLinearColor(HC.R * 0.9f, HC.G * 0.9f, HC.B * 0.9f, A), SX, SY, SW * Frac, SH);
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.16f * A), SX, SY, SW * Frac, SH * 0.35f);   // (a sheen along its top)
			for (int32 i = 1; i < 4; ++i)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), SX + SW * i / 4.f, SY, 1.5f * Scale, SH);
			}
			if (Frac <= 0.24f)
			{
				const float Pulse = 0.65f + 0.35f * FMath::Sin(Now * 7.f);
				DrawText(TEXT("CRITICAL - GET TO COVER"), FLinearColor(0.f, 0.f, 0.f, 0.7f * Pulse), PX + 2.f, PY - 28.f * Scale + 2.f, ZSFonts::Condensed(), 1.05f * Scale);
				DrawText(TEXT("CRITICAL - GET TO COVER"), FLinearColor(0.95f, 0.2f, 0.12f, Pulse), PX, PY - 28.f * Scale, ZSFonts::Condensed(), 1.05f * Scale);
			}
			return;
		}
		const float BW = 280.f * Scale, BH = 7.f * Scale;
		const float BX = 48.f * Scale, BY = Canvas->ClipY - 58.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * A), BX - 2.f, BY - 2.f, BW + 4.f, BH + 4.f);
		DrawRect(FLinearColor(0.9f, 0.88f, 0.85f, 0.7f * A), BX, BY, BW * TrailFrac, BH);
		DrawRect(FLinearColor(HC.R * 0.85f, HC.G * 0.85f, HC.B * 0.85f, A), BX, BY, BW * Frac, BH);
		for (int32 i = 1; i < 4; ++i)
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * A), BX + BW * i / 4.f, BY, 1.f, BH);
		}
		if (Frac <= 0.24f)
		{
			const float Pulse = 0.65f + 0.35f * FMath::Sin(Now * 7.f);
			DrawText(TEXT("CRITICAL - GET TO COVER"), FLinearColor(0.95f, 0.2f, 0.12f, Pulse), BX, BY - 26.f * Scale, ZSFonts::Condensed(), 1.05f * Scale);
		}
		return;
	}

	// Survivor card, bottom left (Left 4 Dead style): name, big health number and bar in green / yellow / red,
	// a white trail showing damage just taken, armour plates underneath.
	const float CardW = 440.f * Scale, CardH = 118.f * Scale;
	const float CardX = 40.f * Scale, CardY = Canvas->ClipY - 36.f * Scale - CardH;
	DrawPlate(CardX, CardY, CardW, CardH, PlateTint);
	UFont* Small = ZSFonts::Condensed();
	UFont* BigFont = ZSFonts::Display();
	const FLinearColor HC = HealthColor(Frac);

	// Just what the card is: the level is beside the cash, bottom right.
	const FString Name = TEXT("HEALTH");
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
		const FString Warn = Char->IsRaid() ? TEXT("CRITICAL - GET TO COVER") : TEXT("BLEEDING OUT");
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

	if (Health->IsDead() && !GetWorld()->GetGameState<AZSGameState_Survival>() && !GetWorld()->GetGameState<AZSGameState_Raid>())   // (the raid has its own end screen)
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

static TAutoConsoleVariable<int32> CVarHudToastB47(TEXT("zs.Hud.ToastB47"), 1,
	TEXT("1947 (round 6): 1 = the banners (FITTED, SOLD, TIER 2, unlocks) on the Bionic 47 lamp plate, in the menus and in the field; 0 = the dark brush-stroke plate."));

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
	// "M4 reached level 5 - unlocked X, Y, Z" reads as a headline and a smaller line under it, so a long list of
	// unlocks stays a compact block instead of a line running out across the gun.
	FString Head = Text, Sub;
	if (Text.Split(TEXT(" - "), &Head, &Sub) && Sub.Len() > 0)
	{
		Sub[0] = FChar::ToUpper(Sub[0]);
	}
	else
	{
		Head = Text;
		Sub.Reset();
	}
	// (In the menus - the market's "SOLD 12 PIECES" and "FITTED IRON HEART" - twice the size and lower, under the soldier's
	// belt: at the play size it was a caption nobody saw. 20 Dec.)
	const AZSPlayerController* ToastPC = Cast<AZSPlayerController>(GetOwningPlayerController());
	const float Big = (ToastPC && ToastPC->IsMenuOpen()) ? 1.9f : 1.f;
	Scale *= Big;
	const float TS = 1.35f * Scale, SS = 1.05f * Scale;
	float HW, HH, SW = 0.f, SH = 0.f;
	GetTextSize(Head, HW, HH, Font, TS);
	if (!Sub.IsEmpty())
	{
		GetTextSize(Sub, SW, SH, Font, SS);
	}
	const float TW = FMath::Max(HW, SW);
	const float TH = HH + (Sub.IsEmpty() ? 0.f : SH + 2.f * Scale);
	const float X = Canvas->ClipX * 0.5f - TW * 0.5f + (1.f - In) * -40.f * Scale;
	const float Y = Canvas->ClipY * (Big > 1.f ? 0.8f : 0.66f);
	// (Round 6, zs.Hud.ToastB47: in the 1947 game the banner is the Bionic 47 lamp plate - its lamp lit at the left, the
	// words on its olive face - in the menus and in the field alike.)
	UTexture2D* const ToastTex = CVarHudToastB47.GetValueOnGameThread() != 0 && (IsB47Menu() || IsB47Hud()) ? B47(TEXT("T_B47_Info_Toast")) : nullptr;
	if (ToastTex)
	{
		// The plate is 1600 x 274: the lamp's box and the plate's brass end on the left (345 px, kept whole), pipes along the top, the olive face from 85 to 250.
		const float PH = (TH + 20.f * Scale) / 0.6f, PK = PH / 274.f;
		const float PW = 345.f * PK + 12.f * Scale + TW + 34.f * Scale + 110.f * PK;
		const float PX = Canvas->ClipX * 0.5f - PW * 0.5f + (1.f - In) * -40.f * Scale;
		const float PY = Y + TH * 0.5f - PH * (162.f / 274.f);
		DrawNine(ToastTex, PX, PY, PW, PH, 345.f, 137.f, 110.f, 137.f, PK, FLinearColor(1.f, 1.f, 1.f, A));
		const float TX = PX + 345.f * PK + 12.f * Scale;
		const FLinearColor Hi(FColor(255, 243, 212)), Brass(FColor(255, 186, 74));
		DrawText(Head, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), TX + 2.f, Y + 2.f, Font, TS);
		DrawText(Head, FLinearColor(Hi.R, Hi.G, Hi.B, A), TX, Y, Font, TS);
		if (!Sub.IsEmpty())
		{
			DrawText(Sub, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), TX + 2.f, Y + HH + 2.f * Scale + 2.f, Font, SS);
			DrawText(Sub, FLinearColor(Brass.R, Brass.G, Brass.B, A), TX, Y + HH + 2.f * Scale, Font, SS);
		}
		return;
	}
	// A solid dark plate under a brush stroke with a gold notch: the menus' look, in the match.
	DrawRect(FLinearColor(0.02f, 0.012f, 0.012f, 0.6f * A), X - 30.f * Scale, Y - 8.f * Scale, TW + 60.f * Scale, TH + 16.f * Scale);
	DrawStroke(X - 46.f * Scale, Y - 10.f * Scale, TW + 92.f * Scale, TH + 20.f * Scale, FLinearColor(0.04f, 0.02f, 0.02f, 0.85f * A));
	DrawRect(HeadGold * FLinearColor(1, 1, 1, A), X - 20.f * Scale, Y + 2.f * Scale, 4.f * Scale, TH - 4.f * Scale);
	DrawText(Head, HudShadow * FLinearColor(1, 1, 1, A), X + 2.f, Y + 2.f, Font, TS);
	DrawText(Head, HudWhite * FLinearColor(1, 1, 1, A), X, Y, Font, TS);
	if (!Sub.IsEmpty())
	{
		DrawText(Sub, HudShadow * FLinearColor(1, 1, 1, A), X + 2.f, Y + HH + 2.f * Scale + 2.f, Font, SS);
		DrawText(Sub, HeadGold * FLinearColor(1, 1, 1, A), X, Y + HH + 2.f * Scale, Font, SS);
	}
}

void AZSHUD::DrawInteractPrompt(const AZSPlayerCharacter* Char, float Scale)
{
	const UZSInteractionComponent* Interaction = Char->GetInteraction();
	const AZSPlayerController* MenuPC = Cast<AZSPlayerController>(GetOwningPlayerController());
	if (!Interaction || !Interaction->GetFocused() || (MenuPC && MenuPC->IsMenuOpen()))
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
	const FString Key = bGamepad ? FString(TEXT("X")) : UZSInputSet::KeyWord(TEXT("Use"));
	const FString Text = Interaction->GetPrompt().ToString();
	const float TS = 1.4f * Scale;
	float KW, KH, TW, TH;
	GetTextSize(Key, KW, KH, Font, TS);
	GetTextSize(Text, TW, TH, Font, TS);
	const float ChipW = FMath::Max(KW + 18.f * Scale, TH + 2.f * Scale);
	const float Gap = 12.f * Scale;
	// A valuable shows what it is: its picture on the plate's left, in its tier's frame.
	const AZSLootItem* Loot = Cast<AZSLootItem>(Interaction->GetFocused());
	UTexture2D* Pic = Loot ? GetMenuImage(ZSIcons::Valuable(Loot->GetValuable().Id)) : nullptr;
	const float PicS = Pic ? TH + 30.f * Scale : 0.f;
	const float PicW = Pic ? PicS + Gap : 0.f;
	const float Total = PicW + ChipW + Gap + TW;
	const float X0 = Canvas->ClipX * 0.5f - Total * 0.5f;
	const float Y = Canvas->ClipY * 0.5f + 104.f * Scale;
	if (Pic)
	{
		const FLinearColor TC = ZSValuableCatalog::TierColor(Loot->GetValuable().Tier);
		const float PY0 = Y + TH * 0.5f - PicS * 0.5f;
		DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.6f), X0 - 10.f * Scale, PY0 - 4.f * Scale, PicS + 8.f * Scale, PicS + 8.f * Scale);
		DrawRect(FLinearColor(TC.R, TC.G, TC.B, 0.9f), X0 - 10.f * Scale, PY0 - 4.f * Scale, 3.f * Scale, PicS + 8.f * Scale);
		DrawRect(FLinearColor(0.08f, 0.08f, 0.085f, 0.9f), X0 - 4.f * Scale, PY0, PicS, PicS);
		DrawTexture(Pic, X0 - 4.f * Scale, PY0, PicS, PicS, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
	}
	const float X = X0 + PicW;
	DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.6f), X - 10.f * Scale, Y - 6.f * Scale, ChipW + Gap + TW + 20.f * Scale, TH + 12.f * Scale);
	DrawRect(FLinearColor(0.88f, 0.84f, 0.76f, 0.95f), X, Y - 1.f * Scale, ChipW, TH + 2.f * Scale);
	// A hold: the plate fills under the text as the key is held.
	if (const float Hold = Char->GetInteractHoldProgress(); Hold > 0.f)
	{
		DrawRect(FLinearColor(0.85f, 0.62f, 0.2f, 0.95f), X + ChipW + Gap, Y + TH + 3.f * Scale, TW * Hold, 3.f * Scale);
	}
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
	if (!Profile || (PC && PC->IsMenuOpen()) || GM->bFrontEnd)   // (the front end draws its own screens: no card flashing up before it opens)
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

bool AZSHUD::IsUnderRoof(const AActor* Who) const
{
	if (!Who || !GetWorld())
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSHudRoof), false, Who);
	const FVector From = Who->GetActorLocation() + FVector(0.f, 0.f, 100.f);
	return GetWorld()->LineTraceSingleByChannel(Hit, From, From + FVector(0.f, 0.f, 600.f), ECC_Visibility, Q);
}

static TAutoConsoleVariable<int32> CVarHudMarkerB47(TEXT("zs.Hud.MarkerB47"), 1,
	TEXT("1947 (round 6): 1 = the objective's marker in the world is the Bionic 47 compass's framed diamond, its label on a plate with a brass rule; 0 = the flat diamond."));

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
	// (The mission: kept clear of the compass and the alert word under it - "MULE 6 m" sat jammed against LOCKDOWN.)
	const AZSPlayerCharacter* MarkChar = Cast<AZSPlayerCharacter>(PC->GetPawn());
	const float MTop = (MarkChar && MarkChar->IsRaid()) ? 112.f * Scale : M;
	bool bEdge = false;
	// (On screen but up among the compass: held just under it where it is, not thrown round to the edge circle.)
	if (bOnScreen && !bBehind && P.X >= M && P.X <= Canvas->ClipX - M && P.Y >= M && P.Y < MTop)
	{
		P.Y = MTop;
	}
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
		// (Behind you: on the left or right edge, half way up - the way to turn. Up or down hardly matters there, and
		// with it the marker went up under the compass whenever the objective stood a little higher than the camera.)
		P = Mid + (bBehind ? FVector2D(Local.Y >= 0.f ? 1.f : -1.f, FMath::Clamp(-Local.Z / FMath::Max(ToMarker.Size(), 1.f), -0.3f, 0.3f)).GetSafeNormal() : Dir) * Reach;
		P.Y = FMath::Max(P.Y, MTop);
		bEdge = true;
	}
	// (Not over the raid's objective and squad panels in the top left corner: just under them.)
	if (MarkChar && MarkChar->IsRaid() && P.X < 390.f * Scale && P.Y < 262.f * Scale) { P.Y = 262.f * Scale; }
	const float D = 12.f * Scale;
	// (The mission, as CoD does it: the marker fades back when you look straight at it - the crosshair's top tick cut
	// through "GATE 25 m" every time you aimed toward the objective.)
	float Fade = 1.f;
	if (MarkChar && MarkChar->IsRaid() && !bEdge)
	{
		const float FromMid = FVector2D::Distance(P, GetAimScreenPoint());   // (where the crosshair is: the body cam moves it)
		Fade = FMath::GetMappedRangeValueClamped(FVector2D(45.f * Scale, 150.f * Scale), FVector2D(0.28f, 1.f), FromMid);
		// (Over your own man - "FLAK 48 m" sat on his helmet: it fades back there too, so he and it both read.)
		// (Not when the body is hidden from the camera, close against a wall or in the scope: there is no one there to see.)
		if (const USkeletalMeshComponent* Body = MarkChar->GetMesh(); Body && Body->IsVisible() && !Body->bOwnerNoSee)
		{
			FVector2D Top, Low;
			const FVector Head = Body->DoesSocketExist(TEXT("head")) ? Body->GetSocketLocation(TEXT("head")) : MarkChar->GetActorLocation() + FVector(0.f, 0.f, 70.f);
			if (PC->ProjectWorldLocationToScreen(Head + FVector(0.f, 0.f, 25.f), Top, false) &&
				PC->ProjectWorldLocationToScreen(MarkChar->GetActorLocation() - FVector(0.f, 0.f, 40.f), Low, false))
			{
				// (Capped: a camera close behind the head projects the head and feet far off screen, and the box would be the
				// whole screen.)
				const float HalfW = FMath::Min(FMath::Max(40.f * Scale, (Low.Y - Top.Y) * 0.32f), Canvas->ClipX * 0.2f);
				if (P.Y > Top.Y - 14.f * Scale && P.Y < Low.Y && FMath::Abs(P.X - Top.X) < HalfW)
				{
					Fade = FMath::Min(Fade, 0.38f);
				}
			}
		}
	}
	const float Dist = PC->GetPawn() ? FVector::Dist(PC->GetPawn()->GetActorLocation(), World) / 100.f : 0.f;
	const FString Text = FString::Printf(TEXT("%s  %.0f m"), *Label, Dist);
	float TW, TH;
	GetTextSize(Text, TW, TH, Font, 1.05f * Scale);
	const float TX = FMath::Clamp(P.X - TW * 0.5f, 8.f, Canvas->ClipX - TW - 8.f);
	const float Pad = 5.f * Scale;
	if (MarkFrame != GFrameCounter) { MarkFrame = GFrameCounter; MarkPlates.Reset(); if (WordsPlate.bIsValid && WordsFrame + 1 >= GFrameCounter) { MarkPlates.Add(WordsPlate); } }
	if (WordsPlate.bIsValid && WordsFrame + 1 >= GFrameCounter && WordsPlate.ExpandBy(D).IsInside(P)) { Fade = FMath::Min(Fade, 0.3f); }
	// (Two that lie one behind the other: BARRACKS and RADIO MAST were one smear of letters. The next goes under the one before; a side
	// job that would be the third in the heap is left out until he is near enough to tell them apart.)
	float Under = 0.f;
	int32 Rows = 0;
	const bool bRaidMark = MarkChar && MarkChar->IsRaid();
	if (bRaidMark && !(bEdge && P.Y > Canvas->ClipY * 0.75f))
	{
		const float Y0 = P.Y + D + 6.f;
		for (bool bAgain = true; bAgain && Rows < 6;)
		{
			bAgain = false;
			for (const FBox2D& B : MarkPlates)
			{
				if (TX - Pad < B.Max.X && TX + TW + Pad > B.Min.X && Y0 + Under - Pad * 0.4f < B.Max.Y && Y0 + Under + TH + Pad * 0.4f > B.Min.Y) { Under = float(B.Max.Y) - Y0 + Pad; ++Rows; bAgain = true; }
			}
		}
		if (Rows > 1 && !bPinToEdge) { return; }
	}
	// (The diamond itself behind the reload bar: back, so that RELOADING reads.)
	if (bRaidMark && MarkChar->GetWeaponComponent() && MarkChar->GetWeaponComponent()->GetReloadProgress() > 0.f && FMath::Abs(P.X - Canvas->ClipX * 0.5f) < 90.f * Scale
		&& FMath::Abs(P.Y - Canvas->ClipY * 0.5f - ReloadBarDrop(Scale) - 12.f * Scale) < 30.f * Scale) { Fade = FMath::Min(Fade, 0.2f); }
	const FLinearColor Shade(HudShadow.R, HudShadow.G, HudShadow.B, HudShadow.A * Fade);
	// (Two nearly in line: the second's diamond lay on the first's name and hid its distance. It goes, smaller, before its own name.)
	FVector2D C = P;
	float CD = D;
	if (Under > 0.f) { for (const FBox2D& B : MarkPlates) { if (B.ExpandBy(D).IsInside(P)) { CD = D * 0.55f; C = FVector2D(TX - Pad - CD * 1.6f, P.Y + D + 6.f + Under + TH * 0.5f); break; } } }
	// A diamond with a pulse ring; on the edge, a chevron pointing out.
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f);
	// (Round 6, zs.Hud.MarkerB47: the objective - the one pinned to the edge - is the Bionic 47 compass's framed diamond,
	// the same mark as on the tape above, so the two read as one thing.)
	UTexture2D* const MarkTex = bPinToEdge && CVarHudMarkerB47.GetValueOnGameThread() != 0 && IsB47Hud() ? B47(TEXT("T_B47_Compass_Marker_Objective")) : nullptr;
	if (MarkTex)
	{
		const float MS = D * 2.5f;
		DrawTexture(MarkTex, P.X - MS * 0.5f, P.Y - MS * 0.5f, MS, MS, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.95f * Fade), BLEND_Translucent);
	}
	else
	{
		DrawQuad(FVector2D(C.X, C.Y - CD), FVector2D(C.X + CD, C.Y), FVector2D(C.X, C.Y + CD), FVector2D(C.X - CD, C.Y), FLinearColor(Color.R, Color.G, Color.B, 0.85f * Fade));
	}
	const float R = CD * (1.6f + 0.5f * Pulse);
	const FLinearColor Ring(Color.R, Color.G, Color.B, 0.5f * (1.f - Pulse) * Fade);
	DrawLine(C.X, C.Y - R, C.X + R, C.Y, Ring, 2.f);
	DrawLine(C.X + R, C.Y, C.X, C.Y + R, Ring, 2.f);
	DrawLine(C.X, C.Y + R, C.X - R, C.Y, Ring, 2.f);
	DrawLine(C.X - R, C.Y, C.X, C.Y - R, Ring, 2.f);
	// (Over it only at the bottom of the edge circle: from halfway down, the label jumped over the diamond as the marker
	// went from the edge to the picture at the same spot.)
	float TY = bEdge && P.Y > Canvas->ClipY * 0.75f ? P.Y - D - TH - 6.f : P.Y + D + 6.f + Under;
	// (The mission: the label goes over the diamond when under it would sit on the reload bar below the crosshair - the
	// bar ran straight through "EXTRACTION 97 m".)
	// (Only while the bar is up: always, the label flipped over and back as the marker crossed that band.)
	const UZSWeaponComponent* MarkWeapons = MarkChar ? MarkChar->GetWeaponComponent() : nullptr;
	if (MarkChar && MarkChar->IsRaid() && MarkWeapons && MarkWeapons->GetReloadProgress() > 0.f
		&& FMath::Abs(TX + TW * 0.5f - Canvas->ClipX * 0.5f) < 80.f * Scale + TW * 0.5f
		&& TY + TH > Canvas->ClipY * 0.5f + ReloadBarDrop(Scale) - 10.f * Scale && TY < Canvas->ClipY * 0.5f + ReloadBarDrop(Scale) + 40.f * Scale)
	{
		TY = P.Y - D - TH - 6.f;
	}
	// (A dark plate under it: thin amber letters on a hazy sky or a smoke column read as nothing - a review of the
	// 1947 frames could not make out "LANDING ZONE 95 m".)
	MarkPlates.Add(FBox2D(FVector2D(TX - Pad, TY - Pad * 0.4f), FVector2D(TX + TW + Pad, TY + TH + Pad * 0.4f)));
	// (Round 6, with the Bionic 47 mark: a darker plate - "GATE 44 m" over the drop's flak was still pale on 0.5.)
	DrawRect(FLinearColor(0.02f, 0.02f, 0.02f, (MarkTex ? 0.72f : 0.5f) * Fade), TX - Pad, TY - Pad * 0.4f, TW + Pad * 2.f, TH + Pad * 0.8f);
	if (MarkTex)
	{
		// (A brass rule along the plate's foot: the 1947 HUD's label plates.)
		DrawRect(FLinearColor(Color.R, Color.G, Color.B, 0.7f * Fade), TX - Pad, TY + TH + Pad * 0.4f - 2.f * Scale, TW + Pad * 2.f, 2.f * Scale);
	}
	DrawText(Text, Shade, TX + 2.f, TY + 2.f, Font, 1.05f * Scale);
	DrawText(Text, FLinearColor(Color.R, Color.G, Color.B, Color.A * Fade), TX, TY, Font, 1.05f * Scale);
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
	// The horde's side (red), while it's inbound or on you.
	float HX;
	if (Me && GS->HordeState != 0 && ToX(GS->HordeYaw, HX))
	{
		const float Pulse = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f);
		const FLinearColor C(1.f, 0.18f, 0.1f, Pulse);
		const float D = 8.f * Scale, MY = Y + H * 0.5f;
		DrawRect(C, HX - D * 1.6f, Y + 2.f * Scale, D * 3.2f, H - 4.f * Scale);
		float TW, TH;
		GetTextSize(TEXT("HORDE"), TW, TH, Font, 0.85f * Scale);
		DrawText(TEXT("HORDE"), FLinearColor(0.05f, 0.f, 0.f, 1.f), HX - TW * 0.5f, MY - TH * 0.5f, Font, 0.85f * Scale);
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
				DrawPunchText(GS->bLZOnRoof ? TEXT("THEN CALL THE EXFIL ON THIS ROOF AND HOLD IT") : TEXT("THEN CALL THE EXFIL AT THE LZ AND HOLD IT"),
					Canvas->ClipX * 0.5f, Y0 + 106.f * Scale, ZSFonts::Condensed(), 1.1f * Scale,
					FLinearColor(0.75f, 0.95f, 0.75f, 0.85f * TitleA));
				// A harder, richer operation says so.
				if (GS->LootScale > 1.01f || GS->StartThreat > 1)
				{
					DrawPunchText(FString::Printf(TEXT("LOOT +%d%%     THREAT STARTS AT %d"), FMath::RoundToInt((GS->LootScale - 1.f) * 100.f), FMath::Max(1, GS->StartThreat)),
						Canvas->ClipX * 0.5f, Y0 + 136.f * Scale, ZSFonts::Condensed(), 1.1f * Scale, FLinearColor(1.f, 0.78f, 0.3f, 0.9f * TitleA));
				}
			}
			const FString Region = GS->OperationRegion.ToString();
			const FString Line = (Region.IsEmpty() || Region == TEXT("ASHFORD")) ? FString(TEXT("ASHFORD  -  EAST QUARTER  -  DAY 41 OF THE OUTBREAK"))
				: Region + TEXT("  -  AFTER DARK  -  DAY 41 OF THE OUTBREAK");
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
	if (!(Cast<AZSPlayerController>(GetOwningPlayerController()) && Cast<AZSPlayerController>(GetOwningPlayerController())->IsMenuOpen()))
	{
		DrawMinimap(GS, Scale);
	}
	if (bFullMap)
	{
		DrawFullMap(GS, Scale);
		return true;   // the map covers the rest of the HUD
	}
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Green(0.4f, 1.f, 0.45f, 1.f), Gold(1.f, 0.78f, 0.3f, 1.f), Dim(0.65f, 0.63f, 0.6f, 0.9f), Bone(0.92f, 0.88f, 0.8f, 1.f);
	auto Num = [](int32 N) { return FText::AsNumber(N).ToString(); };

	// ---- The objective card (top left): kills and loot, nothing else. Threat sits beside it as a chip. ----
	const float X = 30.f * Scale, W = 330.f * Scale;
	float Y = 30.f * Scale;
	const FLinearColor Orange(FColor(255, 106, 19)), RedC(FColor(216, 50, 42)), Grey(FColor(154, 160, 166));
	const float RowS = 1.05f * Scale;
	float RowW, RowH;
	GetTextSize(TEXT("KILLS"), RowW, RowH, Small, RowS);
	const float RowStep = RowH + 12.f * Scale;
	const float CardH = 14.f * Scale + RowStep * 2.f + 4.f * Scale;
	DrawPlate(X, Y, W, CardH, FLinearColor(0.015f, 0.015f, 0.015f, 0.8f));
	DrawRect(GS->bObjectiveDone ? Green : Orange, X, Y, 3.f * Scale, CardH);
	{
		const FString Threat = FString::Printf(TEXT("THREAT %d"), FMath::Max(1, GS->Round));
		float TW, TH;
		GetTextSize(Threat, TW, TH, Small, 0.9f * Scale);
		const float Flash = FMath::Clamp(1.f - (Now - GS->ThreatTime) / 1.5f, 0.f, 1.f) * (0.5f + 0.5f * FMath::Sin(Now * 18.f));
		const float BX = X + W + 8.f * Scale, BY = Y, BW = TW + 16.f * Scale, BH = TH + 8.f * Scale;
		DrawRect(FLinearColor(0.02f, 0.02f, 0.02f, 0.7f), BX, BY, BW, BH);
		DrawRect(FLinearColor(RedC.R, RedC.G, RedC.B, 0.85f * Flash), BX, BY, BW, BH);
		DrawRect(RedC, BX, BY + BH - 2.f * Scale, BW, 2.f * Scale);
		DrawText(Threat, Bone, BX + 8.f * Scale, BY + 4.f * Scale, Small, 0.9f * Scale);
	}
	Y += 12.f * Scale;
	auto ObjectiveRow = [&](const FString& Label, const FString& Count, float Frac, const FLinearColor& BarColor, bool bDone)
	{
		DrawText(Label, HudShadow, X + 18.f * Scale, Y + 1.5f, Small, RowS);
		DrawText(Label, bDone ? Green : Grey, X + 16.f * Scale, Y, Small, RowS);
		float CW, CH;
		GetTextSize(Count, CW, CH, Small, RowS);
		DrawText(Count, HudShadow, X + W - CW - 14.f * Scale, Y + 1.5f, Small, RowS);
		DrawText(Count, bDone ? Green : HudWhite, X + W - CW - 16.f * Scale, Y, Small, RowS);
		const float BY = Y + RowH + 2.f * Scale;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f), X + 16.f * Scale, BY, W - 32.f * Scale, 3.f * Scale);
		DrawRect(bDone ? Green : BarColor, X + 16.f * Scale, BY, (W - 32.f * Scale) * FMath::Clamp(Frac, 0.f, 1.f), 3.f * Scale);
		Y += RowStep;
	};
	ObjectiveRow(TEXT("KILLS"), FString::Printf(TEXT("%s / %s"), *Num(GS->Kills), *Num(GS->KillTarget)), float(GS->Kills) / FMath::Max(1, GS->KillTarget), RedC,
		GS->Kills >= GS->KillTarget);
	ObjectiveRow(TEXT("LOOT"), FString::Printf(TEXT("$%s / $%s"), *Num(GS->HaulValue), *Num(GS->ValueTarget)), float(GS->HaulValue) / FMath::Max(1, GS->ValueTarget), Gold,
		GS->HaulValue >= GS->ValueTarget);
	Y = 30.f * Scale + CardH + 8.f * Scale;
	if (GS->bObjectiveDone && GS->ExfilState == 0)
	{
		const float P = 0.75f + 0.25f * FMath::Sin(Now * 4.f);
		const FString Done = GS->bLZOnRoof ? TEXT("DONE - EXFIL FROM THE LZ ROOF, OR KEEP LOOTING") : TEXT("DONE - EXFIL FROM THE LZ, OR KEEP LOOTING");
		DrawText(Done, HudShadow, X + 2.f, Y + 2.f, Small, 0.95f * Scale);
		DrawText(Done, FLinearColor(Green.R, Green.G, Green.B, P), X, Y, Small, 0.95f * Scale);
		Y += 24.f * Scale;
	}
	// The blackout: the power failing, then how long the dark lasts (and that loot is worth double in it).
	if (GS->BlackoutState == 1 || GS->BlackoutState == 2)
	{
		const float BPulse = 0.55f + 0.45f * FMath::Sin(Now * 9.f);
		const FLinearColor Cold(0.55f, 0.75f, 1.f, GS->BlackoutState == 1 ? 0.55f + 0.45f * BPulse : 1.f);
		const int32 S = FMath::Max(0, FMath::CeilToInt(GS->BlackoutLeft));
		const FString BText = GS->BlackoutState == 1 ? FString::Printf(TEXT("POWER FAILING  %d s"), S)
			: FString::Printf(TEXT("BLACKOUT  %d:%02d  -  LOOT x2"), S / 60, S % 60);
		DrawRect(Cold, X, Y + 4.f * Scale, 5.f * Scale, 16.f * Scale);
		DrawText(BText, HudShadow, X + 16.f * Scale, Y + 2.f, Small, 1.f * Scale);
		DrawText(BText, Cold, X + 14.f * Scale, Y, Small, 1.f * Scale);
		Y += 24.f * Scale;
	}
	// The horde: when the next one comes; inbound with a countdown and a red pulse round the screen; then how many left.
	{
		FString HordeText;
		FLinearColor HordeCol = Dim;
		const float Pulse = 0.55f + 0.45f * FMath::Sin(Now * 7.f);
		if (GS->HordeState == 1)
		{
			HordeText = FString::Printf(TEXT("HORDE INBOUND  %d s  -  %s INFECTED"), FMath::CeilToInt(GS->HordeEta), *Num(GS->HordeSize));
			HordeCol = FLinearColor(1.f, 0.25f, 0.15f, 0.6f + 0.4f * Pulse);
		}
		else if (GS->HordeState == 2)
		{
			HordeText = FString::Printf(TEXT("HORDE  %s LEFT"), *Num(GS->HordeLeft));
			HordeCol = FLinearColor(1.f, 0.25f, 0.15f, 1.f);
		}
		else if (GS->NextHordeIn > 0.f && GS->NextHordeIn <= 60.f && GS->Phase == EZSRoundPhase::Active)
		{
			const int32 S = FMath::CeilToInt(GS->NextHordeIn);
			HordeText = FString::Printf(TEXT("NEXT HORDE  %d:%02d"), S / 60, S % 60);
			HordeCol = S <= 30 ? FLinearColor(1.f, 0.55f, 0.25f, 0.95f) : Dim;
		}
		if (!HordeText.IsEmpty())
		{
			DrawRect(FLinearColor(HordeCol.R, HordeCol.G, HordeCol.B, 0.9f * HordeCol.A), X, Y + 4.f * Scale, 5.f * Scale, 16.f * Scale);
			DrawText(HordeText, HudShadow, X + 16.f * Scale, Y + 2.f, Small, 1.f * Scale);
			DrawText(HordeText, HordeCol, X + 14.f * Scale, Y, Small, 1.f * Scale);
		}
		if (GS->HordeState == 1)
		{
			// Red at the screen's edges, strongest on the side it's coming from.
			const APawn* Pawn = GetOwningPawn();
			const APlayerController* OPC = GetOwningPlayerController();
			const float ViewYaw = OPC ? OPC->GetControlRotation().Yaw : 0.f;
			const float Rel = FMath::DegreesToRadians(FRotator::NormalizeAxis(GS->HordeYaw - ViewYaw));
			const float Right = FMath::Max(0.f, FMath::Sin(Rel)), Left = FMath::Max(0.f, -FMath::Sin(Rel));
			const float Front = FMath::Max(0.f, FMath::Cos(Rel)), Back = FMath::Max(0.f, -FMath::Cos(Rel));
			const float Base = 0.08f + 0.1f * Pulse;
			const float EW = Canvas->ClipX * 0.12f, EH = Canvas->ClipY * 0.14f;
			auto Band = [&](FVector2D A, FVector2D B, FVector2D C, FVector2D D, float Strength)
			{
				// A-B is the screen edge (red), C-D the inner edge (clear).
				const FLinearColor Red(0.7f, 0.02f, 0.01f, FMath::Min(0.55f, Base * (0.35f + Strength))), Clear(0.7f, 0.02f, 0.01f, 0.f);
				FCanvasUVTri T1, T2;
				T1.V0_Pos = A; T1.V1_Pos = B; T1.V2_Pos = C; T1.V0_Color = Red; T1.V1_Color = Red; T1.V2_Color = Clear;
				T2.V0_Pos = A; T2.V1_Pos = C; T2.V2_Pos = D; T2.V0_Color = Red; T2.V1_Color = Clear; T2.V2_Color = Clear;
				FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
				Item.TriangleList = { T1, T2 };
				Item.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Item);
			};
			const float CW = Canvas->ClipX, CH = Canvas->ClipY;
			Band(FVector2D(0.f, 0.f), FVector2D(0.f, CH), FVector2D(EW, CH), FVector2D(EW, 0.f), Left * 2.f);
			Band(FVector2D(CW, 0.f), FVector2D(CW, CH), FVector2D(CW - EW, CH), FVector2D(CW - EW, 0.f), Right * 2.f);
			Band(FVector2D(0.f, 0.f), FVector2D(CW, 0.f), FVector2D(CW, EH), FVector2D(0.f, EH), Front * 2.f);
			Band(FVector2D(0.f, CH), FVector2D(CW, CH), FVector2D(CW, CH - EH), FVector2D(0.f, CH - EH), Back * 2.f);
			(void)Pawn;
		}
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

	DrawCrates(GS, Scale);
	DrawLootReveal(Scale);

	// ---- The LZ marker ----
	const APawn* Me = GetOwningPawn();
	const float LZDist = Me ? FVector::Dist2D(Me->GetActorLocation(), GS->LZ) : 0.f;
	if (GS->ExfilState == 1)
	{
		if (GS->bOutsideLZ)
		{
			DrawWorldMarker(GS->LZ + FVector(0.f, 0.f, 350.f), TEXT("EXFIL"), KillRed, Scale, false);
		}
	}
	else if (GS->ExfilState == 0)
	{
		// Far off: the LZ. Close (35 m): the radio itself, always on screen, so there's no hunting for it.
		const bool bNear = LZDist < 3500.f;
		// Locked (grey) until the operation is done: the kills or the haul.
		DrawWorldMarker((bNear ? GS->ExfilRadio + FVector(0.f, 0.f, 190.f) : GS->LZ + FVector(0.f, 0.f, 350.f)),
			bNear ? (GS->bObjectiveDone ? TEXT("EXFIL RADIO") : TEXT("EXFIL - LOCKED")) : TEXT("LZ"), GS->bObjectiveDone ? Green : FLinearColor(0.62f, 0.64f, 0.66f, 0.9f), Scale, bNear);
		const AZSPlayerCharacter* PChar = Cast<AZSPlayerCharacter>(Me);
		const bool bPromptShown = PChar && PChar->GetInteraction() && !PChar->GetInteraction()->GetPrompt().IsEmpty();
		const AZSGameMode_Expedition* XGM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
		if (bNear && !bPromptShown && Me && XGM && !XGM->CanCallExfil() && FVector::Dist2D(Me->GetActorLocation(), GS->ExfilRadio) <= 600.f)
		{
			// At the radio but it can't be used yet: the operation isn't done (say what's left), or it's cooling down after
			// an abort.
			const float In = XGM->GetExfilReadyIn();
			FString Why = In > 0.f ? FString::Printf(TEXT("EXFIL RADIO READY IN %d s"), FMath::CeilToInt(In)) : FString(TEXT("EXFIL RADIO - STAND BY"));
			if (!GS->bObjectiveDone)
			{
				Why = FString::Printf(TEXT("EXFIL LOCKED  -  %s MORE KILLS  OR  $%s MORE LOOT"), *FText::AsNumber(FMath::Max(0, GS->KillTarget - GS->Kills)).ToString(),
					*FText::AsNumber(FMath::Max(0, GS->ValueTarget - GS->HaulValue)).ToString());
			}
			DrawCentered(Why, Canvas->ClipY * 0.66f, Small, 1.1f * Scale, FLinearColor(1.f, 0.78f, 0.3f, 0.95f));
		}
		else if (bNear && !bPromptShown && Me && GS->bObjectiveDone && FVector::Dist2D(Me->GetActorLocation(), GS->ExfilRadio) > 600.f)
		{
			DrawCentered(TEXT("USE THE RADIO TO EXFIL"), Canvas->ClipY * 0.66f, Small, 1.05f * Scale, FLinearColor(0.75f, 1.f, 0.78f, 0.85f));
		}
	}
	else
	{
		DrawWorldMarker(GS->LZ + FVector(0.f, 0.f, 350.f), TEXT("EXTRACTING"), Green, Scale, false);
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
			const FString Title = GS->bOutsideLZ ? (GS->bLZOnRoof ? TEXT("GET BACK ON THE ROOF") : TEXT("GET BACK TO THE LZ"))
				: (GS->bLZOnRoof ? TEXT("HOLD THE ROOF") : TEXT("HOLD THE LZ"));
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
	if (UZSGameUserSettings::Get()->GoreLevel <= 0) { return; }      // (BLOOD OFF)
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
		static const int32 Sets[] = { 2, 3, 4, 6, 10, 12, 13, 14 };   // (not 8, 15, 16, 17: boot prints and a hand - they hung in the sky; not 9, 19, 20: cut off along an edge)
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
	// Above the weapon card (bottom right): one card - cash big; XP and level; the loot you're carrying.
	const UZSProfileSubsystem* Prof = UZSProfileSubsystem::Get(this);
	const bool bLootLine = GS->HaulValue > 0 || GS->RunLoot.Num() > 0;
	const float EH = (bLootLine ? 86.f : 62.f) * Scale;
	const float EY = Canvas->ClipY - 36.f * Scale - 112.f * Scale - 10.f * Scale - EH;
	DrawPlate(Right - 200.f * Scale, EY, 230.f * Scale, EH, PlateTint * FLinearColor(1, 1, 1, 0.85f));
	RightText(FString::Printf(TEXT("$%s"), *FText::AsNumber(GS->RunCash).ToString()), EY + 6.f * Scale, 1.6f * Scale, FLinearColor(0.55f, 0.95f, 0.45f, 0.95f));
	// Cash ticking up to the left of the readout.
	if (const float Age = Now - GS->CashTickAt; Age < 1.4f && GS->CashTick > 0)
	{
		const FString Tick = FString::Printf(TEXT("+%d"), GS->CashTick);
		float TW, TH;
		GetTextSize(FString::Printf(TEXT("$%s"), *FText::AsNumber(GS->RunCash).ToString()), TW, TH, Small, 1.6f * Scale);
		float KW, KH;
		GetTextSize(Tick, KW, KH, Small, 1.25f * Scale);
		const float A = Age < 1.f ? 1.f : 1.f - (Age - 1.f) / 0.4f;
		const float TX = Right - TW - KW - 14.f * Scale;
		const float TY = EY + 10.f * Scale - Age * 10.f * Scale;
		DrawText(Tick, FLinearColor(0.f, 0.f, 0.f, 0.8f * A), TX + 2.f, TY + 2.f, Small, 1.25f * Scale);
		DrawText(Tick, FLinearColor(1.f, 0.86f, 0.25f, A), TX, TY, Small, 1.25f * Scale);
	}
	RightText(FString::Printf(TEXT("%s XP   LV %d"), *FText::AsNumber(GS->RunXP).ToString(), Prof ? Prof->GetLevel() : 1), EY + 38.f * Scale, 0.95f * Scale,
		FLinearColor(0.9f, 0.85f, 0.75f, 0.9f));
	if (bLootLine)
	{
		EZSRarity Best = EZSRarity::Common;
		for (const FZSInventoryWeapon& L : GS->RunLoot) { Best = FMath::Max(Best, L.Rarity); }
		FString LootLine = FString::Printf(TEXT("LOOT $%s"), *FText::AsNumber(GS->HaulValue).ToString());
		if (GS->RunLoot.Num() > 0) { LootLine += FString::Printf(TEXT("  +%d GUN%s"), GS->RunLoot.Num(), GS->RunLoot.Num() == 1 ? TEXT("") : TEXT("S")); }
		RightText(LootLine, EY + 61.f * Scale, 0.95f * Scale, GS->RunLoot.Num() > 0 ? ZSLoot::RarityColor(Best) : FLinearColor(1.f, 0.78f, 0.3f, 1.f));
	}

	// Reward popups, right of the crosshair, drifting up.
	float Y = Canvas->ClipY * 0.5f - 20.f * Scale;
	for (int32 i = GS->Popups.Num() - 1; i >= 0; --i)
	{
		const FZSRewardPopup& P = GS->Popups[i];
		const float Age = Now - P.Time;
		const float Life = P.bBig ? 3.f : 1.4f;
		if (Age > Life || !P.bBig)   // small rewards tick on the money card instead: the crosshair stays clear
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
	// The front-end's card: near-black, hairline border, an accent bar down the left, letter-spaced heading.
	DrawRect(FLinearColor(0.0062f, 0.0070f, 0.0080f, 0.88f), X, Y, W, H);
	const FLinearColor Edge(FColor(42, 46, 51));
	DrawRect(Edge, X, Y, W, 1.f);
	DrawRect(Edge, X, Y + H - 1.f, W, 1.f);
	DrawRect(Edge, X + W - 1.f, Y, 1.f, H);
	DrawRect(Accent, X, Y, 3.f * Scale, H);
	if (!Title.IsEmpty())
	{
		FString Sp;
		for (int32 i = 0; i < Title.Len(); ++i) { Sp.AppendChar(Title[i]); if (i + 1 < Title.Len()) { Sp.AppendChar(TEXT(' ')); } }
		DrawText(Sp, FLinearColor(Accent.R, Accent.G, Accent.B, 0.95f), X + 18.f * Scale, Y + 14.f * Scale, ZSFonts::Condensed(), 1.0f * Scale);
		DrawRect(FLinearColor(Edge.R, Edge.G, Edge.B, 1.f), X + 18.f * Scale, Y + 38.f * Scale, W - 36.f * Scale, 1.f);
		return Y + 50.f * Scale;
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
	// The front-end's palette: orange for a clean extract, red for a lost run, bone text, gold money.
	const FLinearColor Good(FColor(255, 106, 19)), Bad(FColor(216, 50, 42)), Gold(FColor(242, 193, 78)), Dim(FColor(154, 160, 166));
	const FLinearColor Bone(FColor(232, 226, 214));
	const FLinearColor Accent = bWon ? Good : Bad;

	// Dim the world, darker toward the bottom.
	DrawRect(bWon ? FLinearColor(0.004f, 0.0045f, 0.005f, 0.80f) : FLinearColor(0.03f, 0.f, 0.f, 0.80f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	for (int32 i = 0; i < 12; ++i)   // darker toward the bottom, in soft steps
	{
		const float Y0 = Canvas->ClipY * (0.5f + 0.5f * i / 12.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.03f * i), 0.f, Y0, Canvas->ClipX, Canvas->ClipY / 24.f + 1.f);
	}

	// Title.
	float Y = Canvas->ClipY * 0.14f;
	const FString Op = GS->OperationName.IsEmpty() ? FString(TEXT("OPERATION")) : GS->OperationName.ToString();
	if (bWon)
	{
		FString Kick;
		const FString KickSrc = (Op + TEXT("  -  DEBRIEF")).ToUpper();
		for (int32 i = 0; i < KickSrc.Len(); ++i) { Kick.AppendChar(KickSrc[i]); if (i + 1 < KickSrc.Len()) { Kick.AppendChar(TEXT(' ')); } }
		DrawCentered(Kick, Y - 18.f * Scale, Small, 1.1f * Scale, Dim);
		DrawPunchText(TEXT("EXTRACTED"), Canvas->ClipX * 0.5f, Y + 52.f * Scale, Big, 3.6f * Scale, Bone);
		// Orange rule under the title, opening out from the middle.
		const float RuleW = 260.f * Scale * FMath::SmoothStep(0.05f, 0.45f, T);
		DrawRect(Good, Canvas->ClipX * 0.5f - RuleW * 0.5f, Y + 112.f * Scale, RuleW, 3.f * Scale);
		Y += 140.f * Scale;
	}
	else
	{
		DrawBloodText(R.Outcome == EZSRunOutcome::Abandoned ? TEXT("ABANDONED") : TEXT("YOU DIED"), Canvas->ClipX * 0.5f, Y - 10.f * Scale, 130.f * Scale, 1.f);
		DrawCentered(Op + TEXT("  -  MISSING IN ACTION"), Y + 118.f * Scale, Small, 1.2f * Scale, Dim);
		Y += 160.f * Scale;
	}

	// Four numbers and nothing else: cash, XP, level, loot. Then the loot itself, and one line on what happens next.
	const FString CashV = FString::Printf(TEXT("%s$%s"), bWon ? TEXT("+") : TEXT(""), *FText::AsNumber(bWon ? R.CashKept : R.CashEarned).ToString());
	const FString XPV = FString::Printf(TEXT("%s%s"), bWon ? TEXT("+") : TEXT(""), *FText::AsNumber(bWon ? R.XPKept : R.XPEarned).ToString());
	const FString LevelV = FString::FromInt(R.LevelAfter);
	const FString LootV = FString::Printf(TEXT("$%s"), *FText::AsNumber(R.HaulValue).ToString());
	const FString Values[] = { CashV, XPV, LevelV, LootV };
	const TCHAR* Labels[] = { TEXT("CASH"), TEXT("XP"), TEXT("LEVEL"), TEXT("LOOT VALUE") };
	const FLinearColor ValueColors[] = { bWon ? Gold : Bad, bWon ? Good : Bad, Bone, bWon ? Gold : Bad };
	const int32 NumTiles = 4;
	const float TileW = 230.f * Scale, TileH = 132.f * Scale, Gap = 16.f * Scale;
	const float RowW = NumTiles * TileW + (NumTiles - 1) * Gap;
	for (int32 i = 0; i < NumTiles; ++i)
	{
		const float A = FMath::SmoothStep(0.15f + i * 0.1f, 0.4f + i * 0.1f, T);
		if (A <= 0.f) { continue; }
		const float X = Canvas->ClipX * 0.5f - RowW * 0.5f + i * (TileW + Gap);
		const float TY = Y + (1.f - A) * 18.f * Scale;
		DrawRect(FLinearColor(0.0062f, 0.0070f, 0.0080f, 0.9f * A), X, TY, TileW, TileH);
		DrawRect(FLinearColor(0.165f, 0.18f, 0.2f, A), X, TY, TileW, 1.f);
		DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.9f * A), X, TY + TileH - 3.f * Scale, TileW, 3.f * Scale);
		float TW, TH;
		GetTextSize(Labels[i], TW, TH, Small, 1.0f * Scale);
		DrawText(Labels[i], FLinearColor(Dim.R, Dim.G, Dim.B, A), X + (TileW - TW) * 0.5f, TY + 12.f * Scale, Small, 1.0f * Scale);
		const FLinearColor VC = ValueColors[i];
		GetTextSize(Values[i], TW, TH, Big, 2.7f * Scale);
		const float VX = X + (TileW - TW) * 0.5f, VY = TY + 36.f * Scale;
		DrawText(Values[i], FLinearColor(VC.R, VC.G, VC.B, A), VX, VY, Big, 2.7f * Scale);
		if (!bWon && i != 2 && (i != 3 || R.HaulValue > 0))
		{
			DrawRect(FLinearColor(Bad.R, Bad.G, Bad.B, 0.9f * A), VX - 4.f, VY + TH * 0.52f, TW + 8.f, 3.f * Scale);   // struck out: lost
		}
		if (i == 2)
		{
			// The level's progress bar inside its tile.
			const float Frac = FMath::Clamp(static_cast<float>(R.LevelXP) / FMath::Max(R.LevelXPNeeded, 1), 0.f, 1.f);
			const float BX = X + 18.f * Scale, BW = TileW - 36.f * Scale, BY = TY + TileH - 18.f * Scale;
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.1f * A), BX, BY, BW, 4.f * Scale);
			DrawRect(FLinearColor(Good.R, Good.G, Good.B, A), BX, BY, BW * Frac * FMath::SmoothStep(0.6f, 1.3f, T), 4.f * Scale);
		}
	}
	Y += TileH + 18.f * Scale;
	if (R.LevelAfter > R.LevelBefore)
	{
		DrawCentered(FString::Printf(TEXT("LEVEL UP!  %d  ->  %d"), R.LevelBefore, R.LevelAfter), Y, Big, 1.3f * Scale,
			FLinearColor(HeadGold.R, HeadGold.G, HeadGold.B, FMath::SmoothStep(0.7f, 1.0f, T)));
		Y += 44.f * Scale;
	}

	// The loot, most valuable first (up to 6), in one compact list.
	const float ListA = FMath::SmoothStep(0.6f, 0.9f, T);
	if (ListA > 0.f && R.Haul.Num() > 0)
	{
		TArray<FZSValuable> Sorted = R.Haul;
		Sorted.Sort([](const FZSValuable& A, const FZSValuable& B) { return A.Value > B.Value; });
		const int32 Shown = FMath::Min(Sorted.Num(), 6);
		const float LW = 520.f * Scale, LX = Canvas->ClipX * 0.5f - LW * 0.5f;
		for (int32 i = 0; i < Shown; ++i)
		{
			const FZSValuable& V = Sorted[i];
			const FLinearColor TC = ZSValuableCatalog::TierColor(V.Tier);
			// Its picture (greyed when it was lost), a tier stripe, the name and what it's worth.
			const float PicS = 30.f * Scale;
			DrawRect(FLinearColor(TC.R, TC.G, TC.B, 0.9f * ListA), LX, Y, 3.f * Scale, PicS);
			DrawRect(FLinearColor(0.08f, 0.08f, 0.085f, 0.85f * ListA), LX + 6.f * Scale, Y, PicS, PicS);
			if (UTexture2D* Pic = GetMenuImage(ZSIcons::Valuable(V.Id)))
			{
				const float Lum = bWon ? 1.f : 0.45f;
				DrawTexture(Pic, LX + 6.f * Scale, Y, PicS, PicS, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum, Lum, Lum, ListA), BLEND_Translucent);
			}
			const float TY = Y + (PicS - 20.f * Scale) * 0.5f;
			DrawText(V.Name.ToUpper(), FLinearColor(1.f, 1.f, 1.f, (bWon ? 0.9f : 0.5f) * ListA), LX + PicS + 16.f * Scale, TY, Small, 1.05f * Scale);
			const FString Val = FString::Printf(TEXT("$%s"), *FText::AsNumber(V.Value).ToString());
			float TW, TH;
			GetTextSize(Val, TW, TH, Small, 1.05f * Scale);
			DrawText(Val, bWon ? FLinearColor(TC.R, TC.G, TC.B, ListA) : FLinearColor(Dim.R, Dim.G, Dim.B, ListA), LX + LW - TW, TY, Small, 1.05f * Scale);
			Y += PicS + 5.f * Scale;
		}
		if (Sorted.Num() > Shown)
		{
			DrawCentered(FString::Printf(TEXT("+ %d more"), Sorted.Num() - Shown), Y, Small, 0.95f * Scale, FLinearColor(Dim.R, Dim.G, Dim.B, ListA));
			Y += 24.f * Scale;
		}
		Y += 10.f * Scale;
	}

	// One line: what happens next.
	{
		FString Next;
		if (bWon)
		{
			Next = R.HaulItems > 0 ? TEXT("Valuables are in your STASH - sell them at the MARKET, or keep them.") : TEXT("Loadout and gear kept.");
		}
		else
		{
			// Name what went down with you (up to three), or say nothing was lost.
			TArray<FString> Lost;
			for (const FText& L : R.LostItems)
			{
				const FString S = L.ToString();
				if (!S.StartsWith(TEXT("Haul left behind"))) { Lost.Add(S); }
			}
			if (Lost.Num() == 0)
			{
				Next = R.HaulItems > 0 ? TEXT("The loot was lost. No gear lost.") : TEXT("No gear lost.");
			}
			else
			{
				Next = TEXT("LOST:  ");
				for (int32 i = 0; i < FMath::Min(3, Lost.Num()); ++i)
				{
					FString Item = Lost[i];
					if (Item.Len() > 34) { Item = Item.Left(32) + TEXT("..."); }
					Next += (i ? TEXT(",  ") : TEXT("")) + Item;
				}
				if (Lost.Num() > 3) { Next += FString::Printf(TEXT("  +%d more"), Lost.Num() - 3); }
			}
		}
		DrawCentered(Next, Y + 6.f * Scale, Small, 1.1f * Scale, FLinearColor(bWon ? Bone.R : Bad.R, bWon ? Bone.G : Bad.G, bWon ? Bone.B : Bad.B, FMath::SmoothStep(0.8f, 1.1f, T)));
	}

	// Key-chip hint, the front-end's style.
	{
		const FString Key = TEXT("A / ENTER");
		const FString Hint = FString::Printf(TEXT("CONTINUE   (%d)"), FMath::CeilToInt(GS->RestartIn));
		float KW, KH, HW, HH;
		GetTextSize(Key, KW, KH, Small, 1.0f * Scale);
		GetTextSize(Hint, HW, HH, Small, 1.1f * Scale);
		const float Pad = 6.f * Scale, Gap2 = 10.f * Scale;
		const float Total = KW + Pad * 2.f + Gap2 + HW;
		const float HX = Canvas->ClipX * 0.5f - Total * 0.5f, HY2 = Canvas->ClipY * 0.92f;
		const FLinearColor Edge(FColor(154, 160, 166));
		DrawRect(Edge, HX, HY2 - 2.f * Scale, KW + Pad * 2.f, 1.f);
		DrawRect(Edge, HX, HY2 + KH + 2.f * Scale, KW + Pad * 2.f, 1.f);
		DrawRect(Edge, HX, HY2 - 2.f * Scale, 1.f, KH + 4.f * Scale);
		DrawRect(Edge, HX + KW + Pad * 2.f, HY2 - 2.f * Scale, 1.f, KH + 4.f * Scale + 1.f);
		DrawText(Key, Bone, HX + Pad, HY2, Small, 1.0f * Scale);
		DrawText(Hint, Bone, HX + KW + Pad * 2.f + Gap2, HY2 - 1.f * Scale, Small, 1.1f * Scale);
	}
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
	if (Path.StartsWith(TEXT("live:")))
	{
		// "live:<gun>:<finish>": the 1947 gunsmith's picture of a gun in its finish, shot in the level (not kept here:
		// it arrives a moment after it is first asked for).
		FString Gun, Finish;
		Path.RightChop(5).Split(TEXT(":"), &Gun, &Finish);
		return AZSIconStudio::LivePicture(GetWorld(), FName(*Gun), FName(*Finish));
	}
	if (const TObjectPtr<UTexture2D>* Found = MenuImages.Find(Path))
	{
		return Found->Get();
	}
	if (Path.Contains(TEXT("|")))
	{
		// Fallbacks: the first that loads.
		TArray<FString> Paths;
		Path.ParseIntoArray(Paths, TEXT("|"));
		UTexture2D* First = nullptr;
		for (const FString& P : Paths)
		{
			if ((First = GetMenuImage(P)) != nullptr) { break; }
		}
		MenuImages.Add(Path, First);
		return First;
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Tex)
	{
		Tex->SetForceMipLevelsToBeResident(3600.f);   // a menu picture: the whole thing, not the streamer's lowest mip
	}
	MenuImages.Add(Path, Tex);   // a missing picture is remembered too (no reload every frame)
	return Tex;
}


static TAutoConsoleVariable<int32> CVarZSMenuB47(TEXT("zs.Menu.B47"), 1,
	TEXT("1947: the menus in the Bionic 47 look - riveted plates for the rows and cards, the logo on the main menu, the status line on a green CRT strip (0 = the flat look)."));
static TAutoConsoleVariable<int32> CVarZSWarMapTable(TEXT("zs.WarMap.Table"), 1,
	TEXT("1947 war map (Bionic 47 look): 1 = the pack's war-room table round the map (its rails, lamp and props), the territories as coloured regions, moving front lines, tokens and attack arrows; 0 = the plain riveted panel."));
static TAutoConsoleVariable<int32> CVarZSHudB47(TEXT("zs.Hud.B47"), 1,
	TEXT("1947: the HUD in the Bionic 47 look - brass compass and minimap housings, CRT read-outs for ammunition, plated health bars, the pack's crosshairs and hit markers (0 = the glass panels)."));

UTexture2D* AZSHUD::B47(const TCHAR* Name)
{
	return GetMenuImage(FString::Printf(TEXT("/Game/ZS_Imported/Bionic47/%s.%s"), Name, Name));
}

bool AZSHUD::IsB47Menu()
{
	return ZSWar::IsOn() && CVarZSMenuB47.GetValueOnGameThread() != 0 && B47(TEXT("T_B47_Button_Normal")) != nullptr;
}

bool AZSHUD::IsB47Hud()
{
	return IsWarHud() && CVarZSHudB47.GetValueOnGameThread() != 0 && B47(TEXT("T_B47_Compass_Housing")) != nullptr;
}

void AZSHUD::DrawNine(UTexture2D* Tex, float X, float Y, float W, float H, float L, float T, float R, float B, float Scale, const FLinearColor& Tint, bool bSkipCentre)
{
	if (!Tex || W <= 1.f || H <= 1.f || Tint.A <= 0.f)
	{
		return;
	}
	const float TW = static_cast<float>(Tex->GetSizeX()), TH = static_cast<float>(Tex->GetSizeY());
	if (TW < 2.f || TH < 2.f)
	{
		return;
	}
	// The corners keep their shape; on a box too small for them they shrink together.
	float DL = L * Scale, DR = R * Scale, DT = T * Scale, DB = B * Scale;
	if (DL + DR > W) { const float F = W / (DL + DR); DL *= F; DR *= F; }
	if (DT + DB > H) { const float F = H / (DT + DB); DT *= F; DB *= F; }
	// Whole pixels, so the nine pieces meet without a seam.
	const float SX[4] = { 0.f, L, TW - R, TW }, SY[4] = { 0.f, T, TH - B, TH };
	const float DX[4] = { FMath::RoundToFloat(X), FMath::RoundToFloat(X + DL), FMath::RoundToFloat(X + W - DR), FMath::RoundToFloat(X + W) };
	const float DY[4] = { FMath::RoundToFloat(Y), FMath::RoundToFloat(Y + DT), FMath::RoundToFloat(Y + H - DB), FMath::RoundToFloat(Y + H) };
	for (int32 j = 0; j < 3; ++j)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float DW = DX[i + 1] - DX[i], DH = DY[j + 1] - DY[j];
			if (DW <= 0.f || DH <= 0.f || SX[i + 1] <= SX[i] || SY[j + 1] <= SY[j] || (bSkipCentre && i == 1 && j == 1))
			{
				continue;
			}
			DrawTexture(Tex, DX[i], DY[j], DW, DH, SX[i] / TW, SY[j] / TH, (SX[i + 1] - SX[i]) / TW, (SY[j + 1] - SY[j]) / TH, Tint, BLEND_Translucent);
		}
	}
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

static TAutoConsoleVariable<int32> CVarZSMenuSquad(TEXT("zs.MenuSquad"), 1,
	TEXT("SEAL main menu: the squad list over the status line (1 = on)."));
static TAutoConsoleVariable<int32> CVarMenuPauseMission(TEXT("zs.Menu.PauseMission"), 1,
	TEXT("1947 (round 6): 1 = paused in a mission, a Bionic 47 panel under the rows says where it stands - the objective, the list with a lamp each, the time on the ground, the loot carried; 0 = the rows alone."));
static TAutoConsoleVariable<int32> CVarMenuMapLabels(TEXT("zs.Menu.MapLabels"), 1,
	TEXT("1947 war map (round 6): 1 = the territory names are placed after the marks and arrows, each on the first side of its mark clear of the other names and marks; 0 = the fixed sides of round 5 (names could overlap in the middle)."));
static TAutoConsoleVariable<int32> CVarZSMenuExtras(TEXT("zs.MenuExtras"), 0,
	TEXT("Main menu: 1 = also show the NEXT UP goals and the field report panels."));

static TAutoConsoleVariable<int32> CVarMenuHide(TEXT("zs.Menu.Hide"), 0, TEXT("1 = the menus draw nothing: the shot behind them alone (for looking at it)."));

void AZSHUD::DrawPauseMenu(float Scale)
{
	if (CVarMenuHide.GetValueOnGameThread() != 0) { return; }
	AZSPlayerController* PC = Cast<AZSPlayerController>(GetOwningPlayerController());
	const FZSMenuPage* Page = PC ? PC->GetTopMenu() : nullptr;
	if (!Page)
	{
		return;
	}
	if (ZSBunkerMenus::IsMilitary() && !ZSWar::IsOn())
	{
		DrawSealMenu(*Page, PC);
		return;
	}
	// Dark and quiet, one hot accent: near-black panels with thin steel borders, bone-white condensed capitals,
	// a burnt-orange selection bar that glides between rows, and the survivor card in the corner. Laid out on the
	// 1280 x 720 grid of the UI mockups (K = pixels per mockup pixel).
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float K = H / 720.f;
	// The SEAL game (zs.MilitaryFrontEnd): the same layout in field colours - near-black olive panels, cool white
	// capitals, olive-grey rules and one signal colour, desert sand, for the selection and the headings.
	const bool bMil = ZSBunkerMenus::IsMilitary();
	const FLinearColor Orange = bMil ? FLinearColor(FColor(226, 186, 102)) : FLinearColor(FColor(255, 106, 19));
	const FLinearColor Bone = bMil ? FLinearColor(FColor(228, 230, 223)) : FLinearColor(FColor(232, 226, 214));
	const FLinearColor Grey = bMil ? FLinearColor(FColor(152, 158, 146)) : FLinearColor(FColor(154, 160, 166));
	const FLinearColor DimGrey = bMil ? FLinearColor(FColor(98, 104, 94)) : FLinearColor(FColor(107, 113, 120));
	const FLinearColor Line = bMil ? FLinearColor(FColor(54, 60, 50)) : FLinearColor(FColor(42, 46, 51));
	const FLinearColor Ink = bMil ? FLinearColor(FColor(8, 9, 7)) : FLinearColor(FColor(10, 11, 12));
	const FLinearColor Gold(FColor(242, 193, 78));
	const FLinearColor PanelC = bMil ? FLinearColor(0.0058f, 0.0068f, 0.0050f, 0.84f) : FLinearColor(0.0062f, 0.0070f, 0.0080f, 0.86f);
	const bool bRoot = Page->bRoot;
	const bool bFront = PC->IsFrontEnd();
	// 1947 (zs.War): the same layout, the war's words.
	const bool bWarGame = bMil && ZSWar::IsOn();
	const FZSWarState* WarNow = bWarGame ? ZSWar::State(this) : nullptr;
	const EZSWarSide WarSide = WarNow ? static_cast<EZSWarSide>(WarNow->Side) : EZSWarSide::None;
	// 1947 in the Bionic 47 look (zs.Menu.B47): riveted brass-and-olive plates under the rows and cards, the logo on the main
	// menu, cream stencil capitals, the status line on a green CRT strip.
	const bool bB47 = bWarGame && IsB47Menu();
	const FLinearColor Cream(FColor(232, 214, 170)), CreamHi(FColor(255, 243, 212)), Amber(FColor(255, 176, 60)), Crt(FColor(110, 255, 120));
	// A Bionic 47 panel (the dialog plate: dark canvas in a brass-cornered steel frame) round a box, a little outside it.
	auto B47Panel = [this, K](float X, float Y, float PW, float PH, float A)
	{
		DrawNine(B47(TEXT("T_B47_Panel_Dialog")), X - 14.f * K, Y - 12.f * K, PW + 28.f * K, PH + 24.f * K, 118.f, 118.f, 118.f, 118.f, 0.17f * K, FLinearColor(1.f, 1.f, 1.f, A));
	};
	bool bBenchGun = false;   // a gun on the bench: the hints say it can be turned
	if (bFront)
	{
		for (TActorIterator<AZSStation> It(GetWorld()); It && !bBenchGun; ++It) { bBenchGun = It->HasWeaponPreview(); }
	}
	// The 1947 gunsmith's studio: its gun stands in the middle of the screen, so the list's dark backing stays off it.
	AZSStation* StudioBench = nullptr;
	if (bFront)
	{
		for (TActorIterator<AZSStation> It(GetWorld()); It; ++It) { if (It->IsStudio()) { StudioBench = *It; break; } }
	}
	const bool bStudioView = StudioBench && Page->bShowcase;

	// Text sized in mockup pixels (CSS font size).
	auto TS = [this, K](UFont* F, float Px)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(TEXT("Ag"), TW, TH, F, 1.f);
		return Px * 1.2f * K / FMath::Max(1.f, TH);
	};
	auto Spaced = [](const FString& S)
	{
		// Letter-spaced capitals: a space between letters, a wide gap between words.
		FString O;
		for (const TCHAR C : S)
		{
			if (C == TEXT(' ')) { O += TEXT("    "); continue; }
			O.AppendChar(C);
			O.AppendChar(TEXT(' '));
		}
		return O.TrimEnd();
	};
	auto Measure = [this](const FString& S, UFont* F, float Sc) { float TW = 0.f, TH = 0.f; GetTextSize(S, TW, TH, F, Sc); return FVector2D(TW, TH); };
	auto Wrap = [&Measure](const FString& Text, float MaxW, UFont* F, float Sc)
	{
		TArray<FString> Out, Paras;
		Text.ParseIntoArray(Paras, TEXT("\n"), false);
		for (const FString& Para : Paras)
		{
			if (Measure(Para, F, Sc).X <= MaxW)
			{
				Out.Add(Para);   // fits: keep its spacing as written (letter-spaced lines)
				continue;
			}
			TArray<FString> Words;
			Para.ParseIntoArray(Words, TEXT(" "), true);
			FString Cur;
			for (const FString& Wd : Words)
			{
				const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
				if (!Cur.IsEmpty() && Measure(Try, F, Sc).X > MaxW) { Out.Add(Cur); Cur = Wd; }
				else { Cur = Try; }
			}
			Out.Add(Cur);
		}
		return Out;
	};
	auto Frame = [this](float X, float Y, float FW, float FH, const FLinearColor& C, float T)
	{
		DrawRect(C, X, Y, FW, T);
		DrawRect(C, X, Y + FH - T, FW, T);
		DrawRect(C, X, Y, T, FH);
		DrawRect(C, X + FW - T, Y, T, FH);
	};
	auto WithA = [](FLinearColor C, float A) { C.A *= A; return C; };

	// Animation clock (real time: the pause menu stops game time). A new page slides in; the highlight glides.
	const double RealNow = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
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

	// ---- Backdrop: in a match the game dims behind; in the front-end the survivor shot stays, darkened on the left
	// (where the menu is) and along the bottom.
	if (!bFront)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, W, H);
	}
	else if (!bMil && !(Page->GridCols > 0 && !Page->bShowcase && !Page->bTurnSurvivor))
	{
		// Firelight from the street below, off to the right: a warm wash that breathes, under the ash and embers.
		const float Breath = 0.8f + 0.12f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 1.9f)
			+ 0.08f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 5.3f + 1.f);
		const int32 Bands = 28;
		for (int32 i = 0; i < Bands; ++i)
		{
			const float T = static_cast<float>(i) / Bands;
			const float Y0 = FMath::FloorToFloat(H - static_cast<float>(i + 1) / Bands * 0.42f * H), Y1 = FMath::FloorToFloat(H - static_cast<float>(i) / Bands * 0.42f * H);
			DrawRect(FLinearColor(1.f, 0.36f, 0.06f, 0.075f * Breath * FMath::Square(1.f - T)), W * 0.4f, Y0, W * 0.6f, Y1 - Y0);
		}
		DrawMenuAir(W, H, K, RealNow, 1.f);
	}
	{
		// Solid dark under the list, fading out across the detail card. (Strip edges land on whole pixels and never
		// overlap: an overlap of one pixel showed as a faint line down the screen at every strip.)
		const int32 Strips = 64;
		const float Reach = W * (bStudioView ? 0.3f : bFront ? 0.62f : 0.66f);
		for (int32 i = 0; i < Strips; ++i)
		{
			const float T = static_cast<float>(i) / Strips;
			const float A = (bStudioView ? 0.62f : (bFront && AZSRaidTerrain::IsSealTheatre()) ? 0.68f : 1.f) * (T < 0.45f ? 0.9f : 0.9f * FMath::Pow(1.f - (T - 0.45f) / 0.55f, 1.4f));
			const float XA = FMath::FloorToFloat(static_cast<float>(i) / Strips * Reach), XB = FMath::FloorToFloat(static_cast<float>(i + 1) / Strips * Reach);
			DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, A), XA, 0.f, XB - XA, H);
		}
		const int32 Rows = 24;
		for (int32 i = 0; i < Rows; ++i)
		{
			const float T = static_cast<float>(i) / Rows;
			const float YA = FMath::FloorToFloat(H - static_cast<float>(i + 1) / Rows * 0.2f * H), YB = FMath::FloorToFloat(H - static_cast<float>(i) / Rows * 0.2f * H);
			DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.5f * (1.f - T)), 0.f, YA, W, YB - YA);
		}
		if (bFront)
		{
			// The corners close in a little (top and right), so the eye stays on the survivor and the list.
			for (int32 i = 0; i < Rows; ++i)
			{
				const float T = static_cast<float>(i) / Rows;
				const float YA = FMath::FloorToFloat(static_cast<float>(i) / Rows * 0.16f * H), YB = FMath::FloorToFloat(static_cast<float>(i + 1) / Rows * 0.16f * H);
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.42f * FMath::Square(1.f - T)), 0.f, YA, W, YB - YA);
				const float XA = FMath::FloorToFloat(W - static_cast<float>(i + 1) / Rows * 0.12f * W), XB = FMath::FloorToFloat(W - static_cast<float>(i) / Rows * 0.12f * W);
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.34f * FMath::Square(1.f - T)), XA, 0.f, XB - XA, H);
			}
		}
	}

	if (Page->GridCols > 0 && !Page->bShowcase && !Page->bTurnSurvivor)
	{
		DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.55f * In), 0.f, 0.f, W, H);   // a collection page fills the screen: the scene behind steps back
	}
	// ---- Header: a letter-spaced kicker (where you are), the title, an orange rule and the subtitle.
	const float X0 = 64.f * K;
	float Y = 48.f * K;
	{
		FString Kicker = bWarGame ? TEXT("THE SECOND WAR FOR EUROPE") : bMil ? TEXT("NAVY SEAL OPERATIONS") : TEXT("ZOMBIESHOOTER");
		if (!bRoot)
		{
			Kicker = bWarGame ? TEXT("1947") : bMil ? TEXT("KESTREL") : TEXT("DEAD CITY");
			const TArray<FZSMenuPage>& Stack = PC->GetMenuStack();
			for (int32 i = 0; i < Stack.Num() - 1; ++i)
			{
				if (!Stack[i].bRoot && !Stack[i].Title.IsEmpty()) { Kicker += TEXT("  /  ") + Stack[i].Title.ToString().ToUpper(); }
			}
		}
		// 1947's main menu in the Bionic 47 look: the logo plate stands in for the kicker and the title.
		UTexture2D* const LogoTex = (bB47 && bRoot) ? B47(TEXT("T_B47_Logo")) : nullptr;
		if (LogoTex)
		{
			const float LW = 330.f * K, LH = LW * LogoTex->GetSizeY() / FMath::Max(1, LogoTex->GetSizeX());
			DrawTexture(LogoTex, X0 - 16.f * K - (1.f - In) * 40.f * K, 20.f * K, LW, LH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, In), BLEND_Translucent);
			Y = 20.f * K + LH + 4.f * K;
		}
		else
		{
		const float KS = TS(Cond, 13.f);
		float KX = X0 - (1.f - In) * 30.f * K;
		if (bMil)
		{
			// The team's mark before the kicker: two stacked chevrons in a frame (our own, not any unit's insignia).
			const float KH0 = Measure(TEXT("A"), Cond, KS).Y;
			const float MW = 15.f * K, MH = KH0, MX = KX, MY = Y;
			Frame(MX, MY - 1.f * K, MW, MH + 2.f * K, WithA(Orange, In), 1.f * K);
			for (int32 c = 0; c < 2; ++c)
			{
				const float CY0 = MY + MH * (0.38f + 0.3f * c);
				DrawLine(MX + 3.f * K, CY0 + 2.5f * K, MX + MW * 0.5f, CY0 - 1.5f * K, WithA(Orange, In), 1.5f * K);
				DrawLine(MX + MW * 0.5f, CY0 - 1.5f * K, MX + MW - 3.f * K, CY0 + 2.5f * K, WithA(Orange, In), 1.5f * K);
			}
			KX += MW + 9.f * K;
		}
		DrawText(Spaced(Kicker), WithA(Grey, In), KX, Y, Cond, KS);
		Y += Measure(TEXT("A"), Cond, KS).Y + 4.f * K;
		const FString Title = bRoot ? (bWarGame ? TEXT("1947") : bMil ? TEXT("KESTREL") : TEXT("DEAD CITY")) : Page->Title.ToString().ToUpper();
		const float TSz = TS(Cond, bRoot ? 64.f : 46.f);
		const float TX = X0 - (1.f - In) * 60.f * K;
		DrawText(Title, FLinearColor(0.f, 0.f, 0.f, 0.6f * In), TX + 2.f * K, Y + 2.f * K, Cond, TSz);
		DrawText(Title, WithA(bB47 ? Cream : Bone, In), TX, Y, Cond, TSz);
		Y += Measure(Title, Cond, TSz).Y + 4.f * K;
		DrawRect(bB47 ? Amber : Orange, X0, Y + 6.f * K, 40.f * K * In, 2.f * K);
		}
		FString WarSub;
		if (bWarGame)
		{
			if (WarSide == EZSWarSide::None || !WarNow)
			{
				WarSub = TEXT("CHOOSE YOUR SIDE");
			}
			else
			{
				int32 Held = 0;
				for (const ZSWar::FTerritory& T : ZSWar::Territories()) { Held += ZSWar::HolderOf(*WarNow, T.Id) == WarSide ? 1 : 0; }
				WarSub = FString::Printf(TEXT("%s  /  %d OF %d HELD  /  %d ORBS"), *ZSWar::SquadName(WarSide), Held, ZSWar::Territories().Num(), WarNow->Orbs);
			}
		}
		FString Sub = bRoot ? Spaced(bWarGame ? WarSub : bMil ? TEXT("TASK UNIT KESTREL  /  EASTERN AFGHANISTAN") : TEXT("ASHFORD QUARANTINE ZONE")) : Page->Subtitle.ToString().TrimStartAndEnd();
		Sub.ReplaceInline(TEXT("     "), TEXT("   "));
		if (!Sub.IsEmpty())
		{
			const float SS = TS(Cond, bRoot ? 12.f : 13.f);
			const TArray<FString> Lines = Wrap(Sub, 520.f * K, Cond, SS);
			const float LH = Measure(TEXT("A"), Cond, SS).Y;
			// (Round 6: in the Bionic 47 look the second line hangs under the first, from the rule's end and in its colour -
			// it went back to the margin in grey, under the rule, and read as a different thing: THE MARKET's credits line.)
			const bool bHang = bB47 && !bRoot && !LogoTex;
			for (int32 i = 0; i < Lines.Num() && i < 3; ++i)
			{
				DrawText(Lines[i], WithA(LogoTex ? Amber : ((i == 0 || bHang) && !bRoot ? (bB47 ? Cream : Bone) : Grey), In), X0 + ((i == 0 || bHang) && !LogoTex ? 52.f * K : 0.f), Y + (i == 0 ? -1.f * K : 2.f * K + i * LH), Cond, SS);
			}
			Y += FMath::Min(3, Lines.Num()) * LH + 6.f * K;
		}
		Y += 14.f * K;
	}

	if (Page->bGunBench)
	{
		// ---- 1947 gunsmith: the gun on the bench in the middle (the studio's own 3D gun, turned by the right stick or the
		// mouse), its parts called out round it - a box each, a line to the part on the gun - the gun's level and bars
		// bottom left, the highlighted part's words and CARRY IT bottom right.
		AZSWeaponBase* BGun = StudioBench ? StudioBench->GetPreviewWeapon() : nullptr;
		const FTransform GunXf = BGun ? BGun->GetWeaponSpaceToWorld() : FTransform::Identity;
		auto Seg = [this](const FVector2D& P0, const FVector2D& P1, const FLinearColor& C, float T)
		{
			FCanvasLineItem L(P0, P1);
			L.SetColor(C);
			L.LineThickness = T;
			Canvas->DrawItem(L);
		};
		struct FCall { int32 Item = 0; FVector2D At = FVector2D::ZeroVector; bool bSeen = false; };
		TArray<FCall> CallRows[2];
		const FZSMenuItem* Button = nullptr;
		int32 PerksOn = 0, Perks = 0;
		for (int32 i = 0; i < Page->Items.Num(); ++i)
		{
			const FZSMenuItem& It = Page->Items[i];
			if (It.Callout < 1 || It.Callout > 2)
			{
				if (!Button) { Button = &It; }
				continue;
			}
			if (!It.bEnabled && !It.Tag.IsEmpty())
			{
				++Perks;
				PerksOn += It.Tag.ToString() != TEXT("LOCKED") ? 1 : 0;
			}
			FCall C;
			C.Item = i;
			if (BGun && Canvas)
			{
				const FVector S = Canvas->Project(GunXf.TransformPosition(It.GunPoint));
				C.At = FVector2D(S.X, S.Y);
				C.bSeen = S.Z > 0.f;
			}
			CallRows[It.Callout - 1].Add(C);
		}
		// (K: pixels per 1280 x 720 mockup pixel. Round 6: the Bionic 47 tag plates are a little bigger - their octagon
		// takes the icon's room - and the lower row spreads to fit them.)
		const float BoxW = (bB47 ? 214.f : 190.f) * K, BoxH = (bB47 ? 50.f : 44.f) * K;
		const float CallY[2] = { 168.f * K, H * (bB47 ? 0.595f : 0.605f) };   // (the lower row ends above the panels in the corners)
		const float LowSpan = (bB47 ? 350.f : 310.f) * K;
		const float SpanL[2] = { W * 0.5f - 390.f * K, W * 0.5f - LowSpan }, SpanR[2] = { W * 0.5f + 390.f * K, W * 0.5f + LowSpan };
		const float SlotS = TS(Cond, 11.f), SlotH = Measure(TEXT("A"), Cond, SlotS).Y;
		for (int32 r = 0; r < 2; ++r)
		{
			TArray<FCall>& Row = CallRows[r];
			// In the gun's own order, butt to muzzle (stable while it turns).
			Row.Sort([Page](const FCall& A, const FCall& B) { return Page->Items[A.Item].GunPoint.X < Page->Items[B.Item].GunPoint.X; });
			const int32 N = Row.Num();
			for (int32 c = 0; c < N; ++c)
			{
				const FCall& C = Row[c];
				const FZSMenuItem& It = Page->Items[C.Item];
				const bool bSel = C.Item == Page->Index;
				const bool bLocked = It.Tag.ToString() == TEXT("LOCKED");
				const float CIn = EaseOut((Age - 0.06f - (r * 3 + c) * 0.04f) / 0.25f);
				const float BX = FMath::Lerp(SpanL[r], SpanR[r], N > 1 ? (c + 0.5f) / N : 0.5f) - BoxW * 0.5f;
				const float BY = CallY[r] + (1.f - CIn) * (r == 0 ? -18.f : 18.f) * K;
				if (C.bSeen)
				{
					// The line: straight out of the box, then to the part, with a ring and a dot on it.
					const FVector2D From(BX + BoxW * 0.5f, r == 0 ? BY + BoxH : BY);
					const FVector2D Knee(From.X, From.Y + (r == 0 ? 16.f : -16.f) * K);
					const FLinearColor LC = WithA(bSel ? Amber : FLinearColor(Cream.R, Cream.G, Cream.B, 0.42f), CIn);
					const float LT = (bSel ? 2.f : 1.2f) * K;
					Seg(From, Knee, LC, LT);
					Seg(Knee, C.At, LC, LT);
					DrawRect(LC, C.At.X - 2.5f * K, C.At.Y - 2.5f * K, 5.f * K, 5.f * K);
					Frame(C.At.X - 7.f * K, C.At.Y - 7.f * K, 14.f * K, 14.f * K, LC, 1.f * K);
				}
				// (Round 6: in the Bionic 47 look each callout is the pack's tag plate - the icon in its brass octagon, the words on
				// its olive plate - lit when highlighted, a shade down when not; the flat box stays for the other looks.)
				UTexture2D* const CallTag = bB47 ? B47(TEXT("T_B47_Info_Tag")) : nullptr;
				const float TagK = BoxH / 277.f;
				if (CallTag)
				{
					if (bSel)
					{
						DrawRect(WithA(Amber, 0.2f * CIn), BX - 5.f * K, BY - 4.f * K, BoxW + 10.f * K, BoxH + 8.f * K);
					}
					const float TL = (bSel ? 1.f : 0.66f) * (bLocked ? 0.8f : 1.f);
					DrawNine(CallTag, BX, BY, BoxW, BoxH, 300.f, 138.5f, 130.f, 138.5f, TagK, FLinearColor(TL, TL, TL, CIn));
				}
				else
				{
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, (bSel ? 0.9f : 0.72f) * CIn), BX, BY, BoxW, BoxH);
				Frame(BX, BY, BoxW, BoxH, WithA(bSel ? Amber : FLinearColor(Cream.R, Cream.G, Cream.B, 0.26f), CIn), (bSel ? 2.f : 1.f) * K);
				if (bSel)
				{
					DrawRect(WithA(Amber, CIn), BX, BY, 4.f * K, BoxH);
				}
				}
				// The icon in a dark well: the reticle, the finish, the perk (a padlock while the gun's level is short of it).
				// (On the tag plate: in its octagon.)
				const float IS = CallTag ? BoxH * 0.5f : BoxH - 12.f * K;
				const float IX = CallTag ? BX + 143.f * TagK - IS * 0.5f : BX + 8.f * K, IY = CallTag ? BY + (BoxH - IS) * 0.5f : BY + 6.f * K;
				if (!CallTag)
				{
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * CIn), IX - 2.f * K, IY - 2.f * K, IS + 4.f * K, IS + 4.f * K);
				}
				if (UTexture2D* Ico = GetMenuImage(It.Icon))
				{
					const float IA = static_cast<float>(Ico->GetSizeX()) / FMath::Max(1, Ico->GetSizeY());
					float DW = IS, DH = IS / IA;
					if (DH > IS) { DH = IS; DW = IS * IA; }
					const float IL = bLocked ? 0.5f : 1.f;
					DrawTexture(Ico, IX + (IS - DW) * 0.5f, IY + (IS - DH) * 0.5f, DW, DH, 0.f, 0.f, 1.f, 1.f, FLinearColor(IL, IL, IL, CIn), BLEND_Translucent);
				}
				// The words: which part (small, spaced), and what is on it (big).
				const float TX = CallTag ? BX + 300.f * TagK + 5.f * K : IX + IS + 9.f * K;
				const float TW = CallTag ? BX + BoxW - 130.f * TagK - TX - 12.f * K : BX + BoxW - TX - 16.f * K;
				const float TY0 = BY + (CallTag ? 7.f : 5.f) * K;   // (on the plate: below its brass top edge)
				DrawText(Spaced(It.Label.ToString().ToUpper()), WithA(bSel ? Amber : (CallTag ? FLinearColor(Amber.R, Amber.G, Amber.B, 0.75f) : Grey), CIn), TX, TY0, Cond, SlotS);
				FString V = It.Value.ToString().ToUpper();
				float VS = TS(Cond, 17.f);
				const float VW0 = Measure(V, Cond, VS).X;
				if (VW0 > TW && TW > 20.f * K) { VS *= FMath::Max(0.72f, TW / VW0); }
				while (V.Len() > 3 && Measure(V, Cond, VS).X > TW) { V = V.LeftChop(2) + TEXT("."); }
				DrawText(V, FLinearColor(0.f, 0.f, 0.f, 0.8f * CIn), TX + 1.f * K, TY0 + 2.f * K + SlotH + 1.f * K, Cond, VS);
				DrawText(V, WithA(bLocked ? (CallTag ? FLinearColor(0.5f, 0.48f, 0.42f, 1.f) : DimGrey) : (bSel ? CreamHi : Cream), CIn), TX, TY0 + 1.f * K + SlotH, Cond, VS);
				// Top right: a + where there is a choice to make; a lamp where a perk is fitted.
				// (On the tag plate: inside its olive plate, clear of the riveted end.)
				const float MarkX = CallTag ? BX + BoxW - 130.f * TagK - 9.f * K : BX + BoxW - 12.f * K;
				if (It.bEnabled)
				{
					const float PS = TS(Cond, 15.f);
					DrawText(TEXT("+"), WithA(Amber, CIn), MarkX, BY + (CallTag ? 4.f : 1.f) * K, Cond, PS);
				}
				else if (It.Accent.A > 0.f)
				{
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f * CIn), MarkX, BY + (CallTag ? 8.f : 5.f) * K, 7.f * K, 7.f * K);
					DrawRect(WithA(It.Accent, CIn), MarkX + 1.f * K, BY + (CallTag ? 9.f : 6.f) * K, 5.f * K, 5.f * K);
				}
			}
		}
		// ---- Bottom left: the gun's level and experience, its perks, its bars (the highlighted part's gain in green).
		const FZSMenuItem* SelIt = Page->Items.IsValidIndex(Page->Index) ? &Page->Items[Page->Index] : nullptr;
		// (Bionic 47: its riveted frame reaches 9 pixels past the panel - clear of the keys along the bottom and the status plate.)
		const float PanW = 280.f * K, PanPad = 12.f * K, PanH = (bB47 ? 179.f : 190.f) * K;
		const float PanY = H - (bB47 ? 57.f : 46.f) * K - PanH;
		{
			const float PX = X0, PY = PanY + (1.f - In) * 30.f * K;
			if (bB47)
			{
				B47Panel(PX, PY, PanW, PanH, In);   // (round 6: the pack's riveted panel, as the menus' cards)
			}
			else
			{
			DrawRect(WithA(PanelC, In), PX, PY, PanW, PanH);
			Frame(PX, PY, PanW, PanH, WithA(Line, In), 1.f * K);
			DrawRect(WithA(Amber, In), PX - 1.f * K, PY - 1.f * K, 28.f * K, 2.f * K);
			}
			float IY = PY + PanPad;
			const FName Gun = BGun ? BGun->ItemId : NAME_None;
			int32 Into = 0, Need = 0, GLv = 1;
			if (WarNow && !Gun.IsNone())
			{
				ZSWarProgress::GunLevelProgress(*WarNow, Gun, Into, Need);
				GLv = ZSWarProgress::GunLevel(*WarNow, Gun);
			}
			const float LvS = TS(Cond, 17.f), SmS = TS(Cond, 11.f);
			const FString LvT = FString::Printf(TEXT("GUN LEVEL %d"), GLv);
			DrawText(LvT, WithA(Cream, In), PX + PanPad, IY, Cond, LvS);
			const FString XpT = GLv >= ZSWarProgress::MaxGunLevel ? FString(TEXT("TOP")) : FString::Printf(TEXT("%d / %d XP"), Into, Need);
			DrawText(XpT, WithA(Amber, In), PX + PanW - PanPad - Measure(XpT, Cond, SmS).X, IY + 6.f * K, Cond, SmS);
			IY += Measure(TEXT("A"), Cond, LvS).Y + 4.f * K;
			const float XpW = PanW - PanPad * 2.f;
			DrawRect(WithA(Line, In), PX + PanPad, IY, XpW, 4.f * K);
			DrawRect(WithA(Amber, In), PX + PanPad, IY, XpW * (Need > 0 ? FMath::Clamp(static_cast<float>(Into) / Need, 0.f, 1.f) : 1.f), 4.f * K);
			IY += 10.f * K;
			// Perks: a pip each, lit when fitted.
			DrawText(FString::Printf(TEXT("PERKS  %d / %d"), PerksOn, Perks), WithA(Grey, In), PX + PanPad, IY, Cond, SmS);
			for (int32 p = 0; p < Perks; ++p)
			{
				const float PipX = PX + PanW - PanPad - (Perks - p) * 12.f * K;
				DrawRect(WithA(Line, In), PipX, IY + 1.f * K, 8.f * K, 8.f * K);
				if (p < PerksOn) { DrawRect(WithA(Amber, In), PipX + 1.5f * K, IY + 2.5f * K, 5.f * K, 5.f * K); }
			}
			IY += Measure(TEXT("A"), Cond, SmS).Y + 6.f * K;
			if (SelIt && SelIt->Stats.Num() > 0)
			{
				const FLinearColor Gain(FColor(111, 191, 74)), Loss(FColor(217, 70, 43));
				const float BarRow = 16.f * K, LabelW = 70.f * K;
				const float TrackX = PX + PanPad + LabelW, TrackW = PanW - PanPad * 2.f - LabelW, TrackH = 5.f * K;
				const float Grow = EaseOut((Age - 0.08f) / 0.35f);
				for (const FZSMenuItem::FStat& St : SelIt->Stats)
				{
					const float LH2 = Measure(TEXT("A"), Cond, SmS).Y;
					DrawText(St.Label, WithA(Grey, In), PX + PanPad, IY + (BarRow - LH2) * 0.5f - 2.f * K, Cond, SmS);
					const float BY = IY + (BarRow - TrackH) * 0.5f - 1.f * K;
					DrawRect(WithA(Line, In), TrackX, BY, TrackW, TrackH);
					const float Vv = FMath::Clamp(St.Value, 0.f, 1.f) * Grow;
					if (St.Base >= 0.f && FMath::Abs(St.Value - St.Base) > 0.005f)
					{
						const float B = FMath::Clamp(St.Base, 0.f, 1.f) * Grow;
						const float Lo = FMath::Min(Vv, B), Hi = FMath::Max(Vv, B);
						DrawRect(WithA(Cream, In), TrackX, BY, TrackW * Lo, TrackH);
						DrawRect(WithA(St.Value > St.Base ? Gain : Loss, In), TrackX + TrackW * Lo, BY, TrackW * (Hi - Lo), TrackH);
					}
					else
					{
						DrawRect(WithA(Cream, In), TrackX, BY, TrackW * Vv, TrackH);
					}
					for (int32 t = 1; t < 5; ++t)
					{
						DrawRect(WithA(PanelC, In), TrackX + TrackW * t / 5.f - 0.5f * K, BY, 1.f * K, TrackH);
					}
					IY += BarRow;
				}
			}
		}
		// ---- Bottom right: CARRY IT, and the highlighted part's words.
		{
			const float PX = W - 56.f * K - PanW + (1.f - In) * 30.f * K, PY = PanY;
			float IY = PY;
			if (Button)
			{
				const bool bSelB = SelIt == Button;
				const float BH2 = (bB47 ? 34.f : 30.f) * K;
				// (Round 6, Bionic 47: the pack's button, brass-lit when highlighted, as the list's rows.)
				UTexture2D* const BtnTex = bB47 ? B47(bSelB ? TEXT("T_B47_Button_Hovered") : (Button->bEnabled ? TEXT("T_B47_Button_Normal") : TEXT("T_B47_Button_Disabled"))) : nullptr;
				if (BtnTex)
				{
					const float BL2 = bSelB ? 0.95f + 0.05f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 3.f) : 0.74f;
					DrawNine(BtnTex, PX, IY, PanW, BH2, 150.f, 0.f, 150.f, 0.f, BH2 / FMath::Max(1, BtnTex->GetSizeY()), FLinearColor(BL2, BL2, BL2, In));
				}
				else
				{
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.85f * In), PX, IY, PanW, BH2);
				if (bSelB) { DrawRect(WithA(Amber, In), PX, IY, PanW, BH2); }
				Frame(PX, IY, PanW, BH2, WithA(bSelB ? Amber : FLinearColor(Cream.R, Cream.G, Cream.B, 0.35f), In), (bSelB ? 2.f : 1.f) * K);
				}
				const FString BL = Button->Label.ToString().ToUpper();
				const float BS = TS(Cond, 16.f);
				const FVector2D BM = Measure(BL, Cond, BS);
				const FLinearColor BtnC = BtnTex ? (Button->bEnabled ? (bSelB ? CreamHi : Cream) : FLinearColor(0.42f, 0.4f, 0.35f, 1.f)) : (bSelB ? Ink : (Button->bEnabled ? Cream : DimGrey));
				const float BTX = PX + (BtnTex ? 22.f : 12.f) * K;
				if (BtnTex) { DrawText(BL, FLinearColor(0.f, 0.f, 0.f, 0.8f * In), BTX + 1.5f * K, IY + (BH2 - BM.Y) * 0.5f + 1.5f * K, Cond, BS); }
				DrawText(BL, WithA(BtnC, In), BTX, IY + (BH2 - BM.Y) * 0.5f, Cond, BS);
				const FString BV = Button->Value.ToString().ToUpper();
				if (!BV.IsEmpty())
				{
					const float VS2 = TS(Cond, 12.f);
					DrawText(BV, WithA(BtnTex ? (bSelB ? CreamHi : Amber) : (bSelB ? Ink : Amber), In), PX + PanW - (BtnTex ? 24.f : 12.f) * K - Measure(BV, Cond, VS2).X, IY + (BH2 - Measure(BV, Cond, VS2).Y) * 0.5f, Cond, VS2);
				}
				IY += BH2 + (bB47 ? 12.f : 7.f) * K;
			}
			const float DH = PY + PanH - IY;
			if (bB47)
			{
				B47Panel(PX, IY, PanW, DH, In);
			}
			else
			{
			DrawRect(WithA(PanelC, In), PX, IY, PanW, DH);
			Frame(PX, IY, PanW, DH, WithA(Line, In), 1.f * K);
			}
			if (SelIt)
			{
				FString Head, Text = SelIt->Detail.ToString();
				if (!Text.Split(TEXT("\n"), &Head, &Text)) { Head = Text; Text.Reset(); }
				const float HS = TS(Cond, 15.f);
				float BS = TS(Body, 12.f);
				float TY = IY + 9.f * K;
				DrawText(Head.ToUpper(), WithA(Amber, In), PX + PanPad, TY, Cond, HS);
				TY += Measure(TEXT("A"), Cond, HS).Y + 6.f * K;
				// (Words too many for the card: a size smaller, rather than losing the last line.)
				if (Wrap(Text.TrimStart(), PanW - PanPad * 2.f, Body, BS).Num() * Measure(TEXT("A"), Body, BS).Y * 1.12f > IY + DH - 8.f * K - TY)
				{
					BS *= 0.88f;
				}
				const float BLH = Measure(TEXT("A"), Body, BS).Y * 1.12f;
				for (const FString& Ln : Wrap(Text.TrimStart(), PanW - PanPad * 2.f, Body, BS))
				{
					if (TY + BLH > IY + DH - 8.f * K) { break; }
					DrawText(Ln, WithA(Ln.IsEmpty() ? Grey : (bB47 ? Cream : Bone), In), PX + PanPad, TY, Body, BS);
					TY += BLH;
				}
			}
		}
	}
	else if (Page->GridCols <= 0)

	{
		// ---- The list.
		const float ListX = X0;
		const float ListW = (bRoot ? (bB47 ? 330.f : 300.f) : 450.f) * K;
		const float RowH = (bB47 ? (bRoot ? 44.f : 37.f) : (bRoot ? 35.f : 34.f)) * K;
		const float ListTop = FMath::Max(bRoot ? 196.f * K : 176.f * K, Y);
		const float LabelS = TS(Cond, bRoot ? 22.f : 19.f);
		const float ValueS = TS(Cond, bRoot ? 15.f : 15.f);
		const float LabelH = Measure(TEXT("A"), Cond, LabelS).Y;
		const float ValueH = Measure(TEXT("A"), Cond, ValueS).Y;
		const int32 MaxRows = FMath::Max(4, FMath::FloorToInt((H - 120.f * K - ListTop) / RowH));
		const int32 First = FMath::Clamp(Page->Index - MaxRows / 2, 0, FMath::Max(0, Page->Items.Num() - MaxRows));
		const int32 Last = FMath::Min(Page->Items.Num(), First + MaxRows);
		// The SEAL game's main menu leads with its operation: the first row is a picture card, not a line of text.
		const bool bFeature = bMil && bRoot && First == 0 && Page->Items.Num() > 0 && !Page->Items[0].Image.IsEmpty();
		const float FeatH = 112.f * K;
		// Row tops (gaps make them uneven).
		TArray<float> RowY;
		{
			float RY = ListTop;
			for (int32 i = First; i < Last; ++i)
			{
				if (Page->Items[i].bGapBefore && i > First) { RY += 13.f * K; }
				RowY.Add(RY);
				RY += (bFeature && i == 0) ? FeatH + 10.f * K : RowH;
			}
		}
		// Bionic 47: every row on a riveted plate (olive; grey steel when it can't be chosen), under the highlight. The
		// plate is stretched along its length only: its riveted ends keep their shape.
		const float PlateInset = 3.f * K, PlateH = RowH - 2.f * PlateInset;
		auto RowPlate = [&](const TCHAR* Name, float PX, float PY, float PW, float A, float Lum)
		{
			if (UTexture2D* P = B47(Name))
			{
				DrawNine(P, PX, PY + PlateInset - 1.f * K, PW, PlateH, 150.f, 0.f, 150.f, 0.f, PlateH / FMath::Max(1, P->GetSizeY()), FLinearColor(Lum, Lum, Lum, A));
			}
		};
		if (bB47)
		{
			for (int32 i = First; i < Last; ++i)
			{
				if (bFeature && i == 0) { continue; }
				const float PIn = EaseOut((Age - 0.03f - (i - First) * 0.03f) / 0.2f);
				const bool bOn = Page->Items[i].bEnabled;
				RowPlate(bOn ? TEXT("T_B47_Button_Normal") : TEXT("T_B47_Button_Disabled"), ListX - (1.f - PIn) * 36.f * K, RowY[i - First], ListW, 0.96f * PIn, bOn ? 0.74f : 0.55f);
			}
		}
		if (Page->Items.IsValidIndex(Page->Index) && Page->Index >= First && Page->Index < Last)
		{
			const float TargetY = RowY[Page->Index - First];
			MenuSelY = MenuSelY < 0.f ? TargetY : MenuSelY + (TargetY - MenuSelY) * FMath::Min(1.f, MenuDt * 22.f);
			const float SelIn = EaseOut((Age - 0.05f) / 0.22f);
			if (bB47)
			{
				// Bionic 47: the brass-edged plate glides to the row.
				const float Glow = 0.93f + 0.07f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 3.f);
				RowPlate(TEXT("T_B47_Button_Hovered"), ListX, MenuSelY, ListW, SelIn, Glow);
			}
			else if (!(bFeature && Page->Index == 0))   // (the card lights itself)
			{
			DrawRect(WithA(Orange, SelIn), ListX, MenuSelY, ListW * SelIn, RowH - 2.f * K);
			{
				// A sheen crosses the bar, then it rests: the one moving thing your eye is already on.
				const float Sweep = FMath::Fmod(static_cast<float>(RealNow) * 0.4f, 1.7f);
				if (Sweep < 1.f && SelIn > 0.99f)
				{
					// Twelve thin strips, brightest in the middle: a soft-edged band, not a block.
					const float SW = 84.f * K, SX = ListX + Sweep * (ListW + SW) - SW, Strip = SW / 12.f;
					for (int32 s = 0; s < 12; ++s)
					{
						const float A0 = FMath::Max(SX + s * Strip, ListX), A1 = FMath::Min(SX + (s + 1) * Strip + 0.5f, ListX + ListW);
						if (A1 > A0)
						{
							DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.22f * FMath::Sin(Sweep * PI) * FMath::Sin((s + 0.5f) / 12.f * PI)), A0, MenuSelY, A1 - A0, RowH - 2.f * K);
						}
					}
				}
			}
			// A notch on the right end: "select to go in".
			const float NX = ListX + ListW * SelIn - 16.f * K, NY = MenuSelY + RowH * 0.5f - 1.f * K;
			DrawTri(FVector2D(NX, NY - 5.f * K), FVector2D(NX + 6.f * K, NY), FVector2D(NX, NY + 5.f * K), WithA(Ink, SelIn));
			}
		}
		for (int32 i = First; i < Last; ++i)
		{
			const FZSMenuItem& Item = Page->Items[i];
			const bool bSel = i == Page->Index;
			const float Top = RowY[i - First];
			if (Item.bGapBefore && i > First)
			{
				DrawRect(Line, ListX + 14.f * K, Top - 7.f * K, ListW - 28.f * K, 1.f * K);
			}
			const float RowIn = EaseOut((Age - 0.03f - (i - First) * 0.03f) / 0.2f);
			const float RX = ListX + (bB47 ? 30.f : 14.f) * K - (1.f - RowIn) * 36.f * K;
			if (bFeature && i == 0)
			{
				// The operation's picture, cropped to the card, darkened toward the words; framed in the signal colour
				// when it's the one chosen.
				const float CX0 = ListX - (1.f - RowIn) * 36.f * K;
				if (UTexture2D* Pic = GetMenuImage(Item.Image))
				{
					const float PicAspect = static_cast<float>(Pic->GetSizeX()) / FMath::Max(1, Pic->GetSizeY());
					const float CardAspect = ListW / FeatH;
					const float VL = FMath::Clamp(PicAspect / CardAspect, 0.1f, 1.f);
					const float Lum = (bSel ? 1.f : 0.55f) * RowIn;
					DrawTexture(Pic, CX0, Top, ListW, FeatH, 0.f, 0.5f - VL * 0.5f, 1.f, VL, FLinearColor(Lum, Lum, Lum, 1.f), BLEND_Opaque);
				}
				for (int32 b = 0; b < 16; ++b)
				{
					const float T = static_cast<float>(b) / 16.f;
					DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.82f * T * T * RowIn), CX0, Top + FeatH * T, ListW, FeatH / 16.f + 0.5f);
				}
				Frame(CX0, Top, ListW, FeatH, WithA(bSel ? Orange : Line, RowIn), (bSel ? 2.f : 1.f) * K);
				if (bSel)
				{
					DrawRect(WithA(Orange, RowIn), CX0, Top + FeatH - 4.f * K, ListW, 4.f * K);
				}
				const float TagS = TS(Cond, 11.f), BigS = TS(Cond, 30.f);
				const FString Tag = Spaced(TEXT("NEXT OPERATION"));
				const float TagW = Measure(Tag, Cond, TagS).X + 12.f * K, TagH = Measure(TEXT("A"), Cond, TagS).Y + 4.f * K;
				DrawRect(WithA(bSel ? Orange : FLinearColor(Ink.R, Ink.G, Ink.B, 0.8f), RowIn), CX0 + 10.f * K, Top + 10.f * K, TagW, TagH);
				DrawText(Tag, WithA(bSel ? Ink : Bone, RowIn), CX0 + 16.f * K, Top + 12.f * K, Cond, TagS);
				const FString Big = Item.Label.ToString().ToUpper();
				const float BigH = Measure(TEXT("A"), Cond, BigS).Y;
				DrawText(Big, FLinearColor(0.f, 0.f, 0.f, 0.6f * RowIn), CX0 + 15.f * K, Top + FeatH - BigH - 9.f * K, Cond, BigS);
				DrawText(Big, WithA(Bone, RowIn), CX0 + 14.f * K, Top + FeatH - BigH - 10.f * K, Cond, BigS);
				const FString Sub = Spaced(Item.Value.ToString().ToUpper());
				const float SubS = TS(Cond, 12.f);
				DrawText(Sub, WithA(bSel ? Orange : Grey, RowIn), CX0 + 15.f * K, Top + FeatH - BigH - 10.f * K - Measure(TEXT("A"), Cond, SubS).Y + 2.f * K, Cond, SubS);
				continue;
			}
			// On the orange bar: dark text (faded when the row can't be chosen). Elsewhere: bone, grey for the
			// main menu's OPTIONS / QUIT, dim grey when it can't be chosen.
			FLinearColor C = bSel ? (Item.bEnabled ? Ink : FLinearColor(Ink.R, Ink.G, Ink.B, 0.5f))
				: (!Item.bEnabled ? DimGrey : ((bRoot && i >= Page->Items.Num() - 2) ? Grey : Bone));
			if (bB47)
			{
				C = !Item.bEnabled ? FLinearColor(0.36f, 0.35f, 0.31f, 1.f) : (bSel ? CreamHi : Cream);
			}
			// Bionic 47: the row's icon in a dark well at the plate's right end (the value moves left of it).
			float IconW = 0.f;
			if (bB47 && !Item.Icon.IsEmpty())
			{
				if (UTexture2D* Ico = GetMenuImage(Item.Icon))
				{
					const float IS = PlateH - 12.f * K;
					const float IX = ListX + ListW - 24.f * K - IS - (1.f - RowIn) * 36.f * K, IY = Top + PlateInset - 1.f * K + (PlateH - IS) * 0.5f;
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.42f * RowIn), IX - 2.f * K, IY - 2.f * K, IS + 4.f * K, IS + 4.f * K);
					const float IL = Item.bEnabled ? (bSel ? 1.f : 0.8f) : 0.45f;
					DrawTexture(Ico, IX, IY, IS, IS, 0.f, 0.f, 1.f, 1.f, FLinearColor(IL, IL, IL, RowIn), BLEND_Translucent);
					IconW = IS + 10.f * K;
				}
			}
			const FString V = Item.Value.ToString().ToUpper();
			const float VW = V.IsEmpty() ? 0.f : Measure(V, Cond, ValueS).X;
			// The label never runs into the value: it shrinks (to 3/4 size), then is cut short with "...".
			FString L = Item.Label.ToString().ToUpper();
			float LS = LabelS;
			{
				const float Avail = ListW - (bB47 ? 30.f + IconW / K : 14.f) * K - (V.IsEmpty() ? (bSel ? 34.f : 14.f) * K : VW + (bSel ? 28.f : 14.f) * K + 14.f * K);
				const float LW = Measure(L, Cond, LabelS).X;
				if (LW > Avail && Avail > 40.f * K)
				{
					LS = TS(Cond, (bRoot ? 22.f : 19.f) * FMath::Max(0.75f, Avail / LW));
					if (Measure(L, Cond, LS).X > Avail)
					{
						FString Cut = L;
						while (Cut.Len() > 3 && Measure(Cut + TEXT("..."), Cond, LS).X > Avail) { Cut.LeftChopInline(1); }
						L = Cut.TrimEnd() + TEXT("...");
					}
				}
			}
			const float LH3 = Measure(TEXT("A"), Cond, LS).Y;
			if (bB47)
			{
				DrawText(L, FLinearColor(0.f, 0.f, 0.f, 0.8f * RowIn), RX + 1.5f * K, Top + (RowH - 2.f * K - LH3) * 0.5f + 1.5f * K, Cond, LS);
			}
			DrawText(L, WithA(C, RowIn), RX, Top + (RowH - 2.f * K - LH3) * 0.5f, Cond, LS);
			if (Item.Accent.A > 0.f && !bSel)
			{
				if (bB47)
				{
					// Bionic 47: a small lamp in the plate's colour, left of the words (a bar there read as a letter I).
					const float LS2 = 7.f * K, LX2 = ListX + 17.f * K, LY2 = Top + (RowH - 2.f * K - LS2) * 0.5f;
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f * RowIn), LX2 - 1.f * K, LY2 - 1.f * K, LS2 + 2.f * K, LS2 + 2.f * K);
					DrawRect(WithA(Item.Accent, RowIn), LX2, LY2, LS2, LS2);
				}
				else
				{
					DrawRect(WithA(Item.Accent, RowIn), ListX + 2.f * K, Top + 7.f * K, 3.f * K, RowH - 16.f * K);
				}
			}
			if (!V.IsEmpty())
			{
				FLinearColor VC = bSel ? (Item.bEnabled ? Ink : FLinearColor(Ink.R, Ink.G, Ink.B, 0.5f))
					: (!Item.bEnabled ? DimGrey : (Item.Accent.A > 0.f ? Item.Accent : Grey));
				if (bB47)
				{
					VC = !Item.bEnabled ? FLinearColor(0.36f, 0.35f, 0.31f, 1.f) : (Item.Accent.A > 0.f ? Item.Accent : (bSel ? CreamHi : Amber));
				}
				const float VX = bB47 ? ListX + ListW - VW - 30.f * K - IconW : ListX + ListW - VW - (bSel ? 28.f : 14.f) * K;
				if (bB47)
				{
					DrawText(V, FLinearColor(0.f, 0.f, 0.f, 0.8f * RowIn), VX + 1.5f * K, Top + (RowH - 2.f * K - ValueH) * 0.5f + 1.5f * K, Cond, ValueS);
				}
				DrawText(V, WithA(VC, RowIn), VX, Top + (RowH - 2.f * K - ValueH) * 0.5f, Cond, ValueS);
			}
		}
		if (Page->Items.Num() > MaxRows && RowY.Num() > 0)
		{
			DrawText(FString::Printf(TEXT("%d / %d"), Page->Index + 1, Page->Items.Num()), Grey, ListX + 14.f * K, RowY.Last() + RowH + 4.f * K, Cond, TS(Cond, 12.f));
		}

		// ---- The theatre map (the SEAL game's OPERATIONS): Southwest Asia under the list, a mark for each operation.
		if (Page->bTheatreMap && RowY.Num() > 0)
		{
			const float MX = ListX, MW = ListW;
			const float MY = RowY.Last() + RowH + 22.f * K;
			const float MH = FMath::Min(H - 86.f * K - MY, MW * 0.6f);
			if (MH > 120.f * K)
			{
				const float A = In;
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.78f * A), MX, MY, MW, MH);
				// Equirectangular, squeezed by cos(30 degrees); the box shows 41..71.5 E, 22.5..37.5 N, centred.
				const double Lon0 = 41.0, Lon1 = 71.5, Lat0 = 22.5, Lat1 = 37.5, Sq = 0.866;
				const float HeadH = 22.f * K;
				const float BoxX = MX + 6.f * K, BoxY = MY + HeadH, BoxW = MW - 12.f * K, BoxH = MH - HeadH - 8.f * K;
				const float Sc = FMath::Min(BoxW / static_cast<float>((Lon1 - Lon0) * Sq), BoxH / static_cast<float>(Lat1 - Lat0));
				const float OX = BoxX + (BoxW - static_cast<float>((Lon1 - Lon0) * Sq) * Sc) * 0.5f;
				const float OY = BoxY + (BoxH - static_cast<float>(Lat1 - Lat0) * Sc) * 0.5f;
				auto At = [=](double Lat, double Lon) { return FVector2D(OX + static_cast<float>((Lon - Lon0) * Sq) * Sc, OY + static_cast<float>(Lat1 - Lat) * Sc); };
				auto Line2 = [this](const FVector2D& P0, const FVector2D& P1, const FLinearColor& C, float T)
				{
					FCanvasLineItem L(P0, P1);
					L.SetColor(C);
					L.LineThickness = T;
					Canvas->DrawItem(L);
				};
				// Grid: every 5 degrees, with its numbers on the edge.
				const float GS = TS(Cond, 9.f);
				for (int32 Lon = 45; Lon <= 70; Lon += 5)
				{
					const FVector2D T0 = At(Lat1, Lon), T1 = At(Lat0, Lon);
					Line2(T0, T1, WithA(Line, 0.7f * A), 1.f);
					DrawText(FString::Printf(TEXT("%dE"), Lon), WithA(DimGrey, A), T0.X + 3.f * K, T0.Y + 1.f * K, Cond, GS);
				}
				for (int32 Lat = 25; Lat <= 35; Lat += 5)   // (lines across, numbers on the right)
				{
					const FVector2D T0 = At(Lat, Lon0), T1 = At(Lat, Lon1);
					Line2(T0, T1, WithA(Line, 0.7f * A), 1.f);
					DrawText(FString::Printf(TEXT("%dN"), Lat), WithA(DimGrey, A), T1.X - Measure(TEXT("35N"), Cond, GS).X - 3.f * K, T1.Y + 1.f * K, Cond, GS);
				}
				// Coasts (rough, from memory of the map: the Gulf, the Gulf of Oman, the Makran coast, the south Caspian).
				static const double Gulf[][2] = { {30.05,47.95},{29.37,47.98},{28.52,48.40},{27.70,49.00},{27.00,49.65},{26.45,50.10},{25.95,50.25},{25.40,50.60},
					{24.75,50.85},{24.55,51.30},{25.10,51.55},{25.75,51.45},{26.15,51.25},{25.60,51.60},{25.10,51.60},{24.60,51.70},{24.20,52.60},{24.30,53.60},
					{24.45,54.40},{25.25,55.30},{25.80,56.00},{26.38,56.38},{25.60,56.30},{25.10,56.36},{24.40,56.70},{23.95,57.50},{23.60,58.60},{22.80,59.40},{22.50,59.80},{22.00,59.65} };
				static const double Iran[][2] = { {30.05,48.60},{29.95,49.40},{29.50,50.20},{28.95,50.83},{28.20,51.25},{27.85,51.55},{27.40,52.40},{26.85,53.50},
					{26.55,54.30},{26.70,55.20},{26.95,55.70},{27.15,56.30},{26.95,56.95},{26.40,57.10},{25.70,57.80},{25.45,58.80},{25.30,59.60},{25.35,60.60},
					{25.10,61.60},{25.15,62.35},{25.25,63.50},{25.30,64.60},{25.45,65.60},{25.20,66.40},{24.85,66.95},{24.25,67.30},{23.80,67.70},{23.60,68.30},{23.70,68.80} };
				auto Coast = [&](const double (*Pts)[2], int32 N)
				{
					for (int32 i = 1; i < N; ++i) { Line2(At(Pts[i - 1][0], Pts[i - 1][1]), At(Pts[i][0], Pts[i][1]), WithA(Grey, 0.85f * A), 1.5f * K); }
				};
				Coast(Gulf, UE_ARRAY_COUNT(Gulf));
				Coast(Iran, UE_ARRAY_COUNT(Iran));
				// Borders, dashed and faint: Iraq and Iran, and round Afghanistan.
				static const double IraqIran[][2] = { {30.05,48.60},{31.00,47.70},{32.00,47.40},{32.50,46.50},{33.50,45.70},{34.60,45.50},{35.60,46.10},{36.60,45.20},{37.30,44.80} };
				static const double Afghan[][2] = { {35.60,61.25},{34.40,61.00},{33.50,60.60},{31.50,61.75},{29.85,60.87},{29.40,62.50},{29.45,64.10},{29.80,66.30},{31.00,66.70},
					{31.60,68.80},{32.50,69.30},{33.90,70.00},{34.50,71.10},{35.50,71.60},{36.60,71.30},{37.10,71.50},{37.40,70.20},{37.20,67.80},{37.30,66.50},
					{36.90,65.00},{35.60,63.30},{35.30,62.30},{35.60,61.25} };
				auto Border = [&](const double (*Pts)[2], int32 N)
				{
					for (int32 i = 1; i < N; ++i)
					{
						const FVector2D P0 = At(Pts[i - 1][0], Pts[i - 1][1]), P1 = At(Pts[i][0], Pts[i][1]);
						const float Len = (P1 - P0).Size();
						const int32 Dashes = FMath::Max(1, FMath::RoundToInt(Len / (6.f * K)));
						for (int32 d = 0; d < Dashes; d += 2)
						{
							Line2(P0 + (P1 - P0) * (static_cast<float>(d) / Dashes), P0 + (P1 - P0) * (static_cast<float>(d + 1) / Dashes), WithA(DimGrey, 0.9f * A), 1.f);
						}
					}
				};
				Border(IraqIran, UE_ARRAY_COUNT(IraqIran));
				Border(Afghan, UE_ARRAY_COUNT(Afghan));
				// Country names, small and dim.
				const float NS = TS(Cond, 9.f);
				auto Name = [&](const TCHAR* S, double Lat, double Lon) { const FVector2D P = At(Lat, Lon); DrawText(Spaced(S), WithA(DimGrey, A), P.X, P.Y, Cond, NS); };
				Name(TEXT("IRAN"), 31.6, 54.0);
				Name(TEXT("SAUDI ARABIA"), 26.6, 42.2);
				Name(TEXT("PAKISTAN"), 27.6, 66.0);
				// The marks: the selected operation pulses, the others sit dim.
				const float Pulse = static_cast<float>(FMath::Fmod(RealNow, 1.6) / 1.6);
				const float LS = TS(Cond, 11.f);
				for (int32 i = 0; i < Page->Items.Num(); ++i)
				{
					const FZSMenuItem& It = Page->Items[i];
					if (It.MapAt.IsZero()) { continue; }
					const FVector2D P = At(It.MapAt.X, It.MapAt.Y);
					const bool bSel = i == Page->Index;
					const FLinearColor C = bSel ? Orange : (It.bEnabled ? Bone : Grey);
					const float R = (bSel ? 5.f : 3.5f) * K;
					if (bSel)
					{
						const float RR = R + Pulse * 16.f * K;
						for (int32 s = 0; s < 24; ++s)
						{
							const float A0 = s * UE_TWO_PI / 24.f, A1 = (s + 1) * UE_TWO_PI / 24.f;
							Line2(P + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * RR, P + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * RR, WithA(Orange, (1.f - Pulse) * A), 1.5f * K);
						}
					}
					// A diamond.
					const FVector2D U(0.f, -R), Rr(R, 0.f), D(0.f, R), Lf(-R, 0.f);
					Line2(P + U, P + Rr, WithA(C, A), 2.f * K); Line2(P + Rr, P + D, WithA(C, A), 2.f * K);
					Line2(P + D, P + Lf, WithA(C, A), 2.f * K); Line2(P + Lf, P + U, WithA(C, A), 2.f * K);
					if (bSel || It.bEnabled) { DrawRect(WithA(C, A), P.X - 1.5f * K, P.Y - 1.5f * K, 3.f * K, 3.f * K); }
					// Its name beside it (the two Iraq marks sit close: Anbar's name goes below, Baghdad's above; Kuwait's to the
					// right, over the water).
					const FString Lb = Spaced(It.Value.ToString().ToUpper());
					const float LW = Measure(Lb, Cond, LS).X, LH2 = Measure(TEXT("A"), Cond, LS).Y;
					const bool bBelow = It.MapAt.Y < 44.0;
					const bool bSide = It.MapAt.X < 30.0;
					const FVector2D LP = bSide ? P + FVector2D(10.f * K, -LH2 * 0.5f) : P + FVector2D(7.f * K, bBelow ? 7.f * K : -7.f * K - LH2);
					DrawRect(WithA(Ink, (bSel ? 0.85f : 0.6f) * A), LP.X - 3.f * K, LP.Y - 1.f * K, LW + 6.f * K, LH2 + 2.f * K);
					DrawText(Lb, WithA(bSel ? Orange : (It.bEnabled ? Bone : Grey), A), LP.X, LP.Y, Cond, LS);
				}
				// Header and footer of the display.
				const float HS2 = TS(Cond, 11.f);
				DrawText(Spaced(TEXT("THEATRE  /  SOUTHWEST ASIA")), WithA(Orange, A), MX + 10.f * K, MY + 7.f * K, Cond, HS2);
				const FString Sel = Page->Items.IsValidIndex(Page->Index) && !Page->Items[Page->Index].MapAt.IsZero()
					? FString::Printf(TEXT("%.2f N   %.2f E"), Page->Items[Page->Index].MapAt.X, Page->Items[Page->Index].MapAt.Y) : FString(TEXT("--"));
				const float SelW = Measure(Sel, Cond, HS2).X;
				DrawText(Sel, WithA(Grey, A), MX + MW - 10.f * K - SelW, MY + 7.f * K, Cond, HS2);
				Frame(MX, MY, MW, MH, WithA(Line, A), 1.f * K);
				// Corner ticks.
				const float Tk = 10.f * K;
				for (int32 c = 0; c < 4; ++c)
				{
					const float CXk = (c & 1) ? MX + MW : MX, CYk = (c & 2) ? MY + MH : MY;
					const float SX = (c & 1) ? -1.f : 1.f, SY = (c & 2) ? -1.f : 1.f;
					DrawRect(WithA(Orange, A), FMath::Min(CXk, CXk + SX * Tk), CYk - (SY < 0.f ? 2.f * K : 0.f), Tk, 2.f * K);
					DrawRect(WithA(Orange, A), CXk - (SX < 0.f ? 2.f * K : 0.f), FMath::Min(CYk, CYk + SY * Tk), 2.f * K, Tk);
				}
			}
		}

		// ---- 1947's war map: Western Europe from the Channel to Vienna, every territory in its holder's colour with
		// its strength, the borders between them (the front lines brighter), the highlighted row's territory marked.
		if (Page->bWarMap && WarNow)
		{
			const float A = In;
			// (With the war-room table round it the map stands in from the screen's edges by the table's rails, so none of the
			// brass is cut off at the right or the top - a review, 20 Dec.)
			const bool bTableFrame = bB47 && CVarZSWarMapTable.GetValueOnGameThread() != 0;
			const float FrameIn = bTableFrame ? 32.f * K : 0.f;
			const float MX = ListX + ListW + 30.f * K + FrameIn, MY = 44.f * K + FrameIn;
			const float MW = W - 40.f * K - FrameIn - MX, MH = H - 70.f * K - FrameIn - MY;
			FVector4f LampPiece(0.f, 0.f, 0.f, 0.f);   // (where the table's lamp goes: drawn last, over the map)
			UTexture2D* const Table = bB47 && CVarZSWarMapTable.GetValueOnGameThread() != 0 ? B47(TEXT("T_B47_WarMap_Table")) : nullptr;
			if (Table && Table->GetSizeX() > 1000)
			{
				// The owner, 20 Dec: a war map "more alive and better looking". The pack's war-room table round it: its brass
				// rails, the radio, the field glasses, the compass and the rolled maps at the corners, its lamp over the
				// top edge (kept at its own shape: the rails either side of it stretch instead). The paper is ours.
				DrawRect(FLinearColor(0.035f, 0.032f, 0.026f, 0.97f * A), MX, MY, MW, MH);
				const float TW = static_cast<float>(Table->GetSizeX()), TH = static_cast<float>(Table->GetSizeY());
				const float SL = 210.f * TW / 3840.f, SR = 200.f * TW / 3840.f, ST = 210.f * TH / 2160.f, SB = 215.f * TH / 2160.f;
				const float S = 0.15f * K * 3840.f / TW;
				const float DL = SL * S, DR = SR * S, DT = ST * S, DB = SB * S;
				const FLinearColor Tint(1.f, 1.f, 1.f, A);
				auto Piece = [&](float X, float Y, float PW, float PH, float U0, float V0, float U1, float V1)
				{
					if (PW > 0.f && PH > 0.f)
					{
						DrawTexture(Table, X, Y, PW, PH, U0 / TW, V0 / TH, (U1 - U0) / TW, (V1 - V0) / TH, Tint, BLEND_Translucent);
					}
				};
				const float X0f = MX - DL, X1f = MX, X2f = MX + MW, Y0f = MY - DT, Y1f = MY, Y2f = MY + MH;
				Piece(X0f, Y0f, DL, DT, 0.f, 0.f, SL, ST);                       // corners
				Piece(X2f, Y0f, DR, DT, TW - SR, 0.f, TW, ST);
				Piece(X0f, Y2f, DL, DB, 0.f, TH - SB, SL, TH);
				Piece(X2f, Y2f, DR, DB, TW - SR, TH - SB, TW, TH);
				Piece(X0f, Y1f, DL, MH, 0.f, ST, SL, TH - SB);                   // left and right rails
				Piece(X2f, Y1f, DR, MH, TW - SR, ST, TW, TH - SB);
				Piece(X1f, Y2f, MW, DB, SL, TH - SB, TW - SR, TH);               // bottom rail
				// The top rail in three: left of the lamp, the lamp at its own shape (hanging into the map), right of it.
				const float LU0 = 1650.f * TW / 3840.f, LU1 = 2190.f * TW / 3840.f, LV1 = 300.f * TH / 2160.f;
				const float LampW = (LU1 - LU0) * S, LampH = LV1 * S;
				const float LX = MX + (MW - LampW) * 0.5f;
				Piece(X1f, Y0f, LX - X1f, DT, SL, 0.f, LU0, ST);
				Piece(LX + LampW, Y0f, X2f - LX - LampW, DT, LU1, 0.f, TW - SR, ST);
				LampPiece = FVector4f(LX, Y0f, LampW, LampH);
			}
			else if (bB47)
			{
				B47Panel(MX, MY, MW, MH, A);   // (the map on dark canvas in a riveted frame)
			}
			else
			{
				DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.86f * A), MX, MY, MW, MH);
			}
			const double Lon0 = -2.2, Lon1 = 18.2, Lat0 = 46.6, Lat1 = 56.6, Sq = 0.62;
			const float HeadH = 26.f * K;
			const float BoxX = MX + 10.f * K, BoxY = MY + HeadH, BoxW = MW - 20.f * K, BoxH = MH - HeadH - 10.f * K;
			const float Sc = FMath::Min(BoxW / static_cast<float>((Lon1 - Lon0) * Sq), BoxH / static_cast<float>(Lat1 - Lat0));
			const float OX = BoxX + (BoxW - static_cast<float>((Lon1 - Lon0) * Sq) * Sc) * 0.5f;
			const float OY = BoxY + (BoxH - static_cast<float>(Lat1 - Lat0) * Sc) * 0.5f;
			auto At = [=](double Lat, double Lon) { return FVector2D(OX + static_cast<float>((Lon - Lon0) * Sq) * Sc, OY + static_cast<float>(Lat1 - Lat) * Sc); };
			// (Clip to the map: the coasts run past its edges.)
			auto InMap = [=](const FVector2D& P) { return P.X >= MX && P.X <= MX + MW && P.Y >= MY + HeadH && P.Y <= MY + MH; };
			auto Line2 = [this](const FVector2D& P0, const FVector2D& P1, const FLinearColor& C, float T)
			{
				FCanvasLineItem L(P0, P1);
				L.SetColor(C);
				L.LineThickness = T;
				Canvas->DrawItem(L);
			};
			auto Disc = [this](const FVector2D& P, float R, const FLinearColor& C)
			{
				FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
				Item.TriangleList.Reset();
				const int32 Segs = 20;
				for (int32 sgm = 0; sgm < Segs; ++sgm)
				{
					const float A0 = UE_TWO_PI * sgm / Segs, A1 = UE_TWO_PI * (sgm + 1) / Segs;
					FCanvasUVTri T;
					T.V0_Pos = P; T.V1_Pos = P + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R; T.V2_Pos = P + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R;
					T.V0_Color = C; T.V1_Color = C; T.V2_Color = C;
					Item.TriangleList.Add(T);
				}
				Item.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Item);
			};
			auto Ring = [&](const FVector2D& P, float R, const FLinearColor& C, float T, float From = 0.f, float To = 1.f)
			{
				const int32 Segs = FMath::Max(4, FMath::RoundToInt32(28.f * (To - From)));
				for (int32 sgm = 0; sgm < Segs; ++sgm)
				{
					const float A0 = (From + (To - From) * sgm / Segs) * UE_TWO_PI - UE_HALF_PI, A1 = (From + (To - From) * (sgm + 1) / Segs) * UE_TWO_PI - UE_HALF_PI;
					Line2(P + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R, P + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R, C, T);
				}
			};
			// Coasts (rough): the Channel and the North Sea from Normandy to Jutland, the Baltic to Danzig, England's east.
			static const double Coast1[][2] = { {48.65,-2.6},{48.65,-1.6},{49.7,-1.9},{49.65,-1.25},{49.35,-1.1},{49.3,-0.4},{49.45,0.1},{49.7,0.2},{49.95,1.1},{50.15,1.6},
				{50.7,1.6},{50.95,1.85},{51.05,2.5},{51.35,3.3},{51.45,3.6},{51.7,3.7},{52.0,4.1},{52.5,4.6},{52.95,4.75},{53.2,5.0},{53.4,5.7},{53.45,6.6},{53.35,7.0},
				{53.5,7.2},{53.7,7.8},{53.55,8.1},{53.9,8.6},{54.1,8.8},{54.5,8.6},{54.9,8.6},{55.5,8.1},{56.0,8.1},{56.6,8.2},{57.1,8.6},{57.6,10.0},{57.0,10.4},
				{56.5,10.3},{56.1,10.7},{55.6,9.9},{55.2,9.6},{54.8,9.9},{54.5,10.2},{54.3,11.0},{54.1,10.9},{53.95,11.4},{54.15,12.1},{54.4,12.9},{54.6,13.4},
				{54.1,13.8},{53.9,14.2},{54.2,15.4},{54.45,16.4},{54.6,17.5},{54.8,18.3},{54.6,18.6} };
			static const double England[][2] = { {50.6,-2.6},{50.75,-1.0},{50.8,0.3},{51.1,1.4},{51.4,1.4},{51.5,0.6},{51.95,1.3},{52.5,1.7},{52.95,1.3},{52.95,0.4},
				{53.5,0.1},{54.0,-0.2},{54.5,-0.6},{55.0,-1.4},{55.6,-1.7},{56.0,-2.5},{56.1,-2.6} };
			auto Poly = [&](const double (*Pts)[2], int32 N, const FLinearColor& C, float T)
			{
				for (int32 i = 1; i < N; ++i)
				{
					const FVector2D P0 = At(Pts[i - 1][0], Pts[i - 1][1]), P1 = At(Pts[i][0], Pts[i][1]);
					if (InMap(P0) && InMap(P1)) { Line2(P0, P1, C, T); }
				}
			};
			const FLinearColor CoastC = WithA(Grey, 0.55f * A);
			Poly(Coast1, UE_ARRAY_COUNT(Coast1), CoastC, 1.5f * K);
			Poly(England, UE_ARRAY_COUNT(England), CoastC, 1.5f * K);
			// Graticule every two degrees, very faint.
			for (int32 Lon = -2; Lon <= 18; Lon += 2) { Line2(At(Lat1, Lon), At(Lat0, Lon), WithA(Line, 0.45f * A), 1.f); }
			for (int32 Lat = 48; Lat <= 56; Lat += 2) { Line2(At(Lat, Lon0), At(Lat, Lon1), WithA(Line, 0.45f * A), 1.f); }
			// Seas and countries, faint and spaced.
			const float NS = TS(Cond, 10.f);
			auto Name = [&](const TCHAR* S, double Lat, double Lon, float Al) { const FVector2D P = At(Lat, Lon); DrawText(Spaced(S), WithA(DimGrey, Al * A), P.X, P.Y, Cond, NS); };
			Name(TEXT("NORTH SEA"), 55.4, 3.2, 0.8f);
			Name(TEXT("BALTIC"), 55.3, 14.6, 0.8f);
			Name(TEXT("ENGLAND"), 52.4, -1.9, 0.6f);
			Name(TEXT("FRANCE"), 47.4, 0.2, 0.6f);
			Name(TEXT("SWITZERLAND"), 46.6, 6.4, 0.5f);
			Name(TEXT("POLAND"), 52.6, 16.0, 0.5f);
			const TArray<ZSWar::FTerritory>& Terr = ZSWar::Territories();
			const bool bAlive = Table != nullptr;
			const float WarT = static_cast<float>(RealNow);
			if (bAlive)
			{
				// Each territory's ground in its holder's colour: the land nearer its mark than any other's, out to about a
				// degree and a half (so the open sea stays paper), shaded deeper the stronger it is held. Where blue meets
				// red is the front.
				TArray<FVector2D> Sites;
				for (const ZSWar::FTerritory& T : Terr) { Sites.Add(At(T.Lat, T.Lon)); }
				const float Reach = 1.15f * Sc;   // (1.45 swelled into round bubbles over the sea and the Alps - 20 Dec)
				auto Clip = [](TArray<FVector2D>& Cell, const FVector2D& N, float D)
				{
					// Keeps the side of the line where Dot(N, X) <= D (Sutherland-Hodgman, one edge).
					TArray<FVector2D> Out;
					for (int32 i = 0; i < Cell.Num(); ++i)
					{
						const FVector2D& P = Cell[i];
						const FVector2D& Q = Cell[(i + 1) % Cell.Num()];
						const float DP = FVector2D::DotProduct(N, P) - D, DQ = FVector2D::DotProduct(N, Q) - D;
						if (DP <= 0.f) { Out.Add(P); }
						if ((DP <= 0.f) != (DQ <= 0.f)) { Out.Add(P + (Q - P) * (DP / (DP - DQ))); }
					}
					Cell = MoveTemp(Out);
				};
				for (int32 i = 0; i < Terr.Num(); ++i)
				{
					const FVector2D C = Sites[i];
					TArray<FVector2D> Cell;
					for (int32 s = 0; s < 22; ++s)
					{
						const float Ang = UE_TWO_PI * s / 22.f;
						Cell.Add(C + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Reach);
					}
					for (int32 j = 0; j < Terr.Num() && Cell.Num() >= 3; ++j)
					{
						if (j != i)
						{
							const FVector2D N = Sites[j] - C;
							Clip(Cell, N, FVector2D::DotProduct(N, (C + Sites[j]) * 0.5f));
						}
					}
					Clip(Cell, FVector2D(-1.f, 0.f), -MX - 2.f * K);
					Clip(Cell, FVector2D(1.f, 0.f), MX + MW - 2.f * K);
					Clip(Cell, FVector2D(0.f, -1.f), -(MY + HeadH));
					Clip(Cell, FVector2D(0.f, 1.f), MY + MH - 2.f * K);
					if (Cell.Num() < 3)
					{
						continue;
					}
					const EZSWarSide Holder = ZSWar::HolderOf(*WarNow, Terr[i].Id);
					const float Str = FMath::Clamp(ZSWar::StrengthOf(*WarNow, Terr[i].Id) / 100.f, 0.f, 1.f);
					FLinearColor Fill = ZSWar::SideColor(Holder) * 0.62f;
					Fill.A = (0.12f + 0.16f * Str) * A;
					FLinearColor Rim = Fill;   // (deeper at its mark, thinning to its edge: held ground, not a diagram's bubble)
					Rim.A *= 0.4f;
					FCanvasTriangleItem Fan(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
					Fan.TriangleList.Reset();
					for (int32 k = 0; k < Cell.Num(); ++k)
					{
						FCanvasUVTri Tri;
						Tri.V0_Pos = C; Tri.V1_Pos = Cell[k]; Tri.V2_Pos = Cell[(k + 1) % Cell.Num()];
						Tri.V0_Color = Fill; Tri.V1_Color = Rim; Tri.V2_Color = Rim;
						Fan.TriangleList.Add(Tri);
					}
					Fan.BlendMode = SE_BLEND_Translucent;
					Canvas->DrawItem(Fan);
					// Its borders with its neighbours, faint, in its own colour - not its outer rim, where the ground just fades
					// (the rims stroked drew every territory as a ring: "bubbles", a review, 20 Dec). A rim edge is a chord
					// of the reach circle: its middle is at least cos(pi/22) of the reach from the mark.
					for (int32 k = 0; k < Cell.Num(); ++k)
					{
						const FVector2D& E0 = Cell[k];
						const FVector2D& E1 = Cell[(k + 1) % Cell.Num()];
						if (FVector2D::Distance((E0 + E1) * 0.5f, C) >= 0.985f * Reach)
						{
							continue;
						}
						Line2(E0, E1, WithA(ZSWar::SideColor(Holder), 0.13f * A), 1.f * K);
					}
				}
				// The lamp's pool of warm light on the paper, breathing a little.
				const float Flick = 0.92f + 0.08f * FMath::Sin(WarT * 1.7f) * FMath::Sin(WarT * 0.63f + 1.f);
				const FVector2D LampAt(LampPiece.X + LampPiece.Z * 0.5f, MY + 10.f * K);
				for (int32 r = 0; r < 7; ++r)
				{
					const float RR = (60.f + r * 55.f) * K;
					Disc(LampAt, RR, FLinearColor(1.f, 0.72f, 0.36f, 0.022f * Flick * A));
				}
			}
			// Borders between territories: the front (one side against the other) bright and dashed, the rest faint.
			for (const TPair<FName, FName>& B : ZSWar::Borders())
			{
				const ZSWar::FTerritory* TA = ZSWar::FindTerritory(B.Key);
				const ZSWar::FTerritory* TB = ZSWar::FindTerritory(B.Value);
				if (!TA || !TB) { continue; }
				const FVector2D P0 = At(TA->Lat, TA->Lon), P1 = At(TB->Lat, TB->Lon);
				const bool bFrontLine = ZSWar::HolderOf(*WarNow, TA->Id) != ZSWar::HolderOf(*WarNow, TB->Id);
				if (!bFrontLine)
				{
					Line2(P0, P1, WithA(Grey, 0.22f * A), 1.f * K);
					continue;
				}
				const float Len = (P1 - P0).Size();
				const int32 Dashes = FMath::Max(2, FMath::RoundToInt32(Len / (5.f * K)));
				// (Alive: the dashes march along the front, a slow crawl from the stronger holder toward the weaker.)
				float Ph = 0.f;
				if (bAlive)
				{
					const bool bAToB = ZSWar::StrengthOf(*WarNow, TA->Id) >= ZSWar::StrengthOf(*WarNow, TB->Id);
					Ph = FMath::Fmod(WarT * 1.4f, 2.f) * (bAToB ? 1.f : -1.f);
				}
				for (int32 d = -2; d < Dashes + 2; d += 2)
				{
					const float F0 = FMath::Clamp((d + Ph) / Dashes, 0.f, 1.f), F1 = FMath::Clamp((d + 1 + Ph) / Dashes, 0.f, 1.f);
					if (F1 > F0)
					{
						Line2(P0 + (P1 - P0) * F0, P0 + (P1 - P0) * F1, WithA(Orange, 0.75f * A), (bAlive ? 2.f : 1.5f) * K);
					}
				}
			}
			// Which territories touch the other side (alive: they carry a unit token, the rest a plain mark).
			TSet<FName> OnFront;
			for (const TPair<FName, FName>& B : ZSWar::Borders())
			{
				if (ZSWar::HolderOf(*WarNow, B.Key) != ZSWar::HolderOf(*WarNow, B.Value))
				{
					OnFront.Add(B.Key);
					OnFront.Add(B.Value);
				}
			}
			// The territories.
			const FName SelId = Page->Items.IsValidIndex(Page->Index) ? Page->Items[Page->Index].MapId : NAME_None;
			const float Pulse = static_cast<float>(FMath::Fmod(RealNow, 1.6) / 1.6);
			const float LS = TS(Cond, 11.f), PS = TS(Cond, 10.f);
			// Labels below the mark, except where the middle of the map is crowded: there, beside it.
			auto LabelSide = [](FName Id) -> int32
			{
				static const TMap<FName, int32> Side = { { TEXT("Luxembourg"), -1 }, { TEXT("Saarland"), 1 }, { TEXT("Lorraine"), -1 }, { TEXT("Alsace"), -1 },
					{ TEXT("Baden"), 1 }, { TEXT("Rhineland"), 1 }, { TEXT("Ardennes"), -1 }, { TEXT("Ruhr"), -1 }, { TEXT("Hesse"), 1 }, { TEXT("Champagne"), -1 },
					{ TEXT("Holland"), -1 }, { TEXT("Flanders"), -1 }, { TEXT("Thuringia"), 2 }, { TEXT("Saxony"), 1 }, { TEXT("Berlin"), 2 }, { TEXT("LowerSaxony"), 2 } };
				const int32* S = Side.Find(Id);
				return S ? *S : 0;   // 0 below, 2 above, -1 left, 1 right
			};
			// (Round 6, zs.Menu.MapLabels: in the Bionic 47 look the names are kept until the marks and arrows are down, then
			// placed clear of each other - in the crowded middle they sat on each other and under the attack arrow.)
			struct FMapLabel { FString Lb; FVector2D P; float R; int32 Side; bool bSel; bool bTarget; FLinearColor SideC; float Str; };
			TArray<FMapLabel> MapLabels;
			TArray<FVector4> MapMarks;
			const bool bPlaceLabels = bB47 && CVarMenuMapLabels.GetValueOnGameThread() != 0;
			int32 HeldUs = 0, HeldThem = 0;
			for (const ZSWar::FTerritory& T : Terr)
			{
				const EZSWarSide Holder = ZSWar::HolderOf(*WarNow, T.Id);
				const float Str = ZSWar::StrengthOf(*WarNow, T.Id);
				(Holder == WarSide ? HeldUs : HeldThem) += 1;
				const FLinearColor SideC = ZSWar::SideColor(Holder);
				const FVector2D P = At(T.Lat, T.Lon);
				const bool bSel = T.Id == SelId;
				bool bTarget = false;
				for (const FZSMenuItem& It : Page->Items) { bTarget |= It.MapId == T.Id && It.bEnabled; }
				// (Alive: a territory on the front, or a capital, shows the pack's unit token for who holds it - the kind
				// fixed by its name, armour in the capitals - and is a little bigger.)
				UTexture2D* Token = nullptr;
				if (bAlive && (OnFront.Contains(T.Id) || T.bCapital))
				{
					static const TCHAR* Kinds[] = { TEXT("Infantry"), TEXT("Armour"), TEXT("Artillery"), TEXT("Infantry"), TEXT("Air") };
					const TCHAR* Kind = T.bCapital ? TEXT("Armour") : Kinds[GetTypeHash(T.Id) % UE_ARRAY_COUNT(Kinds)];
					Token = B47(*FString::Printf(TEXT("T_B47_Token_%s_%s"), Holder == EZSWarSide::Reich ? TEXT("Axis") : TEXT("Allies"), Kind));
				}
				const float R = Token ? 13.f * K : (T.bCapital ? 7.5f : 5.5f) * K;
				if (bAlive && bSel)
				{
					// The one picked: the pack's capture ring in its holder's colour, turning slowly under it.
					if (UTexture2D* CapRing = B47(Holder == EZSWarSide::Reich ? TEXT("T_B47_Capture_Ring_Axis") : TEXT("T_B47_Capture_Ring_Allies")))
					{
						const float CR = R + 15.f * K;
						DrawTexture(CapRing, P.X - CR, P.Y - CR, CR * 2.f, CR * 2.f, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent, 1.f, false,
							FMath::Fmod(WarT * 18.f, 360.f), FVector2D(0.5f, 0.5f));
					}
				}
				if (Token)
				{
					const float TW2 = R * 2.3f, TH2 = TW2 * 439.f / 512.f;
					Ring(P, R + 3.f * K, WithA(Line, 0.6f * A), 2.f * K);
					Ring(P, R + 3.f * K, WithA(SideC, A), 2.f * K, 0.f, FMath::Clamp(Str / 100.f, 0.f, 1.f));
					DrawTexture(Token, P.X - TW2 * 0.5f, P.Y - TH2 * 0.5f, TW2, TH2, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
				}
				else
				{
					// A disc in the holder's colour, its strength as a ring round it.
					FLinearColor Fill = SideC * 0.55f;
					Fill.A = 0.9f * A;
					Disc(P, R, Fill);
					Ring(P, R + 2.5f * K, WithA(Line, 0.9f * A), 2.f * K);
					Ring(P, R + 2.5f * K, WithA(SideC, A), 2.f * K, 0.f, FMath::Clamp(Str / 100.f, 0.f, 1.f));
					if (T.bCapital) { Ring(P, R + 6.f * K, WithA(SideC, 0.8f * A), 1.f * K); }
				}
				if (bSel)
				{
					Ring(P, R + 6.f * K + Pulse * 14.f * K, WithA(Orange, (1.f - Pulse) * A), 1.5f * K);
					Ring(P, R + 5.f * K, WithA(Orange, A), 2.f * K);
				}
				else if (bTarget)
				{
					Ring(P, R + 5.f * K, WithA(Orange, 0.5f * A), 1.f * K);
				}
				const FString Lb = FString(T.Name).ToUpper();
				MapMarks.Add(FVector4(P.X - R - 4.f * K, P.Y - R - 4.f * K, P.X + R + 4.f * K, P.Y + R + 4.f * K));
				if (bPlaceLabels)
				{
					MapLabels.Add({ Lb, P, R, LabelSide(T.Id), bSel, bTarget, SideC, Str });   // (placed and drawn after the arrows)
					continue;
				}
				const FVector2D LSz = Measure(Lb, Cond, LS);
				const int32 LSide = LabelSide(T.Id);
				const float Gap = R + 5.f * K;
				const FVector2D LP = LSide == -1 ? FVector2D(P.X - Gap - LSz.X, P.Y - LSz.Y * 0.5f)
					: LSide == 1 ? FVector2D(P.X + Gap, P.Y - LSz.Y * 0.5f)
					: LSide == 2 ? FVector2D(P.X - LSz.X * 0.5f, P.Y - Gap - LSz.Y)
					: FVector2D(P.X - LSz.X * 0.5f, P.Y + Gap - 2.f * K);
				DrawRect(WithA(Ink, (bSel ? 0.85f : 0.5f) * A), LP.X - 3.f * K, LP.Y, LSz.X + 6.f * K, LSz.Y);
				DrawText(Lb, WithA(bSel ? Orange : (bTarget ? Bone : Grey), A), LP.X, LP.Y, Cond, LS);
				if (Str < 99.5f)
				{
					// The strength, where it has been knocked down (or for the one picked).
					const FString Pct = FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Str));
					const FVector2D PSz = Measure(Pct, Cond, PS);
					const FVector2D PP = LSide == 0 || LSide == 2 ? FVector2D(P.X + R + 4.f * K, P.Y - R - PSz.Y * 0.6f) : FVector2D(LP.X + (LSide == -1 ? 0.f : 0.f), LSide == 2 ? LP.Y - PSz.Y : LP.Y + LSz.Y - 2.f * K);
					DrawText(Pct, WithA(SideC, A), PP.X, PP.Y, Cond, PS);
				}
			}
			if (bAlive)
			{
				// The attack being chosen: the pack's arrow in our colour sliding from the nearest ground we hold toward the
				// picked territory, and its battle marker; and where the enemy struck last, their arrow in.
				auto ArrowFrom = [&](FName ToId, EZSWarSide From, float Alpha, bool bSlide)
				{
					const ZSWar::FTerritory* To = ZSWar::FindTerritory(ToId);
					if (!To) { return; }
					const FVector2D PT = At(To->Lat, To->Lon);
					const ZSWar::FTerritory* Best = nullptr;
					float BestD = 1.e9f;
					for (const TPair<FName, FName>& B : ZSWar::Borders())
					{
						const FName Other = B.Key == ToId ? B.Value : (B.Value == ToId ? B.Key : NAME_None);
						const ZSWar::FTerritory* O = Other.IsNone() ? nullptr : ZSWar::FindTerritory(Other);
						if (O && ZSWar::HolderOf(*WarNow, O->Id) == From)
						{
							const float D = FVector2D::Distance(At(O->Lat, O->Lon), PT);
							if (D < BestD) { BestD = D; Best = O; }
						}
					}
					UTexture2D* const Arrow = B47(From == EZSWarSide::Reich ? TEXT("T_B47_Arrow_Axis") : TEXT("T_B47_Arrow_Allies"));
					if (!Best || !Arrow) { return; }
					const FVector2D PF = At(Best->Lat, Best->Lon);
					const FVector2D Dir = (PT - PF).GetSafeNormal();
					const float Ang = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
					const float AW = FMath::Clamp(BestD * 0.55f, 34.f * K, 70.f * K), AH = AW * 317.f / 512.f;
					const float Cyc = bSlide ? FMath::Fmod(WarT, 2.2f) / 2.2f : 0.5f;
					const FVector2D C = FMath::Lerp(PF, PT, 0.32f + 0.3f * Cyc);
					const float Fade = bSlide ? FMath::Sin(Cyc * UE_PI) : 1.f;
					DrawTexture(Arrow, C.X - AW * 0.5f, C.Y - AH * 0.5f, AW, AH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, Alpha * (0.35f + 0.65f * Fade) * A), BLEND_Translucent, 1.f, false, Ang, FVector2D(0.5f, 0.5f));
				};
				const ZSWar::FTerritory* SelT = ZSWar::FindTerritory(SelId);
				if (SelT && ZSWar::HolderOf(*WarNow, SelId) != WarSide)
				{
					ArrowFrom(SelId, WarSide, 1.f, true);
					if (UTexture2D* Battle = B47(TEXT("T_B47_Marker_Battle")))
					{
						const FVector2D P = At(SelT->Lat, SelT->Lon);
						const float BS2 = (24.f + 2.f * FMath::Sin(WarT * 4.f)) * K;
						DrawTexture(Battle, P.X + 14.f * K, P.Y - 14.f * K - BS2, BS2, BS2, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
					}
				}
				if (!WarNow->LastStrike.IsNone() && WarNow->LastStrike != SelId && ZSWar::HolderOf(*WarNow, WarNow->LastStrike) == WarSide)
				{
					ArrowFrom(WarNow->LastStrike, ZSWar::Enemy(WarSide), 0.55f + 0.35f * FMath::Abs(FMath::Sin(WarT * 2.f)), false);
				}
				// A reconnaissance sweep: a faint bright line crossing the paper every eight seconds.
				const float SweepX = MX + MW * (FMath::Fmod(WarT, 8.f) / 8.f);
				for (int32 i = 0; i < 8; ++i)
				{
					DrawRect(FLinearColor(1.f, 0.85f, 0.55f, 0.012f * (8 - i) * A), SweepX - i * 4.f * K, MY + HeadH, 4.f * K, MH - HeadH);
				}
				// The lamp over the top edge, last, so it hangs over the map.
				if (LampPiece.Z > 0.f)
				{
					DrawTexture(Table, LampPiece.X, LampPiece.Y, LampPiece.Z, LampPiece.W, 1650.f / 3840.f, 0.f, (2190.f - 1650.f) / 3840.f, 300.f / 2160.f,
						FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
				}
			}
			// (Round 6, zs.Menu.MapLabels) The names, now every mark and arrow is down: each takes the first side of its mark
			// that is clear of the other names and marks and on the paper - the picked one first, then those that can be
			// attacked. Its strength, where knocked down, under the name.
			if (bPlaceLabels && MapLabels.Num() > 0)
			{
				MapLabels.StableSort([](const FMapLabel& La, const FMapLabel& Lc) { return (La.bSel ? 2 : (La.bTarget ? 1 : 0)) > (Lc.bSel ? 2 : (Lc.bTarget ? 1 : 0)); });
				auto OverArea = [](const FVector4& Ra, const FVector4& Rb)
				{
					const double Ox = FMath::Min(Ra.Z, Rb.Z) - FMath::Max(Ra.X, Rb.X), Oy = FMath::Min(Ra.W, Rb.W) - FMath::Max(Ra.Y, Rb.Y);
					return Ox > 0.0 && Oy > 0.0 ? Ox * Oy : 0.0;
				};
				const FVector4 MapBox(MX + 6.f * K, MY + HeadH + 4.f * K, MX + MW - 6.f * K, MY + MH - 6.f * K);
				TArray<FVector4> Placed;
				for (const FMapLabel& Lab : MapLabels)
				{
					const FVector2D NameSz = Measure(Lab.Lb, Cond, LS);
					const FString PctTxt = Lab.Str < 99.5f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Lab.Str)) : FString();
					const FVector2D PctSz = PctTxt.IsEmpty() ? FVector2D::ZeroVector : Measure(PctTxt, Cond, PS);
					const double BlockW = FMath::Max(NameSz.X, PctSz.X) + 6.f * K, BlockH = NameSz.Y + (PctTxt.IsEmpty() ? 0.0 : PctSz.Y - 3.f * K);
					const double Gp = Lab.R + 6.f * K;
					const int32 Tries[5] = { Lab.Side, 0, 1, -1, 2 };
					FVector4 BestBox(0.0, 0.0, 0.0, 0.0);
					int32 BestSide = Lab.Side;
					double BestCost = 1.e18;
					for (const int32 Sd : Tries)
					{
						const double BX0 = Sd == -1 ? Lab.P.X - Gp - BlockW : (Sd == 1 ? Lab.P.X + Gp : Lab.P.X - BlockW * 0.5);
						const double BY0 = Sd == 2 ? Lab.P.Y - Gp - BlockH : (Sd == 0 ? Lab.P.Y + Gp - 2.f * K : Lab.P.Y - NameSz.Y * 0.5);
						const FVector4 Box(BX0, BY0, BX0 + BlockW, BY0 + BlockH);
						double Cost = 0.0;
						for (const FVector4& Other : Placed) { Cost += OverArea(Box, Other) * 4.0; }
						for (const FVector4& Mark : MapMarks) { Cost += OverArea(Box, Mark); }
						Cost += (BlockW * BlockH - OverArea(Box, MapBox)) * 4.0;   // (off the paper: as bad as on another name)
						if (Cost < BestCost - 0.5) { BestCost = Cost; BestBox = Box; BestSide = Sd; }
						if (BestCost <= 0.5) { break; }
					}
					Placed.Add(BestBox);
					const double LabX = BestSide == -1 ? BestBox.Z - 3.f * K - NameSz.X : (BestSide == 1 ? BestBox.X + 3.f * K : (BestBox.X + BestBox.Z - NameSz.X) * 0.5);
					DrawRect(WithA(Ink, (Lab.bSel ? 0.85f : 0.55f) * A), BestBox.X, BestBox.Y, BlockW, BlockH);
					DrawText(Lab.Lb, WithA(Lab.bSel ? Orange : (Lab.bTarget ? Bone : Grey), A), LabX, BestBox.Y, Cond, LS);
					if (!PctTxt.IsEmpty())
					{
						const double PctX = BestSide == -1 ? BestBox.Z - 3.f * K - PctSz.X : (BestSide == 1 ? BestBox.X + 3.f * K : (BestBox.X + BestBox.Z - PctSz.X) * 0.5);
						DrawText(PctTxt, WithA(Lab.SideC, A), PctX, BestBox.Y + NameSz.Y - 3.f * K, Cond, PS);
					}
				}
			}
			// Header: the theatre, and the count for each side.
			const float HS2 = TS(Cond, 11.f);
			// (Round 6: in the Bionic 47 frame the date ran under the frame's lamp and into the count; the date is on the status
			// line below, so the frame's heading is the theatre alone.)
			DrawText(Spaced(bB47 ? TEXT("WAR MAP  /  WESTERN EUROPE") : TEXT("WAR MAP  /  WESTERN EUROPE  /  OCTOBER 1947")), WithA(bB47 ? Amber : Orange, A), MX + 12.f * K, MY + 8.f * K, Cond, HS2);
			{
				const EZSWarSide Them = ZSWar::Enemy(WarSide);
				const FString L1 = FString::Printf(TEXT("%s  %d"), *ZSWar::SideName(WarSide), HeldUs), L2 = FString::Printf(TEXT("%s  %d"), *ZSWar::SideName(Them), HeldThem);
				float LX = MX + MW - 12.f * K - Measure(L1, Cond, HS2).X - Measure(L2, Cond, HS2).X - 46.f * K;
				DrawRect(WithA(ZSWar::SideColor(WarSide), A), LX, MY + 10.f * K, 9.f * K, 9.f * K);
				DrawText(L1, WithA(Bone, A), LX + 14.f * K, MY + 8.f * K, Cond, HS2);
				LX += 14.f * K + Measure(L1, Cond, HS2).X + 18.f * K;
				DrawRect(WithA(ZSWar::SideColor(Them), A), LX, MY + 10.f * K, 9.f * K, 9.f * K);
				DrawText(L2, WithA(Bone, A), LX + 14.f * K, MY + 8.f * K, Cond, HS2);
			}
			// The highlighted row's card, in the map's lower left (over the Atlantic and France).
			if (Page->Items.IsValidIndex(Page->Index) && !Page->Items[Page->Index].Detail.IsEmpty())
			{
				const FZSMenuItem& Item = Page->Items[Page->Index];
				const float CW = ListW;
				const float TSz = TS(Cond, 18.f), BS = TS(Body, 12.f);
				TArray<FString> Lines = Wrap(Item.Detail.ToString(), CW - 24.f * K, Body, BS);
				const float BLH = Measure(TEXT("A"), Body, BS).Y;
				const float CH = 16.f * K + Measure(TEXT("A"), Cond, TSz).Y + 8.f * K + FMath::Min(Lines.Num(), 9) * BLH + 14.f * K;
				// (Round 6: from the last row's real foot - the gap before BACK included - and clear of the riveted frame, which
				// stands out past the card's edge: the card sat on BACK.)
				const float ListEnd = (RowY.Num() > 0 ? RowY.Last() + RowH : ListTop + FMath::Min(Page->Items.Num(), MaxRows) * RowH) + (bB47 ? 26.f : 14.f) * K;
				const float CX = ListX, CY = FMath::Min(ListEnd, H - 70.f * K - CH);
				if (bB47)
				{
					B47Panel(CX, CY, CW, CH, A);
				}
				else
				{
					DrawRect(WithA(PanelC, A), CX, CY, CW, CH);
					Frame(CX, CY, CW, CH, WithA(Line, A), 1.f * K);
					DrawRect(WithA(Orange, A), CX, CY, 3.f * K, CH);
				}
				DrawText(Item.Label.ToString().ToUpper(), WithA(bB47 ? Amber : Bone, A), CX + 14.f * K, CY + 12.f * K, Cond, TSz);
				float TY = CY + 16.f * K + Measure(TEXT("A"), Cond, TSz).Y + 6.f * K;
				for (int32 i = 0; i < Lines.Num() && i < 9; ++i)
				{
					DrawText(Lines[i], WithA(Grey, A), CX + 14.f * K, TY, Body, BS);
					TY += BLH;
				}
			}
			Frame(MX, MY, MW, MH, WithA(Line, A), bB47 ? 0.f : 1.f * K);
			const float Tk = 10.f * K;
			for (int32 c = 0; c < 4 && !bB47; ++c)
			{
				const float CXk = (c & 1) ? MX + MW : MX, CYk = (c & 2) ? MY + MH : MY;
				const float SXk = (c & 1) ? -1.f : 1.f, SYk = (c & 2) ? -1.f : 1.f;
				DrawRect(WithA(Orange, A), FMath::Min(CXk, CXk + SXk * Tk), CYk - (SYk < 0.f ? 2.f * K : 0.f), Tk, 2.f * K);
				DrawRect(WithA(Orange, A), CXk - (SXk < 0.f ? 2.f * K : 0.f), FMath::Min(CYk, CYk + SYk * Tk), 2.f * K, Tk);
			}
		}

		// ---- Detail card beside the list: a heading, the picture (maps), the text.
		if (!Page->bHideDetail && Page->Items.IsValidIndex(Page->Index))
		{
			const FZSMenuItem& Item = Page->Items[Page->Index];
			UTexture2D* Img = (bFeature && Page->Index == 0) ? nullptr : GetMenuImage(Item.Image);   // (the card already shows it)
			FString Heading = Item.Label.ToString().ToUpper();
			FString Text = Item.Detail.ToString();
			// A detail whose first line is a short all-caps line uses it as the heading.
			{
				FString FirstLine, Rest;
				auto IsHeading = [](const FString& L)
				{
					int32 Letters = 0;
					for (const TCHAR C : L)
					{
						if (FChar::IsDigit(C) || FChar::IsLower(C)) { return false; }
						Letters += FChar::IsAlpha(C) ? 1 : 0;
					}
					return Letters >= 3;
				};
				if (Text.Split(TEXT("\n"), &FirstLine, &Rest) && FirstLine.Len() <= 40 && IsHeading(FirstLine))
				{
					Heading = FirstLine;
					Text = Rest;
				}
			}
			if (Img || !Text.IsEmpty() || Item.Stats.Num() > 0)
			{
				// Front end: the right column, under the survivor card (the middle of the frame is the survivor's). In a
				// match: beside the list.
				float RootCardY = 0.f;
				const bool bRightCol = bRoot || Page->bShowcase || bFront;
				if (bRightCol)
				{
					const UZSProfileSubsystem* Pr = UZSProfileSubsystem::Get(this);
					const float NmH = Measure(TEXT("A"), Cond, TS(Cond, 22.f)).Y, SmH = Measure(TEXT("A"), Cond, TS(Cond, 11.f)).Y, BgH = Measure(TEXT("A"), Cond, TS(Cond, 24.f)).Y;
					const float SurvH = 16.f * K + NmH + (Pr && (bMil || Pr->GetPrestige() > 0) ? SmH + 4.f * K : 0.f) + 10.f * K + 4.f * K + 6.f * K + SmH + 14.f * K + SmH + BgH + 16.f * K;
					RootCardY = 44.f * K + SurvH + (bB47 ? 34.f : 14.f) * K;
				}
				const float CX = bRightCol ? W - 48.f * K - 330.f * K + (1.f - In) * 40.f * K : ListX + ListW + 32.f * K + (1.f - In) * 40.f * K;
				const float CW = bRightCol ? 330.f * K : FMath::Min(380.f * K, W - CX - 48.f * K);
				const float CY = bRightCol ? RootCardY : FMath::Max(ListTop, 214.f * K);
				const float Pad = 16.f * K;
				const float HS = TS(Cond, 12.f);
				float BS = TS(Body, 14.f);
				const float HH = Measure(TEXT("A"), Cond, HS).Y;
				float BL = Measure(TEXT("A"), Body, BS).Y * 1.15f;
				TArray<FString> Lines = Text.IsEmpty() ? TArray<FString>() : Wrap(Text, CW - Pad * 2.f, Body, BS);
				const float BarRow = 21.f * K;
				const float BarsH = Item.Stats.Num() > 0 ? Item.Stats.Num() * BarRow + 10.f * K : 0.f;
				int32 MaxLines = FMath::Max(1, FMath::FloorToInt((H - 140.f * K - CY - BarsH) / BL) - (Img ? 9 : 2));
				// (A long text lost its last lines off the card's foot - the war's contract page cut "LOOT: ... it is yours to"
				// mid-sentence. It takes a smaller hand first, down to 80%, and only then is cut. QA round 5.)
				for (int32 Step = 1; Lines.Num() > MaxLines && Step <= 4; ++Step)
				{
					BS = TS(Body, 14.f) * (1.f - 0.05f * Step);
					BL = Measure(TEXT("A"), Body, BS).Y * 1.15f;
					Lines = Wrap(Text, CW - Pad * 2.f, Body, BS);
					MaxLines = FMath::Max(1, FMath::FloorToInt((H - 140.f * K - CY - BarsH) / BL) - (Img ? 9 : 2));
				}
				const int32 Shown = FMath::Min(Lines.Num(), MaxLines);
				// Pictures keep their own shape (a gun is 2:1), no taller than 16:9.
				const float IH = Img ? (CW - Pad * 2.f) / FMath::Max(16.f / 9.f, static_cast<float>(Img->GetSizeX()) / FMath::Max(1, Img->GetSizeY())) : 0.f;
				const bool bCutout = Img && Item.Image.Contains(TEXT("/UI/Icons/"));   // an item picture with a see-through background
				const float CH = Pad + HH + 8.f * K + (Img ? IH + 12.f * K : 0.f) + BarsH + Shown * BL + Pad;
				if (bB47)
				{
					B47Panel(CX, CY, CW, CH, In);
				}
				else
				{
				DrawRect(WithA(PanelC, In), CX, CY, CW, CH);
				Frame(CX, CY, CW, CH, WithA(Line, In), 1.f * K);
				DrawRect(Orange, CX - 1.f * K, CY - 1.f * K, 28.f * K, 2.f * K);
				}
				float TY = CY + Pad;
				{
					// Letter-spaced when it fits the card; plain, then smaller, when it doesn't.
					FString Hd = Spaced(Heading);
					float HdS = HS;
					if (Measure(Hd, Cond, HdS).X > CW - Pad * 2.f) { Hd = Heading; }
					const float HdW = Measure(Hd, Cond, HdS).X;
					if (HdW > CW - Pad * 2.f) { HdS = TS(Cond, 12.f * FMath::Max(0.7f, (CW - Pad * 2.f) / HdW)); }
					DrawText(Hd, WithA(bB47 ? Amber : Orange, In), CX + Pad, TY, Cond, HdS);
				}
				TY += HH + 8.f * K;
				if (Img)
				{
					// Opaque: some pictures (the pack's camo tiles) keep a mask in alpha and would draw see-through. The card's
					// fade-in is a fade up from black instead.
					const float Lum = (Item.bEnabled ? 1.f : 0.35f) * FMath::Clamp(In, 0.f, 1.f);
					if (bCutout)
					{
						DrawRect(FLinearColor(0.02f, 0.021f, 0.024f, In), CX + Pad, TY, CW - Pad * 2.f, IH);
						DrawTexture(Img, CX + Pad, TY, CW - Pad * 2.f, IH, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum, Lum, Lum, In), BLEND_Translucent);
					}
					else
					{
						DrawTexture(Img, CX + Pad, TY, CW - Pad * 2.f, IH, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum, Lum, Lum, 1.f), BLEND_Opaque);
					}
					Frame(CX + Pad, TY, CW - Pad * 2.f, IH, WithA(Line, In), 1.f * K);
					TY += IH + 12.f * K;
				}
				if (Item.Stats.Num() > 0)
				{
					// Gunsmith bars: label, track, fill; an attachment's gain in green, its cost in red.
					const FLinearColor Gain(FColor(111, 191, 74)), Loss(FColor(217, 70, 43));
					const float LS = TS(Cond, 12.f);
					const float LabelW = 92.f * K;
					const float TrackX = CX + Pad + LabelW, TrackW = CW - Pad * 2.f - LabelW, TrackH = 6.f * K;
					const float Grow = EaseOut((Age - 0.08f) / 0.35f);
					for (const FZSMenuItem::FStat& St : Item.Stats)
					{
						const float LH2 = Measure(TEXT("A"), Cond, LS).Y;
						DrawText(St.Label, WithA(Grey, In), CX + Pad, TY + (BarRow - LH2) * 0.5f - 2.f * K, Cond, LS);
						const float BY = TY + (BarRow - TrackH) * 0.5f - 1.f * K;
						DrawRect(WithA(Line, In), TrackX, BY, TrackW, TrackH);
						const float V = FMath::Clamp(St.Value, 0.f, 1.f) * Grow;
						if (St.Base >= 0.f && FMath::Abs(St.Value - St.Base) > 0.005f)
						{
							const float B = FMath::Clamp(St.Base, 0.f, 1.f) * Grow;
							const float Lo = FMath::Min(V, B), Hi = FMath::Max(V, B);
							DrawRect(WithA(Bone, In), TrackX, BY, TrackW * Lo, TrackH);
							DrawRect(WithA(St.Value > St.Base ? Gain : Loss, In), TrackX + TrackW * Lo, BY, TrackW * (Hi - Lo), TrackH);
						}
						else
						{
							DrawRect(WithA(Bone, In), TrackX, BY, TrackW * V, TrackH);
						}
						// Ticks every fifth of the bar, gunsmith style.
						for (int32 t = 1; t < 5; ++t)
						{
							DrawRect(WithA(PanelC, In), TrackX + TrackW * t / 5.f - 0.5f * K, BY, 1.f * K, TrackH);
						}
						TY += BarRow;
					}
					TY += 10.f * K;
				}
				for (int32 i = 0; i < Shown; ++i)
				{
					const bool bLastNote = bRoot && i == Shown - 1 && Shown > 1;
					DrawText(Lines[i], WithA(bLastNote ? Grey : (bB47 ? Cream : Bone), In), CX + Pad, TY, Body, BS);
					TY += BL;
				}
			}
		}
		// ---- (Round 6, zs.Menu.PauseMission) Paused in a 1947 mission: where it stands, under the rows - the objective,
		// the list with a lamp each, the time on the ground and the loot carried (his only if he gets out).
		const AZSGameState_Raid* PauseGS = (Page->bPausesGame && !bFront && bWarGame && bB47 && CVarMenuPauseMission.GetValueOnGameThread() != 0 && GetWorld())
			? GetWorld()->GetGameState<AZSGameState_Raid>() : nullptr;
		if (PauseGS && PauseGS->bWar && RowY.Num() > 0)
		{
			const float MX = ListX, MW = ListW, Pad = 18.f * K;
			const float MY = RowY.Last() + RowH + 30.f * K;
			const float HS = TS(Cond, 12.f), OS = TS(Cond, 17.f), RS = TS(Cond, 14.f);
			const float HH = Measure(TEXT("A"), Cond, HS).Y, OH = Measure(TEXT("A"), Cond, OS).Y, RHt = Measure(TEXT("A"), Cond, RS).Y;
			const float LineH = RHt + 9.f * K;
			const int32 NList = FMath::Min(PauseGS->WarChecklist.Num(), 6);
			const AZSGameMode_War* PauseGM = GetWorld()->GetAuthGameMode<AZSGameMode_War>();
			const float MH = Pad + HH + 8.f * K + OH + 14.f * K + NList * LineH + 12.f * K + RHt + Pad;
			const float PA = EaseOut((Age - 0.15f) / 0.3f);
			if (PA > 0.f && MY + MH < H - 40.f * K)
			{
				B47Panel(MX, MY, MW, MH, PA);
				float Y2 = MY + Pad;
				DrawText(Spaced(FString::Printf(TEXT("THE MISSION  /  %s"), *PauseGS->WarTerritoryName.ToUpper())), WithA(Amber, PA), MX + Pad, Y2, Cond, HS);
				const FString Clock = FString::Printf(TEXT("%d:%02d ON THE GROUND"), FMath::FloorToInt32(PauseGS->MissionTime / 60.f), FMath::FloorToInt32(PauseGS->MissionTime) % 60);
				DrawText(Clock, WithA(Grey, PA), MX + MW - Pad - Measure(Clock, Cond, HS).X, Y2, Cond, HS);
				Y2 += HH + 8.f * K;
				FString Obj = PauseGS->Objective.ToString().ToUpper();
				float ObjS = OS;
				const float ObjW = Measure(Obj, Cond, ObjS).X;
				if (ObjW > MW - Pad * 2.f && ObjW > 1.f) { ObjS *= FMath::Max(0.7f, (MW - Pad * 2.f) / ObjW); }
				while (Obj.Len() > 4 && Measure(Obj, Cond, ObjS).X > MW - Pad * 2.f) { Obj = Obj.LeftChop(2).TrimEnd() + TEXT("."); }
				DrawText(Obj, WithA(CreamHi, PA), MX + Pad, Y2, Cond, ObjS);
				Y2 += OH + 6.f * K;
				DrawRect(WithA(Amber, 0.45f * PA), MX + Pad, Y2, MW - Pad * 2.f, 1.f * K);
				Y2 += 8.f * K;
				for (int32 i = 0; i < NList; ++i)
				{
					const TPair<FString, bool>& Ln = PauseGS->WarChecklist[i];
					const float LH = RHt * 0.95f, LW = LH * 152.f / 239.f;
					if (UTexture2D* Lamp = B47(Ln.Value ? TEXT("T_B47_Lamp_Green") : TEXT("T_B47_Lamp_Red")))
					{
						DrawTexture(Lamp, MX + Pad, Y2 + (LineH - LH) * 0.5f, LW, LH, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, (Ln.Value ? 1.f : 0.45f) * PA), BLEND_Translucent);
					}
					FString Key = Ln.Key.ToUpper();
					while (Key.Len() > 4 && Measure(Key, Cond, RS).X > MW - Pad * 2.f - LW - 12.f * K) { Key = Key.LeftChop(2).TrimEnd() + TEXT("."); }
					DrawText(Key, WithA(Ln.Value ? Cream : Grey, PA), MX + Pad + LW + 12.f * K, Y2 + (LineH - RHt) * 0.5f, Cond, RS);
					Y2 += LineH;
				}
				Y2 += 12.f * K;
				if (PauseGM)
				{
					const int32 NLoot = PauseGM->GetCarriedLoot().Num();
					const FString LootL = FString::Printf(TEXT("LOOT CARRIED  %d"), NLoot);
					const FString LootV = ZSWarMarket::Money(PauseGM->GetCarriedValue());
					const FLinearColor LootC = NLoot > 0 ? FLinearColor(1.f, 0.78f, 0.3f, 1.f) : Grey;
					DrawText(LootL, WithA(LootC, PA), MX + Pad, Y2, Cond, RS);
					DrawText(LootV, WithA(LootC, PA), MX + MW - Pad - Measure(LootV, Cond, RS).X, Y2, Cond, RS);
				}
			}
		}
	}
	else
	{
		// ---- A collection page: picture tiles on the right (or in the right column when a gun or the survivor stands in
		// the middle), and everything about the highlighted one on the left.
		const int32 Cols = FMath::Max(1, Page->GridCols);
		const int32 N = Page->Items.Num();
		const bool bSide = Page->bShowcase || Page->bTurnSurvivor;
		const float InfoX = X0, InfoW = (bSide ? 330.f : 400.f) * K;
		const float Top = FMath::Max(176.f * K, Y);
		const float Bottom = H - 64.f * K;
		// The tiles start under the survivor card (top right).
		float CardBottom = 0.f;
		{
			const UZSProfileSubsystem* Pr = UZSProfileSubsystem::Get(this);
			const float NmH = Measure(TEXT("A"), Cond, TS(Cond, 22.f)).Y, SmH = Measure(TEXT("A"), Cond, TS(Cond, 11.f)).Y, BgH = Measure(TEXT("A"), Cond, TS(Cond, 24.f)).Y;
			CardBottom = 44.f * K + 16.f * K + NmH + (Pr && (bMil || Pr->GetPrestige() > 0) ? SmH + 4.f * K : 0.f) + 10.f * K + 4.f * K + 6.f * K + SmH + 14.f * K + SmH + BgH + 16.f * K;
		}
		const float GX1 = W - 56.f * K;
		const float GX0 = bSide ? GX1 - 380.f * K : InfoX + InfoW + 40.f * K;
		const float GY0 = FMath::Max(Top, CardBottom + 16.f * K);
		const float Gap = (bB47 ? 16.f : 10.f) * K;   // (round 6: room for the Bionic 47 slots' frames)
		const float TileW = (GX1 - GX0 - Gap * (Cols - 1)) / Cols;
		const float ImgH = TileW / FMath::Max(0.5f, Page->TileAspect);
		// Narrow tiles (beside a gun or the survivor): the name and the price on two lines, so neither is cut short.
		const bool bTwoLine = TileW < 190.f * K;
		const float StripH = (bTwoLine ? 44.f : 28.f) * K;
		const float TileH = ImgH + StripH;
		const int32 Rows = (N + Cols - 1) / Cols;
		const int32 VisRows = FMath::Max(1, FMath::FloorToInt((Bottom - GY0 + Gap) / (TileH + Gap)));
		const int32 SelRow = Page->Index / Cols;
		if (MenuGridKey != MenuPageKey) { MenuGridKey = MenuPageKey; GridFirstRow = 0; }
		if (SelRow < GridFirstRow) { GridFirstRow = SelRow; }
		if (SelRow >= GridFirstRow + VisRows) { GridFirstRow = SelRow - VisRows + 1; }
		GridFirstRow = FMath::Clamp(GridFirstRow, 0, FMath::Max(0, Rows - VisRows));
		const float NameS = TS(Cond, bTwoLine ? 14.f : 15.f), ValS = TS(Cond, bTwoLine ? 12.f : 13.f), TagS = TS(Cond, 11.f);
		const float NameH = Measure(TEXT("A"), Cond, NameS).Y, ValH = Measure(TEXT("A"), Cond, ValS).Y, TagH = Measure(TEXT("A"), Cond, TagS).Y;
		// A lighter plate under the picture, brightest at its foot (a floor light), so dark guns read against it.
		// (Round 6, Bionic 47: lamp-warm, as the pack's canvas, not the cool grey.)
		const FLinearColor PoolC = bB47 ? FLinearColor(0.95f, 0.72f, 0.42f) : FLinearColor(0.6f, 0.62f, 0.66f);
		auto Pool = [this, &WithA, PoolC](float PX, float PY, float PW, float PH, float A)
		{
			constexpr int32 Bands = 24;
			for (int32 b = 0; b < Bands; ++b)
			{
				const float T = static_cast<float>(b) / (Bands - 1);
				DrawRect(FLinearColor(PoolC.R, PoolC.G, PoolC.B, A * (0.35f + 0.65f * T * T)), PX, PY + PH * b / Bands, PW, PH / Bands + 0.5f);
			}
		};
		// (Round 6) The Bionic 47 tile: the pack's riveted slot round it (its dark canvas behind the picture), the name on
		// the pack's button plate - brass-lit when highlighted - as the list's rows.
		UTexture2D* const SlotTex = bB47 ? B47(TEXT("T_B47_Inventory_Slot")) : nullptr;
		for (int32 i = GridFirstRow * Cols; i < N && i < (GridFirstRow + VisRows) * Cols; ++i)
		{
			const FZSMenuItem& It = Page->Items[i];
			const bool bSel = i == Page->Index;
			const int32 R = i / Cols - GridFirstRow, Cc = i % Cols;
			const float TileIn = EaseOut((Age - 0.03f - (R * Cols + Cc) * 0.02f) / 0.22f);
			const float TX = GX0 + Cc * (TileW + Gap) + (1.f - TileIn) * 30.f * K;
			const float TY = GY0 + R * (TileH + Gap);
			if (SlotTex)
			{
				if (bSel)
				{
					// A brass glow round the highlighted one.
					DrawRect(WithA(Amber, 0.16f * TileIn), TX - 9.f * K, TY - 9.f * K, TileW + 18.f * K, TileH + 18.f * K);
				}
				const float SL = bSel ? 1.f : 0.7f;
				DrawNine(SlotTex, TX - 5.f * K, TY - 5.f * K, TileW + 10.f * K, TileH + 10.f * K, 120.f, 120.f, 120.f, 120.f, 0.08f * K, FLinearColor(SL, SL, SL, TileIn));
			}
			else
			{
			DrawRect(WithA(FLinearColor(0.012f, 0.013f, 0.015f, bSel ? 0.97f : 0.9f), TileIn), TX, TY, TileW, TileH);
			}
			Pool(TX + (SlotTex ? 6.f * K : 0.f), TY + (SlotTex ? 6.f * K : 0.f), TileW - (SlotTex ? 12.f * K : 0.f), ImgH - (SlotTex ? 6.f * K : 0.f), (bSel ? 0.075f : 0.045f) * TileIn);
			UTexture2D* Img = GetMenuImage(It.Image);
			const float Lum = It.bEnabled ? 1.f : 0.3f;
			if (Img)
			{
				const float IA = static_cast<float>(Img->GetSizeX()) / FMath::Max(1, Img->GetSizeY());
				const float PadI = 8.f * K;
				float DW = TileW - PadI * 2.f, DH = DW / IA;
				if (DH > ImgH - PadI * 2.f) { DH = ImgH - PadI * 2.f; DW = DH * IA; }
				DrawTexture(Img, TX + (TileW - DW) * 0.5f, TY + (ImgH - DH) * 0.5f, DW, DH, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum, Lum, Lum, TileIn), BLEND_Translucent);
			}
			else if (It.Swatch.A > 0.f)
			{
				// A colour chip: the colour, lit from above (lighter at the top, a soft sheen across), framed.
				const float PadS = 14.f * K;
				const float SX = TX + PadS, SY = TY + PadS, SW = TileW - PadS * 2.f, SH = ImgH - PadS * 2.f;
				constexpr int32 Bands = 16;
				for (int32 b = 0; b < Bands; ++b)
				{
					const float T = static_cast<float>(b) / (Bands - 1);
					const float Lift = 1.25f - 0.45f * T;
					const FLinearColor C(FMath::Min(1.f, It.Swatch.R * Lift * Lum + 0.015f), FMath::Min(1.f, It.Swatch.G * Lift * Lum + 0.015f), FMath::Min(1.f, It.Swatch.B * Lift * Lum + 0.015f), TileIn);
					DrawRect(C, SX, SY + SH * b / Bands, SW, SH / Bands + 0.5f);
				}
				DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.07f * TileIn), SX, SY, SW, SH * 0.18f);
				Frame(SX, SY, SW, SH, FLinearColor(1.f, 1.f, 1.f, 0.12f * TileIn), 1.f * K);
			}
			else
			{
				// No picture: the name, big, in its place.
				const float BS2 = TS(Cond, 20.f);
				const TArray<FString> BL = Wrap(It.Label.ToString().ToUpper(), TileW - 24.f * K, Cond, BS2);
				const float LH = Measure(TEXT("A"), Cond, BS2).Y;
				// (Under the tile's tag, when it has one: a two-line name ran into LOCKED.)
				const float TagFoot = It.Tag.IsEmpty() ? 0.f : (SlotTex ? 16.f : 12.f) * K + TagH;
				const float NameTall = LH * FMath::Min(2, BL.Num());
				float BY = TY + FMath::Max((ImgH - NameTall) * 0.5f, FMath::Min(TagFoot, ImgH - NameTall));
				for (int32 l = 0; l < BL.Num() && l < 2; ++l)
				{
					DrawText(BL[l], WithA(It.bEnabled ? Bone : DimGrey, TileIn), TX + (TileW - Measure(BL[l], Cond, BS2).X) * 0.5f, BY, Cond, BS2);
					BY += LH;
				}
			}
			if (It.Accent.A > 0.f)
			{
				DrawRect(WithA(It.Accent, TileIn), TX + (SlotTex ? 6.f * K : 0.f), TY + ImgH - 3.f * K, TileW - (SlotTex ? 12.f * K : 0.f), 3.f * K);   // rarity along the picture's foot
			}
			// Name strip: the name on the left, the price or state on the right (no picture: the name is already big above).
			if (SlotTex)
			{
				if (UTexture2D* StripTex = B47(bSel ? TEXT("T_B47_Button_Hovered") : (It.bEnabled ? TEXT("T_B47_Button_Normal") : TEXT("T_B47_Button_Disabled"))))
				{
					const float SL = bSel ? 0.95f + 0.05f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 3.f) : 0.74f;
					DrawNine(StripTex, TX + 2.f * K, TY + ImgH, TileW - 4.f * K, StripH - 2.f * K, 150.f, 0.f, 150.f, 0.f, (StripH - 2.f * K) / FMath::Max(1, StripTex->GetSizeY()), FLinearColor(SL, SL, SL, TileIn));
				}
			}
			else
			{
			DrawRect(WithA(bSel ? Orange : FLinearColor(0.03f, 0.032f, 0.036f, 0.96f), TileIn), TX, TY + ImgH, TileW, StripH);
			}
			const FString V = It.Value.ToString().ToUpper();
			const float VW = V.IsEmpty() ? 0.f : Measure(V, Cond, ValS).X;
			FString L = (Img || It.Swatch.A > 0.f) ? It.Label.ToString().ToUpper() : FString();
			const bool bStack = bTwoLine && !L.IsEmpty();   // one line each; a tile without a picture has its name above
			const float StripPad = (SlotTex ? 16.f : 8.f) * K;   // (the plate's riveted ends)
			const float Avail = TileW - StripPad * 2.f - (VW > 0.f && !bStack ? VW + 10.f * K : 0.f);
			// A long name shrinks to fit first (down to 4/5 size), and only then is cut short with "...".
			float LabelS = NameS;
			const float FullW = L.IsEmpty() ? 0.f : Measure(L, Cond, NameS).X;
			if (!L.IsEmpty() && FullW > Avail)
			{
				LabelS = NameS * FMath::Max(0.8f, Avail / FullW);
				if (Measure(L, Cond, LabelS).X > Avail)
				{
					while (L.Len() > 3 && Measure(L + TEXT("..."), Cond, LabelS).X > Avail) { L.LeftChopInline(1); }
					L = L.TrimEnd() + TEXT("...");
				}
			}
			const float LabelH = NameH * LabelS / NameS;
			const float NameY = bStack ? TY + ImgH + 4.f * K + (NameH - LabelH) * 0.5f : TY + ImgH + (StripH - LabelH) * 0.5f;
			const FLinearColor NameC = SlotTex ? (It.bEnabled ? (bSel ? CreamHi : Cream) : FLinearColor(0.42f, 0.4f, 0.35f, 1.f)) : (bSel ? Ink : (It.bEnabled ? Bone : DimGrey));
			if (SlotTex) { DrawText(L, FLinearColor(0.f, 0.f, 0.f, 0.8f * TileIn), TX + StripPad + 1.5f * K, NameY + 1.5f * K, Cond, LabelS); }
			DrawText(L, WithA(NameC, TileIn), TX + StripPad, NameY, Cond, LabelS);
			if (!V.IsEmpty())
			{
				const FLinearColor VC = SlotTex ? (!It.bEnabled ? FLinearColor(0.42f, 0.4f, 0.35f, 1.f) : (It.Accent.A > 0.f ? It.Accent : (bSel ? CreamHi : Amber)))
					: (bSel ? Ink : (!It.bEnabled ? DimGrey : (It.Accent.A > 0.f ? It.Accent : Gold)));
				const float ValY = bStack ? TY + ImgH + 4.f * K + NameH - 1.f * K : TY + ImgH + (StripH - ValH) * 0.5f;
				DrawText(V, WithA(VC, TileIn), bStack ? TX + StripPad : TX + TileW - StripPad - VW, ValY, Cond, ValS);
			}
			const FString Tg = It.Tag.ToString().ToUpper();
			if (!Tg.IsEmpty())
			{
				const bool bHot = Tg.Contains(TEXT("EQUIP")) || Tg.Contains(TEXT("WORN")) || Tg.Contains(TEXT("ACTIVE")) || Tg.Contains(TEXT("FITTED"));
				const float TW2 = Measure(Tg, Cond, TagS).X + 10.f * K;
				const float TgX = TX + (SlotTex ? 10.f : 6.f) * K, TgY = TY + (SlotTex ? 10.f : 6.f) * K;
				if (SlotTex)
				{
					// (Bionic 47: EQUIPPED on a lit amber chip, LOCKED on a dark one with a brass edge.)
					DrawRect(WithA(bHot ? Amber : FLinearColor(0.07f, 0.065f, 0.05f, 0.92f), TileIn), TgX, TgY, TW2, TagH + 4.f * K);
					if (!bHot) { Frame(TgX, TgY, TW2, TagH + 4.f * K, WithA(FLinearColor(Amber.R, Amber.G, Amber.B, 0.6f), TileIn), 1.f * K); }
					DrawText(Tg, WithA(bHot ? Ink : Cream, TileIn), TgX + 5.f * K, TgY + 2.f * K, Cond, TagS);
				}
				else
				{
				DrawRect(WithA(bHot ? Orange : FLinearColor(0.86f, 0.84f, 0.8f, 1.f), TileIn), TX + 6.f * K, TY + 6.f * K, TW2, TagH + 4.f * K);
				DrawText(Tg, WithA(Ink, TileIn), TX + 11.f * K, TY + 8.f * K, Cond, TagS);
				}
			}
			if (!SlotTex)
			{
				Frame(TX, TY, TileW, TileH, WithA(bSel ? Orange : Line, TileIn), (bSel ? 2.f : 1.f) * K);
			}
		}
		if (Rows > VisRows)
		{
			// More rows: a scroll bar beside the tiles and a count.
			const float TrackX = GX1 + 12.f * K, TrackH = VisRows * (TileH + Gap) - Gap;
			DrawRect(Line, TrackX, GY0, 3.f * K, TrackH);
			DrawRect((bB47 ? Amber : Orange), TrackX, GY0 + TrackH * GridFirstRow / Rows, 3.f * K, TrackH * VisRows / Rows);
			const FString More = FString::Printf(TEXT("%d / %d"), Page->Index + 1, N);
			DrawText(More, Grey, GX1 - Measure(More, Cond, TS(Cond, 12.f)).X, GY0 + TrackH + 6.f * K, Cond, TS(Cond, 12.f));
		}

		// ---- The highlighted item, on the left: its picture (when nothing stands in the middle), name, price, bars, text.
		if (Page->Items.IsValidIndex(Page->Index))
		{
			const FZSMenuItem& It = Page->Items[Page->Index];
			const float Pad = 16.f * K;
			const float CW2 = InfoW - Pad * 2.f;
			// Beside the survivor (no picture, no bars): a card the height of its words, not an empty column.
			// (Round 6: the same beside the gun on the bench's part pages - OPTIC, FINISH - where a tall empty column stood.)
			const float PanelH = ((Page->bTurnSurvivor || (bB47 && Page->bShowcase)) && It.Stats.Num() == 0) ? FMath::Min(Bottom - Top, 340.f * K) : Bottom - Top;
			// (Round 6: the Bionic 47 card - the riveted panel, cream words, amber for the price - as the list pages' cards.)
			const FLinearColor InfoText = bB47 ? Cream : Bone, InfoHot = bB47 ? Amber : Orange;
			if (bB47)
			{
				B47Panel(InfoX, Top, InfoW, PanelH, In);
			}
			else
			{
			DrawRect(WithA(PanelC, In), InfoX, Top, InfoW, PanelH);
			Frame(InfoX, Top, InfoW, PanelH, WithA(Line, In), 1.f * K);
			DrawRect(Orange, InfoX - 1.f * K, Top - 1.f * K, 28.f * K, 2.f * K);
			}
			float IY = Top + Pad;
			if (UTexture2D* Img = !bSide ? GetMenuImage(It.Image) : nullptr)
			{
				const float IA = static_cast<float>(Img->GetSizeX()) / FMath::Max(1, Img->GetSizeY());
				const float BoxH = CW2 / FMath::Max(1.6f, IA);
				Pool(InfoX + Pad, IY, CW2, BoxH, 0.05f * In);
				float DW = CW2, DH = DW / IA;
				if (DH > BoxH) { DH = BoxH; DW = DH * IA; }
				const float Lum2 = It.bEnabled ? 1.f : 0.4f;
				DrawTexture(Img, InfoX + Pad + (CW2 - DW) * 0.5f, IY + (BoxH - DH) * 0.5f, DW, DH, 0.f, 0.f, 1.f, 1.f, FLinearColor(Lum2, Lum2, Lum2, In), BLEND_Translucent);
				IY += BoxH + 10.f * K;
			}
			const float HS2 = TS(Cond, 30.f);
			const TArray<FString> NL = Wrap(It.Label.ToString().ToUpper(), CW2, Cond, HS2);
			const float NLH = Measure(TEXT("A"), Cond, HS2).Y;
			for (int32 l = 0; l < NL.Num() && l < 2; ++l)
			{
				DrawText(NL[l], WithA(InfoText, In), InfoX + Pad, IY, Cond, HS2);
				IY += NLH;
			}
			const FString V = It.Value.ToString().ToUpper(), Tg = It.Tag.ToString().ToUpper();
			if (!V.IsEmpty() || !Tg.IsEmpty())
			{
				const float VS2 = TS(Cond, 17.f);
				const FString VL = Tg.IsEmpty() ? V : (V.IsEmpty() ? Tg : Tg + TEXT("     ") + V);
				DrawText(VL, WithA(It.bEnabled ? (It.Accent.A > 0.f ? It.Accent : InfoHot) : DimGrey, In), InfoX + Pad, IY + 2.f * K, Cond, VS2);
				IY += Measure(TEXT("A"), Cond, VS2).Y + 6.f * K;
			}
			DrawRect(WithA(Line, In), InfoX + Pad, IY + 4.f * K, CW2, 1.f * K);
			IY += 14.f * K;
			if (It.Stats.Num() > 0)
			{
				const FLinearColor Gain(FColor(111, 191, 74)), Loss(FColor(217, 70, 43));
				const float LS = TS(Cond, 12.f), BarRow = 21.f * K, LabelW = 92.f * K;
				const float TrackX = InfoX + Pad + LabelW, TrackW = CW2 - LabelW, TrackH = 6.f * K;
				const float Grow = EaseOut((Age - 0.08f) / 0.35f);
				for (const FZSMenuItem::FStat& St : It.Stats)
				{
					const float LH2 = Measure(TEXT("A"), Cond, LS).Y;
					DrawText(St.Label, WithA(Grey, In), InfoX + Pad, IY + (BarRow - LH2) * 0.5f - 2.f * K, Cond, LS);
					const float BY = IY + (BarRow - TrackH) * 0.5f - 1.f * K;
					DrawRect(WithA(Line, In), TrackX, BY, TrackW, TrackH);
					const float Vv = FMath::Clamp(St.Value, 0.f, 1.f) * Grow;
					if (St.Base >= 0.f && FMath::Abs(St.Value - St.Base) > 0.005f)
					{
						const float B = FMath::Clamp(St.Base, 0.f, 1.f) * Grow;
						const float Lo = FMath::Min(Vv, B), Hi = FMath::Max(Vv, B);
						DrawRect(WithA(InfoText, In), TrackX, BY, TrackW * Lo, TrackH);
						DrawRect(WithA(St.Value > St.Base ? Gain : Loss, In), TrackX + TrackW * Lo, BY, TrackW * (Hi - Lo), TrackH);
					}
					else
					{
						DrawRect(WithA(InfoText, In), TrackX, BY, TrackW * Vv, TrackH);
					}
					for (int32 t = 1; t < 5; ++t)
					{
						DrawRect(WithA(PanelC, In), TrackX + TrackW * t / 5.f - 0.5f * K, BY, 1.f * K, TrackH);
					}
					IY += BarRow;
				}
				IY += 10.f * K;
			}
			// The words: what it is, what it does, why it can't be had yet. A short all-caps first line is dropped (the
			// name above says it).
			FString Text = It.Detail.ToString();
			{
				FString First, Rest;
				if (Text.Split(TEXT("\n"), &First, &Rest) && First.Len() <= 40 && First.ToUpper() == First && First.Len() >= 3)
				{
					Text = Rest.TrimStart();
				}
			}
			if (!Text.IsEmpty())
			{
				const float BS = TS(Body, 14.f);
				const float BL = Measure(TEXT("A"), Body, BS).Y * 1.15f;
				const TArray<FString> Lines = Wrap(Text, CW2, Body, BS);
				for (int32 l = 0; l < Lines.Num() && IY + BL < Top + PanelH - Pad; ++l)
				{
					DrawText(Lines[l], WithA(Lines[l].IsEmpty() ? Grey : InfoText, In), InfoX + Pad, IY, Body, BS);
					IY += BL;
				}
			}
		}
	}

	// ---- The survivor card, top right: level, XP, cash and what the stash is worth (prices need something to
	// compare against, so it's on every page). (Not over 1947's war map, which takes the whole right of the screen.)
	const UZSProfileSubsystem* CardProfile = (Page->bWarMap || Page->bGunBench) ? nullptr : UZSProfileSubsystem::Get(this);   // (nor over the gunsmith's bench: its callouts)
	if (const UZSProfileSubsystem* Profile = CardProfile)
	{
		const float PW = 330.f * K, Pad = 16.f * K;
		const float PX = W - 48.f * K - PW + (1.f - In) * 40.f * K, PY = 44.f * K;
		const float NameS = TS(Cond, 22.f), SmallS = TS(Cond, 11.f), LvS = TS(Cond, 20.f), BigS = TS(Cond, 24.f);
		const float NameH = Measure(TEXT("A"), Cond, NameS).Y, SmallH = Measure(TEXT("A"), Cond, SmallS).Y, BigH = Measure(TEXT("A"), Cond, BigS).Y;
		const bool bPrestige = bMil || Profile->GetPrestige() > 0;   // (the line under the name: the rank, in the SEAL game)
		const float PH = Pad + NameH + (bPrestige ? SmallH + 4.f * K : 0.f) + 10.f * K + 4.f * K + 6.f * K + SmallH + 14.f * K + SmallH + BigH + Pad;
		if (bB47)
		{
			B47Panel(PX, PY, PW, PH, In);
		}
		else
		{
		DrawRect(WithA(FLinearColor(PanelC.R, PanelC.G, PanelC.B, 0.9f), In), PX, PY, PW, PH);
		Frame(PX, PY, PW, PH, WithA(Line, In), 1.f * K);
		// Bone corner brackets.
		const float CL = 10.f * K, CT = 2.f * K;
		for (int32 cx = 0; cx < 2; ++cx)
		{
			for (int32 cy = 0; cy < 2; ++cy)
			{
				const float BX = cx ? PX + PW - CL + 1.f * K : PX - 1.f * K, BY = cy ? PY + PH - CT + 1.f * K : PY - 1.f * K;
				DrawRect(WithA(Bone, In), BX, BY, CL, CT);
				DrawRect(WithA(Bone, In), cx ? PX + PW - CT + 1.f * K : PX - 1.f * K, cy ? PY + PH - CL + 1.f * K : PY - 1.f * K, CT, CL);
			}
		}
		}
		float Y2 = PY + Pad;
		const FString CardName = bWarGame ? (WarSide == EZSWarSide::None ? FString(TEXT("NO SIDE YET")) : ZSWar::LeaderName(WarSide)) : FString(bMil ? TEXT("KESTREL ONE") : TEXT("SURVIVOR"));
		DrawText(Spaced(CardName), WithA(Bone, In), PX + Pad, Y2, Cond, NameS);
		// (20 Dec: the war has its own soldier's level, 1-30, and stat points instead of credits.)
		const bool bWarLv = bWarGame && WarNow;
		int32 WarInto = 0, WarNeed = 0;
		if (bWarLv) { ZSWarProgress::LevelProgress(*WarNow, WarInto, WarNeed); }
		const int32 CardLevel = bWarLv ? ZSWarProgress::Level(*WarNow) : Profile->GetLevel();
		const FString Lv = FString::Printf(TEXT("%d"), CardLevel);
		const float LvW = Measure(Lv, Cond, LvS).X;
		DrawText(Lv, WithA(Orange, In), PX + PW - Pad - LvW, Y2 + 2.f * K, Cond, LvS);
		DrawText(TEXT("LEVEL"), WithA(Grey, In), PX + PW - Pad - LvW - Measure(TEXT("LEVEL "), Cond, SmallS).X, Y2 + NameH - SmallH - 2.f * K, Cond, SmallS);
		Y2 += NameH;
		if (bPrestige)
		{
			const FString PrestigeLine = Profile->GetPrestige() > 0
				? FString::Printf(TEXT("PRESTIGE %d  %s"), Profile->GetPrestige(), *UZSProfileSubsystem::PrestigeTier(Profile->GetPrestige()).ToString().ToUpper()) : FString();
			const FString RankLine = bWarGame ? (WarNow && WarSide != EZSWarSide::None
				? FString::Printf(TEXT("%s   TIER %d"), *ZSWar::TierName(WarSide, WarNow->Tier).ToUpper(), static_cast<int32>(WarNow->Tier)) : FString(TEXT("UNITED STATES  OR  THE REICH")))
				: ZSBunkerMenus::RankFor(Profile->GetLevel());
			DrawText(bMil ? Spaced(RankLine) + (PrestigeLine.IsEmpty() ? FString() : TEXT("   ") + PrestigeLine) : PrestigeLine,
				WithA(bMil ? Orange : Gold, In), PX + Pad, Y2 + 2.f * K, Cond, SmallS);
			Y2 += SmallH + 4.f * K;
		}
		Y2 += 10.f * K;
		const float Pct = bWarLv ? (WarNeed > 0 ? FMath::Clamp(static_cast<float>(WarInto) / WarNeed, 0.f, 1.f) : 1.f)
			: FMath::Clamp(static_cast<float>(Profile->GetLevelXP()) / FMath::Max(1, Profile->GetXPToNextLevel()), 0.f, 1.f);
		DrawRect(WithA(Line, In), PX + Pad, Y2, PW - Pad * 2.f, 4.f * K);
		DrawRect(WithA(Orange, In), PX + Pad, Y2, (PW - Pad * 2.f) * Pct * In, 4.f * K);
		Y2 += 4.f * K + 6.f * K;
		DrawText(bWarLv && WarNeed <= 0 ? FString(TEXT("XP  TOP LEVEL")) : FString::Printf(TEXT("XP %s / %s"), *FText::AsNumber(bWarLv ? WarInto : Profile->GetLevelXP()).ToString(), *FText::AsNumber(bWarLv ? WarNeed : Profile->GetXPToNextLevel()).ToString()),
			WithA(Grey, In), PX + Pad, Y2, Cond, SmallS);
		const FString Next = bWarLv && WarNeed <= 0 ? FString() : FString::Printf(TEXT("NEXT: LEVEL %d"), CardLevel + 1);
		DrawText(Next, WithA(Grey, In), PX + PW - Pad - Measure(Next, Cond, SmallS).X, Y2, Cond, SmallS);
		Y2 += SmallH + 7.f * K;
		DrawRect(WithA(Line, In), PX + Pad, Y2, PW - Pad * 2.f, 1.f * K);
		Y2 += 7.f * K;
		const float Col2 = PX + PW * 0.5f + 6.f * K;
		if (bWarGame)
		{
			// 1947: the codex orbs you have brought home, and how much of Europe your side holds.
			int32 Held = 0;
			if (WarNow && WarSide != EZSWarSide::None)
			{
				for (const ZSWar::FTerritory& T : ZSWar::Territories()) { Held += ZSWar::HolderOf(*WarNow, T.Id) == WarSide ? 1 : 0; }
			}
			// Three columns: the stat points to spend, the orbs, and the credits the market takes (20 Dec, evening: the market is
			// back - CREDITS here, so its prices have something beside them; the territories held are in the main menu's subtitle).
			const float ColW = (PW - Pad * 2.f) / 3.f;
			const float CA = PX + Pad, CB = CA + ColW, CC = CA + ColW * 2.f;
			DrawText(TEXT("STAT POINTS"), WithA(Grey, In), CA, Y2, Cond, SmallS);
			DrawText(TEXT("CODEX ORBS"), WithA(Grey, In), CB, Y2, Cond, SmallS);
			DrawText(TEXT("CREDITS"), WithA(Grey, In), CC, Y2, Cond, SmallS);
			Y2 += SmallH;
			const FLinearColor OrbC(0.35f, 0.95f, 1.f, 1.f);
			const int32 FreePoints = WarNow ? ZSWarProgress::PointsFree(*WarNow) : 0;
			DrawText(FString::Printf(TEXT("%d"), FreePoints), WithA(FreePoints > 0 ? (bB47 ? Amber : Gold) : Grey, In), CA, Y2, Cond, BigS);
			DrawText(FString::Printf(TEXT("%d"), WarNow ? WarNow->Orbs : 0), WithA(OrbC, In), CB, Y2, Cond, BigS);
			{
				const FString Cr = ZSWarMarket::Money(WarNow ? WarNow->Credits : 0);
				float CrW = 0.f, CrH = 0.f;
				GetTextSize(Cr, CrW, CrH, Cond, BigS);
				const float CrS = CrW > ColW - 6.f && CrW > 1.f ? BigS * (ColW - 6.f) / CrW : BigS;   // ("$123,456" still fits its column)
				DrawText(Cr, WithA(FLinearColor(1.f, 0.78f, 0.3f, 1.f), In), CC, Y2 + (BigS - CrS) * 12.f, Cond, CrS);
				(void)Held;
			}
		}
		else
		{
		DrawText(bMil ? TEXT("FUNDS") : TEXT("CASH"), WithA(Grey, In), PX + Pad, Y2, Cond, SmallS);
		DrawText(bMil ? (AZSRaidTerrain::IsSealTheatre() ? TEXT("RAIDS WON") : TEXT("ARSENAL")) : TEXT("STASH VALUE"), WithA(Grey, In), Col2, Y2, Cond, SmallS);
		Y2 += SmallH;
		DrawText(FString::Printf(TEXT("$%s"), *FText::AsNumber(Profile->GetCash()).ToString()), WithA(Bone, In), PX + Pad, Y2, Cond, BigS);
		DrawText(bMil ? (AZSRaidTerrain::IsSealTheatre() && Profile->GetSave() ? FString::Printf(TEXT("%d"), Profile->GetSave()->Seal.Won) : FString::Printf(TEXT("%d WEAPONS"), Profile->GetWeapons().Num())) : FString::Printf(TEXT("$%s"), *FText::AsNumber(Profile->GetStashValue()).ToString()),
			WithA(bMil ? Bone : Gold, In), Col2, Y2, Cond, BigS);
		}

		// ---- Main menu: NEXT UP - what the next level of each gun in the loadout and of the survivor unlock, so there's
		// always a goal in sight. Off by default: the main menu keeps to level, XP, cash and stash (zs.MenuExtras 1).
		if (bRoot && CVarZSMenuExtras.GetValueOnGameThread() != 0)
		{
			struct FGoal { FString Name; FString Level; FString Unlock; float Pct = 0.f; };
			TArray<FGoal> Goals;
			const FZSLoadout Loadout = Profile->GetLoadout(Profile->GetActiveLoadoutIndex());
			for (const FGuid& Gid : { Loadout.Primary, Loadout.Secondary })
			{
				const FZSInventoryWeapon* Wpn = Gid.IsValid() ? Profile->FindWeapon(Gid) : nullptr;
				if (!Wpn)
				{
					continue;
				}
				const int32 L = Profile->GetWeaponLevel(Wpn->ItemId);
				int32 XP = 0, Need = 1;
				Profile->GetWeaponLevelProgress(Wpn->ItemId, XP, Need);
				// The next level at which this gun unlocks something, and what.
				int32 NextL = MAX_int32;
				TArray<FString> Names;
				auto Offer = [&NextL, &Names, L](int32 Req, const FString& What)
				{
					if (Req <= L) { return; }
					if (Req < NextL) { NextL = Req; Names.Reset(); }
					if (Req == NextL) { Names.Add(What); }
				};
				if (const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Wpn->ItemId))
				{
					for (const FName AttId : E->Attachments)
					{
						if (const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttId)) { Offer(A->RequiredLevel, A->DisplayName.ToString()); }
					}
				}
				for (const ZSWeaponCatalog::FCamo& C : ZSWeaponCatalog::Camos())
				{
					if (C.Price <= 0) { Offer(C.RequiredLevel, C.DisplayName.ToString() + TEXT(" camo")); }   // premium ones are bought
				}
				FGoal G;
				G.Name = ZSWeaponCatalog::DisplayName(Wpn->ItemId).ToString().ToUpper();
				G.Level = FString::Printf(TEXT("LV %d"), L);
				G.Unlock = NextL == MAX_int32 ? FString(TEXT("Everything unlocked"))
					: FString::Printf(TEXT("LV %d: %s%s"), NextL, *Names[0], Names.Num() > 1 ? *FString::Printf(TEXT(" +%d more"), Names.Num() - 1) : TEXT(""));
				G.Pct = FMath::Clamp(static_cast<float>(XP) / FMath::Max(1, Need), 0.f, 1.f);
				Goals.Add(G);
			}
			{
				// The survivor: the next level at which the market opens up a gun, an attachment or a piece of gear.
				const int32 SurvLv = Profile->GetLevel();
				int32 NextL = MAX_int32;
				TArray<FString> Names;
				auto Offer = [&NextL, &Names, SurvLv](int32 Req, const FString& What)
				{
					if (Req <= SurvLv) { return; }
					if (Req < NextL) { NextL = Req; Names.Reset(); }
					if (Req == NextL) { Names.Add(What); }
				};
				for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All()) { Offer(E.RequiredLevel, E.DisplayName.ToString()); }
				for (const ZSWeaponCatalog::FAttachment& A : ZSWeaponCatalog::Attachments()) { Offer(A.RequiredLevel, A.DisplayName.ToString()); }
				for (const ZSGearCatalog::FGear& Gear : ZSGearCatalog::All()) { Offer(Gear.RequiredLevel, Gear.DisplayName.ToString()); }
				FGoal G;
				G.Name = bMil ? TEXT("OPERATOR") : TEXT("SURVIVOR");
				G.Level = FString::Printf(TEXT("LV %d"), SurvLv);
				G.Unlock = NextL == MAX_int32 ? FString(TEXT("The whole market is open"))
					: FString::Printf(TEXT("LV %d in the market: %s%s"), NextL, *Names[0], Names.Num() > 1 ? *FString::Printf(TEXT(" +%d more"), Names.Num() - 1) : TEXT(""));
				G.Pct = Pct;
				Goals.Add(G);
			}
			if (const UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this))
			{
				// The daily or weekly contract closest to done, with what it pays.
				const TArray<FZSMissionStatus> Active = Missions->GetActive();
				const FZSMissionStatus* Best = nullptr;
				float BestPct = -1.f;
				for (const FZSMissionStatus& M : Active)
				{
					if (M.bComplete || M.Mission.Kind == EZSMissionKind::Story) { continue; }
					const float Pc = static_cast<float>(M.Total()) / FMath::Max(1, M.Mission.Target);
					if (Pc > BestPct) { BestPct = Pc; Best = &M; }
				}
				if (Best)
				{
					FGoal G;
					G.Name = Best->Mission.Kind == EZSMissionKind::Weekly ? TEXT("WEEKLY CONTRACT") : TEXT("DAILY CONTRACT");
					G.Level = FString::Printf(TEXT("+$%s"), *FText::AsNumber(Best->Mission.RewardCash).ToString());
					G.Unlock = FString::Printf(TEXT("%s  (%s / %s)"), *Best->Mission.Title.ToString(), *FText::AsNumber(Best->Total()).ToString(),
						*FText::AsNumber(Best->Mission.Target).ToString());
					G.Pct = FMath::Clamp(BestPct, 0.f, 1.f);
					Goals.Add(G);
				}
			}
			const float GoalRowS = TS(Cond, 15.f), SubS = TS(Cond, 12.f);
			const float GoalRowH = Measure(TEXT("A"), Cond, GoalRowS).Y, SubH = Measure(TEXT("A"), Cond, SubS).Y;
			const float GY = PY + PH + 14.f * K;
			const float Each = GoalRowH + 3.f * K + SubH + 5.f * K + 3.f * K + 10.f * K;
			const float GH = Pad + SmallH + 8.f * K + Goals.Num() * Each + Pad - 10.f * K;
			DrawRect(WithA(FLinearColor(PanelC.R, PanelC.G, PanelC.B, 0.9f), In), PX, GY, PW, GH);
			Frame(PX, GY, PW, GH, WithA(Line, In), 1.f * K);
			DrawRect(WithA(Orange, In), PX, GY, 3.f * K, GH);   // the hot edge
			float GYc = GY + Pad;
			DrawText(Spaced(TEXT("NEXT UP")), WithA(Orange, In), PX + Pad, GYc, Cond, SmallS);
			GYc += SmallH + 8.f * K;
			for (const FGoal& G : Goals)
			{
				DrawText(G.Name, WithA(Bone, In), PX + Pad, GYc, Cond, GoalRowS);
				DrawText(G.Level, WithA(Orange, In), PX + PW - Pad - Measure(G.Level, Cond, GoalRowS).X, GYc, Cond, GoalRowS);
				GYc += GoalRowH + 3.f * K;
				DrawText(G.Unlock, WithA(Grey, In), PX + Pad, GYc, Cond, SubS);
				GYc += SubH + 5.f * K;
				DrawRect(WithA(Line, In), PX + Pad, GYc, PW - Pad * 2.f, 3.f * K);
				DrawRect(WithA(Gold, In), PX + Pad, GYc, (PW - Pad * 2.f) * G.Pct * In, 3.f * K);
				GYc += 3.f * K + 10.f * K;
			}
		}
	}

	// ---- Main menu only: the field report (news from the camp, or a tip). Off by default (zs.MenuExtras 1).
	if (bRoot && CVarZSMenuExtras.GetValueOnGameThread() != 0)
	{
		FString Title, Text;
		const AZSBunkerGameMode* BGM = GetWorld()->GetAuthGameMode<AZSBunkerGameMode>();
		if (BGM && !BGM->Notice.IsEmpty())
		{
			Title = bMil ? TEXT("Word from the TOC") : TEXT("Word from the camp");
			Text = BGM->Notice.ToString();
		}
		else
		{
			static const TCHAR* Tips[][2] = {
				{ TEXT("Hordes come every few minutes"), TEXT("A warning sounds before they hit and the compass shows their side. Find a corridor and make them come to you.") },
				{ TEXT("The pistol never runs dry"), TEXT("Your sidearm has endless reserve ammo. Rifles don't: ammo caches are amber on the minimap.") },
				{ TEXT("Search everything"), TEXT("Supply boxes are quick, military crates hold better finds, and lockers take longest but pay the most.") },
				{ TEXT("Earn the way out"), TEXT("The exfil opens once you've killed 500 or found the haul. Then hold the LZ roof until the bird lands and you keep everything you found.") },
				{ TEXT("Hold the ramps"), TEXT("The LZ building has two ramps up. Everything that wants you on the roof has to come up one of them.") },
			};
			const int32 Day = FDateTime::Now().GetDayOfYear();
			Title = Tips[Day % UE_ARRAY_COUNT(Tips)][0];
			Text = Tips[Day % UE_ARRAY_COUNT(Tips)][1];
		}
		const float FX = X0, FW = 380.f * K, Pad = 14.f * K;
		const float KS = TS(Cond, 12.f), T1 = TS(Cond, 18.f), T2 = TS(Body, 13.f);
		const TArray<FString> Lines = Wrap(Text, FW - Pad * 2.f, Body, T2);
		const float L2 = Measure(TEXT("A"), Body, T2).Y * 1.12f;
		const float FH = Pad + Measure(TEXT("A"), Cond, KS).Y + 6.f * K + Measure(TEXT("A"), Cond, T1).Y + 4.f * K + FMath::Min(3, Lines.Num()) * L2 + Pad;
		const float FY = H - 60.f * K - FH;
		DrawRect(WithA(FLinearColor(PanelC.R, PanelC.G, PanelC.B, 0.92f), In), FX, FY, FW, FH);
		Frame(FX, FY, FW, FH, WithA(Line, In), 1.f * K);
		float Y3 = FY + Pad;
		DrawText(Spaced(TEXT("FIELD REPORT")), WithA(Orange, In), FX + Pad, Y3, Cond, KS);
		Y3 += Measure(TEXT("A"), Cond, KS).Y + 6.f * K;
		DrawText(Title.ToUpper(), WithA(Bone, In), FX + Pad, Y3, Cond, T1);
		Y3 += Measure(TEXT("A"), Cond, T1).Y + 4.f * K;
		for (int32 i = 0; i < Lines.Num() && i < 3; ++i)
		{
			DrawText(Lines[i], WithA(Grey, In), FX + Pad, Y3, Body, T2);
			Y3 += L2;
		}
	}

	// ---- Button hints, bottom left: outlined key chips.
	{
		struct FHint { const TCHAR* Key; const TCHAR* Action; };
		TArray<FHint> Hints = { { TEXT("D-PAD / ARROWS"), TEXT("MOVE") }, { TEXT("A / ENTER"), TEXT("SELECT") } };
		if (!bRoot) { Hints.Add({ TEXT("B / ESC"), TEXT("BACK") }); }
		if (Page->bTurnSurvivor) { Hints.Add({ TEXT("RIGHT STICK / MOUSE"), bMil ? TEXT("TURN THE OPERATOR") : TEXT("TURN THE SURVIVOR") }); }
		else if (Page->bShowcase && bBenchGun) { Hints.Add({ TEXT("RIGHT STICK / MOUSE"), TEXT("TURN THE GUN") }); }
		const float KS = TS(Cond, 11.f), AS = TS(Cond, 12.f);
		const float KH = Measure(TEXT("A"), Cond, KS).Y;
		float HX = X0;
		const float HY = H - 26.f * K - KH;
		for (const FHint& Hn : Hints)
		{
			const float KW = Measure(Hn.Key, Cond, KS).X + 8.f * K;
			if (bB47)
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), HX, HY - 3.f * K, KW, KH + 6.f * K);
			}
			Frame(HX, HY - 3.f * K, KW, KH + 6.f * K, bB47 ? FLinearColor(Amber.R, Amber.G, Amber.B, 0.55f) : DimGrey, 1.f * K);
			DrawText(Hn.Key, bB47 ? Cream : Bone, HX + 4.f * K, HY, Cond, KS);
			HX += KW + 6.f * K;
			DrawText(Hn.Action, Grey, HX, HY - 1.f * K, Cond, AS);
			HX += Measure(Hn.Action, Cond, AS).X + 22.f * K;
		}
		if (bMil && bFront && bRoot && CVarZSMenuSquad.GetValueOnGameThread() != 0 && !(bWarGame && WarSide == EZSWarSide::None))
		{
			// Main menu, bottom right over the status line: the squad - who goes in with you and what each does (the
			// party list of a modern shooter's front end; everyone is ready, nobody is lost between missions).
			struct FMember { FString Name; FString Role; };
			TArray<FMember> Team = { { TEXT("KESTREL ONE"), TEXT("TEAM LEADER") }, { TEXT("MAKO"), TEXT("POINT") },
				{ TEXT("BRICK"), TEXT("BREACHER") }, { TEXT("DOC"), TEXT("CORPSMAN") } };
			if (bWarGame && WarNow && WarSide != EZSWarSide::None)
			{
				Team.Reset();
				Team.Add({ ZSWar::LeaderName(WarSide), ZSWar::TierName(WarSide, WarNow->Tier).ToUpper() });
				for (int32 m = 0; m < 3; ++m) { Team.Add({ FString(ZSWar::MateName(WarSide, m)).ToUpper(), ZSWar::TierName(WarSide, ZSWar::RosterTier(*WarNow, m)).ToUpper() }); }
			}
			else if (bWarGame)
			{
				Team.Reset();
			}
			const FLinearColor Ready(0.42f, 0.78f, 0.36f, 1.f);
			const float HeadS = TS(Cond, 11.f), RowS = TS(Cond, 14.f);
			const float HeadH = Measure(TEXT("A"), Cond, HeadS).Y, RowH = Measure(TEXT("A"), Cond, RowS).Y + 5.f * K;
			const float RW = 330.f * K, RX = W - 48.f * K - RW;
			const float RH = 10.f * K + HeadH + 8.f * K + Team.Num() * RowH + 6.f * K;
			const float RY = HY - (bB47 ? 34.f : 16.f) * K - RH;
			if (bB47)
			{
				B47Panel(RX, RY, RW, RH, 1.f);
			}
			else
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), RX, RY, RW, RH);
				Frame(RX, RY, RW, RH, Line, 1.f * K);
				DrawRect(Orange, RX, RY, 3.f * K, RH);
			}
			float RYc = RY + 10.f * K;
			DrawText(Spaced(TEXT("SQUAD")), bB47 ? Amber : Orange, RX + 16.f * K, RYc, Cond, HeadS);
			const FString Count = FString::Printf(TEXT("%d / %d  READY"), Team.Num(), Team.Num());
			DrawText(Count, Grey, RX + RW - 14.f * K - Measure(Count, Cond, HeadS).X, RYc, Cond, HeadS);
			RYc += HeadH + 8.f * K;
			for (const FMember& M : Team)
			{
				const float RowText = Measure(TEXT("A"), Cond, RowS).Y;
				DrawRect(Ready, RX + 16.f * K, RYc + RowText * 0.5f - 2.5f * K, 5.f * K, 5.f * K);
				DrawText(M.Name, bB47 ? Cream : Bone, RX + 28.f * K, RYc, Cond, RowS);
				DrawText(M.Role, Grey, RX + (bWarGame ? 168.f : 150.f) * K, RYc + (RowText - HeadH) * 0.5f, Cond, HeadS);
				DrawText(TEXT("READY"), Ready, RX + RW - 14.f * K - Measure(TEXT("READY"), Cond, HeadS).X, RYc + (RowText - HeadH) * 0.5f, Cond, HeadS);
				RYc += RowH;
			}
		}
		if (bMil && bFront)
		{
			// Bottom right, the base's status line: a steady link light and the local time.
			const FDateTime Now = FDateTime::Now();
			const FString Status = bWarGame
				? FString::Printf(TEXT("%s    /    OCTOBER 1947    /    %02d:%02d"), WarSide == EZSWarSide::None ? TEXT("NO SIDE") : *FString::Printf(TEXT("%s ONLINE"), *ZSWar::HQName(WarSide)), Now.GetHour(), Now.GetMinute())
				: FString::Printf(TEXT("SECURE LINK    /    FOB SANDPIPER    /    %02d:%02d L"), Now.GetHour(), Now.GetMinute());
			const float SW = Measure(Status, Cond, AS).X;
			const float SX = W - 56.f * K - SW;
			if (UTexture2D* StatusBar = bB47 ? B47(TEXT("T_B47_Bar_Status")) : nullptr)
			{
				// Bionic 47: the line on a green CRT strip between two bolted caps.
				const float BH = KH + 18.f * K, BS2 = BH / FMath::Max(1, StatusBar->GetSizeY());
				DrawNine(StatusBar, SX - 24.f * K - BH * 0.95f, HY - 9.f * K, SW + 36.f * K + BH * 1.9f, BH, 190.f, 0.f, 190.f, 0.f, BS2, FLinearColor::White);
			}
			else
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), SX - 22.f * K, HY - 5.f * K, SW + 32.f * K, KH + 10.f * K);
			}
			const float Blink = 0.55f + 0.45f * FMath::Sin(static_cast<float>(FMath::Fmod(RealNow, 3600.0)) * 2.4f);
			DrawRect(FLinearColor(0.42f, 0.78f, 0.36f, Blink), SX - 13.f * K, HY + KH * 0.5f - 2.5f * K, 5.f * K, 5.f * K);
			DrawText(Status, bB47 ? Crt : Grey, SX, HY - 1.f * K, Cond, AS);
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

// ---------------------------------------------------------------------------------------------------------------------
// Expedition map: the radar and the full map (both read the top-down capture the expedition mode takes at run start).

void AZSHUD::DrawTri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
{
	FCanvasTriangleItem Tri(A, B, C, GWhiteTexture);
	Tri.SetColor(Color);
	Tri.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tri);
}

namespace ZSMapIcons
{
	const FLinearColor Ammo(1.f, 0.66f, 0.18f, 1.f);
	const FLinearColor Exfil(0.4f, 1.f, 0.45f, 1.f);
	const FLinearColor Zombie(0.95f, 0.16f, 0.12f, 1.f);
	const FLinearColor Lurker(0.6f, 0.12f, 0.1f, 0.85f);
	const FLinearColor Fire(1.f, 0.45f, 0.1f, 0.9f);
	const FLinearColor Player(1.f, 0.97f, 0.9f, 1.f);
	const FLinearColor House(0.36f, 0.86f, 0.8f, 1.f);   // stash houses (teal: apart from ammo amber and fire orange)
	FLinearColor Tier(int32 T)
	{
		return T >= 2 ? FLinearColor(1.f, 0.78f, 0.3f, 1.f) : (T == 1 ? FLinearColor(0.45f, 0.68f, 0.9f, 1.f) : FLinearColor(0.7f, 0.7f, 0.7f, 0.9f));
	}
}

void AZSHUD::DrawMinimap(const AZSGameState_Survival* GS, float Scale)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	const APawn* Me = GetOwningPawn();
	const APlayerController* PC = GetOwningPlayerController();
	if (!GM || !Me || !PC || bFullMap)
	{
		return;
	}
	const float R = 118.f * Scale;
	const FVector2D C(Canvas->ClipX - R - 30.f * Scale, R + 30.f * Scale);
	const float WorldR = 6000.f;   // the rim is 60 m out
	const float S = R / WorldR;
	const float YawRad = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
	const FVector2D F(FMath::Cos(YawRad), FMath::Sin(YawRad));
	const FVector2D Rt(-F.Y, F.X);
	const FVector2D P(Me->GetActorLocation());
	auto ToScreen = [&](const FVector& W) { const FVector2D D = FVector2D(W) - P; return C + FVector2D(FVector2D::DotProduct(D, Rt), -FVector2D::DotProduct(D, F)) * S; };
	auto OffToWorld = [&](const FVector2D& Off) { const FVector2D W = P + Rt * (Off.X / S) - F * (Off.Y / S); return FVector(W, 0.f); };

	// Backing disc, then the map itself as a fan of textured triangles (heading-up, clipped to the circle).
	const int32 N = 72;
	{
		TArray<FCanvasUVTri> Disc;
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			FCanvasUVTri T;
			T.V0_Pos = C; T.V1_Pos = C + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * (R + 3.f * Scale); T.V2_Pos = C + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * (R + 3.f * Scale);
			T.V0_Color = T.V1_Color = T.V2_Color = FLinearColor(0.f, 0.f, 0.f, 0.75f);
			Disc.Add(T);
		}
		FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
		Item.TriangleList = MoveTemp(Disc);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	if (UTextureRenderTarget2D* Tex = GM->GetMapTexture(); Tex && Tex->GetResource())
	{
		TArray<FCanvasUVTri> Fan;
		const FLinearColor Tint(0.86f, 0.82f, 0.76f, 1.f);
		const FVector2D UVC = GM->WorldToMapUV(FVector(P, 0.f));
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			const FVector2D O0 = FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R, O1 = FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R;
			FCanvasUVTri T;
			T.V0_Pos = C; T.V0_UV = UVC;
			T.V1_Pos = C + O0; T.V1_UV = GM->WorldToMapUV(OffToWorld(O0));
			T.V2_Pos = C + O1; T.V2_UV = GM->WorldToMapUV(OffToWorld(O1));
			T.V0_Color = T.V1_Color = T.V2_Color = Tint;
			Fan.Add(T);
		}
		FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, Tex->GetResource());
		Item.TriangleList = MoveTemp(Fan);
		Item.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Item);
		// A soft dark edge.
		TArray<FCanvasUVTri> Ring;
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			const float In = R * 0.8f;
			const FLinearColor Clear(0.f, 0.f, 0.f, 0.f), Dark(0.f, 0.f, 0.f, 0.7f);
			FCanvasUVTri T1, T2;
			T1.V0_Pos = C + D0 * In; T1.V1_Pos = C + D0 * R; T1.V2_Pos = C + D1 * R;
			T1.V0_Color = Clear; T1.V1_Color = Dark; T1.V2_Color = Dark;
			T2.V0_Pos = C + D0 * In; T2.V1_Pos = C + D1 * R; T2.V2_Pos = C + D1 * In;
			T2.V0_Color = Clear; T2.V1_Color = Dark; T2.V2_Color = Clear;
			Ring.Add(T1); Ring.Add(T2);
		}
		FCanvasTriangleItem RingItem(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
		RingItem.TriangleList = MoveTemp(Ring);
		RingItem.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(RingItem);
	}
	// Rim, then the dotted 30 m ring (separate loops so the canvas batches each).
	for (int32 i = 0; i < N; ++i)
	{
		const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
		const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
		DrawLine(C.X + D0.X * R, C.Y + D0.Y * R, C.X + D1.X * R, C.Y + D1.Y * R, FLinearColor(1.f, 0.42f, 0.08f, 0.85f), 2.f * Scale);
	}
	for (int32 i = 0; i < N; i += 3)
	{
		const float A0 = 2.f * PI * i / N;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.22f), C.X + FMath::Cos(A0) * R * 0.5f - 1.f, C.Y + FMath::Sin(A0) * R * 0.5f - 1.f, 2.f, 2.f);
	}

	const float Inner = R - 7.f * Scale;
	auto Place = [&](const FVector& W, bool bPin, FVector2D& Out) -> bool
	{
		Out = ToScreen(W);
		const FVector2D D = Out - C;
		const float Len = D.Size();
		if (Len <= Inner) { return true; }
		if (!bPin) { return false; }
		Out = C + D / Len * Inner;
		return true;
	};
	auto Square = [&](const FVector2D& At, float Half, const FLinearColor& Col)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), At.X - Half - 1.5f, At.Y - Half - 1.5f, Half * 2.f + 3.f, Half * 2.f + 3.f);
		DrawRect(Col, At.X - Half, At.Y - Half, Half * 2.f, Half * 2.f);
	};
	auto Diamond = [&](const FVector2D& At, float Half, const FLinearColor& Col)
	{
		DrawTri(At + FVector2D(0.f, -Half), At + FVector2D(Half, 0.f), At + FVector2D(0.f, Half), Col);
		DrawTri(At + FVector2D(0.f, -Half), At + FVector2D(0.f, Half), At + FVector2D(-Half, 0.f), Col);
	};

	// Landmarks first (fires), then loot, caches, zombies, the exfil, the player on top.
	for (TActorIterator<AZSFireSpot> It(GetWorld()); It; ++It)
	{
		FVector2D At;
		if (Place(It->GetActorLocation(), false, At)) { Diamond(At, 3.f * Scale, ZSMapIcons::Fire); }
	}
	for (const TWeakObjectPtr<AZSLootItem>& Weak : AZSLootItem::GetAll())
	{
		// Loose valuables show only close up (25 m): the radar points you at them, it doesn't do the searching.
		const AZSLootItem* L = Weak.Get();
		FVector2D At;
		if (L && FVector::DistSquared2D(L->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(2500.f) && Place(L->GetActorLocation(), false, At))
		{
			Diamond(At, (L->GetValuable().Tier >= 2 ? 4.5f : 3.2f) * Scale, ZSMapIcons::Tier(L->GetValuable().Tier));
		}
	}
	for (const TWeakObjectPtr<AZSLootHouse>& Weak : GM->GetHouses())
	{
		const AZSLootHouse* H = Weak.Get();
		FVector2D At;
		if (H && Place(H->GetActorLocation(), !H->WasVisited(), At))
		{
			const FLinearColor Col = H->WasVisited() ? FLinearColor(0.4f, 0.4f, 0.4f, 0.7f) : ZSMapIcons::House;
			const float HS = 6.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), At.X - HS - 1.5f, At.Y - HS * 0.7f - 1.5f, HS * 2.f + 3.f, HS * 1.4f + 3.f);
			DrawRect(Col, At.X - HS, At.Y - HS * 0.7f, HS * 2.f, HS * 1.4f);
			DrawTri(FVector2D(At.X - HS - 2.f, At.Y - HS * 0.7f), FVector2D(At.X + HS + 2.f, At.Y - HS * 0.7f), FVector2D(At.X, At.Y - HS * 1.5f), Col);
		}
	}
	for (const TWeakObjectPtr<AZSLootCrate>& Weak : AZSLootCrate::GetAll())
	{
		const AZSLootCrate* Crate = Weak.Get();
		FVector2D At;
		if (Crate && Place(Crate->GetActorLocation(), false, At))
		{
			const FLinearColor Col = Crate->IsOpened() ? FLinearColor(0.4f, 0.4f, 0.4f, 0.7f) : CrateColor(Crate->GetKind());
			const float H = 4.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), At.X - H - 1.5f, At.Y - H - 1.5f, H * 2.f + 3.f, H * 2.f + 3.f);
			DrawRect(Col, At.X - H, At.Y - H, H * 2.f, 1.5f * Scale);
			DrawRect(Col, At.X - H, At.Y + H - 1.5f * Scale, H * 2.f, 1.5f * Scale);
			DrawRect(Col, At.X - H, At.Y - H, 1.5f * Scale, H * 2.f);
			DrawRect(Col, At.X + H - 1.5f * Scale, At.Y - H, 1.5f * Scale, H * 2.f);
		}
	}
	const AActor* NearestCache = nullptr;
	float NearestCacheD = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<AActor>& Weak : GM->GetSupplyCaches())
	{
		if (const AActor* Cache = Weak.Get())
		{
			const float D = FVector::DistSquared2D(Cache->GetActorLocation(), Me->GetActorLocation());
			if (D < NearestCacheD) { NearestCacheD = D; NearestCache = Cache; }
		}
	}
	for (const TWeakObjectPtr<AActor>& Weak : GM->GetSupplyCaches())
	{
		FVector2D At;
		if (const AActor* Cache = Weak.Get(); Cache && Place(Cache->GetActorLocation(), Cache == NearestCache, At))
		{
			Square(At, 4.5f * Scale, ZSMapIcons::Ammo);
		}
	}
	for (TActorIterator<AZSPickup> It(GetWorld()); It; ++It)
	{
		FVector2D At;
		if (It->Type == EZSPickupType::Ammo && Place(It->GetActorLocation(), false, At)) { Square(At, 2.5f * Scale, ZSMapIcons::Ammo); }
	}
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		// Lurkers (idle packs) stay off the radar until they wake: they're the ambush.
		FVector2D At;
		if (!It->IsDead() && !It->IsLurking() && Place(It->GetActorLocation(), false, At))
		{
			DrawRect(ZSMapIcons::Zombie, At.X - 2.8f * Scale, At.Y - 2.8f * Scale, 5.6f * Scale, 5.6f * Scale);
		}
	}
	{
		FVector2D At;
		const FVector Radio = GS->ExfilState == 0 ? GS->ExfilRadio : GS->LZ;
		if (Place(Radio, true, At))
		{
			const FLinearColor Col = GS->ExfilState == 1 ? FLinearColor(1.f, 0.3f, 0.2f, 1.f) : ZSMapIcons::Exfil;
			Diamond(At, 8.f * Scale, FLinearColor(0.f, 0.f, 0.f, 0.8f));
			Diamond(At, 6.f * Scale, Col);
		}
	}
	// The horde's side: a red arc on the rim.
	if (GS->HordeState != 0)
	{
		const float Rel = FMath::DegreesToRadians(FRotator::NormalizeAxis(GS->HordeYaw - PC->GetControlRotation().Yaw));
		const float Pulse = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f);
		for (int32 i = -6; i < 6; ++i)
		{
			// Screen angle: 0 rad = straight up on the radar.
			const float A0 = Rel + i * 0.07f - PI * 0.5f, A1 = A0 + 0.07f;
			const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
			DrawLine(C.X + D0.X * (R - 3.f * Scale), C.Y + D0.Y * (R - 3.f * Scale), C.X + D1.X * (R - 3.f * Scale), C.Y + D1.Y * (R - 3.f * Scale), FLinearColor(1.f, 0.15f, 0.08f, Pulse), 6.f * Scale);
		}
	}
	// You: an arrow pointing up (the map turns with you).
	DrawTri(C + FVector2D(0.f, -9.f) * Scale, C + FVector2D(6.5f, 7.f) * Scale, C + FVector2D(-6.5f, 7.f) * Scale, FLinearColor(0.f, 0.f, 0.f, 0.8f));
	DrawTri(C + FVector2D(0.f, -7.f) * Scale, C + FVector2D(5.f, 5.f) * Scale, C + FVector2D(0.f, 2.5f) * Scale, ZSMapIcons::Player);
	DrawTri(C + FVector2D(0.f, -7.f) * Scale, C + FVector2D(0.f, 2.5f) * Scale, C + FVector2D(-5.f, 5.f) * Scale, ZSMapIcons::Player);
	// North on the rim.
	{
		const FVector2D North = C + (ToScreen(FVector(P, 0.f) + FVector(1000.f, 0.f, 0.f)) - C).GetSafeNormal() * (R + 0.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), North.X - 8.f * Scale, North.Y - 8.f * Scale, 16.f * Scale, 16.f * Scale);
		float TW, TH;
		GetTextSize(TEXT("N"), TW, TH, ZSFonts::Condensed(), 0.95f * Scale);
		DrawText(TEXT("N"), FLinearColor(1.f, 0.55f, 0.2f, 1.f), North.X - TW * 0.5f, North.Y - TH * 0.5f, ZSFonts::Condensed(), 0.95f * Scale);
	}
	// Under it: the map key.
	{
		const FString Hint = TEXT("[M / VIEW] MAP");
		float TW, TH;
		GetTextSize(Hint, TW, TH, ZSFonts::Condensed(), 0.8f * Scale);
		DrawText(Hint, FLinearColor(0.8f, 0.78f, 0.74f, 0.75f), C.X - TW * 0.5f, C.Y + R + 8.f * Scale, ZSFonts::Condensed(), 0.8f * Scale);
	}
}

void AZSHUD::DrawFullMap(const AZSGameState_Survival* GS, float Scale)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	const APawn* Me = GetOwningPawn();
	const APlayerController* PC = GetOwningPlayerController();
	if (!GM || !Me || !PC || !bFullMap)
	{
		return;
	}
	UFont* Head = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	DrawRect(FLinearColor(0.01f, 0.012f, 0.014f, 0.86f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	const float Size = Canvas->ClipY * 0.84f;
	const float X0 = Canvas->ClipX * 0.5f - Size * 0.5f - 110.f * Scale, Y0 = Canvas->ClipY * 0.5f - Size * 0.5f + 12.f * Scale;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), X0 - 4.f * Scale, Y0 - 4.f * Scale, Size + 8.f * Scale, Size + 8.f * Scale);
	// Just the operation area (the texture reaches well beyond it, for the radar).
	const FBox2D View = GM->GetMapViewUV();
	const FVector2D ViewSize = View.GetSize();
	if (UTextureRenderTarget2D* Tex = GM->GetMapTexture())
	{
		DrawTexture(Tex, X0, Y0, Size, Size, View.Min.X, View.Min.Y, ViewSize.X, ViewSize.Y, FLinearColor(0.9f, 0.86f, 0.8f, 1.f), BLEND_Opaque);
	}
	auto ToScreen = [&](const FVector& W) { const FVector2D UV = (GM->WorldToMapUV(W) - View.Min) / ViewSize; return FVector2D(X0 + UV.X * Size, Y0 + UV.Y * Size); };
	// A survey grid (100 m squares).
	{
		const float Step = 10000.f;
		const FVector Corner0 = GM->MapUVToWorld(FVector2D(View.Min.X, View.Max.Y)), Corner1 = GM->MapUVToWorld(FVector2D(View.Max.X, View.Min.Y));
		for (float X = FMath::CeilToFloat(Corner0.X / Step) * Step; X < Corner1.X; X += Step)
		{
			const FVector2D A = ToScreen(FVector(X, Corner0.Y, 0.f)), B = ToScreen(FVector(X, Corner1.Y, 0.f));
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.07f), FMath::Min(A.X, B.X), A.Y, FMath::Abs(B.X - A.X), 1.f);
		}
		for (float Y = FMath::CeilToFloat(Corner0.Y / Step) * Step; Y < Corner1.Y; Y += Step)
		{
			const FVector2D A = ToScreen(FVector(Corner0.X, Y, 0.f)), B = ToScreen(FVector(Corner1.X, Y, 0.f));
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.07f), A.X, FMath::Min(A.Y, B.Y), 1.f, FMath::Abs(B.Y - A.Y));
		}
	}
	auto Diamond = [&](const FVector2D& At, float Half, const FLinearColor& Col)
	{
		DrawTri(At + FVector2D(0.f, -Half), At + FVector2D(Half, 0.f), At + FVector2D(0.f, Half), Col);
		DrawTri(At + FVector2D(0.f, -Half), At + FVector2D(0.f, Half), At + FVector2D(-Half, 0.f), Col);
	};
	for (TActorIterator<AZSFireSpot> It(GetWorld()); It; ++It)
	{
		Diamond(ToScreen(It->GetActorLocation()), 4.f * Scale, ZSMapIcons::Fire);
	}
	int32 Rare = 0;
	for (const TWeakObjectPtr<AZSLootItem>& Weak : AZSLootItem::GetAll())
	{
		const AZSLootItem* L = Weak.Get();
		// The full map only shows what you've been near (60 m): the city still has to be searched.
		if (L && FVector::Dist2D(L->GetActorLocation(), Me->GetActorLocation()) < 6000.f)
		{
			Diamond(ToScreen(L->GetActorLocation()), (L->GetValuable().Tier >= 2 ? 5.f : 3.5f) * Scale, ZSMapIcons::Tier(L->GetValuable().Tier));
			Rare += L->GetValuable().Tier >= 2 ? 1 : 0;
		}
	}
	// Every container: the unsearched ones are where the valuables are.
	int32 CratesLeft = 0;
	for (const TWeakObjectPtr<AZSLootCrate>& Weak : AZSLootCrate::GetAll())
	{
		const AZSLootCrate* Crate = Weak.Get();
		if (!Crate)
		{
			continue;
		}
		const FVector2D At = ToScreen(Crate->GetActorLocation());
		const float H = (Crate->GetKind() == 2 ? 7.f : 5.5f) * Scale;
		const FLinearColor Col = Crate->IsOpened() ? FLinearColor(0.35f, 0.35f, 0.35f, 0.8f) : CrateColor(Crate->GetKind());
		CratesLeft += Crate->IsOpened() ? 0 : 1;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), At.X - H - 2.f, At.Y - H - 2.f, H * 2.f + 4.f, H * 2.f + 4.f);
		DrawRect(Col, At.X - H, At.Y - H, H * 2.f, 2.f * Scale);
		DrawRect(Col, At.X - H, At.Y + H - 2.f * Scale, H * 2.f, 2.f * Scale);
		DrawRect(Col, At.X - H, At.Y - H, 2.f * Scale, H * 2.f);
		DrawRect(Col, At.X + H - 2.f * Scale, At.Y - H, 2.f * Scale, H * 2.f);
	}
	// Stash houses on top of their own crates: a house glyph, teal until you've been inside.
	for (const TWeakObjectPtr<AZSLootHouse>& Weak : GM->GetHouses())
	{
		if (const AZSLootHouse* H = Weak.Get())
		{
			const FVector2D At = ToScreen(H->GetActorLocation());
			const FLinearColor Col = H->WasVisited() ? FLinearColor(0.42f, 0.42f, 0.42f, 0.9f) : ZSMapIcons::House;
			const float HS = 9.f * Scale;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), At.X - HS - 2.f, At.Y - HS * 0.6f - 2.f, HS * 2.f + 4.f, HS * 1.6f + 4.f);
			DrawTri(FVector2D(At.X - HS - 4.f, At.Y - HS * 0.6f), FVector2D(At.X + HS + 4.f, At.Y - HS * 0.6f), FVector2D(At.X, At.Y - HS * 1.6f - 3.f), FLinearColor(0.f, 0.f, 0.f, 0.9f));
			DrawRect(Col, At.X - HS, At.Y - HS * 0.6f, HS * 2.f, HS * 1.6f);
			DrawTri(FVector2D(At.X - HS - 2.f, At.Y - HS * 0.6f), FVector2D(At.X + HS + 2.f, At.Y - HS * 0.6f), FVector2D(At.X, At.Y - HS * 1.6f), Col);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), At.X - HS * 0.25f, At.Y + HS * 0.2f, HS * 0.5f, HS * 0.8f);   // the door
		}
	}
	for (const TWeakObjectPtr<AActor>& Weak : GM->GetSupplyCaches())
	{
		if (const AActor* Cache = Weak.Get())
		{
			const FVector2D At = ToScreen(Cache->GetActorLocation());
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), At.X - 6.5f * Scale, At.Y - 6.5f * Scale, 13.f * Scale, 13.f * Scale);
			DrawRect(ZSMapIcons::Ammo, At.X - 5.f * Scale, At.Y - 5.f * Scale, 10.f * Scale, 10.f * Scale);
		}
	}
	// The exfil, with a line from you to it.
	const FVector2D You = ToScreen(Me->GetActorLocation());
	const FVector2D Ex = ToScreen(GS->ExfilRadio);
	DrawLine(You.X, You.Y, Ex.X, Ex.Y, FLinearColor(0.4f, 1.f, 0.45f, 0.45f), 2.f * Scale);
	Diamond(Ex, 12.f * Scale, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Diamond(Ex, 9.f * Scale, ZSMapIcons::Exfil);
	{
		const FString L = FString::Printf(TEXT("EXFIL  %.0f m"), FVector::Dist2D(Me->GetActorLocation(), GS->ExfilRadio) / 100.f);
		DrawText(L, ZSMapIcons::Exfil, Ex.X + 14.f * Scale, Ex.Y - 9.f * Scale, Small, 1.0f * Scale);
	}
	// You (pointing where you look; north-up map).
	{
		const float Yaw = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
		const FVector2D Fw = FVector2D(FMath::Sin(Yaw), -FMath::Cos(Yaw));   // screen: +Y world is right, +X world is up
		const FVector2D Sd(-Fw.Y, Fw.X);
		const float L = 13.f * Scale;
		DrawTri(You + Fw * L, You - Fw * L * 0.6f + Sd * L * 0.75f, You - Fw * L * 0.6f - Sd * L * 0.75f, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		DrawTri(You + Fw * L * 0.75f, You - Fw * L * 0.4f + Sd * L * 0.55f, You - Fw * L * 0.4f - Sd * L * 0.55f, ZSMapIcons::Player);
	}
	// Frame, title and legend.
	DrawRect(FLinearColor(1.f, 0.42f, 0.08f, 1.f), X0 - 4.f * Scale, Y0 - 4.f * Scale, Size + 8.f * Scale, 3.f * Scale);
	DrawText(GS->OperationRegion.IsEmpty() ? GS->OperationName.ToString() : GS->OperationName.ToString() + TEXT("  -  ") + GS->OperationRegion.ToString(),
		FLinearColor(0.95f, 0.92f, 0.86f, 1.f), X0, Y0 - 44.f * Scale, Head, 1.25f * Scale);
	const float LX = X0 + Size + 36.f * Scale;
	float LY = Y0 + 8.f * Scale;
	DrawText(TEXT("LEGEND"), FLinearColor(1.f, 0.42f, 0.08f, 1.f), LX, LY, Small, 1.2f * Scale);
	LY += 34.f * Scale;
	struct FRow { FLinearColor Col; const TCHAR* Text; bool bSquare; bool bBox = false; bool bHouse = false; };
	const FRow Rows[] = {
		{ ZSMapIcons::Exfil, TEXT("EXFIL RADIO (the way out)"), false },
		{ ZSMapIcons::Ammo, TEXT("AMMO CACHE"), true },
		{ ZSMapIcons::House, TEXT("STASH HOUSE (loot and infected inside)"), false, false, true },
		{ CrateColor(2), TEXT("SUPPLY LOCKER (best finds)"), false, true },
		{ CrateColor(1), TEXT("MILITARY CRATE"), false, true },
		{ CrateColor(0), TEXT("SUPPLY BOX"), false, true },
		{ FLinearColor(0.35f, 0.35f, 0.35f, 1.f), TEXT("SEARCHED"), false, true },
		{ ZSMapIcons::Tier(2), TEXT("RARE VALUABLE (seen)"), false },
		{ ZSMapIcons::Tier(1), TEXT("VALUABLE (seen)"), false },
		{ ZSMapIcons::Tier(0), TEXT("SCRAP (seen)"), false },
		{ ZSMapIcons::Fire, TEXT("FIRE"), false },
	};
	for (const FRow& Row : Rows)
	{
		if (Row.bHouse)
		{
			const float HS = 6.f * Scale, BX = LX + 6.f * Scale, BY = LY + 12.f * Scale;
			DrawRect(Row.Col, BX - HS, BY - HS * 0.6f, HS * 2.f, HS * 1.6f);
			DrawTri(FVector2D(BX - HS - 2.f, BY - HS * 0.6f), FVector2D(BX + HS + 2.f, BY - HS * 0.6f), FVector2D(BX, BY - HS * 1.6f), Row.Col);
		}
		else if (Row.bBox)
		{
			const float H = 6.f * Scale, BX = LX + 6.f * Scale, BY = LY + 10.f * Scale;
			DrawRect(Row.Col, BX - H, BY - H, H * 2.f, 2.f * Scale);
			DrawRect(Row.Col, BX - H, BY + H - 2.f * Scale, H * 2.f, 2.f * Scale);
			DrawRect(Row.Col, BX - H, BY - H, 2.f * Scale, H * 2.f);
			DrawRect(Row.Col, BX + H - 2.f * Scale, BY - H, 2.f * Scale, H * 2.f);
		}
		else if (Row.bSquare) { DrawRect(Row.Col, LX, LY + 4.f * Scale, 12.f * Scale, 12.f * Scale); }
		else { Diamond(FVector2D(LX + 6.f * Scale, LY + 10.f * Scale), 7.f * Scale, Row.Col); }
		DrawText(Row.Text, FLinearColor(0.88f, 0.86f, 0.8f, 1.f), LX + 26.f * Scale, LY, Small, 1.0f * Scale);
		LY += 30.f * Scale;
	}
	LY += 20.f * Scale;
	DrawText(FString::Printf(TEXT("HAUL  $%s"), *FText::AsNumber(GS->HaulValue).ToString()), FLinearColor(1.f, 0.78f, 0.3f, 1.f), LX, LY, Small, 1.1f * Scale);
	LY += 28.f * Scale;
	DrawText(FString::Printf(TEXT("KILLS  %d / %d"), GS->Kills, GS->KillTarget), FLinearColor(0.88f, 0.86f, 0.8f, 1.f), LX, LY, Small, 1.1f * Scale);
	LY += 28.f * Scale;
	DrawText(FString::Printf(TEXT("UNSEARCHED CONTAINERS  %d"), CratesLeft), FLinearColor(0.88f, 0.86f, 0.8f, 1.f), LX, LY, Small, 1.1f * Scale);
	DrawText(TEXT("[M / VIEW]  CLOSE MAP"), FLinearColor(0.8f, 0.78f, 0.74f, 0.85f), LX, Y0 + Size - 24.f * Scale, Small, 1.0f * Scale);
}

// ---------------------------------------------------------------------------------------------------------------------
// Expedition containers: their markers, the search bar, and what came out.

FLinearColor AZSHUD::CrateColor(uint8 Kind)
{
	// The colour hints at what's inside: bone (scrap, mostly), blue (valuables), gold (the best odds).
	return Kind >= 2 ? FLinearColor(1.f, 0.78f, 0.3f, 1.f) : (Kind == 1 ? FLinearColor(0.5f, 0.72f, 0.95f, 1.f) : FLinearColor(0.9f, 0.86f, 0.78f, 1.f));
}

void AZSHUD::ShowLootReveal(const APawn* Player, const FText& Title, const TArray<FZSValuable>& Items)
{
	if (const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr)
	{
		if (AZSHUD* HUD = Cast<AZSHUD>(PC->GetHUD()))
		{
			HUD->LootReveal.Title = Title;
			HUD->LootReveal.Items = Items;
			HUD->LootReveal.Start = HUD->GetWorld()->GetTimeSeconds();
			HUD->LootReveal.bPickup = false;
			HUD->LootReveal.bAppended = false;
			HUD->LootReveal.Total = 0;
			for (const FZSValuable& V : Items) { HUD->LootReveal.Total += V.Value; }
		}
	}
}

void AZSHUD::ShowPickup(const APawn* Player, const FZSValuable& Item)
{
	const APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	AZSHUD* HUD = PC ? Cast<AZSHUD>(PC->GetHUD()) : nullptr;
	if (!HUD)
	{
		return;
	}
	FLootReveal& R = HUD->LootReveal;
	const float Now = HUD->GetWorld()->GetTimeSeconds();
	const bool bShowing = Now - R.Start < 4.5f + 0.25f * R.Items.Num();
	if (bShowing && R.Items.Num() > 0)
	{
		// Still up (a running list, or a crate just searched): this one joins it - the newest slides in, the older
		// ones stay put, and the oldest drops off past six. The total keeps everything the card has added.
		if (R.Items.Num() >= 6)
		{
			R.Items.RemoveAt(0);
		}
		R.Items.Add(Item);
		R.Total += Item.Value;
		R.bAppended = true;
		R.Start = Now - 0.18f * (R.Items.Num() - 1) + 0.02f;
		return;
	}
	R.Title = NSLOCTEXT("ZS", "PickedUpTitle", "PICKED UP");
	R.Items = { Item };
	R.Start = Now;
	R.bPickup = true;
	R.bAppended = false;
	R.Total = Item.Value;
}

void AZSHUD::DrawCrates(const AZSGameState_Survival* GS, float Scale)
{
	const APlayerController* PC = GetOwningPlayerController();
	const APawn* Me = GetOwningPawn();
	if (!PC || !Me || !PC->PlayerCameraManager)
	{
		return;
	}
	UFont* Small = ZSFonts::Condensed();
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	int32 Traces = 0;
	const AZSLootCrate* Searching = nullptr;
	for (const TWeakObjectPtr<AZSLootCrate>& Weak : AZSLootCrate::GetAll())
	{
		const AZSLootCrate* Crate = Weak.Get();
		if (!Crate)
		{
			continue;
		}
		if (Crate->IsSearchingBy(Me))
		{
			Searching = Crate;
		}
		if (Crate->IsOpened())
		{
			continue;
		}
		// Unsearched containers in view within 35 m get a marker (lockers from 50 m).
		const FVector At = Crate->GetLabelPoint();
		const float Dist = FVector::Dist(Cam, At);
		const float Range = Crate->GetKind() == 2 ? 5000.f : 3500.f;
		if (Dist > Range || Dist < 250.f || FVector::DotProduct((At - Cam).GetSafeNormal(), Fwd) < 0.6f || Traces >= 10)
		{
			continue;
		}
		++Traces;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCrateLabel), false, Me);
		Params.AddIgnoredActor(Crate);
		if (GetWorld()->LineTraceTestByChannel(Cam, At, ECC_Visibility, Params))
		{
			continue;
		}
		FVector2D S;
		if (!PC->ProjectWorldLocationToScreen(At, S, false))
		{
			continue;
		}
		const FLinearColor C = CrateColor(Crate->GetKind());
		const float Fade = FMath::Clamp((Range - Dist) / (Range * 0.3f), 0.f, 1.f);
		const float H = 7.f * Scale;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * Fade), S.X - H - 2.f, S.Y - H - 2.f, H * 2.f + 4.f, H * 2.f + 4.f);
		DrawRect(FLinearColor(C.R, C.G, C.B, Fade), S.X - H, S.Y - H, H * 2.f, 2.f * Scale);
		DrawRect(FLinearColor(C.R, C.G, C.B, Fade), S.X - H, S.Y + H - 2.f * Scale, H * 2.f, 2.f * Scale);
		DrawRect(FLinearColor(C.R, C.G, C.B, Fade), S.X - H, S.Y - H, 2.f * Scale, H * 2.f);
		DrawRect(FLinearColor(C.R, C.G, C.B, Fade), S.X + H - 2.f * Scale, S.Y - H, 2.f * Scale, H * 2.f);
		const FString Text = Dist < 1500.f ? Crate->GetKindName().ToString() : FString::Printf(TEXT("%.0f m"), Dist / 100.f);
		float TW, TH;
		GetTextSize(Text, TW, TH, Small, 0.95f * Scale);
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.7f * Fade), S.X - TW * 0.5f + 1.5f, S.Y + H + 4.f * Scale + 1.5f, Small, 0.95f * Scale);
		DrawText(Text, FLinearColor(C.R, C.G, C.B, Fade), S.X - TW * 0.5f, S.Y + H + 4.f * Scale, Small, 0.95f * Scale);
	}
	// The search bar, where the use prompt sits.
	if (Searching)
	{
		const float W = 300.f * Scale, Hh = 8.f * Scale;
		const float X = Canvas->ClipX * 0.5f - W * 0.5f, Y = Canvas->ClipY * 0.5f + 112.f * Scale;
		const FString Label = FString::Printf(TEXT("SEARCHING %s"), *Searching->GetKindName().ToString());
		float TW, TH;
		GetTextSize(Label, TW, TH, Small, 1.25f * Scale);
		DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.7f), X - 12.f * Scale, Y - TH - 14.f * Scale, W + 24.f * Scale, TH + Hh + 26.f * Scale);
		DrawText(Label, FLinearColor(1.f, 0.78f, 0.3f, 1.f), Canvas->ClipX * 0.5f - TW * 0.5f, Y - TH - 6.f * Scale, Small, 1.25f * Scale);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), X, Y, W, Hh);
		DrawRect(FLinearColor(1.f, 0.42f, 0.08f, 1.f), X, Y, W * Searching->GetSearchProgress(), Hh);
	}
}

void AZSHUD::DrawLootReveal(float Scale)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float T = Now - LootReveal.Start;
	const float Life = 4.5f + 0.25f * LootReveal.Items.Num();
	if (T < 0.f || T > Life || LootReveal.Items.Num() == 0)
	{
		return;
	}
	UFont* Big = ZSFonts::Display();
	UFont* Small = ZSFonts::Condensed();
	const float Out = FMath::Clamp((Life - T) / 0.5f, 0.f, 1.f);
	const float W = 430.f * Scale;
	const float RowH = 50.f * Scale;   // room for each item's picture
	const float X = Canvas->ClipX - W - 40.f * Scale;
	const float Y0 = Canvas->ClipY * 0.36f;
	// A big crate shows five rows and "+ N more" (a running list never holds more than six).
	const int32 Shown = LootReveal.Items.Num() <= 6 ? LootReveal.Items.Num() : 5;
	const int32 More = LootReveal.Items.Num() - Shown;
	const float H = 58.f * Scale + RowH * Shown + (More > 0 ? 28.f * Scale : 0.f) + 44.f * Scale;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.022f, 0.82f * Out), X, Y0, W, H);
	DrawRect(FLinearColor(1.f, 0.42f, 0.08f, Out), X, Y0, 4.f * Scale, H);
	DrawText(LootReveal.Title.ToString(), FLinearColor(0.95f, 0.92f, 0.86f, Out), X + 20.f * Scale, Y0 + 10.f * Scale, Big, 0.95f * Scale);
	{
		const FString Tag = LootReveal.bPickup ? TEXT("IN THE BAG") : TEXT("SEARCHED");
		float GW, GH;
		GetTextSize(Tag, GW, GH, Small, 0.95f * Scale);
		DrawText(Tag, FLinearColor(1.f, 0.42f, 0.08f, Out), X + W - 20.f * Scale - GW, Y0 + 18.f * Scale, Small, 0.95f * Scale);
	}
	for (int32 i = 0; i < Shown; ++i)
	{
		// One at a time, sliding in from the right.
		const float Ti = T - 0.18f * i;
		if (Ti < 0.f)
		{
			continue;
		}
		const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Ti / 0.22f, 0.f, 1.f), 2.f);
		const FZSValuable& V = LootReveal.Items[i];
		const FLinearColor C = ZSValuableCatalog::TierColor(V.Tier);
		const float RY = Y0 + 58.f * Scale + RowH * i;
		const float RX = X + 20.f * Scale + (1.f - In) * 60.f * Scale;
		const float A = In * Out;
		DrawRect(FLinearColor(C.R, C.G, C.B, 0.9f * A), RX, RY + 4.f * Scale, 4.f * Scale, RowH - 8.f * Scale);
		// The thing itself, on a dark tile.
		const float PicS = RowH - 8.f * Scale, PicX = RX + 10.f * Scale, PicY = RY + 4.f * Scale;
		DrawRect(FLinearColor(0.08f, 0.08f, 0.085f, 0.9f * A), PicX, PicY, PicS, PicS);
		if (UTexture2D* Pic = GetMenuImage(ZSIcons::Valuable(V.Id)))
		{
			DrawTexture(Pic, PicX, PicY, PicS, PicS, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, A), BLEND_Translucent);
		}
		const float TX0 = PicX + PicS + 12.f * Scale;
		DrawText(V.Name.ToUpper(), FLinearColor(0.92f, 0.9f, 0.84f, A), TX0, RY + 5.f * Scale, Small, 1.15f * Scale);
		const FString Tier = ZSValuableCatalog::TierName(V.Tier).ToString().ToUpper();
		float TW, TH;
		GetTextSize(Tier, TW, TH, Small, 0.8f * Scale);
		DrawText(Tier, FLinearColor(C.R, C.G, C.B, A), TX0, RY + 26.f * Scale, Small, 0.75f * Scale);
		const FString Val = FString::Printf(TEXT("$%s"), *FText::AsNumber(V.Value).ToString());
		GetTextSize(Val, TW, TH, Small, 1.15f * Scale);
		DrawText(Val, FLinearColor(C.R, C.G, C.B, A), X + W - 20.f * Scale - TW, RY + 12.f * Scale, Small, 1.15f * Scale);
	}
	if (More > 0 && T > 0.18f * Shown)
	{
		const FString M = FString::Printf(TEXT("+ %d MORE"), More);
		DrawText(M, FLinearColor(0.7f, 0.68f, 0.62f, Out), X + 44.f * Scale, Y0 + 58.f * Scale + RowH * Shown + 2.f * Scale, Small, 1.0f * Scale);
	}
	// The total: once the rows are in, and from then on while things keep joining the card (no flicker as they do).
	if (LootReveal.bAppended || T > 0.18f * Shown + 0.2f)
	{
		const FString Total = FString::Printf(TEXT("+$%s TO YOUR HAUL"), *FText::AsNumber(LootReveal.Total).ToString());
		float TW, TH;
		GetTextSize(Total, TW, TH, Small, 1.1f * Scale);
		DrawText(Total, FLinearColor(1.f, 0.78f, 0.3f, Out), X + W - 20.f * Scale - TW, Y0 + H - 34.f * Scale, Small, 1.1f * Scale);
	}
}
