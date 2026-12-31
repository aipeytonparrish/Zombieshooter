// Dev pictures: men holding every gun, each seen from all round and with both hands close up ("ZSRaid holds").
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Core/ZSCharacterCatalog.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Zombieshooter.h"

void AZSRaidSoldier::HoldStill(float Aim, bool bCrouch)
{
	DevAim = FMath::Clamp(Aim, 0.f, 1.f);
	bDevCrouch = bCrouch;
}

void AZSRaidSoldier::HoldReload(float Seconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	ReloadUntil = Now + Seconds;
	StartReload(Now, ReloadUntil);
}

namespace
{
	struct FHoldView { const TCHAR* Name; float Round; float Dist; float Height; float Fov; int32 Focus; };   // (Focus: 0 the whole man, 1 the left hand, 2 the right)
	const FHoldView Views[] = {
		{ TEXT("a_frontleft"), -38.f, 400.f, 130.f, 50.f, 0 }, { TEXT("b_left"), -90.f, 400.f, 120.f, 50.f, 0 }, { TEXT("c_front"), 8.f, 400.f, 130.f, 50.f, 0 },
		{ TEXT("d_right"), 90.f, 400.f, 120.f, 50.f, 0 }, { TEXT("e_back"), 180.f, 400.f, 130.f, 50.f, 0 },
		{ TEXT("f_lhand"), -62.f, 85.f, 12.f, 40.f, 1 }, { TEXT("g_lunder"), 25.f, 85.f, -18.f, 40.f, 1 }, { TEXT("h_rhand"), 75.f, 85.f, 14.f, 40.f, 2 } };
	const FHoldView HeadViews[] = {
		{ TEXT("a_frontleft"), -38.f, 78.f, 6.f, 38.f, 3 }, { TEXT("b_front"), 0.f, 78.f, 0.f, 38.f, 3 }, { TEXT("c_left"), -90.f, 78.f, 4.f, 38.f, 3 }, { TEXT("d_backleft"), -145.f, 78.f, 14.f, 38.f, 3 },
		{ TEXT("e_right"), 90.f, 78.f, 4.f, 38.f, 3 }, { TEXT("f_top"), 40.f, 60.f, 48.f, 38.f, 3 } };
	const FHoldView LegViews[] = {
		{ TEXT("a_front"), 12.f, 230.f, 60.f, 38.f, 4 }, { TEXT("b_left"), -90.f, 230.f, 50.f, 38.f, 4 }, { TEXT("c_back"), 172.f, 230.f, 60.f, 38.f, 4 }, { TEXT("d_right"), 90.f, 230.f, 50.f, 38.f, 4 },
		{ TEXT("e_footl"), -50.f, 75.f, 26.f, 42.f, 5 }, { TEXT("f_footr"), 50.f, 75.f, 26.f, 42.f, 6 } };
	struct FHoldRun
	{
		TArray<TWeakObjectPtr<AZSRaidSoldier>> Men;
		TArray<FString> Names;
		TWeakObjectPtr<ACameraActor> Cam;
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		int32 Man = 0, View = 0, Wait = 0, Mode = 0;
		bool bAsked = false;
		FTSTicker::FDelegateHandle Tick;
	};
	FHoldRun GHold;

	bool TickHolds(float)
	{
		UWorld* W = GHold.World.Get();
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!PC || !GHold.Cam.IsValid()) { return false; }
		if (GHold.Man >= GHold.Men.Num())
		{
			UE_LOG(LogZS, Log, TEXT("Holds: done."));
			PC->SetViewTarget(PC->GetPawn());
			for (const TWeakObjectPtr<AZSRaidSoldier>& M : GHold.Men) { if (M.IsValid()) { M->Destroy(); } }
			GHold.Men.Reset();
			GHold.Cam->Destroy();
			return false;
		}
		AZSRaidSoldier* S = GHold.Men[GHold.Man].Get();
		const bool bReload = GHold.Mode == 4;
		if (S)
		{
			const FHoldView& V = GHold.Mode == 5 ? HeadViews[GHold.View] : GHold.Mode >= 6 ? LegViews[GHold.View] : Views[bReload ? 0 : GHold.View];
			const USkeletalMeshComponent* Body = S->GetMesh();
			const FVector Feet = S->GetActorLocation() - FVector(0.f, 0.f, S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			FVector Look = Feet + FVector(0.f, 0.f, S->bIsCrouched ? 66.f : 94.f);
			if (V.Focus == 3) { Look = Body->GetBoneLocation(TEXT("head")) + FVector(0.f, 0.f, 7.f); }
			else if (V.Focus == 4) { Look = (Body->GetBoneLocation(TEXT("calf_l")) + Body->GetBoneLocation(TEXT("calf_r"))) * 0.5f; }
			else if (V.Focus > 4) { Look = Body->GetBoneLocation(V.Focus == 5 ? TEXT("ball_l") : TEXT("ball_r")); }
			else if (V.Focus > 0)
			{
				const TCHAR* Side = V.Focus == 1 ? TEXT("_l") : TEXT("_r");
				Look = (Body->GetBoneLocation(FName(*(FString(TEXT("hand")) + Side))) + Body->GetBoneLocation(FName(*(FString(TEXT("middle_02")) + Side)))) * 0.5f;
			}
			const FVector From = (V.Focus > 0 ? Look : Feet) + FRotator(0.f, S->GetActorRotation().Yaw + V.Round, 0.f).Vector() * V.Dist + FVector(0.f, 0.f, V.Height);
			GHold.Cam->SetActorLocationAndRotation(From, (Look - From).Rotation());
			GHold.Cam->GetCameraComponent()->SetFieldOfView(V.Fov);
			if (GHold.Wait == 0 && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
			if (bReload && GHold.View == 0 && GHold.Wait == 0) { S->HoldReload(2.4f); }
		}
		const int32 Need = GHold.Man == 0 && GHold.View == 0 ? 90 : bReload ? 22 : 9;
		if (++GHold.Wait < Need) { return true; }
		if (!GHold.bAsked)
		{
			FScreenshotRequest::RequestScreenshot(GHold.Folder / FString::Printf(TEXT("%s_%s.png"), *GHold.Names[GHold.Man], bReload ? *FString::Printf(TEXT("r%d"), GHold.View) : (GHold.Mode == 5 ? HeadViews : GHold.Mode >= 6 ? LegViews : Views)[GHold.View].Name), false, false);
			GHold.bAsked = true;
			return true;
		}
		if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
		GHold.bAsked = false;
		GHold.Wait = 0;
		if (++GHold.View >= (bReload || GHold.Mode >= 5 ? 6 : int32(UE_ARRAY_COUNT(Views)))) { GHold.View = 0; ++GHold.Man; }
		return true;
	}
}

void AZSGameMode_Raid::HoldSheet(APlayerController* PC, int32 Mode, int32 Who, int32 Only)
{
	// Mode: 0 the carry, 1 aiming, 2 the carry crouched, 3 aiming crouched, 4 a reload in six pictures, 5 heads close up, 6 legs and feet
	// (7 crouched, 8 aiming). Who: 0 your own guns on your operator, 1 the team, 2 the fighters, 3 the outfits in Saved/WearRow.txt. Only: one of them (-1 = all).
	if (!PC || !PC->GetPawn() || GHold.Men.Num() > 0) { return; }
	struct FMan { int32 Body; const TCHAR* Gun; const TCHAR* Parts; };
	static const FMan Mine[] = {
		{ 37, TEXT("SF_CQB"), TEXT("OPT_HOLO,MUZ_SUPPRESSOR") }, { 37, TEXT("SF_M4"), TEXT("OPT_HOLO,MUZ_SUPPRESSOR") }, { 37, TEXT("SF_M4"), TEXT("OPT_PRISM,UB_VGRIP,LAS_COMBO") }, { 37, TEXT("SF_M4"), TEXT("OPT_LPVO,UB_BIPOD,LAS_LIGHT") },
		{ 37, TEXT("SF_416"), TEXT("OPT_HOLO,UB_VGRIP,LAS_LASER") }, { 37, TEXT("SF_416"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_SCAR"), TEXT("OPT_LPVO,MUZ_SUPPRESSOR,LAS_COMBO") }, { 37, TEXT("SF_PDW"), TEXT("OPT_HOLO,LAS_LIGHT") },
		{ 37, TEXT("SF_SHOT"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_DMR"), TEXT("UB_BIPOD") }, { 37, TEXT("SF_DMR"), TEXT("") }, { 37, TEXT("SF_BOLT"), TEXT("OPT_LPVO,UB_BIPOD") }, { 37, TEXT("SF_LMG"), TEXT("OPT_HOLO") },
		{ 37, TEXT("SF_MK48"), TEXT("OPT_ELCAN") }, { 37, TEXT("SF_PISTOL"), TEXT("") }, { 37, TEXT("SF_COMPACT"), TEXT("") } };
	static const FMan Team[] = { { ZSCharacterCatalog::MarksmanBody, TEXT("SF_DMR"), TEXT("") }, { ZSCharacterCatalog::SealBody + 1, TEXT("SF_LMG"), TEXT("") }, { ZSCharacterCatalog::CorpsmanBody, TEXT("SF_SCAR"), TEXT("") }, { ZSCharacterCatalog::SealBody, TEXT("SF_CQB"), TEXT("") } };
	static const FMan Foe[] = { { 0, TEXT("SF_AK"), TEXT("") }, { 1, TEXT("SF_AK"), TEXT("") }, { 2, TEXT("SF_PKM"), TEXT("") }, { 3, TEXT("SF_AK"), TEXT("") }, { 4, TEXT("SF_SVD"), TEXT("") }, { 5, TEXT("SF_AK"), TEXT("") }, { 6, TEXT("SF_PKM"), TEXT("") }, { 7, TEXT("SF_RPG"), TEXT("") }, { 8, TEXT("SF_AK"), TEXT("") }, { 9, TEXT("SF_AK"), TEXT("") }, { 10, TEXT("SF_AK"), TEXT("") }, { 11, TEXT("SF_AK"), TEXT("") }, { 12, TEXT("SF_AK"), TEXT("") }, { 13, TEXT("SF_AK"), TEXT("") } };
	TArray<FString> Wear;
	if (Who == 3) { FFileHelper::LoadFileToStringArray(Wear, *(FPaths::ProjectSavedDir() / TEXT("WearRow.txt"))); Wear.RemoveAll([](const FString& L) { return L.TrimStartAndEnd().IsEmpty(); }); }
	static const FMan Dressed = { ZSCharacterCatalog::KitBody, TEXT("SF_CQB"), TEXT("") };
	const FMan* List = Who == 1 ? Team : Who == 2 ? Foe : Mine;
	const int32 Num = Who == 3 ? Wear.Num() : Who == 1 ? UE_ARRAY_COUNT(Team) : Who == 2 ? UE_ARRAY_COUNT(Foe) : UE_ARRAY_COUNT(Mine);
	const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
	const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	GHold = FHoldRun();
	for (int32 i = 0; i < Num; ++i)
	{
		if (Only >= 0 && i != Only) { continue; }
		const FMan& Man = Who == 3 ? Dressed : List[i];
		const FVector P = PC->GetPawn()->GetActorLocation() + Fwd * (900.f + 480.f * (i / 4)) + Right * ((i % 4) - 1.5f) * 480.f;
		AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, FVector(P.X, P.Y, AZSRaidTerrain::HeightAt(P.X, P.Y) + 50.f), Yaw.Yaw + 180.f, Who == 2 ? ZSCharacterCatalog::Fighter(Man.Body) : Man.Body, FName(Man.Gun), FText::FromString(TEXT("Row")));
		if (!S) { continue; }
		TArray<FString> Each;
		FString(Man.Parts).ParseIntoArray(Each, TEXT(","));
		if (Each.Num() > 0)
		{
			TArray<FName> Parts;
			for (const FString& E : Each) { Parts.Add(FName(*E)); }
			S->Rearm(FName(Man.Gun), Parts);
		}
		if (Who == 3) { S->Rewear(Wear[i].TrimStartAndEnd()); }
		S->HoldStill(Mode == 8 || Mode == 1 || Mode == 3 || Mode == 4 ? 1.f : 0.f, Mode == 2 || Mode == 3 || Mode == 7);
		GHold.Men.Add(S);
		GHold.Names.Add(FString::Printf(TEXT("%d%02d_%s"), Who, i, Man.Gun));
	}
	GHold.World = GetWorld();
	GHold.Mode = Mode;
	GHold.Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(PC->GetPawn()->GetActorLocation()));
	if (GHold.Cam.IsValid()) { GHold.Cam->GetCameraComponent()->SetConstraintAspectRatio(false); }
	GHold.Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Holds") / FString::Printf(TEXT("m%d"), Mode));
	if (PC->GetHUD()) { PC->GetHUD()->bShowHUD = false; }
	PC->SetViewTarget(GHold.Cam.Get());
	GHold.Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickHolds));
	UE_LOG(LogZS, Log, TEXT("Holds: %d men, mode %d, to %s."), GHold.Men.Num(), Mode, *GHold.Folder);
}
