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
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Seal/ZSSealHold.h"
#include "Weapons/ZSWeaponBase.h"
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
		{ TEXT("a_frontleft"), -38.f, 104.f, 6.f, 38.f, 3 }, { TEXT("b_front"), 0.f, 104.f, 0.f, 38.f, 3 }, { TEXT("c_left"), -90.f, 104.f, 4.f, 38.f, 3 }, { TEXT("d_backleft"), -145.f, 104.f, 14.f, 38.f, 3 },
		{ TEXT("e_right"), 90.f, 104.f, 4.f, 38.f, 3 }, { TEXT("f_top"), 40.f, 78.f, 62.f, 38.f, 3 } };
	const FHoldView LegViews[] = {
		{ TEXT("a_front"), 12.f, 230.f, 60.f, 38.f, 4 }, { TEXT("b_left"), -90.f, 230.f, 50.f, 38.f, 4 }, { TEXT("c_back"), 172.f, 230.f, 60.f, 38.f, 4 }, { TEXT("d_right"), 90.f, 230.f, 50.f, 38.f, 4 },
		{ TEXT("e_footl"), -50.f, 75.f, 26.f, 42.f, 5 }, { TEXT("f_footr"), 50.f, 75.f, 26.f, 42.f, 6 } };
	// (The approval pictures: the whole man from three sides, then each hand close up from where it can be seen.)
	const FHoldView CardViews[] = {
		{ TEXT("a_front"), 6.f, 400.f, 112.f, 49.f, 0 }, { TEXT("b_right"), 64.f, 400.f, 112.f, 49.f, 0 }, { TEXT("c_left"), -62.f, 400.f, 112.f, 49.f, 0 },
		{ TEXT("f_lhand"), -48.f, 62.f, 14.f, 40.f, 1 }, { TEXT("g_lunder"), 28.f, 62.f, -14.f, 40.f, 1 }, { TEXT("h_rhand"), 58.f, 62.f, 8.f, 40.f, 2 } };
	// (Clothes against each other: the whole man from four sides, then his boots and his head.)
	const FHoldView GearViews[] = {
		{ TEXT("a_front"), 14.f, 400.f, 104.f, 49.f, 0 }, { TEXT("b_left"), -78.f, 400.f, 104.f, 49.f, 0 }, { TEXT("c_back"), 194.f, 400.f, 104.f, 49.f, 0 }, { TEXT("d_right"), 78.f, 400.f, 104.f, 49.f, 0 },
		{ TEXT("e_boots"), -42.f, 200.f, 34.f, 28.f, 4 }, { TEXT("f_head"), -130.f, 90.f, 22.f, 38.f, 3 } };
	static TAutoConsoleVariable<FString> CVarHoldsOption(TEXT("zs.Holds.Options"), TEXT("-1"),
		TEXT("Dev pictures (ZSRaid holds 9-11): which ways of carrying to take, \"-1\" the game's own, \"0:1:2\" all three."));
	static TAutoConsoleVariable<float> CVarHoldsWall(TEXT("zs.Holds.Wall"), 1.6f, TEXT("Dev pictures (ZSRaid holds 9-11): how bright the wall behind him is."));
	static TAutoConsoleVariable<FString> CVarHoldsOnly(TEXT("zs.Holds.Only"), TEXT(""), TEXT("Dev pictures: only the guns named in here (SF_RPG:SF_PISTOL)."));
	static TAutoConsoleVariable<FString> CVarHoldsViews(TEXT("zs.Holds.Views"), TEXT(""), TEXT("Dev pictures: only the views whose letters are in here (acd); all when empty."));
	static TAutoConsoleVariable<FString> CVarHoldsParts(TEXT("zs.Holds.Parts"), TEXT(""), TEXT("Dev pictures: these parts on every gun, whatever it has (UB_ANGLED:OPT_TUBE); what a gun cannot take is left off."));
	static TAutoConsoleVariable<float> CVarHoldsFill(TEXT("zs.Holds.Fill"), 90.f, TEXT("Dev pictures (ZSRaid holds 9-11): candelas of the soft light beside the camera."));
	struct FHoldRun
	{
		TArray<TWeakObjectPtr<AZSRaidSoldier>> Men;
		TArray<FString> Names;
		TWeakObjectPtr<ACameraActor> Cam;
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		int32 Man = 0, View = 0, Wait = 0, Mode = 0;
		bool bAsked = false;
		bool bStudio = false;
		TWeakObjectPtr<AStaticMeshActor> Wall, Floor;
		TArray<int32> Options;
		FTSTicker::FDelegateHandle Tick;
	};
	FHoldRun GHold;

	const FHoldView& ViewNow()
	{
		return GHold.Mode >= 12 ? GearViews[GHold.View] : GHold.bStudio ? CardViews[GHold.View] : GHold.Mode == 5 ? HeadViews[GHold.View] : GHold.Mode >= 6 ? LegViews[GHold.View] : Views[GHold.Mode == 4 ? 0 : GHold.View];
	}

	/** How straight each wrist is and how far each hand is from its hold, in the log. */
	void TellHands(const AZSRaidSoldier* S, const FString& Name)
	{
		const USkeletalMeshComponent* Body = S->GetMesh();
		auto Bend = [Body](const TCHAR* Side)
		{
			const FVector E = Body->GetBoneLocation(FName(*(FString(TEXT("lowerarm")) + Side))), H = Body->GetBoneLocation(FName(*(FString(TEXT("hand")) + Side))), K = Body->GetBoneLocation(FName(*(FString(TEXT("middle_01")) + Side)));
			return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct((H - E).GetSafeNormal(), (K - H).GetSafeNormal())), -1.f, 1.f)));
		};
		auto Elbow = [Body](const TCHAR* Side)
		{
			const FVector U = Body->GetBoneLocation(FName(*(FString(TEXT("upperarm")) + Side))), E = Body->GetBoneLocation(FName(*(FString(TEXT("lowerarm")) + Side))), H = Body->GetBoneLocation(FName(*(FString(TEXT("hand")) + Side)));
			return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct((U - E).GetSafeNormal(), (H - E).GetSafeNormal())), -1.f, 1.f)));
		};
		const UZSPlayerBodyAnimInstance* An = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		UE_LOG(LogZS, Log, TEXT("Holds: %s wrists bent R %.0f L %.0f, elbows open R %.0f L %.0f, hands off R %.1f L %.1f cm, finger off the trigger %.1f."), *Name, Bend(TEXT("_r")), Bend(TEXT("_l")), Elbow(TEXT("_r")), Elbow(TEXT("_l")),
			An ? An->GetRightGripGap() : -1.f, An ? An->GetLeftGripGap() : -1.f, An ? An->GetTriggerGap() : -1.f);
		const float Bottom = S->GetActorLocation().Z - S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FHitResult Under;
		FCollisionQueryParams Not(NAME_None, false, S);
		const bool bUnder = S->GetWorld()->LineTraceSingleByChannel(Under, S->GetActorLocation(), S->GetActorLocation() - FVector(0.f, 0.f, 400.f), ECC_Visibility, Not);
		UE_LOG(LogZS, Log, TEXT("Holds: %s legs: %s; lowest toe %.1f cm over his own ground, that %.1f over the floor, mesh at %.1f, half height %.0f, hips %.1f (at rest %.1f), knees %.0f and %.0f%s."), *Name, An ? *An->GetMatchText() : TEXT("?"),
			FMath::Min(Body->GetBoneLocation(TEXT("ball_l")).Z, Body->GetBoneLocation(TEXT("ball_r")).Z) - Bottom, bUnder ? Bottom - Under.ImpactPoint.Z : -1.f, Body->GetRelativeLocation().Z,
			S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Body->GetBoneLocation(TEXT("pelvis")).Z - Bottom,
			Body->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose()[FMath::Max(Body->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(TEXT("pelvis")), 0)].GetTranslation().Z,
			Body->GetBoneLocation(TEXT("calf_l")).Z - Bottom, Body->GetBoneLocation(TEXT("calf_r")).Z - Bottom, S->bIsCrouched ? TEXT(", crouched") : TEXT(""));
		if (AZSWeaponBase* Gun = S->GetGun())
		{
			FZSGripHold R, L;
			const FQuat Facing = FRotator(0.f, S->GetActorRotation().Yaw, 0.f).Quaternion();
			const FVector Mid = (Body->GetBoneLocation(TEXT("clavicle_l")) + Body->GetBoneLocation(TEXT("clavicle_r"))) * 0.5f;
			const FVector Side = Facing.UnrotateVector(Body->GetBoneLocation(TEXT("clavicle_r")) - Body->GetBoneLocation(TEXT("clavicle_l")));
			const FVector Up = Facing.UnrotateVector(Body->GetBoneLocation(TEXT("neck_01")) - Body->GetBoneLocation(TEXT("spine_03")));
			if (Gun->MakeHolds(R, L))
			{
				UE_LOG(LogZS, Log, TEXT("Holds: %s gun lies %s, its grip %s from the collarbones (%.0f cm off the ground); chest turned %.0f, leant %.0f."), *Name, *(Facing.Inverse() * Gun->GetActorQuat()).Rotator().ToCompactString(),
					*Facing.UnrotateVector(Gun->GetActorTransform().TransformPosition(R.Point) - Mid).ToCompactString(), Gun->GetActorTransform().TransformPosition(R.Point).Z - S->GetActorLocation().Z + S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
					FMath::RadiansToDegrees(FMath::Atan2(-Side.X, Side.Y)), FMath::RadiansToDegrees(FMath::Atan2(Up.X, Up.Z)));
			}
		}
	}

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
			for (const TWeakObjectPtr<AStaticMeshActor>& A : { GHold.Wall, GHold.Floor }) { if (A.IsValid()) { A->Destroy(); } }
			return false;
		}
		AZSRaidSoldier* S = GHold.Men[GHold.Man].Get();
		const bool bReload = GHold.Mode == 4;
		if (S)
		{
			const FHoldView& V = ViewNow();
			const USkeletalMeshComponent* Body = S->GetMesh();
			const FVector Feet = S->GetActorLocation() - FVector(0.f, 0.f, S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			FVector Look = Feet + FVector(0.f, 0.f, S->bIsCrouched ? 66.f : 94.f);
			if (V.Focus == 3) { const FVector H = Body->GetBoneLocation(TEXT("head")); Look = H + (H - Body->GetBoneLocation(TEXT("neck_01"))).GetSafeNormal() * 5.f + S->GetActorForwardVector() * 7.f; }
			else if (V.Focus == 4) { Look = (Body->GetBoneLocation(TEXT("calf_l")) + Body->GetBoneLocation(TEXT("calf_r"))) * 0.5f - FVector(0.f, 0.f, GHold.Mode >= 12 ? 26.f : 0.f); }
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
			if (AStaticMeshActor* Wall = GHold.Wall.Get())
			{
				// (A plain wall behind him, whichever side he is seen from.)
				const FRotator Side(0.f, S->GetActorRotation().Yaw + V.Round, 0.f);
				Wall->SetActorLocationAndRotation(Feet - Side.Vector() * 330.f + FVector(0.f, 0.f, 250.f), Side);
			}
		}
		const int32 Need = GHold.Man == 0 && GHold.View == 0 ? 90 : bReload ? 22 : GHold.bStudio && GHold.View == 0 ? 14 : 9;
		if (++GHold.Wait < Need) { return true; }
		if (!GHold.bAsked)
		{
			if (S && GHold.View == 0 && GHold.Mode != 5) { TellHands(S, GHold.Names[GHold.Man]); }
			FScreenshotRequest::RequestScreenshot(GHold.Folder / FString::Printf(TEXT("%s_%s.png"), *GHold.Names[GHold.Man], bReload ? *FString::Printf(TEXT("r%d"), GHold.View) : ViewNow().Name), false, false);
			GHold.bAsked = true;
			return true;
		}
		if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
		GHold.bAsked = false;
		GHold.Wait = 0;
		const int32 Of = GHold.bStudio || bReload || GHold.Mode >= 5 ? 6 : int32(UE_ARRAY_COUNT(Views));
		const FString Want = CVarHoldsViews.GetValueOnGameThread();
		do { if (++GHold.View >= Of) { GHold.View = 0; ++GHold.Man; } } while (!Want.IsEmpty() && GHold.View > 0 && !Want.Contains(FString(ViewNow().Name).Left(1)));   // (the first always: it waits for him to settle)
		return true;
	}
}

void AZSGameMode_Raid::HoldSheet(APlayerController* PC, int32 Mode, int32 Who, int32 Only)
{
	// Mode: 0 the carry, 1 aiming, 2 the carry crouched, 3 aiming crouched, 4 a reload in six pictures, 5 heads close up, 6 legs and feet
	// (7 crouched, 8 aiming); 9 the carry, 10 running on the spot, 11 aiming, before a plain wall (the owner's approval pictures); 12 standing, 13 running, 14 crouched, 15 aiming, before it for his clothes; 16 walking, aiming; 17 crouched, aiming; 18 creeping, aiming. Who: 4 every gun on one man, 0 your own guns on your operator, 1 the team, 2 the fighters, 3 the outfits in Saved/WearRow.txt. Only: one of them (-1 = all).
	if (!PC || !PC->GetPawn() || GHold.Men.Num() > 0) { return; }
	struct FMan { int32 Body; const TCHAR* Gun; const TCHAR* Parts; };
	static const FMan Mine[] = {
		{ 37, TEXT("SF_CQB"), TEXT("OPT_HOLO,MUZ_SUPPRESSOR") }, { 37, TEXT("SF_M4"), TEXT("OPT_HOLO,MUZ_SUPPRESSOR") }, { 37, TEXT("SF_M4"), TEXT("OPT_PRISM,UB_VGRIP,LAS_COMBO") }, { 37, TEXT("SF_M4"), TEXT("OPT_LPVO,UB_BIPOD,LAS_LIGHT") },
		{ 37, TEXT("SF_416"), TEXT("OPT_HOLO,UB_VGRIP,LAS_LASER") }, { 37, TEXT("SF_416"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_SCAR"), TEXT("OPT_LPVO,MUZ_SUPPRESSOR,LAS_COMBO") }, { 37, TEXT("SF_PDW"), TEXT("OPT_HOLO,LAS_LIGHT") },
		{ 37, TEXT("SF_SHOT"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_DMR"), TEXT("UB_BIPOD") }, { 37, TEXT("SF_DMR"), TEXT("") }, { 37, TEXT("SF_BOLT"), TEXT("OPT_LPVO,UB_BIPOD") }, { 37, TEXT("SF_LMG"), TEXT("OPT_HOLO") },
		{ 37, TEXT("SF_MK48"), TEXT("OPT_ELCAN") }, { 37, TEXT("SF_PISTOL"), TEXT("") }, { 37, TEXT("SF_COMPACT"), TEXT("") } };
	static const FMan Team[] = { { ZSCharacterCatalog::MarksmanBody, TEXT("SF_DMR"), TEXT("") }, { ZSCharacterCatalog::SealBody + 1, TEXT("SF_LMG"), TEXT("") }, { ZSCharacterCatalog::CorpsmanBody, TEXT("SF_SCAR"), TEXT("") }, { ZSCharacterCatalog::SealBody, TEXT("SF_CQB"), TEXT("") } };
	static const FMan Foe[] = { { 0, TEXT("SF_AK"), TEXT("") }, { 1, TEXT("SF_AK"), TEXT("") }, { 2, TEXT("SF_PKM"), TEXT("") }, { 3, TEXT("SF_AK"), TEXT("") }, { 4, TEXT("SF_SVD"), TEXT("") }, { 5, TEXT("SF_AK"), TEXT("") }, { 6, TEXT("SF_PKM"), TEXT("") }, { 7, TEXT("SF_RPG"), TEXT("") }, { 8, TEXT("SF_AK"), TEXT("") }, { 9, TEXT("SF_AK"), TEXT("") }, { 10, TEXT("SF_AK"), TEXT("") }, { 11, TEXT("SF_AK"), TEXT("") }, { 12, TEXT("SF_AK"), TEXT("") }, { 13, TEXT("SF_AK"), TEXT("") } };
	// (Every gun in the game on the one man, bare and with what goes under its barrel.)
	static const FMan Every[] = {
		{ 37, TEXT("SF_CQB"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_M4"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_M4"), TEXT("OPT_HOLO,UB_VGRIP") }, { 37, TEXT("SF_416"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_416"), TEXT("OPT_HOLO,UB_VGRIP") },
		{ 37, TEXT("SF_SCAR"), TEXT("") }, { 37, TEXT("SF_PDW"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_SHOT"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_DMR"), TEXT("") }, { 37, TEXT("SF_BOLT"), TEXT("") }, { 37, TEXT("SF_LMG"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_MK48"), TEXT("OPT_ELCAN") },
		{ 37, TEXT("SF_PISTOL"), TEXT("") }, { 37, TEXT("SF_COMPACT"), TEXT("") }, { 37, TEXT("SF_AK"), TEXT("") }, { 37, TEXT("SF_SVD"), TEXT("") }, { 37, TEXT("SF_PKM"), TEXT("") }, { 37, TEXT("SF_RPG"), TEXT("") },
		{ 37, TEXT("SF_SMG"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_BLK"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_AR10"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_LONG"), TEXT("") }, { 37, TEXT("SF_SPR"), TEXT("") }, { 37, TEXT("SF_EBR"), TEXT("") }, { 37, TEXT("SF_AUTO"), TEXT("OPT_HOLO") }, { 37, TEXT("SF_FIFTY"), TEXT("") }, { 37, TEXT("SF_MG60"), TEXT("") }, { 37, TEXT("SF_AKS"), TEXT("") }, { 37, TEXT("SF_P45"), TEXT("") }, { 37, TEXT("SF_P1911"), TEXT("") } };
	TArray<FString> Wear;
	if (Who == 3) { FFileHelper::LoadFileToStringArray(Wear, *(FPaths::ProjectSavedDir() / TEXT("WearRow.txt"))); Wear.RemoveAll([](const FString& L) { return L.TrimStartAndEnd().IsEmpty(); }); }
	static const FMan Dressed = { ZSCharacterCatalog::KitBody, TEXT("SF_CQB"), TEXT("") };
	const FMan* List = Who == 1 ? Team : Who == 2 ? Foe : Who == 4 ? Every : Mine;
	const int32 Num = Who == 3 ? Wear.Num() : Who == 4 ? UE_ARRAY_COUNT(Every) : Who == 1 ? UE_ARRAY_COUNT(Team) : Who == 2 ? UE_ARRAY_COUNT(Foe) : UE_ARRAY_COUNT(Mine);
	FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
	const bool bStudio = Mode >= 9;
	if (bStudio)
	{
		// (The sun over the camera's left shoulder: on his right side, where the gun is.)
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (const UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>()) { Yaw.Yaw = Sun->GetComponentRotation().Yaw - 22.f; break; }
		}
	}
	const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	GHold = FHoldRun();
	GHold.bStudio = bStudio;
	ZSSealHold::ReadTuning();
	{
		TArray<FString> O;
		CVarHoldsOption.GetValueOnGameThread().Replace(TEXT("_"), TEXT(":")).ParseIntoArray(O, TEXT(":"));
		for (const FString& X : O) { GHold.Options.Add(FMath::Clamp(FCString::Atoi(*X), -1, ZSSealHold::Options - 1)); }
		if (GHold.Options.Num() == 0 || !bStudio || Mode >= 11) { GHold.Options = { -1 }; }
	}
	const FVector Studio = PC->GetPawn()->GetActorLocation() + FVector(0.f, 0.f, 30000.f);
	auto Slab = [this](const FVector& At, const FVector& Size, const FLinearColor& Colour, bool bSolid) -> AStaticMeshActor*
	{
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
		if (!A) { return nullptr; }
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		C->SetWorldScale3D(Size / 100.f);
		C->SetCastShadow(false);
		C->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bSolid) { C->SetCollisionProfileName(TEXT("BlockAll")); }
		if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) { M->SetVectorParameterValue(TEXT("Color"), Colour); }
		return A;
	};
	if (bStudio)
	{
		GHold.Floor = Slab(Studio - FVector(0.f, 0.f, 50.f), FVector(90000.f, 90000.f, 100.f), FLinearColor(0.30f, 0.30f, 0.29f), true);
		GHold.Wall = Slab(Studio, FVector(10.f, 1400.f, 900.f), FLinearColor(0.42f, 0.44f, 0.45f), false);
		if (GHold.Wall.IsValid())
		{
			// (Lit by itself: the same grey whichever way it is turned from the sun.)
			UStaticMeshComponent* C = GHold.Wall->GetStaticMeshComponent();
			if (UMaterialInterface* Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")))
			{
				C->SetMaterial(0, Flat);
				if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) { M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.50f, 0.54f, 0.58f)); M->SetScalarParameterValue(TEXT("Intensity"), CVarHoldsWall.GetValueOnGameThread()); }
			}
		}
	}
	for (int32 k = 0; k < Num * GHold.Options.Num(); ++k)
	{
		const int32 i = k / GHold.Options.Num(), Option = GHold.Options[k % GHold.Options.Num()];
		if (Only >= 0 && i != Only) { continue; }
		const FString Just = CVarHoldsOnly.GetValueOnGameThread();
		if (Who != 3 && !Just.IsEmpty() && !Just.Contains(List[i].Gun)) { continue; }
		const FMan& Man = Who == 3 ? Dressed : List[i];
		const FVector P = bStudio ? Studio + Fwd * (1500.f * (k / 8)) + Right * ((k % 8) - 3.5f) * 1500.f : PC->GetPawn()->GetActorLocation() + Fwd * (900.f + 480.f * (i / 4)) + Right * ((i % 4) - 1.5f) * 480.f;
		AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, FVector(P.X, P.Y, bStudio ? P.Z + 100.f : AZSRaidTerrain::HeightAt(P.X, P.Y) + 50.f), Yaw.Yaw + 180.f, Who == 2 ? ZSCharacterCatalog::Fighter(Man.Body) : Man.Body, FName(Man.Gun), FText::FromString(TEXT("Row")));
		if (!S) { continue; }
		TArray<FString> Each;
		FString(Man.Parts).ParseIntoArray(Each, TEXT(","));
		if (const FString Put = CVarHoldsParts.GetValueOnGameThread(); !Put.IsEmpty()) { Put.ParseIntoArray(Each, TEXT(":")); }
		if (Each.Num() > 0)
		{
			TArray<FName> Parts;
			for (const FString& E : Each) { Parts.Add(FName(*E)); }
			S->Rearm(FName(Man.Gun), Parts);
		}
		if (Who == 3) { S->Rewear(Wear[i].TrimStartAndEnd()); }
		if (S->GetGun()) { S->GetGun()->HoldOption = Option; }
		if (Mode == 10 || Mode == 13) { S->HoldRun(460.f); }
		if (Mode == 16 || Mode == 18) { S->HoldRun(150.f); }
		S->HoldStill(Mode == 8 || Mode == 11 || Mode == 16 || Mode == 17 || Mode == 18 || Mode == 15 || Mode == 1 || Mode == 3 || Mode == 4 ? 1.f : 0.f, Mode == 2 || Mode == 3 || Mode == 7 || Mode == 14 || Mode == 17 || Mode == 18);
		GHold.Men.Add(S);
		GHold.Names.Add(FString::Printf(TEXT("%d%02d_%s%s"), Who, i, Man.Gun, bStudio ? *FString::Printf(TEXT("_%c"), Option < 0 ? TCHAR('A') : TCHAR('A' + Option)) : TEXT("")));
	}
	GHold.World = GetWorld();
	GHold.Mode = Mode;
	GHold.Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(PC->GetPawn()->GetActorLocation()));
	if (GHold.Cam.IsValid()) { GHold.Cam->GetCameraComponent()->SetConstraintAspectRatio(false); }
	if (bStudio && GHold.Cam.IsValid())
	{
		FPostProcessSettings& PP = GHold.Cam->GetCameraComponent()->PostProcessSettings;
		PP.bOverride_BloomIntensity = PP.bOverride_VignetteIntensity = PP.bOverride_FilmGrainIntensity = PP.bOverride_MotionBlurAmount = true;
		PP.BloomIntensity = PP.VignetteIntensity = PP.FilmGrainIntensity = PP.MotionBlurAmount = 0.f;
		// (A soft light by the camera, so the hands are not in the gun's shadow.)
		UPointLightComponent* Fill = NewObject<UPointLightComponent>(GHold.Cam.Get());
		Fill->SetupAttachment(GHold.Cam->GetRootComponent());
		Fill->SetRelativeLocation(FVector(-20.f, -60.f, 50.f));
		Fill->SetIntensityUnits(ELightUnits::Candelas);
		Fill->SetIntensity(CVarHoldsFill.GetValueOnGameThread());
		Fill->SetAttenuationRadius(900.f);
		Fill->SetSourceRadius(30.f);
		Fill->SetCastShadows(false);
		Fill->RegisterComponent();
	}
	GHold.Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Holds") / FString::Printf(TEXT("m%d"), Mode));
	if (PC->GetHUD()) { PC->GetHUD()->bShowHUD = false; }
	PC->SetViewTarget(GHold.Cam.Get());
	GHold.Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickHolds));
	UE_LOG(LogZS, Log, TEXT("Holds: %d men, mode %d, to %s."), GHold.Men.Num(), Mode, *GHold.Folder);
}
