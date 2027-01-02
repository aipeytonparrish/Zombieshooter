// Tests of long shots: "ZSRaid far METRES" stands one of their men that far off in plain sight, holds him still and points your gun at his
// chest; "ZSRaid far 0" says what became of him and how many of your rounds struck.
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Combat/ZSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Camera/CameraComponent.h"
#include "Weapons/ZSBallistics.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Seal/ZSSealMap.h"
#include "TimerManager.h"
#include "Zombieshooter.h"

void ZSRaidFarTest(AZSPlayerCharacter* Me, APlayerController* PC, float Metres, float Side)
{
	static TWeakObjectPtr<AZSRaidSoldier> Man;
	static int32 Out0 = 0, In0 = 0;
	static float At = 0.f;
	UWorld* World = Me ? Me->GetWorld() : nullptr;
	UZSWeaponComponent* WC = Me ? Me->GetWeaponComponent() : nullptr;
	if (!World || !PC || !WC) { return; }
	if (Metres < -0.5f)
	{
		// "far -1": the sights back on his chest and one round at once (what the gun does, with no hand to hold it still).
		if (!Man.IsValid()) { return; }
		// (His chest as it is drawn: that is what a person aims at.)
		const FVector Eye = Me->GetFirstPersonCamera()->GetComponentLocation(), Chest = Man->GetMesh()->GetBoneLocation(TEXT("spine_02"));
		FHitResult See;
		FCollisionQueryParams SQ(SCENE_QUERY_STAT(ZSRaidFarSee), true, Me);
		TArray<AActor*> Held;
		Me->GetAttachedActors(Held, true, true);
		SQ.AddIgnoredActors(Held);
		World->LineTraceSingleByChannel(See, Eye, Eye + (Chest - Eye).GetSafeNormal() * 60000.0, ZS_TRACE_WEAPON, SQ);
		UE_LOG(LogZS, Log, TEXT("Raid far: a round: his chest is drawn %.0f cm from the middle of him; the straight line to it meets %s %s at %.1f m; drawn %d; spread %.3f."), FVector::Dist2D(Chest, Man->GetActorLocation()),
			*GetNameSafe(See.GetActor()), *See.BoneName.ToString(), See.Distance / 100.f, Man->GetMesh()->WasRecentlyRendered(0.3f) && !Man->IsHidden() ? 1 : 0, WC->GetCurrentSpread());
		FRotator Aim = (Chest - Eye).Rotation();
		if (const FZSBallistics& Air = FZSBallistics::Get(); Air.bFly && Side < 0.5f)
		{
			Aim.Pitch += FMath::RadiansToDegrees(Air.DropMils(At, WC->GetMuzzleSpeed()) * 0.001f);
			Aim.Yaw -= FMath::RadiansToDegrees(Air.DriftMils(At, WC->GetMuzzleSpeed(), Aim.Vector()) * 0.001f);
		}
		PC->SetControlRotation(Aim);
		WC->SetTriggerHeld(true);
		TWeakObjectPtr<UZSWeaponComponent> Gun(WC);
		World->GetTimerManager().SetTimerForNextTick([Gun]() { if (Gun.IsValid()) { Gun->SetTriggerHeld(false); } });
		return;
	}
	if (Metres < 1.f)
	{
		const UZSHealthComponent* H = Man.IsValid() ? Man->FindComponentByClass<UZSHealthComponent>() : nullptr;
		UE_LOG(LogZS, Log, TEXT("Raid far: %.0f m: %d rounds out, %d struck; he is %s (%.0f health)."), At, WC->RoundsOut - Out0, WC->RoundsIn - In0,
			H && !H->IsDead() ? TEXT("STANDING") : TEXT("DOWN"), H ? H->GetHealth() : 0.f);
		return;
	}
	Man = nullptr;
	for (AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(World))
	{
		if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && S->IsActorTickEnabled() && !S->IsHidden() && !S->GetAttachParentActor()) { Man = S; break; }
	}
	if (!Man.IsValid()) { UE_LOG(LogZS, Log, TEXT("Raid far: nobody left to stand there.")); return; }
	const FVector Eye = Me->GetFirstPersonCamera()->GetComponentLocation();
	const float Half = Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidFar), true, Me);
	Q.AddIgnoredActor(Man.Get());
	const float Yaw0 = PC->GetControlRotation().Yaw;
	for (int32 k = 0; k < 360; ++k)
	{
		const float Yaw = Yaw0 + (k % 2 ? 1.f : -1.f) * (k + 1) / 2;
		const FVector2D P = FVector2D(Eye) + FVector2D(FRotator(0.f, Yaw, 0.f).Vector()) * Metres * 100.f;
		const FVector Feet(P.X, P.Y, AZSRaidTerrain::HeightAt(P.X, P.Y));
		FHitResult Hit;
		// (Seen whole, from the knee up, and not standing in a house.)
		if (World->LineTraceSingleByChannel(Hit, Eye, Feet + FVector(0.f, 0.f, 50.f), ZS_TRACE_WEAPON, Q) || World->LineTraceSingleByChannel(Hit, Eye, Feet + FVector(0.f, 0.f, 175.f), ZS_TRACE_WEAPON, Q)
			|| World->LineTraceSingleByChannel(Hit, Feet + FVector(0.f, 0.f, 900.f), Feet + FVector(0.f, 0.f, 60.f), ZS_TRACE_WEAPON, Q)) { continue; }
		Man->SetActorTickEnabled(false);
		Man->GetCharacterMovement()->StopMovementImmediately();
		Man->GetCharacterMovement()->DisableMovement();
		Man->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half + 2.f), FRotator(0.f, Yaw + 180.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector Chest = Feet + FVector(0.f, 0.f, 128.f);
		FRotator Aim = (Chest - Eye).Rotation();
		const FZSBallistics& Air = FZSBallistics::Get();
		// (Held off by what the round will fall and drift, as a marksman does it; Side 1 = straight at him, to see it miss.)
		if (Air.bFly && Side < 0.5f)
		{
			Aim.Pitch += FMath::RadiansToDegrees(Air.DropMils(Metres, WC->GetMuzzleSpeed()) * 0.001f);
			Aim.Yaw -= FMath::RadiansToDegrees(Air.DriftMils(Metres, WC->GetMuzzleSpeed(), Aim.Vector()) * 0.001f);
		}
		PC->SetControlRotation(Aim);
		At = Metres; Out0 = WC->RoundsOut; In0 = WC->RoundsIn;
		UE_LOG(LogZS, Log, TEXT("Raid far: %s at %.0f m, %s."), *Man->GetName(), FVector::Dist(Eye, Chest) / 100.f, *Feet.ToCompactString());
		return;
	}
	UE_LOG(LogZS, Log, TEXT("Raid far: no open line of %.0f m from here."), Metres);
}

/** "ZSRaid walls N [K]": stands him before N low walls, one after another (every Kth there is), presses the pad's A as a finger does, and
 *  says whether he came down on the far side and whether the gun went off. */
void ZSRaidWallTest(AZSPlayerCharacter* Me, APlayerController* PC, int32 Count, int32 Every)
{
	struct FWall { FVector At; FVector Across; float Thick; float High; FString Name; };
	TSharedRef<TArray<FWall>> Walls = MakeShared<TArray<FWall>>();
	const TSharedPtr<FJsonObject> Json = AZSSealMap::Layout().Json;
	const TArray<TSharedPtr<FJsonValue>>* Insts = nullptr;
	if (!Me || !PC || !Json.IsValid() || !Json->TryGetArrayField(TEXT("inst"), Insts)) { return; }
	int32 Seen = 0;
	for (const TSharedPtr<FJsonValue>& V : *Insts)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		const FString Path = O->GetStringField(TEXT("m"));
		if (!Path.Contains(TEXT("wall_low")) && !Path.Contains(TEXT("sandbags")) && !Path.Contains(TEXT("barrier"))) { continue; }
		if (Every < 0 && Path.Contains(TEXT("wall_low"))) { continue; }      // ("walls N -1": sandbags and barriers only)
		const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh) { continue; }
		const FBox Box = Mesh->GetBoundingBox();
		for (const TSharedPtr<FJsonValue>& T : O->GetArrayField(TEXT("t")))
		{
			if (Seen++ % FMath::Max(Every, 1) != 0) { continue; }
			TArray<double> N;
			for (const TSharedPtr<FJsonValue>& X : T->AsArray()) { N.Add(X->AsNumber()); }
			if (N.Num() < 9) { continue; }
			const FTransform At(FRotator(N[4], N[3], N[5]), FVector(N[0], N[1], N[2]), FVector(N[6], N[7], N[8]));
			const FVector Size = Box.GetSize() * At.GetScale3D();
			const bool bX = Size.X < Size.Y;
			{
				// (Only what a man could get over: its top between his knee and his chin, from the side he comes from.)
				const FVector Mid = At.TransformPosition(Box.GetCenter()), Way = At.TransformVectorNoScale(bX ? FVector::XAxisVector : FVector::YAxisVector).GetSafeNormal2D() * (float(bX ? Size.X : Size.Y) * 0.5f + 62.f);
				const float Over = Mid.Z + Size.Z * 0.5f - AZSRaidTerrain::HeightAt(Mid.X - Way.X, Mid.Y - Way.Y), Less = Mid.Z + Size.Z * 0.5f - AZSRaidTerrain::HeightAt(Mid.X + Way.X, Mid.Y + Way.Y);
				if (Over < 45.f || Over > 165.f || Less < 20.f) { continue; }
			}
			Walls->Add({ At.TransformPosition(Box.GetCenter()), At.TransformVectorNoScale(bX ? FVector::XAxisVector : FVector::YAxisVector).GetSafeNormal2D(), float(bX ? Size.X : Size.Y), float(Size.Z), FPaths::GetBaseFilename(Path) });
		}
	}
	if (Walls->Num() > Count) { Walls->SetNum(Count); }
	UE_LOG(LogZS, Log, TEXT("Raid walls: %d of %d to cross."), Walls->Num(), Seen);
	struct FRun { int32 i = -1, Over = 0, Shots = 0, Skipped = 0, Rounds = 0, Step = 0; FTimerHandle T; };
	TSharedRef<FRun> Run = MakeShared<FRun>();
	TWeakObjectPtr<AZSPlayerCharacter> Man(Me);
	TWeakObjectPtr<APlayerController> Player(PC);
	Me->GetWorldTimerManager().SetTimer(Run->T, FTimerDelegate::CreateLambda([Walls, Run, Man, Player]()
	{
		if (!Man.IsValid() || !Player.IsValid()) { return; }
		UZSWeaponComponent* WC = Man->GetWeaponComponent();
		if (Run->Step == 1)
		{
			const FKeyEvent Press(EKeys::Gamepad_FaceButton_Bottom, FModifierKeysState(), 0, false, 0, 0);
			Run->Rounds = WC ? WC->RoundsOut : 0;
			FSlateApplication::Get().ProcessKeyDownEvent(Press);
			FTimerHandle Up;
			Man->GetWorldTimerManager().SetTimer(Up, FTimerDelegate::CreateLambda([Press]() { if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().ProcessKeyUpEvent(Press); } }), 0.12f, false);
		}
		if (Run->Step < 4 && Run->i >= 0) { ++Run->Step; return; }
		if (Run->i >= 0)
		{
			const FWall& W = (*Walls)[Run->i];
			const float Past = FVector::DotProduct(Man->GetActorLocation() - W.At, W.Across);
			const bool bOver = Past > W.Thick * 0.5f, bShot = WC && WC->RoundsOut != Run->Rounds;
			Run->Over += bOver; Run->Shots += bShot;
			UE_LOG(LogZS, Log, TEXT("Raid walls: %s %.0f cm over the ground, %.0f thick at %s: %s%s"), *W.Name, W.At.Z + W.High * 0.5f - AZSRaidTerrain::HeightAt(W.At.X - W.Across.X * (W.Thick * 0.5f + 62.f), W.At.Y - W.Across.Y * (W.Thick * 0.5f + 62.f)), W.Thick, *W.At.ToCompactString(), bOver ? TEXT("OVER") : TEXT("not over"), bShot ? TEXT(", AND THE GUN FIRED") : TEXT(""));
		}
		if (++Run->i >= Walls->Num())
		{
			UE_LOG(LogZS, Log, TEXT("Raid walls: over %d of %d; the gun fired %d times."), Run->Over, Walls->Num(), Run->Shots);
			Man->GetWorldTimerManager().ClearTimer(Run->T);
			return;
		}
		const FWall& W = (*Walls)[Run->i];
		const FVector Stand = W.At - W.Across * (W.Thick * 0.5f + 62.f);
		const float Ground = FMath::Max(AZSRaidTerrain::HeightAt(Stand.X, Stand.Y), W.At.Z - W.High * 0.5f);
		Man->TeleportTo(FVector(Stand.X, Stand.Y, Ground + 100.f), W.Across.Rotation(), false, true);
		Player->SetControlRotation(FRotator(-4.f, W.Across.Rotation().Yaw, 0.f));
		Run->Step = 0;
	}), 0.42f, true);
}
