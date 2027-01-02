// The test player's fighting, for the missions that ask for more than standing in the open (the SEAL raid): he gets behind
// something, comes up to shoot, goes down to reload and when he is being hit, waits for his men and lets a wound close. So that
// a run he can lose says something about the difficulty. Tests only.
#include "Raid/ZSGameMode_Raid.h"
#include "Core/ZSCost.h"

#include "Combat/ZSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Movement/ZSMovementComponent.h"
#include "NavigationSystem.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSRaidSoldier.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

#if !UE_BUILD_SHIPPING

void AZSGameMode_Raid::BotCrouch(AZSPlayerCharacter* Char, bool bDown)
{
	UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
	if (!Move || bBotDown == bDown) { return; }
	// (Out of a run he slows first: straight down would be a slide.)
	if (bDown && Char->GetVelocity().Size2D() > 330.f) { Move->SetSprintInput(false); return; }
	bBotDown = bDown;
	if (bDown) { Move->SetSprintInput(false); Move->HandleCrouchPressed(false); } else { Move->HandleCrouchReleased(false); }
}

bool AZSGameMode_Raid::BotFightSpot(const AZSPlayerCharacter* Char, const AZSRaidSoldier* At, FVector& Out) const
{
	const FZSCost Cost(TEXT("test: fight spot"));
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Char || !At || !Nav) { return false; }
	const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBotSpot), false, Char);
	TArray<const AZSRaidSoldier*> Theirs;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!S) { continue; }
		Q.AddIgnoredActor(S);
		if (S != At && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::Dist(S->GetActorLocation(), Feet) < 7000.f) { Theirs.Add(S); }
	}
	const FVector Eye = At->GetEyeLocation(), Chest = At->GetChestLocation();
	float Best = 1.e9f;
	for (const float Far : { 0.f, 180.f, 380.f, 620.f, 950.f, 1300.f })
	{
		for (int32 k = 0; k < (Far < 1.f ? 1 : 14); ++k)
		{
			FNavLocation On;
			if (!Nav->ProjectPointToNavigation(Feet + FRotator(0.f, k * (360.f / 14.f) + Far * 0.1f, 0.f).Vector() * Far, On, FVector(90.f, 90.f, 180.f)) || FMath::Abs(On.Location.Z - Feet.Z) > 180.f) { continue; }
			const FVector P = On.Location;
			if (FVector::Dist2D(P, Chest) < 700.f) { continue; }
			FHitResult Hit;
			// Down there he is hidden; stood up he has the man.
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, P + FVector(0.f, 0.f, 75.f), ECC_Visibility, Q)) { continue; }
			if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 162.f), Chest, ECC_Visibility, Q)) { continue; }
			float Score = Far;
			for (int32 i = 0; i < FMath::Min(Theirs.Num(), 8); ++i)
			{
				if (!GetWorld()->LineTraceSingleByChannel(Hit, Theirs[i]->GetEyeLocation(), P + FVector(0.f, 0.f, 75.f), ECC_Visibility, Q)) { Score += 450.f; }
			}
			if (Score < Best) { Best = Score; Out = P; }
		}
		if (Best < Far + 300.f) { break; }
	}
	return Best < 1.e8f;
}

int32 AZSGameMode_Raid::TickBotFight(AZSPlayerCharacter* Char, const AZSRaidSoldier* Best, const FVector& BestAt, float BestD, float DeltaSeconds)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	UZSWeaponComponent* Weapons = Char->GetWeaponComponent();
	const UZSHealthComponent* HC = Char->GetHealthComponent();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float Hp = HC ? HC->GetHealth() / FMath::Max(1.f, HC->MaxHealth) : 1.f;
	const AZSWeaponBase* Gun = Weapons->GetCurrentWeapon();
	auto Off = [&]() { Weapons->SetTriggerHeld(false); Weapons->SetADSHeld(false); };
	auto Shoot = [&]()
	{
		if (Best != BotTarget.Get()) { BotTarget = Best; BotTargetSince = Now; }
		const FVector From = Char->GetAimRayStart(PC->GetControlRotation().Vector());
		const FRotator Want = (BestAt - From).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 9.f));
		const float Miss = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(PC->GetControlRotation().Vector(), Want.Vector()), -1.0, 1.0)));
		Weapons->SetADSHeld(BestD > 1000.f);
		const FVector Beyond = BestAt + (BestAt - From).GetSafeNormal() * 7000.f;      // (and whoever stands well behind him)
		// (He needs a moment to see a man before he shoots at him, as anyone does.)
		Weapons->SetTriggerHeld(Now - BotTargetSince > 0.28 && Miss < 1.1f && FMath::Fmod(Now, 0.55) < 0.32 && !IsCivilianInLine(From, Beyond, 110.f));
	};
	if (Gun && Gun->GetAmmoInMag() <= 0) { Weapons->RequestReload(); if (BotFight == 2) { bBotUp = false; BotPhaseUntil = Now + 2.2; } }
	if (Best) { BotContactAt = Now; }
	if (BotFight == 0)
	{
		BotCrouch(Char, false);
		if (!Best || Now < BotAdvanceUntil) { return 0; }
		BotFight = BotFightSpot(Char, Best, BotSpot) && FVector::Dist2D(Feet, BotSpot) > 60.f ? 1 : 2;
		bBotSpot = BotFight == 1 || FVector::Dist2D(Feet, BotSpot) <= 60.f;
		BotFightSince = BotPhaseSince = Now;
		bBotUp = true;
		BotPhaseUntil = Now + 2.0;
	}
	if (BotFight == 1)
	{
		if (FVector::Dist2D(Feet, BotSpot) < 60.f || Now - BotFightSince > 4.5)
		{
			bBotSpot = FVector::Dist2D(Feet, BotSpot) < 160.f;
			BotFight = 2;
			BotFightSince = Now;
			bBotUp = false;
			BotPhaseUntil = Now + 0.5;
		}
		else if (Best && BestD < 900.f)
		{
			Shoot();   // (one in his face: he stops for that one)
			return 1;
		}
		else { Off(); return 2; }
	}
	// ---- Behind it (or, with nothing to get behind, on one knee where he is) ----
	const bool bClose = Best && BestD < 800.f;
	if (!bBotSpot)
	{
		BotCrouch(Char, true);
		if (Best) { Shoot(); } else { Off(); }
		if (Now - BotFightSince > 6.0 || (!Best && Now - BotContactAt > 1.0) || Hp < 0.6f)
		{
			BotFight = 0;
			if (Best) { BotAdvanceUntil = Now + 2.5; }
		}
		return 1;
	}
	if (bBotUp && !bClose && (Hp < 0.55f || (Hp < BotHpWas - 0.12f)))
	{
		bBotUp = false;   // (hit: down)
		BotPhaseUntil = Now + 1.8;
	}
	if (Now >= BotPhaseUntil || bClose)
	{
		const bool bHeal = !bBotUp && !bClose && Hp < 0.8f && Now - BotFightSince < 45.0;
		if (bHeal) { BotPhaseUntil = Now + 0.5; }
		else
		{
			bBotUp = bClose || !bBotUp;
			BotPhaseUntil = Now + (bBotUp ? FMath::FRandRange(1.9f, 3.f) : FMath::FRandRange(0.7f, 1.3f));
			if (bBotUp) { BotHpWas = Hp; }
		}
	}
	BotCrouch(Char, !bBotUp);
	if (bBotUp && Best) { Shoot(); }
	else
	{
		Off();
		if (!bBotUp && Gun && Gun->GetAmmoInMag() < Gun->Stats.MagSize / 2) { Weapons->RequestReload(); }
	}
	// Done here: nobody shows for a few seconds with him up and looking, or it is going nowhere.
	const bool bQuiet = Now - BotContactAt > 3.2 && Hp > 0.75f;
	const bool bStale = Now - FMath::Max(BotFightSince, BotLastKill) > 22.0;
	if (bQuiet || bStale)
	{
		BotFight = 0;
		if (bStale) { BotAdvanceUntil = Now + 3.0; }
	}
	BotWatchSince = -1.0;
	BotStuckSince = -1.0;
	return 1;
}

bool AZSGameMode_Raid::BotStandOff(const FVector& About, float Near, float Far, int32 Enough, FVector& Out) const
{
	const FZSCost Cost(TEXT("test: stand off"));
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AZSPlayerCharacter* Char = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Char || !Nav || Now < BotOffNot) { return false; }
	// (A minute and a half of it and nobody down: he walked from one such place to the next for the rest of the mission. In he goes.)
	if (BotOffBegan < 0.0) { BotOffBegan = Now; }
	if (Now - FMath::Max(BotOffBegan, BotLastKill) > 90.0) { BotOffBegan = -1.0; BotOffSince = -1.0; BotOffAt = FVector::ZeroVector; BotOffNot = Now + 120.0; return false; }
	const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	// (There, and nobody has fallen for a while: they are not coming. He goes in after all.)
	if (!BotOffAt.IsZero() && FVector::Dist2D(Feet, BotOffAt) < 250.0) { if (BotOffSince < 0.0) { BotOffSince = Now; } }
	// (Forty seconds on the way and still not there: some other way.)
	if (BotOffAt.IsZero()) { BotOffFrom = Now; }
	if ((BotOffSince >= 0.0 && Now - FMath::Max(BotOffSince, BotLastKill) > 14.0) || (BotOffSince < 0.0 && Now - BotOffFrom > 40.0 && FVector::Dist2D(Feet, BotOffAt) < 2500.0)) { BotOffSince = -1.0; BotOffAt = FVector::ZeroVector; BotOffNot = Now + 12.0; return false; }
	if (Now < BotOffNext) { Out = BotOffAt; return !BotOffAt.IsZero(); }
	BotOffNext = Now + 6.0;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBotOff), false, Char);
	TArray<const AZSRaidSoldier*> Theirs;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!S) { continue; }
		Q.AddIgnoredActor(S);
		if (S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::Dist(S->GetActorLocation(), About) < 6500.0) { Theirs.Add(S); }
	}
	BotOffAt = FVector::ZeroVector;
	if (Theirs.Num() <= Enough) { return false; }
	double Best = 1.e12;
	for (float R = Near; R <= Far; R += 420.f)
	{
		for (int32 k = 0; k < 28; ++k)
		{
			FNavLocation On;
			if (!Nav->ProjectPointToNavigation(FVector(About.X, About.Y, Feet.Z) + FRotator(0.f, k * (360.f / 28.f) + R * 0.07f, 0.f).Vector() * R, On, FVector(150.f, 150.f, 250.f))) { continue; }
			const FVector P = On.Location;
			const double Way = FVector::Dist2D(P, Feet);
			if (Way > Best) { continue; }
			int32 Up = 0, Down = 0;   // (how many he has from there standing, and how many have him when he is down)
			for (const AZSRaidSoldier* S : Theirs)
			{
				FHitResult Hit;
				if (FVector::Dist2D(S->GetActorLocation(), P) < 900.0) { Down = 9; break; }
				Up += GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 162.f), S->GetChestLocation(), ECC_Visibility, Q) ? 0 : 1;
				Down += GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 75.f), S->GetEyeLocation(), ECC_Visibility, Q) ? 0 : 1;
				if (Up > 4 || Down > 1) { break; }
			}
			if (Up < 1 || Up > 4 || Down > 1) { continue; }
			const double Price = Way + 500.0 * (Up - 1) + 1500.0 * Down;
			if (Price > Best) { continue; }
			Best = Price;
			BotOffAt = P;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid bot: %d of them by there; %s."), Theirs.Num(), BotOffAt.IsZero() ? TEXT("no place to stand off") : *FString::Printf(TEXT("standing off at %s, %.0f m from it"), *BotOffAt.ToCompactString(), FVector::Dist2D(BotOffAt, About) / 100.0));
	Out = BotOffAt;
	return !BotOffAt.IsZero();
}

bool AZSGameMode_Raid::BotWaitsForSquad(const AZSPlayerCharacter* Char) const
{
	// The nearest man still on his feet is well behind: a few seconds for him to come up.
	float Near = 1.e9f;
	for (const AZSRaidSoldier* S : Squad) { if (IsValid(S) && S->IsFit()) { Near = FMath::Min(Near, FVector::Dist2D(S->GetActorLocation(), Char->GetActorLocation())); } }
	return Near < 1.e8f && Near > 1600.f;
}

#endif
