#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeapon_TacticalAR.h"
#include "Profile/ZSLoot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture.h"
#include "Weapons/ZSFPAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Weapons/ZSDroppedMag.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"

// Peak muzzle light (candelas). It was 120: in the dark bunker, with the eye adapted to the dark, every shot
// whited out the hands and the near walls.
static constexpr float MuzzleLightPeak = 24.f;

// Maps with a dark interior push their exposure up (the bunker's unbound post-process volume has bias +4 and its lamps
// are ~1 cd), which turned a daylight-sized flash into a white-out. Undo the map's exposure bias for the flash.
float ZSMapLightScale(UWorld* World)
{
	static TWeakObjectPtr<UWorld> CachedWorld;
	static float Cached = 1.f;
	if (CachedWorld.Get() == World)
	{
		return Cached;
	}
	CachedWorld = World;
	Cached = 1.f;
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		if (It->bUnbound && It->bEnabled && It->Settings.bOverride_AutoExposureBias && It->Settings.AutoExposureBias > 0.f)
		{
			Cached = FMath::Min(Cached, FMath::Pow(2.f, -It->Settings.AutoExposureBias));
		}
	}
	return Cached;
}

static TAutoConsoleVariable<int32> CVarZSMuzzleFX(TEXT("zs.MuzzleFX"), 0, TEXT("Pack muzzle flash Niagara: 0 off (our own spark flash), 1 pack flame, 2 pack flame + smoke. The pack's flame reads as a pink smudge 70 cm in front of the camera in daylight."));
#include "Sound/SoundBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

namespace ZSWeaponPaths
{
	static const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	static const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	static const TCHAR* ShapeMaterial = TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint");
}

AZSWeaponBase::AZSWeaponBase()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	RootComponent = WeaponRoot;

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(WeaponRoot);
	MuzzleLight->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetAttenuationRadius(380.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.62f, 0.25f));
	MuzzleLight->SetCastShadows(false);

	DriverMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("DriverMesh"));
	DriverMesh->SetupAttachment(WeaponRoot);
	DriverMesh->SetHiddenInGame(true);
	DriverMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DriverMesh->SetCastShadow(false);
	DriverMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(DriverMesh);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCastShadow(false);
	WeaponMesh->SetOnlyOwnerSee(true);
	WeaponMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	WeaponMesh->bUseAttachParentBound = false;
	WeaponMesh->SetBoundsScale(3.f);

	Stats.FireModes = { EZSFireMode::Auto, EZSFireMode::Semi };
}

// ---- Part helpers ---------------------------------------------------------------------------

FZSWeaponPart AZSWeaponBase::MakeImportedPart(FName Name, const TCHAR* MeshPath, bool bMagazine)
{
	FZSWeaponPart Part;
	Part.Name = Name;
	Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
	Part.bIsMagazine = bMagazine;
	return Part;
}

FZSWeaponPart AZSWeaponBase::MakeBoxPart(FName Name, const FVector& Min, const FVector& Max, const FLinearColor& Color, bool bMagazine)
{
	FZSWeaponPart Part;
	Part.Name = Name;
	Part.PlaceholderShape = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(ZSWeaponPaths::Cube));
	Part.PlaceholderOffset = FTransform(FRotator::ZeroRotator, (Min + Max) * 0.5f, (Max - Min).GetAbs() / 100.f);
	Part.PlaceholderColor = Color;
	Part.bIsMagazine = bMagazine;
	return Part;
}

FZSWeaponPart AZSWeaponBase::MakeCylinderPart(FName Name, const FVector& Center, float Length, float Diameter, const FLinearColor& Color)
{
	FZSWeaponPart Part;
	Part.Name = Name;
	Part.PlaceholderShape = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(ZSWeaponPaths::Cylinder));
	// Engine cylinder is 100 cm tall along Z; pitch it to lie along X.
	Part.PlaceholderOffset = FTransform(FRotator(90.f, 0.f, 0.f), Center, FVector(Diameter, Diameter, Length) / 100.f);
	Part.PlaceholderColor = Color;
	return Part;
}

// ---- Lifecycle ------------------------------------------------------------------------------

void AZSWeaponBase::BeginPlay()
{
	Super::BeginPlay();
	// A swapped-in optic: the sight line moves to its reticle; the gun keeps its place at the hip.
	for (const FName Id : Attachments)
	{
		if (const FVector* Sight = Stats.OpticSightPoints.Find(Id))
		{
			Stats.HipOffset -= *Sight - Stats.SightPoint;
			Stats.SightPoint = *Sight;
			break;
		}
	}
	for (const FName Id : Attachments)
	{
		if (const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(Id); A && A->Apply)
		{
			A->Apply(Stats);
		}
	}
	ZSLoot::ApplyBonuses(Bonuses, Stats);
	if (Stats.FireModes.Num() == 0)
	{
		Stats.FireModes.Add(EZSFireMode::Semi);
	}
	ZSApplyGamePace(Stats);
	if (!FireSound && !FireSoundAsset.IsNull())
	{
		FireSound = FireSoundAsset.LoadSynchronous();
	}   // faster aim / swap / reload for every gun (the clips play at the fitted rate)
	RefillAmmo();
	BuildVisuals();
}

void AZSWeaponBase::BorrowRifleRig()
{
	AZSWeapon_TacticalAR::ApplyRifleRig(AnimSet);
	AnimSet.bBorrowedRig = true;
	AnimSet.FireSounds.Reset();          // the gun's own shot sound plays instead
	AnimSet.FireTail.Reset();            // (and not the AR's tail)
	AnimSet.MuzzleFlash.Reset();         // the rig's flash sits on the hidden rig gun's muzzle
	AnimSet.ADSViewOffset = FVector::ZeroVector;   // solved per gun
}

void AZSWeaponBase::BuildVisuals()
{
	USceneComponent* PartsParent = WeaponRoot;
	// A borrowed rig is a first-person thing: in the (dev) third-person view the gun is built the old way.
	const AZSPlayerCharacter* OwnerChar = Cast<AZSPlayerCharacter>(GetOwner());
	const bool bSkipBorrowed = AnimSet.bBorrowedRig && OwnerChar && !OwnerChar->IsFirstPerson();
	if (bSkipBorrowed)
	{
		AnimSet.bBorrowedRig = false;
		AnimSet.DriverMesh.Reset();
	}
	const bool bAnimatedRig = !bSkipBorrowed && TryBuildAnimated();
	if (bAnimatedRig && AnimSet.bBorrowedRig)
	{
		// The rig's own gun keeps animating (hidden); this gun's parts ride the weapon bone.
		WeaponMesh->SetVisibility(false);
		BorrowRoot = NewObject<USceneComponent>(this, TEXT("BorrowRoot"));
		BorrowRoot->SetupAttachment(DriverMesh, AnimSet.WeaponAttachBone);
		BorrowRoot->RegisterComponent();
		PartsParent = BorrowRoot;
	}
	else if (bAnimatedRig)
	{
		MuzzleLight->AttachToComponent(WeaponMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			WeaponMesh->DoesSocketExist(AnimSet.MuzzleSocket) ? AnimSet.MuzzleSocket : NAME_None);
		if (!WeaponMesh->DoesSocketExist(AnimSet.MuzzleSocket))
		{
			MuzzleLight->SetRelativeLocation(AnimSet.MuzzleOffset);
		}
		return;
	}
	WeaponMesh->SetVisibility(false);

	UMaterialInterface* ShapeMaterial = LoadObject<UMaterialInterface>(nullptr, ZSWeaponPaths::ShapeMaterial);
	int32 Missing = 0;

	const bool bAltOptic = Attachments.ContainsByPredicate([this](FName A) { return Stats.OpticSightPoints.Contains(A); });
	for (const FZSWeaponPart& Part : Stats.Parts)
	{
		if ((!Part.RequiredAttachment.IsNone() && !Attachments.Contains(Part.RequiredAttachment)) || (Part.bFactoryOptic && bAltOptic)
			|| (!Part.ExcludedAttachment.IsNone() && Attachments.Contains(Part.ExcludedAttachment)))
		{
			continue;
		}
		UStaticMesh* Mesh = Part.Mesh.IsNull() ? nullptr : Part.Mesh.LoadSynchronous();
		FTransform Offset = Part.Offset;
		bool bPlaceholder = false;

		if (!Mesh)
		{
			if (!Part.Mesh.IsNull())
			{
				++Missing;
			}
			Mesh = Part.PlaceholderShape.IsNull() ? nullptr : Part.PlaceholderShape.LoadSynchronous();
			Offset = Part.PlaceholderOffset;
			bPlaceholder = true;
		}
		if (!Mesh)
		{
			continue;
		}

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None);
		Comp->SetupAttachment(PartsParent);
		Comp->SetStaticMesh(Mesh);
		Comp->SetRelativeTransform(Offset);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetOnlyOwnerSee(true);
		Comp->SetCastShadow(false);
		Comp->bSelfShadowOnly = false;
		Comp->RegisterComponent();

		if (!bPlaceholder && !Part.MaterialOverride.IsNull())
		{
			if (UMaterialInterface* M = Part.MaterialOverride.LoadSynchronous())
			{
				for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot) { Comp->SetMaterial(Slot, M); }
			}
		}
		if (bPlaceholder && ShapeMaterial)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ShapeMaterial, Comp);
			MID->SetVectorParameterValue(TEXT("Color"), Part.PlaceholderColor);
			Comp->SetMaterial(0, MID);
		}

		PartComponents.Add(Comp);
		if (Part.bNoCamo || Part.ScopedVisibility == 2 || !Part.MaterialOverride.IsNull())
		{
			NoCamoParts.Add(Comp);
		}
		if (Part.ScopedVisibility != 0)
		{
			ScopedParts.Emplace(Comp, Part.ScopedVisibility);
			Comp->SetVisibility(Part.ScopedVisibility == 1);
		}
		if (Part.bFlattenWhenAiming && !bPlaceholder)
		{
			FlatParts.Add({ Comp, Offset, Part.FlattenPivotX });
		}
		if (Part.bIsMagazine)
		{
			MagazineComponents.Add(Comp);
			MagazineBaseTransforms.Add(Offset);
		}
	}

	// Where the left hand takes the magazine on a reload: the centre of the mag part(s), weapon space.
	{
		FBox MagBox(ForceInit);
		for (int32 i = 0; i < MagazineComponents.Num(); ++i)
		{
			const UStaticMesh* M = MagazineComponents[i] ? MagazineComponents[i]->GetStaticMesh() : nullptr;
			if (M && MagazineBaseTransforms.IsValidIndex(i))
			{
				MagBox += M->GetBoundingBox().TransformBy(MagazineBaseTransforms[i]);
			}
		}
		MagazineCenter = MagBox.IsValid ? MagBox.GetCenter() : FVector::ZeroVector;
	}

	// Laser sight: a faint red beam from the front of the device (drawn with the gun), the dot placed in the world in Tick.
	if (Stats.bLaser)
	{
		for (const FName A : Attachments)
		{
			if (const FVector* P = Stats.DevicePoints.Find(A)) { LaserOrigin = *P; }
		}
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* LaserMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Laser.M_ZS_Laser"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Cyl && LaserMat && !LaserOrigin.IsZero())
		{
			const float Len = 260.f;
			LaserBeam = NewObject<UStaticMeshComponent>(this, TEXT("LaserBeam"));
			LaserBeam->SetupAttachment(PartsParent);
			LaserBeam->SetStaticMesh(Cyl);
			// The engine cylinder stands 100 cm along Z about its centre: lay it along the barrel, 1.2 mm thick.
			LaserBeam->SetRelativeTransform(FTransform(FRotator(-90.f, 0.f, 0.f), LaserOrigin + FVector(Len * 0.5f, 0.f, 0.f), FVector(0.0012f, 0.0012f, Len / 100.f)));
			LaserBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			LaserBeam->SetCastShadow(false);
			LaserBeam->SetOnlyOwnerSee(true);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(LaserMat, LaserBeam);
			MID->SetScalarParameterValue(TEXT("Intensity"), 1.2f);
			LaserBeam->SetMaterial(0, MID);
			LaserBeam->RegisterComponent();
			NoCamoParts.Add(LaserBeam);
		}
	}

	if (Missing > 0)
	{
		UE_LOG(LogZS, Warning, TEXT("%s: %d imported part mesh(es) missing - using placeholders. Run Tools/Import scripts (Docs/ThirdPartyAssets.md)."),
			*GetName(), Missing);
	}

	if (BorrowRoot)
	{
		SolveBorrowedRig();
		MuzzleLight->AttachToComponent(BorrowRoot, FAttachmentTransformRules::KeepRelativeTransform);
	}
	MuzzleLight->SetRelativeLocation(Stats.MuzzlePoint + FVector(70.f, 0.f, 0.f));   // ahead of the gun: lights the room, not the hands
}

void AZSWeaponBase::SolveBorrowedRig()
{
	// Pose the rig fully aimed with the camera at the origin (actor at identity: view root = camera, X fwd, Z up).
	UZSFPAnimInstance* Arms = GetArmsAnim();
	if (Arms)
	{
		Arms->SetLocomotionState(0.f, 0.f, 1.f);
	}
	const FTransform Saved = GetActorTransform();
	SetActorTransform(FTransform::Identity);
	DriverMesh->TickAnimation(0.f, false);
	DriverMesh->RefreshBoneTransforms();
	UpdateDriverPlacement();
	DriverMesh->UpdateComponentToWorld();
	const FName HandBone = TEXT("hand_r");
	if (!DriverMesh->DoesSocketExist(HandBone) || !DriverMesh->DoesSocketExist(AnimSet.WeaponAttachBone))
	{
		SetActorTransform(Saved);
		return;
	}
	const FTransform Hand = DriverMesh->GetSocketTransform(HandBone);
	const FTransform Bone = DriverMesh->GetSocketTransform(AnimSet.WeaponAttachBone);
	// The gun lies along the sight line (camera X); its wrist point goes where the animated right wrist is.
	const FTransform GunInCam(FQuat::Identity, Hand.GetLocation() - Stats.RightHand.Location + BorrowGripNudge);
	FTransform Rel = GunInCam.GetRelativeTransform(Bone);
	Rel.SetScale3D(FVector::OneVector);
	BorrowRoot->SetRelativeTransform(Rel);
	// At full ADS the sight point sits on the camera axis, ADSEyeRelief ahead of the eye.
	const FVector Sight = GunInCam.TransformPosition(Stats.SightPoint);
	AnimSet.ADSViewOffset = FVector(Stats.ADSEyeRelief, 0.f, 0.f) - Sight;
	// Magazines follow the rig's magazine bone through reloads (offset to where this gun's magazine sits).
	if (WeaponMesh && WeaponMesh->GetSkinnedAsset())
	{
		WeaponMesh->UpdateComponentToWorld();
		FName MagBone = NAME_None;
		for (const FName& Candidate : { FName(TEXT("magazine")), FName(TEXT("Magazine")), FName(TEXT("b_Magazine")), FName(TEXT("magazine_01")) })
		{
			if (WeaponMesh->GetBoneIndex(Candidate) != INDEX_NONE) { MagBone = Candidate; break; }
		}
		if (MagBone.IsNone())
		{
			const FReferenceSkeleton& RS = WeaponMesh->GetSkinnedAsset()->GetRefSkeleton();
			for (int32 i = 0; i < RS.GetNum(); ++i)
			{
				if (RS.GetBoneName(i).ToString().Contains(TEXT("mag"), ESearchCase::IgnoreCase)) { MagBone = RS.GetBoneName(i); break; }
			}
		}
		if (!MagBone.IsNone())
		{
			BorrowRoot->UpdateComponentToWorld();
			for (UStaticMeshComponent* Mag : MagazineComponents)
			{
				if (Mag)
				{
					Mag->UpdateComponentToWorld();
					Mag->AttachToComponent(WeaponMesh, FAttachmentTransformRules::KeepWorldTransform, MagBone);
				}
			}
			MagazineComponents.Reset();   // (the procedural magazine drop is for code-posed guns)
		}
	}
	UE_LOG(LogZS, Log, TEXT("%s: borrowed rifle rig, grip %s, ADS offset %s"), *GetName(), *Rel.GetLocation().ToCompactString(),
		*AnimSet.ADSViewOffset.ToCompactString());
	SetActorTransform(Saved);
}

void AZSWeaponBase::ApplyCamo(FName CamoId)
{
	if (bForged)
	{
		return;   // the Forge's finish stays
	}
	const ZSWeaponCatalog::FCamo* C = ZSWeaponCatalog::FindCamo(CamoId);
	UMaterialInstanceDynamic* MID = nullptr;
	UTexture* Pattern = (C && C->Texture) ? LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Camo/%s.%s"), C->Texture, C->Texture), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	UMaterialInterface* TexBase = Pattern ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_CamoTex.M_ZS_CamoTex"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (TexBase)
	{
		// A real pattern, box-wrapped round the gun in its own space.
		MID = UMaterialInstanceDynamic::Create(TexBase, this);
		MID->SetTextureParameterValue(TEXT("Pattern"), Pattern);
		MID->SetScalarParameterValue(TEXT("Scale"), C->TexScale);
		MID->SetVectorParameterValue(TEXT("Tint"), C->Tint);
	}
	else if (C && C->Id != TEXT("NONE"))
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Camo.M_ZS_Camo"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("ColorA"), C->A);
			MID->SetVectorParameterValue(TEXT("ColorB"), C->B);
			MID->SetVectorParameterValue(TEXT("ColorC"), C->C);
			MID->SetScalarParameterValue(TEXT("Scale"), C->Scale);
			MID->SetScalarParameterValue(TEXT("Metal"), C->Metal);
			MID->SetScalarParameterValue(TEXT("Emissive"), C->Emissive);
		}
	}
	if (WeaponMesh && WeaponMesh->GetSkinnedAsset())
	{
		WeaponMesh->SetOverlayMaterial(MID);
	}
	for (UStaticMeshComponent* P : PartComponents)
	{
		if (P && !NoCamoParts.Contains(P)) { P->SetOverlayMaterial(MID); }
	}
}

void AZSWeaponBase::Forge()
{
	if (bForged)
	{
		return;
	}
	bForged = true;
	ForgedRound = FMath::RandBool() ? EZSForgedRound::Cinder : EZSForgedRound::Arc;
	UE_LOG(LogTemp, Log, TEXT("Forged %s with %s"), *Stats.DisplayName.ToString(), ForgedRound == EZSForgedRound::Cinder ? TEXT("Cinder rounds") : TEXT("Arc rounds"));
	Stats.Damage *= 1.8f;
	Stats.MagSize = FMath::RoundToInt(Stats.MagSize * 1.5f);
	Stats.MaxReserve = FMath::RoundToInt(Stats.MaxReserve * 2.f);
	Stats.DisplayName = FText::Format(NSLOCTEXT("ZS", "ForgedName", "{0} MK II"), Stats.DisplayName);
	Stats.PenetrationDepth *= 1.5f;
	Stats.MaxPenetrations += 1;
	RefillAmmo();
	// A molten finish: the camo material, dark iron with glowing orange veins.
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Camo.M_ZS_Camo"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		ForgeMID = UMaterialInstanceDynamic::Create(Base, this);
		ForgeMID->SetVectorParameterValue(TEXT("ColorA"), FLinearColor(0.02f, 0.015f, 0.012f));
		ForgeMID->SetVectorParameterValue(TEXT("ColorB"), FLinearColor(0.08f, 0.03f, 0.01f));
		ForgeMID->SetVectorParameterValue(TEXT("ColorC"), FLinearColor(1.f, 0.35f, 0.04f));
		ForgeMID->SetScalarParameterValue(TEXT("Scale"), 1.6f);
		ForgeMID->SetScalarParameterValue(TEXT("Metal"), 0.8f);
		ForgeMID->SetScalarParameterValue(TEXT("Emissive"), 6.f);
		if (WeaponMesh && WeaponMesh->GetSkinnedAsset())
		{
			WeaponMesh->SetOverlayMaterial(ForgeMID);
		}
		for (UStaticMeshComponent* P : PartComponents)
		{
			if (P && !NoCamoParts.Contains(P)) { P->SetOverlayMaterial(ForgeMID); }
		}
	}
}

void AZSWeaponBase::SetWeaponVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
}

void AZSWeaponBase::TickLaser()
{
	const APawn* Holder = Cast<APawn>(GetOwner());
	const UZSWeaponComponent* WC = Holder ? Holder->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	// The beam runs down the bore and the dot sits on the camera ray: they only agree while the gun is up and steady at
	// the hip, so both go off while aiming, sprinting, lowered, reloading or swapping.
	const bool bShow = WC && WC->GetCurrentWeapon() == this && !IsHidden() && WC->GetADSAlpha() < 0.35f && Holder->GetController()
		&& !WC->IsWeaponLowered() && WC->GetWeaponState() == EZSWeaponState::Idle;
	if (LaserBeam)
	{
		LaserBeam->SetVisibility(bShow);
	}
	if (!bShow)
	{
		if (LaserDot) { LaserDot->SetVisibility(false); }
		return;
	}
	if (!LaserDot)
	{
		if (bLaserDotTried) { return; }
		bLaserDotTried = true;
		// In the world (not drawn with the view model's field of view): where the hip shot goes.
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* LaserMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Laser.M_ZS_Laser"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Ball || !LaserMat) { return; }
		LaserDot = NewObject<UStaticMeshComponent>(this, TEXT("LaserDot"));
		LaserDot->SetStaticMesh(Ball);
		LaserDot->SetUsingAbsoluteLocation(true);
		LaserDot->SetUsingAbsoluteRotation(true);
		LaserDot->SetUsingAbsoluteScale(true);
		LaserDot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		LaserDot->SetCastShadow(false);
		LaserDot->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(LaserMat, LaserDot);
		MID->SetScalarParameterValue(TEXT("Intensity"), 60.f);
		LaserDot->SetMaterial(0, MID);
		LaserDot->RegisterComponent();
	}
	FVector Eye;
	FRotator ViewRot;
	Holder->GetController()->GetPlayerViewPoint(Eye, ViewRot);
	const FVector Dir = ViewRot.Vector();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSLaser), false, Holder);
	Q.AddIgnoredActor(this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 6000.f, ECC_Visibility, Q);
	LaserDot->SetVisibility(bHit);
	if (bHit)
	{
		const float Size = FMath::Clamp(Hit.Distance * 0.0013f, 1.6f, 7.f);
		LaserDot->SetWorldLocation(Hit.ImpactPoint - Dir * 1.5f);
		LaserDot->SetWorldScale3D(FVector(Size / 100.f));
	}
}

void AZSWeaponBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stats.bLaser)
	{
		TickLaser();
	}

	// High-power scopes: once fully aimed, the scope body goes and a clean crosshair sits over the zoomed view (looking down
	// a dark 3D tube made the eye adapt to the dark and blew the view through it out to white).
	if (ScopedParts.Num() > 0 || bScopeOverlay)
	{
		const AActor* Holder = GetOwner();
		const UZSWeaponComponent* WC = Holder ? Holder->FindComponentByClass<UZSWeaponComponent>() : nullptr;
		const bool bScoped = WC && WC->GetCurrentWeapon() == this && WC->GetADSAlpha() > 0.93f;
		if (bScoped != bScopedView)
		{
			bScopedView = bScoped;
			for (const TPair<TObjectPtr<UStaticMeshComponent>, uint8>& P : ScopedParts)
			{
				if (P.Key) { P.Key->SetVisibility(bScoped ? P.Value == 2 : P.Value == 1); }
			}
		}
	}
	// Optic housings flatten against their rear face over the last part of aiming in (see FZSWeaponPart::bFlattenWhenAiming).
	if (FlatParts.Num() > 0 && !bThirdPersonReady)
	{
		const AActor* Holder = GetOwner();
		const UZSWeaponComponent* WC = Holder ? Holder->FindComponentByClass<UZSWeaponComponent>() : nullptr;
		const float Ads = WC && WC->GetCurrentWeapon() == this ? WC->GetADSAlpha() : 0.f;
		const float Alpha = FMath::SmoothStep(0.55f, 0.95f, Ads);
		if (!FMath::IsNearlyEqual(Alpha, FlatAlpha, 0.002f) || (Alpha == 0.f) != (FlatAlpha == 0.f))
		{
			FlatAlpha = Alpha;
			const float Sx = FMath::Lerp(1.f, 0.05f, Alpha);
			for (const FFlatPart& F : FlatParts)
			{
				if (UStaticMeshComponent* C = F.Comp.Get())
				{
					// Base (mesh -> weapon space), then a squash along weapon X about the pivot plane.
					const FMatrix Squash = FScaleMatrix(FVector(Sx, 1.f, 1.f)) * FTranslationMatrix(FVector(F.PivotX * (1.f - Sx), 0.f, 0.f));
					C->SetRelativeTransform(FTransform(F.Base.ToMatrixWithScale() * Squash));
				}
			}
		}
	}
	if (MuzzleFlashTime > 0.f)
	{
		MuzzleFlashTime = FMath::Max(0.f, MuzzleFlashTime - DeltaSeconds);
		const float Alpha = MuzzleFlashTime / 0.05f;
		MuzzleLight->SetIntensity(Alpha * MuzzleLightPeak * MuzzleFlashScale * ZSMapLightScale(GetWorld()));
	}
}

// ---- Ammo -----------------------------------------------------------------------------------

void AZSWeaponBase::RefillAmmo()
{
	AmmoInMag = Stats.MagSize;
	ReserveAmmo = Stats.MaxReserve;
}

bool AZSWeaponBase::ConsumeRound()
{
	if (AmmoInMag <= 0)
	{
		return false;
	}
	--AmmoInMag;
	return true;
}

bool AZSWeaponBase::CanReload() const
{
	const int32 Capacity = Stats.MagSize + ((Stats.bChamberRound && AmmoInMag > 0) ? 1 : 0);
	return (ReserveAmmo > 0 || HasInfiniteReserve()) && AmmoInMag < Capacity;
}

void AZSWeaponBase::CommitReload(bool bWasEmpty)
{
	const int32 Capacity = Stats.MagSize + ((Stats.bChamberRound && !bWasEmpty) ? 1 : 0);
	const int32 Needed = FMath::Max(0, Capacity - AmmoInMag);
	const int32 Taken = HasInfiniteReserve() ? Needed : FMath::Min(Needed, ReserveAmmo);
	AmmoInMag += Taken;
	if (!HasInfiniteReserve())
	{
		ReserveAmmo -= Taken;
	}
}

EZSFireMode AZSWeaponBase::GetFireMode() const
{
	return Stats.FireModes.IsValidIndex(FireModeIndex) ? Stats.FireModes[FireModeIndex] : EZSFireMode::Semi;
}

void AZSWeaponBase::CycleFireMode()
{
	if (Stats.FireModes.Num() > 1)
	{
		FireModeIndex = (FireModeIndex + 1) % Stats.FireModes.Num();
	}
}

// ---- Visual helpers -------------------------------------------------------------------------

FTransform AZSWeaponBase::GetWeaponSpaceToWorld() const
{
	if (BorrowRoot)
	{
		return BorrowRoot->GetComponentTransform();
	}
	return WeaponRoot->GetComponentTransform();
}

FVector AZSWeaponBase::GetMuzzleWorldLocation() const
{
	if (bAnimated && !BorrowRoot)
	{
		return WeaponMesh->DoesSocketExist(AnimSet.MuzzleSocket) ? WeaponMesh->GetSocketLocation(AnimSet.MuzzleSocket)
			: WeaponMesh->GetComponentTransform().TransformPosition(AnimSet.MuzzleOffset);
	}
	return GetWeaponSpaceToWorld().TransformPosition(Stats.MuzzlePoint);
}

void AZSWeaponBase::PlayMuzzleFlash()
{
	MuzzleFlashTime = 0.05f;
	MuzzleLight->SetIntensity(MuzzleLightPeak * MuzzleFlashScale * ZSMapLightScale(GetWorld()));
	if (CVarZSMuzzleFX.GetValueOnGameThread() == 0)
	{
		if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			FVector Muzzle = GetMuzzleWorldLocation();
			float Size = (Stats.WeaponClass == EZSWeaponClass::Pistol ? 0.6f : 0.8f) * MuzzleFlashScale;
			FVector Fwd = GetActorForwardVector();
			if (const APawn* P = Cast<APawn>(GetOwner()))
			{
				if (P->GetController()) { Fwd = P->GetController()->GetControlRotation().Vector(); }
			}
			// First person: put the flash on the muzzle as drawn (view-model FOV and depth squash), sized to match.
			if (const AZSPlayerCharacter* PC = Cast<AZSPlayerCharacter>(GetOwner()))
			{
				float Depth = 1.f;
				Muzzle = PC->ViewModelVisualLocation(Muzzle, &Depth);
				Size *= FMath::Max(Depth, 0.4f);
			}
			FX->SpawnMuzzleFlash(Muzzle, Fwd, Size, FMath::Pow(ZSMapLightScale(GetWorld()), 0.8f));
		}
	}
}

void AZSWeaponBase::SetMagazineHidden(bool bHide)
{
	if (bHide == bMagazineHidden)
	{
		return;
	}
	bMagazineHidden = bHide;
	for (UStaticMeshComponent* C : MagazineComponents)
	{
		if (C) { C->SetVisibility(!bHide); }
	}
}

void AZSWeaponBase::DropMagazineCopy(const FVector& Velocity)
{
	const AZSPlayerCharacter* Viewer = Cast<AZSPlayerCharacter>(GetOwner());
	for (const UStaticMeshComponent* C : MagazineComponents)
	{
		UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
		if (!M || !C->IsVisible())
		{
			continue;
		}
		const FBox LB = M->GetBoundingBox();
		const FTransform T = C->GetComponentTransform();
		const FVector Centre = T.TransformPosition(LB.GetCenter());
		float Apparent = 1.f;
		// The gun is drawn with its own field of view and squashed toward the lens: drop it from where it was seen.
		const FVector Seen = Viewer ? Viewer->ViewModelVisualLocation(Centre, &Apparent) : Centre;
		TArray<UMaterialInterface*> Mats;
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) { Mats.Add(C->GetMaterial(m)); }
		AZSDroppedMag::Drop(GetWorld(), M, Mats, FTransform(T.GetRotation(), Seen, T.GetScale3D()), LB, Apparent, Velocity);
	}
}

void AZSWeaponBase::SetMagazineOffset(const FVector& Offset, const FRotator& Rotation)
{
	for (int32 i = 0; i < MagazineComponents.Num(); ++i)
	{
		if (MagazineComponents[i] && MagazineBaseTransforms.IsValidIndex(i))
		{
			const FTransform Delta(Rotation, Offset);
			MagazineComponents[i]->SetRelativeTransform(MagazineBaseTransforms[i] * Delta);
		}
	}
}

// ---- Animated rig ---------------------------------------------------------------------------

namespace
{
	template <typename T>
	T* LoadKept(const TSoftObjectPtr<T>& Ptr, TArray<TObjectPtr<UObject>>& Keep)
	{
		if (Ptr.IsNull())
		{
			return nullptr;
		}
		T* Obj = Ptr.LoadSynchronous();
		if (Obj)
		{
			Keep.Add(Obj);
		}
		return Obj;
	}
}

bool AZSWeaponBase::TryBuildAnimated()
{
	FZSWeaponAnimSet& A = AnimSet;
	USkeletalMesh* Driver = LoadKept(A.DriverMesh, KeepAlive);
	USkeletalMesh* Gun = LoadKept(A.WeaponMesh, KeepAlive);
	UAnimSequence* Idle = LoadKept(A.Idle, KeepAlive);
	if (!Driver || !Gun || !Idle)
	{
		if (!A.DriverMesh.IsNull())
		{
			UE_LOG(LogZS, Warning, TEXT("%s: animation pack assets missing (%s) - using code-posed arms and placeholder parts."),
				*GetName(), *A.DriverMesh.ToString());
		}
		return false;
	}

	Loaded.Fire = LoadKept(A.Fire, KeepAlive);
	Loaded.FireAimed = LoadKept(A.FireAimed, KeepAlive);
	Loaded.Reload = LoadKept(A.Reload, KeepAlive);
	Loaded.ReloadEmpty = LoadKept(A.ReloadEmpty, KeepAlive);
	Loaded.Equip = LoadKept(A.Equip, KeepAlive);
	Loaded.Holster = LoadKept(A.Holster, KeepAlive);
	Loaded.Melee = LoadKept(A.Melee, KeepAlive);
	Loaded.WeaponFire = LoadKept(A.WeaponFire, KeepAlive);
	Loaded.WeaponReload = LoadKept(A.WeaponReload, KeepAlive);
	Loaded.WeaponReloadEmpty = LoadKept(A.WeaponReloadEmpty, KeepAlive);
	Loaded.ReloadSoundMontage = LoadKept(A.ReloadSoundMontage, KeepAlive);
	Loaded.ReloadEmptySoundMontage = LoadKept(A.ReloadEmptySoundMontage, KeepAlive);
	for (const TSoftObjectPtr<USoundBase>& S : A.FireSounds)
	{
		if (USoundBase* Sound = LoadKept(S, KeepAlive))
		{
			Loaded.FireSounds.Add(Sound);
		}
	}
	Loaded.FireTail = LoadKept(A.FireTail, KeepAlive);
	Loaded.DryFire = LoadKept(A.DryFire, KeepAlive);
	Loaded.EquipSound = LoadKept(A.EquipSound, KeepAlive);
	Loaded.MuzzleFlash = LoadKept(A.MuzzleFlash, KeepAlive);
	auto LoadTimed = [this](const TArray<FZSTimedSound>& In, TArray<FZSActionSound>& Out)
	{
		for (const FZSTimedSound& T : In)
		{
			if (USoundBase* Sound = LoadKept(T.Sound, KeepAlive))
			{
				FZSActionSound& S = Out.AddDefaulted_GetRef();
				S.Fraction = T.Fraction;
				S.Sound = Sound;
			}
		}
	};
	LoadTimed(A.ReloadSounds, Loaded.ReloadSounds);
	LoadTimed(A.ReloadEmptySounds, Loaded.ReloadEmptySounds);

	DriverMesh->SetSkeletalMeshAsset(Driver);
	DriverMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	DriverMesh->SetAnimInstanceClass(UZSFPAnimInstance::StaticClass());
	if (UZSFPAnimInstance* Arms = GetArmsAnim())
	{
		Arms->SetLoops(Idle, LoadKept(A.Walk, KeepAlive), LoadKept(A.Sprint, KeepAlive), LoadKept(A.AimIdle, KeepAlive), LoadKept(A.AimWalk, KeepAlive));
	}

	WeaponMesh->SetSkeletalMeshAsset(Gun);
	WeaponMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	WeaponMesh->SetAnimInstanceClass(UZSFPAnimInstance::StaticClass());
	if (UZSFPAnimInstance* GunAnim = GetWeaponAnim())
	{
		GunAnim->SetLoops(LoadKept(A.WeaponIdle, KeepAlive), nullptr, nullptr, nullptr, nullptr);
	}
	WeaponMesh->AttachToComponent(DriverMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, A.WeaponAttachBone);
	WeaponMesh->SetRelativeTransform(A.WeaponAttachOffset);

	if (A.CameraSocket.IsNone())
	{
		DriverMesh->SetRelativeTransform(A.DriverRelativeToCamera);
	}
	else
	{
		DriverMesh->TickAnimation(0.f, false);
		DriverMesh->RefreshBoneTransforms();
		UpdateDriverPlacement();
	}

	bAnimated = true;
	return true;
}

UZSFPAnimInstance* AZSWeaponBase::GetArmsAnim() const
{
	return DriverMesh ? Cast<UZSFPAnimInstance>(DriverMesh->GetAnimInstance()) : nullptr;
}

UZSFPAnimInstance* AZSWeaponBase::GetWeaponAnim() const
{
	return WeaponMesh ? Cast<UZSFPAnimInstance>(WeaponMesh->GetAnimInstance()) : nullptr;
}

void AZSWeaponBase::PrepareThirdPerson()
{
	if (bThirdPersonReady)
	{
		return;
	}
	bThirdPersonReady = true;
	// Seen from outside now: everyone sees the gun and it casts a shadow.
	for (UStaticMeshComponent* Part : PartComponents)
	{
		if (Part) { Part->SetOnlyOwnerSee(false); Part->SetCastShadow(true); }
	}
	if (WeaponMesh) { WeaponMesh->SetOnlyOwnerSee(false); WeaponMesh->SetCastShadow(true); }
	if (!bAnimated)
	{
		// Code-built guns already live in weapon space; at full ADS the eye is ADSEyeRelief behind the sight point.
		TPEyeAnchor = Stats.SightPoint - FVector(Stats.ADSEyeRelief, 0.f, 0.f);
		TPRightGrip = Stats.RightHand.Location;
		TPLeftGrip = Stats.LeftHand.Location;
		TPRightFingers = Stats.RightHand.FingerDirection;
		TPRightPalm = Stats.RightHand.PalmNormal;
		TPLeftFingers = Stats.LeftHand.FingerDirection;
		TPLeftPalm = Stats.LeftHand.PalmNormal;
		TPRightCurl = FVector(Stats.RightHand.FingerCurl, Stats.RightHand.IndexCurl, Stats.RightHand.ThumbCurl);
		TPLeftCurl = FVector(Stats.LeftHand.FingerCurl, Stats.LeftHand.IndexCurl, Stats.LeftHand.ThumbCurl);
		if (Stats.WeaponClass != EZSWeaponClass::Pistol)
		{
			// Long guns: the grip angles the animated M4's rig holds its rifle with (checked on the survivor up close);
			// the first-person ones left the third-person fingers clawing at air.
			TPRightFingers = FVector(1.f, 0.07f, 0.08f);
			TPRightPalm = FVector(0.07f, -0.99f, -0.08f);
			TPLeftFingers = FVector(0.99f, 0.03f, -0.13f);
			TPLeftPalm = FVector(0.05f, 0.84f, 0.54f);
			TPRightCurl = FVector(62.f, 28.f, 22.f);
			TPLeftCurl = FVector(62.f, 58.f, 22.f);
		}
		return;
	}
	// Animated guns: pose the first-person rig fully aimed, where the sight line is the camera's axis, and keep the gun
	// mesh exactly there in weapon space (camera at the origin). The hands' wrists in that pose become the grips.
	UZSFPAnimInstance* Arms = GetArmsAnim();
	if (Arms)
	{
		Arms->SetLocomotionState(0.f, 0.f, 1.f);
	}
	const FTransform Saved = GetActorTransform();
	SetActorTransform(FTransform::Identity);
	DriverMesh->TickAnimation(0.f, false);
	DriverMesh->RefreshBoneTransforms();
	UpdateDriverPlacement();
	DriverMesh->UpdateComponentToWorld();
	WeaponMesh->UpdateComponentToWorld();
	const FVector Offset = AnimSet.ADSViewOffset;   // view root -> camera at full ADS
	FTransform GunRel = WeaponMesh->GetComponentTransform();
	GunRel.AddToTranslation(Offset);
	auto Wrist = [this, &Offset](const TCHAR* Bone, const FVector& Fallback)
	{
		return DriverMesh->DoesSocketExist(Bone) ? DriverMesh->GetSocketLocation(Bone) + Offset : Fallback;
	};
	TPRightGrip = Wrist(TEXT("hand_r"), Stats.RightHand.Location);
	TPLeftGrip = Wrist(TEXT("hand_l"), Stats.LeftHand.Location);
	// The animators' grip, read off the first-person hands in that pose: wrist -> middle knuckle, and the palm side
	// (from which side the thumb is on).
	auto Frame = [this](const TCHAR* Side, bool bRight, FVector& OutFingers, FVector& OutPalm)
	{
		auto At = [this, Side](const TCHAR* Base) { return DriverMesh->GetSocketLocation(FName(FString::Printf(TEXT("%s_%s"), Base, Side))); };
		auto Has = [this, Side](const TCHAR* Base) { return DriverMesh->DoesSocketExist(FName(FString::Printf(TEXT("%s_%s"), Base, Side))); };
		if (!Has(TEXT("hand")) || !Has(TEXT("middle_01")) || !Has(TEXT("index_01")) || !Has(TEXT("pinky_01")))
		{
			return;
		}
		const FVector F = (At(TEXT("middle_01")) - At(TEXT("hand"))).GetSafeNormal();
		const FVector Across = (At(TEXT("index_01")) - At(TEXT("pinky_01"))).GetSafeNormal();
		const FVector N = FVector::CrossProduct(Across, F).GetSafeNormal();   // the body's hand-frame rule (both hands)
		(void)bRight;
		if (!F.IsNearlyZero() && !N.IsNearlyZero())
		{
			OutFingers = F;
			OutPalm = N;
		}
	};
	Frame(TEXT("r"), true, TPRightFingers, TPRightPalm);
	Frame(TEXT("l"), false, TPLeftFingers, TPLeftPalm);
	TPRightCurl = FVector(62.f, 28.f, 22.f);
	TPLeftCurl = FVector(62.f, 58.f, 22.f);
	TPEyeAnchor = FVector::ZeroVector;
	WeaponMesh->AttachToComponent(WeaponRoot, FAttachmentTransformRules::KeepRelativeTransform);
	WeaponMesh->SetRelativeTransform(GunRel);
	DriverMesh->SetVisibility(false);
	SetActorTransform(Saved);
	if (Arms)
	{
		Arms->SetLocomotionState(0.f, 0.f, 0.f);
	}
	UE_LOG(LogZS, Log, TEXT("%s third person: grips R %s L %s, gun at %s, R fingers %s palm %s, L fingers %s palm %s"), *GetName(),
		*TPRightGrip.ToCompactString(), *TPLeftGrip.ToCompactString(), *GunRel.GetLocation().ToCompactString(),
		*TPRightFingers.ToCompactString(), *TPRightPalm.ToCompactString(), *TPLeftFingers.ToCompactString(), *TPLeftPalm.ToCompactString());
}

void AZSWeaponBase::UpdateDriverPlacement()
{
	if (!bAnimated && !DriverMesh->GetSkinnedAsset())
	{
		return;
	}
	if (AnimSet.CameraSocket.IsNone() || !DriverMesh->DoesSocketExist(AnimSet.CameraSocket))
	{
		return;
	}
	// Camera = CameraFromSocket * Socket(CS) * Driver(rel) must equal the view root, so Driver(rel) is the inverse.
	const FTransform SocketCS = DriverMesh->GetSocketTransform(AnimSet.CameraSocket, RTS_Component);
	FTransform Rel = (AnimSet.CameraFromSocket * SocketCS).Inverse();
	Rel.SetScale3D(FVector::OneVector);
	DriverMesh->SetRelativeTransform(Rel);
}

void AZSWeaponBase::PlayShotEffects(bool bAimed)
{
	if (!bAnimated)
	{
		return;
	}
	if (Loaded.FireSounds.Num() > 0)
	{
		USoundBase* Sound = Loaded.FireSounds[FMath::RandRange(0, Loaded.FireSounds.Num() - 1)];
		UGameplayStatics::SpawnSoundAttached(Sound, WeaponMesh, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			1.f, FMath::FRandRange(0.97f, 1.03f));
	}
	if (UZSFPAnimInstance* GunAnim = GetWeaponAnim())
	{
		GunAnim->PlayAction(Loaded.WeaponFire, 1.f, 0.02f, 0.08f);
	}
	if (Loaded.MuzzleFlash && CVarZSMuzzleFX.GetValueOnGameThread() != 0)
	{
		const bool bSocket = WeaponMesh->DoesSocketExist(AnimSet.MuzzleSocket);
		UNiagaraComponent* FX = UNiagaraFunctionLibrary::SpawnSystemAttached(Loaded.MuzzleFlash, WeaponMesh, bSocket ? AnimSet.MuzzleSocket : NAME_None,
			bSocket ? FVector::ZeroVector : AnimSet.MuzzleOffset, FRotator::ZeroRotator,
			bSocket ? EAttachLocation::SnapToTarget : EAttachLocation::KeepRelativeOffset, true);
		// The pack's smoke emitter drifts metres downrange from the first-person muzzle and lights up as a big pink cloud
		// in daylight (worst with automatic fire). Keep the flame, drop the smoke.
		if (FX && CVarZSMuzzleFX.GetValueOnGameThread() < 2)
		{
			for (const FNiagaraEmitterHandle& H : Loaded.MuzzleFlash->GetEmitterHandles())
			{
				if (H.GetName().ToString().Contains(TEXT("Smoke")))
				{
					FX->SetEmitterEnable(H.GetName(), false);
				}
			}
		}
	}
}

void AZSWeaponBase::PlayFireTail()
{
	if (bAnimated && Loaded.FireTail)
	{
		UGameplayStatics::SpawnSoundAttached(Loaded.FireTail, WeaponMesh);
	}
}

void AZSWeaponBase::PlayDryFire()
{
	USoundBase* Sound = bAnimated ? Loaded.DryFire : DryFireSound.Get();
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}
