#include "Weapons/ZSWeaponBase.h"
#include "Core/ZSCost.h"
#include "Seal/ZSSealHold.h"
#include "Raid/ZSRaidTerrain.h"
#include "Core/ZSGameUserSettings.h"
#include "AnimationRuntime.h"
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
#include "Camera/PlayerCameraManager.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Weapons/ZSDroppedMag.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "DrawDebugHelpers.h"
#include "Animation/Skeleton.h"
#include "Misc/PackageName.h"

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

static TAutoConsoleVariable<FString> CVarFPFlashLight(TEXT("zs.FP.FlashLight"), TEXT("0.6 900"),
	TEXT("First person in the missions: how brightly each of your rounds lights the street and the gun, and how far (cm). (0.22 and 250 before 28 December: nothing round him changed as he fired.)"));
static TAutoConsoleVariable<float> CVarRaidOwnFlash(TEXT("zs.Raid.OwnFlash"), 0.45f,
	TEXT("Your own gun's muzzle flash in the mission, against everyone else's (1 = the same). A flash a metre from the camera, through the anamorphic bloom, washed out a quarter of the screen on every burst."));
static TAutoConsoleVariable<int32> CVarZSMuzzleFX(TEXT("zs.MuzzleFX"), 0, TEXT("Pack muzzle flash Niagara: 0 off (our own spark flash), 1 pack flame, 2 pack flame + smoke. The pack's flame reads as a pink smudge 70 cm in front of the camera in daylight."));
// Round 6 (main): the iron sights' own parts (SM_<Gun>_IronRear / IronFront) can be painted with the game's own paint
// instead of their imported steel. (They drew pale grey; the cause was the hero's fill light, which rides on the shoulder
// camera behind the eye - see AZSPlayerCharacter::UpdateHeroFill - not the material. Kept as a switch.)
static TAutoConsoleVariable<FString> CVarZSAimIronPaint(TEXT("zs.Aim.IronPaint"), TEXT(""),
	TEXT("Round 6: empty = the iron sights' own rear and front parts wear their imported steel (M_ZS_IronSight); three numbers (linear R G B, e.g. 0.028 0.028 0.031) = painted that colour with the game's paint material instead. Read when a gun is built."));
#include "Sound/SoundBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "UI/ZSHUD.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Raid/ZSRaidGunFX.h"
#include "Raid/ZSGameMode_Raid.h"
#include "War/ZSWar.h"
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
	// (Round 5: the finger poses made in Blender for this gun, if the clips are imported.)
	if (GunHold)
	{
		HandPose = LoadHandPose(GunHold->Gun);
	}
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
	AnimSet.ReserveMagMesh.Reset();      // this gun's own magazine parts ride the rig's magazine bones instead
	AnimSet.DropMagMesh.Reset();
	AnimSet.ADSViewOffset = FVector::ZeroVector;   // solved per gun
}

static TAutoConsoleVariable<int32> CVarZSFPMags(TEXT("zs.FP.Mags"), 1,
	TEXT("First person: the 1947 guns' magazines come out and go in on a reload (0 = they stay in the gun and the hand is empty). Read when a gun is taken up."));

void AZSWeaponBase::BuildVisuals()
{
	USceneComponent* PartsParent = WeaponRoot;
	// A borrowed rig is a first-person thing: in a third-person view, and in any other man's hands (the SEAL team, the
	// garrison: the rig's hip idle carried their gun's parts off their hands), the gun is built the old way.
	const AZSPlayerCharacter* OwnerChar = Cast<AZSPlayerCharacter>(GetOwner());
	const bool bOtherMan = !OwnerChar && Cast<APawn>(GetOwner()) != nullptr;
	const bool bSkipBorrowed = AnimSet.bBorrowedRig && ((OwnerChar && !OwnerChar->IsFirstPerson()) || bOtherMan);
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
		DressRig();
		return;
	}
	WeaponMesh->SetVisibility(false);

	UMaterialInterface* ShapeMaterial = LoadObject<UMaterialInterface>(nullptr, ZSWeaponPaths::ShapeMaterial);
	int32 Missing = 0;

	const bool bAltOptic = Attachments.ContainsByPredicate([this](FName A) { return Stats.OpticSightPoints.Contains(A); });
	// (Round 7, first person: the 1947 guns are one mesh each, so the hand went through a reload with nothing in it. In the
	// hero's own hands the body without its magazine is drawn - SM_<Gun>_NM, Tools/Blender/gun_mag_prep.py - and the
	// magazine, SM_<Gun>_Mag, is a part of its own: it rides the rig's magazine bone, and the spare in the hand is its copy.)
	TArray<FZSWeaponPart> Parts = Stats.Parts;
	if (BorrowRoot && CVarZSFPMags.GetValueOnGameThread() != 0)
	{
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			const FString Path = Parts[i].Mesh.ToSoftObjectPath().GetLongPackageName();
			int32 At = INDEX_NONE;
			if (!Path.Contains(TEXT("/Weapons/Collection/")) || (At = Path.Find(TEXT("_Body"), ESearchCase::CaseSensitive, ESearchDir::FromEnd)) == INDEX_NONE)
			{
				continue;
			}
			const FString Stem = Path.Left(At);
			const FString Mag = Stem + TEXT("_Mag"), Bare = Stem + TEXT("_NM");
			if (!FPackageName::DoesPackageExist(Mag))
			{
				break;
			}
			FZSWeaponPart MagPart = Parts[i];
			MagPart.Name = TEXT("Magazine");
			MagPart.Mesh = FSoftObjectPath(Mag + TEXT(".") + FPackageName::GetShortName(Mag));
			MagPart.PlaceholderShape.Reset();
			MagPart.bIsMagazine = true;
			if (FPackageName::DoesPackageExist(Bare))   // (the Garand's clip goes in whole: its body stays)
			{
				Parts[i].Mesh = FSoftObjectPath(Bare + TEXT(".") + FPackageName::GetShortName(Bare));
				// (That body has no front sight: the scoped G41s, which carry no iron sights of ours, get their post back.)
				const FString Post = Stem + TEXT("_IronFront");
				if (!Parts.ContainsByPredicate([](const FZSWeaponPart& P) { return P.Name == FName(TEXT("IronFront")); }) && FPackageName::DoesPackageExist(Post))
				{
					FZSWeaponPart PostPart = Parts[i];
					PostPart.Name = TEXT("IronFront");
					PostPart.Mesh = FSoftObjectPath(Post + TEXT(".") + FPackageName::GetShortName(Post));
					PostPart.PlaceholderShape.Reset();
					PostPart.bNoCamo = true;
					Parts.Add(PostPart);
				}
			}
			Parts.Add(MagPart);
			break;
		}
	}
	for (const FZSWeaponPart& Part : Parts)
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
		else if (ShapeMaterial && (Part.Name == FName(TEXT("IronRear")) || Part.Name == FName(TEXT("IronFront"))))
		{
			// (Round 6, main: the iron sights' own parts painted, when zs.Aim.IronPaint gives a colour.)
			TArray<FString> RGB;
			CVarZSAimIronPaint.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(RGB);
			if (RGB.Num() >= 3)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ShapeMaterial, Comp);
				MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(FCString::Atof(*RGB[0]), FCString::Atof(*RGB[1]), FCString::Atof(*RGB[2])));
				MID->SetScalarParameterValue(TEXT("Emissive"), 0.f);
				for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot) { Comp->SetMaterial(Slot, MID); }
			}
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
		if (Cyl && LaserMat && !LaserOrigin.IsZero() && !bNoLaserBeam)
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
			TArray<UStaticMeshComponent*> Mains;
			for (UStaticMeshComponent* Mag : MagazineComponents)
			{
				if (Mag)
				{
					Mag->UpdateComponentToWorld();
					RigMagHomes.Add({ Mag, Mag->GetAttachParent(), Mag->GetAttachSocketName(), Mag->GetRelativeTransform() });
					Mag->AttachToComponent(WeaponMesh, FAttachmentTransformRules::KeepWorldTransform, MagBone);
					Mains.Add(Mag);
				}
			}
			MagazineComponents.Reset();   // (the procedural magazine drop is for code-posed guns)
			SetupRigMags(Mains);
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
	TracerTint = C ? C->Tracer : FLinearColor::Transparent;
	UMaterialInstanceDynamic* MID = nullptr;
	UTexture* Pattern = (C && C->Texture) ? LoadObject<UTexture>(nullptr, *ZSWeaponCatalog::CamoTexturePath(*C), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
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
	for (UStaticMeshComponent* P : RigFittedMags)
	{
		if (P) { P->SetOverlayMaterial(MID); }
	}
	PaintNaniteParts(C ? C->Id : FName(TEXT("NONE")));
}

void AZSWeaponBase::PaintNaniteParts(FName CamoId)
{
	// The 1947 guns are Nanite meshes, and Nanite draws no overlay material (the patterns above never showed on them).
	// Their material (M_ZS_MeshyPBR) takes Tint, Saturation, Contrast, RoughnessScale and MetalScale: the finish is
	// painted on with those - whitewash, olive paint, rust, gilt - on the full-detail mesh.
	struct FPaint { float Sat, Con, Rough, Metal; FLinearColor Tint; };
	const ZSWeaponCatalog::FCamo* C = ZSWeaponCatalog::FindCamo(CamoId);
	const bool bFactory = !C || C->Id == FName(TEXT("NONE"));
	FPaint Paint{ 1.f, 1.f, 1.f, 1.f, FLinearColor::White };
	if (!bFactory)
	{
		if (C->Id == FName(TEXT("WOODLAND"))) { Paint = { 0.45f, 1.05f, 1.25f, 0.45f, FLinearColor(0.62f, 0.78f, 0.42f) }; }      // olive drab on the steel, the wood browner
		else if (C->Id == FName(TEXT("ARCTIC"))) { Paint = { 0.f, 0.5f, 1.45f, 0.25f, FLinearColor(1.9f, 1.95f, 2.0f) }; }   // whitewash: lifted, grey-white, matt
		else if (C->Id == FName(TEXT("RUST"))) { Paint = { 0.45f, 1.2f, 1.5f, 0.35f, FLinearColor(1.0f, 0.44f, 0.2f) }; }      // burnt orange and old iron, dull (brighter read salmon under the bench lamp)
		else if (C->Id == FName(TEXT("GOLD"))) { Paint = { 0.f, 0.75f, 0.45f, 4.f, FLinearColor(2.1f, 1.5f, 0.55f) }; }       // gilt: bright, metal, polished
		else
		{
			// The older patterns: their middle colour, as paint.
			const FLinearColor M = (C->A + C->B + C->C) / 3.f;
			const float Top = FMath::Max3(M.R, M.G, M.B);
			Paint = { 0.3f, 1.f, 1.25f, C->Metal > 0.f ? 2.f : 0.5f, Top > 0.f ? M * (1.35f / Top) : FLinearColor::White };
		}
	}
	for (UStaticMeshComponent* P : PartComponents)
	{
		if (!P || NoCamoParts.Contains(P) || !P->GetStaticMesh() || !P->GetStaticMesh()->HasValidNaniteData()) { continue; }
		FPaintedPart* Was = PaintedParts.FindByPredicate([P](const FPaintedPart& X) { return X.Comp.Get() == P; });
		if (!Was)
		{
			if (bFactory) { continue; }   // never painted: nothing to put back
			UMaterialInterface* Own = P->GetMaterial(0);
			float Probe = 0.f;
			if (!Own || !Own->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Saturation")), Probe)) { continue; }   // not the Meshy material
			UMaterialInstanceDynamic* MID = P->CreateDynamicMaterialInstance(0);
			if (!MID) { continue; }
			FPaintedPart N;
			N.Comp = P;
			const UMaterialInterface* Mi = MID;   // (the interface's getters: the instance's own overloads hide them)
			Mi->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Saturation")), N.Sat);
			Mi->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Contrast")), N.Con);
			Mi->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("RoughnessScale")), N.Rough);
			Mi->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("MetalScale")), N.Metal);
			Mi->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Tint")), N.Tint);
			Was = &PaintedParts.Add_GetRef(N);
		}
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(P->GetMaterial(0));
		if (!MID) { continue; }
		MID->SetScalarParameterValue(TEXT("Saturation"), bFactory ? Was->Sat : Was->Sat * Paint.Sat);
		MID->SetScalarParameterValue(TEXT("Contrast"), bFactory ? Was->Con : Was->Con * Paint.Con);
		MID->SetScalarParameterValue(TEXT("RoughnessScale"), bFactory ? Was->Rough : Was->Rough * Paint.Rough);
		MID->SetScalarParameterValue(TEXT("MetalScale"), bFactory ? Was->Metal : Was->Metal * Paint.Metal);
		MID->SetVectorParameterValue(TEXT("Tint"), bFactory ? Was->Tint : Was->Tint * Paint.Tint);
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
		for (UStaticMeshComponent* P : RigFittedMags)
		{
			if (P) { P->SetOverlayMaterial(ForgeMID); }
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
		&& !WC->IsWeaponLowered() && WC->GetWeaponState() == EZSWeaponState::Idle && !WC->IsInspecting();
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
	FVector Eye = Holder->GetActorLocation();
	FRotator ViewRot = Holder->GetActorRotation();
	if (AController* HolderController = Holder->GetController())
	{
		HolderController->GetPlayerViewPoint(Eye, ViewRot);
	}
	if (const AZSPlayerCharacter* RaidHolder = Cast<AZSPlayerCharacter>(Holder); RaidHolder && RaidHolder->IsRaid())
	{
		// The SEAL mission's body cam moves the view, not the aim: the dot goes where the shots go.
		ViewRot = Holder->GetControlRotation();
		Eye = RaidHolder->GetAimRayStart(ViewRot.Vector());
	}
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

static TAutoConsoleVariable<float> CVarZSCharmFwd(TEXT("zs.CharmFwd"), 0.1f, TEXT("Charm mount along the gun (fraction of its half-length, + forward)."));
static TAutoConsoleVariable<float> CVarZSCharmUp(TEXT("zs.CharmUp"), 0.2f, TEXT("Charm mount height (fraction of the gun's half-height, + up)."));

void AZSWeaponBase::ApplyCharm(FName InCharmId)
{
	const ZSWeaponCatalog::FCharm* C = ZSWeaponCatalog::FindCharm(InCharmId);
	if (InCharmId == CharmId && CharmPivot)
	{
		return;
	}
	CharmId = InCharmId;
	for (USceneComponent* Old : { static_cast<USceneComponent*>(CharmMesh.Get()), static_cast<USceneComponent*>(CharmChain.Get()), CharmPivot.Get() })
	{
		if (Old) { Old->DestroyComponent(); }
	}
	CharmMesh = nullptr;
	CharmChain = nullptr;
	CharmPivot = nullptr;
	UStaticMesh* Trinket = (C && C->Mesh) ? LoadObject<UStaticMesh>(nullptr, C->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (!Trinket)
	{
		return;
	}

	// Where it hangs: the gun's left side (the side the player sees), just behind the middle, a little low.
	// Parts-built guns are in gun space (X forward, Y right, Z up); the pack's own skinned guns go by the actor's frame.
	USceneComponent* Parent = BorrowRoot ? BorrowRoot.Get() : nullptr;
	FBox Box(ForceInit);
	FVector Fwd = FVector::ForwardVector, Left = -FVector::RightVector, Up = FVector::UpVector;
	if (!Parent && bAnimated && WeaponMesh && WeaponMesh->GetSkinnedAsset())
	{
		Parent = WeaponMesh;
		Box = WeaponMesh->GetSkinnedAsset()->GetBounds().GetBox();
		// The actor's forward / left / up in the gun mesh's space, snapped to its nearest axes.
		const FTransform ToActor = WeaponMesh->GetComponentTransform().GetRelativeTransform(GetActorTransform());
		auto Snap = [](const FVector& V)
		{
			const FVector A = V.GetAbs();
			if (A.X >= A.Y && A.X >= A.Z) { return FVector(FMath::Sign(V.X), 0.f, 0.f); }
			if (A.Y >= A.Z) { return FVector(0.f, FMath::Sign(V.Y), 0.f); }
			return FVector(0.f, 0.f, FMath::Sign(V.Z));
		};
		Fwd = Snap(ToActor.InverseTransformVectorNoScale(FVector::ForwardVector));
		Left = Snap(ToActor.InverseTransformVectorNoScale(-FVector::RightVector));
		Up = Snap(ToActor.InverseTransformVectorNoScale(FVector::UpVector));
	}
	else
	{
		Parent = Parent ? Parent : WeaponRoot.Get();
		for (const UStaticMeshComponent* P : PartComponents)
		{
			if (P && P->GetStaticMesh() && P->GetAttachParent() == Parent && !MagazineComponents.Contains(P))
			{
				Box += P->GetStaticMesh()->GetBoundingBox().TransformBy(P->GetRelativeTransform());
			}
		}
	}
	if (!Parent || !Box.IsValid)
	{
		return;
	}
	const FVector Ext = Box.GetExtent();
	auto Along = [&Ext](const FVector& Axis) { return FMath::Abs(FVector::DotProduct(Ext, Axis.GetAbs())); };
	// Behind the middle, by the receiver (the support hand holds the middle and would hide it there).
	// High on the left edge, so it hangs down the side the player sees (below the gun it's out of view).
	const float FwdK = CVarZSCharmFwd.GetValueOnGameThread(), UpK = CVarZSCharmUp.GetValueOnGameThread();
	const FVector Anchor = Box.GetCenter() + Fwd * Along(Fwd) * FwdK + Left * (Along(Left) + 0.4f) + Up * Along(Up) * UpK;

	// On the pack's skinned guns, ride the gun body's bone (if its rig moves the whole gun, the charm goes with it).
	FName AttachBone = NAME_None;
	FVector AttachAt = Anchor;
	if (Parent == WeaponMesh && WeaponMesh)
	{
		for (int32 B = 0; B < WeaponMesh->GetNumBones(); ++B)
		{
			const FString Name = WeaponMesh->GetBoneName(B).ToString();
			if (Name.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase) || Name.Equals(TEXT("Body"), ESearchCase::IgnoreCase)
				|| Name.Equals(TEXT("Receiver"), ESearchCase::IgnoreCase) || Name.Equals(TEXT("Gun"), ESearchCase::IgnoreCase))
			{
				AttachBone = WeaponMesh->GetBoneName(B);
				break;
			}
		}
		if (AttachBone.IsNone() && WeaponMesh->GetNumBones() > 0)
		{
			AttachBone = WeaponMesh->GetBoneName(0);
		}
		if (!AttachBone.IsNone())
		{
			const FTransform BoneCS = WeaponMesh->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose().IsValidIndex(WeaponMesh->GetBoneIndex(AttachBone))
				? FAnimationRuntime::GetComponentSpaceTransformRefPose(WeaponMesh->GetSkinnedAsset()->GetRefSkeleton(), WeaponMesh->GetBoneIndex(AttachBone))
				: FTransform::Identity;
			AttachAt = BoneCS.InverseTransformPosition(Anchor);
		}
	}
	CharmPivot = NewObject<USceneComponent>(this, NAME_None, RF_Transient);
	CharmPivot->SetupAttachment(Parent, AttachBone);
	CharmPivot->SetRelativeLocation(AttachAt);
	CharmPivot->SetAbsolute(false, true, true);   // aimed in world space by the swing; scale 1
	CharmPivot->RegisterComponent();

	// Seen and drawn like the gun's own parts (first-person view model when held; plain on the bench).
	const UPrimitiveComponent* Like = PartComponents.Num() > 0 && PartComponents[0] ? static_cast<const UPrimitiveComponent*>(PartComponents[0].Get())
		: static_cast<const UPrimitiveComponent*>(WeaponMesh.Get());
	auto MakePart = [this, Like](UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Comp->SetupAttachment(CharmPivot);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		if (Like)
		{
			Comp->SetFirstPersonPrimitiveType(Like->FirstPersonPrimitiveType);
			Comp->SetOnlyOwnerSee(Like->bOnlyOwnerSee);
		}
		return Comp;
	};
	// The chain: a thin dark rod 3 cm long along the pivot's -Z.
	if (UStaticMesh* Rod = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		CharmChain = MakePart(Rod);
		CharmChain->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -1.5f), FVector(0.0025f, 0.0025f, 0.03f)));
		if (UMaterialInterface* Shape = LoadObject<UMaterialInterface>(nullptr, ZSWeaponPaths::ShapeMaterial))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Shape, CharmChain);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.05f, 0.055f));
			CharmChain->SetMaterial(0, MID);
		}
		CharmChain->RegisterComponent();
	}
	// The trinket at the chain's end, its top at the end of the chain.
	CharmMesh = MakePart(Trinket);
	// Hang it by its long axis (whichever way the mesh was modelled), then the catalog's own turn on top.
	const FBox TB = Trinket->GetBoundingBox();
	const FVector TE = TB.GetExtent() * C->Scale;
	const FRotator LongUp = (TE.X >= TE.Y && TE.X >= TE.Z) ? FRotator(90.f, 0.f, 0.f) : (TE.Y >= TE.Z ? FRotator(0.f, 0.f, 90.f) : FRotator::ZeroRotator);
	const FQuat Rot = C->Rotation.Quaternion() * LongUp.Quaternion();
	const FTransform Local(Rot, FVector::ZeroVector, C->Scale);
	const FBox Placed = TB.TransformBy(Local);
	CharmMesh->SetRelativeTransform(FTransform(Rot, FVector(-Placed.GetCenter().X, -Placed.GetCenter().Y, -3.f - Placed.Max.Z), C->Scale));
	if (C->MaterialFrom)
	{
		if (const UStaticMesh* From = LoadObject<UStaticMesh>(nullptr, C->MaterialFrom, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			CharmMesh->SetMaterial(0, From->GetMaterial(0));
		}
	}
	CharmMesh->RegisterComponent();
	bCharmFresh = true;
	TickCharm(0.f);
	UE_LOG(LogZS, Log, TEXT("%s: charm %s on %s at %s (gun box %s, fwd %s left %s)"), *GetName(), *CharmId.ToString(), *Parent->GetName(),
		*Anchor.ToCompactString(), *Box.GetExtent().ToCompactString(), *Fwd.ToCompactString(), *Left.ToCompactString());
}

void AZSWeaponBase::TickCharm(float DeltaSeconds)
{
	if (!CharmPivot)
	{
		return;
	}
	// A pendulum: the chain leans against the gun's acceleration and settles back under gravity.
	const FVector Pos = CharmPivot->GetComponentLocation();
	const FVector GunFwd = CharmPivot->GetAttachParent() ? GetActorForwardVector() : FVector::ForwardVector;
	if (bCharmFresh || DeltaSeconds <= KINDA_SMALL_NUMBER)
	{
		CharmLastPos = Pos;
		CharmLastVel = FVector::ZeroVector;
		CharmHang = FVector(0.f, 0.f, -1.f);
		CharmHangVel = FVector::ZeroVector;
		bCharmFresh = false;
	}
	else
	{
		const float Dt = FMath::Min(DeltaSeconds, 0.05f);
		const FVector Vel = (Pos - CharmLastPos) / Dt;
		const FVector Acc = ((Vel - CharmLastVel) / Dt).GetClampedToMaxSize(6000.f);
		CharmLastPos = Pos;
		CharmLastVel = Vel;
		const FVector Want = (FVector(0.f, 0.f, -980.f) - Acc * 0.6f).GetSafeNormal();
		CharmHangVel += (Want - CharmHang) * 220.f * Dt;
		CharmHangVel *= FMath::Exp(-6.f * Dt);
		CharmHang = (CharmHang + CharmHangVel * Dt).GetSafeNormal();
		if (CharmHang.IsNearlyZero()) { CharmHang = FVector(0.f, 0.f, -1.f); }
	}
	CharmPivot->SetWorldRotation(FRotationMatrix::MakeFromZX(-CharmHang, GunFwd).Rotator());
}

void AZSWeaponBase::Tick(float DeltaSeconds)
{
	const FZSCost CostHere(TEXT("guns"));
	Super::Tick(DeltaSeconds);
	TickCharm(DeltaSeconds);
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
		// (Over the shoulder in the mission, only the sight view puts the eye to the scope: holding aim stays behind him.)
		const bool bScoped = WC && WC->GetCurrentWeapon() == this && WC->GetScopeAlpha() > 0.93f;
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
		MuzzleLight->SetIntensity(Alpha * MuzzleLightPeak * MuzzleFlashScale * OwnLightScale * ZSMapLightScale(GetWorld()));
	}
	// A hot barrel smokes when the firing stops: a thin wisp curling up off the muzzle, longer the more it was worked.
	if (BarrelHeat > 0.f)
	{
		TimeSinceFlash += DeltaSeconds;
		BarrelHeat = FMath::Max(0.f, BarrelHeat - DeltaSeconds * (TimeSinceFlash > 0.25f ? 2.2f : 0.f));
		if (TimeSinceFlash > 0.22f && BarrelHeat > 2.5f && !IsHidden() && (!GetOwner() || GetOwner()->GetVelocity().SizeSquared2D() < FMath::Square(250.f)))
		{
			SmokeTimer -= DeltaSeconds;
			if (SmokeTimer <= 0.f)
			{
				SmokeTimer = 0.07f;
				if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
				{
					FVector Muzzle = GetMuzzleWorldLocation();
					float Depth = 1.f;
					if (const AZSPlayerCharacter* PC = Cast<AZSPlayerCharacter>(GetOwner()))
					{
						Muzzle = PC->ViewModelVisualLocation(Muzzle, &Depth);
					}
					const float Heat = FMath::Clamp(BarrelHeat / 12.f, 0.f, 1.f);
					const float S = FMath::Max(Depth, 0.4f);
					FX->SpawnSmoke(Muzzle, FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(26.f, 40.f)) * S,
						2.2f * S, FMath::FRandRange(9.f, 14.f) * S, FMath::FRandRange(0.7f, 1.1f), FLinearColor(0.62f, 0.62f, 0.64f), 0.1f + 0.16f * Heat);
				}
			}
		}
	}
}

// ---- Ammo -----------------------------------------------------------------------------------

static TAutoConsoleVariable<int32> CVarZSAmmoUnlimited(TEXT("zs.Ammo.Unlimited"), 1,
	TEXT("Round 6 (the owner: \"we should have unlimited ammo\"): 1 = every gun's spare ammunition is unlimited (shown as an infinity sign; magazines and reloads stay, for the feel); 0 = only sidearms, as before (ammunition points and the bot's dry spells come back)."));

bool AZSWeaponBase::HasInfiniteReserve() const
{
	if (AZSRaidTerrain::IsSealTheatre() && UZSGameUserSettings::bCombatLoadNow) { return false; }
	return Stats.WeaponClass == EZSWeaponClass::Pistol || CVarZSAmmoUnlimited.GetValueOnAnyThread() != 0;
}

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
	// Heat: one per shot (a shotgun blast or a heavy round counts for more), capped; it bleeds off once you stop.
	BarrelHeat = FMath::Min(BarrelHeat + (Stats.PelletCount > 1 ? 2.5f : FMath::Clamp(Stats.Damage / 40.f, 0.8f, 2.5f)), 14.f);
	TimeSinceFlash = 0.f;
	// The mission: your own light a little less (zs.Raid.OwnFlash), and a mate's muzzle light half a metre from the
	// camera lit One's hood and the wall beside him white (it falls off with the square of the distance): dimmer the
	// nearer it fires to the lens, a tenth at 60 cm. Elsewhere, as it was.
	const bool bMine = Cast<APawn>(GetOwner()) && Cast<APawn>(GetOwner())->IsPlayerControlled();
	const bool bInRaid = ZSRaidGunFX::InRaid(this);
	const float Own = (bMine && bInRaid) ? FMath::Clamp(CVarRaidOwnFlash.GetValueOnGameThread(), 0.f, 2.f) : 1.f;
	float NearLens = 1.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0); Cam && bInRaid && !bMine)
	{
		NearLens = FMath::Square(FMath::GetMappedRangeValueClamped(FVector2D(60.f, 400.f), FVector2D(0.32f, 1.f),
			FVector::Dist(Cam->GetCameraLocation(), GetMuzzleWorldLocation())));
	}
	// (Your own light at half again: from a hand's breadth it lit the rifle's own parts white-hot in every shot.)
	// (0.3 still glowed the receiver gold-white, 7-9% of the rifle clipped, in a review: 0.22.)
	float EyeLight[2] = { 0.22f, 250.f };
	const AZSPlayerCharacter* EyeOwner = Cast<AZSPlayerCharacter>(GetOwner());
	const bool bOwnEyes = bMine && EyeOwner && EyeOwner->IsFirstPerson();
	if (bOwnEyes)
	{
		TArray<FString> Parts;
		CVarFPFlashLight.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < 2 && i < Parts.Num(); ++i) { EyeLight[i] = FMath::Max(0.f, FCString::Atof(*Parts[i])); }
	}
	// (His eye at a scope's glass: the flash is behind the tube and the can, and drawn in the glass it filled it yellow at every shot.)
	const AZSHUD* Hud = bOwnEyes && EyeOwner->GetController<APlayerController>() ? Cast<AZSHUD>(EyeOwner->GetController<APlayerController>()->GetHUD()) : nullptr;
	const bool bSoft = bInRaid && UZSGameUserSettings::Get()->bReduceFlashes;      // (REDUCE FLASHES: it did nothing out here)
	const float InGlass = (Hud && Hud->IsGlassUp() ? 0.16f : 1.f) * (bSoft ? 0.3f : 1.f);
	OwnLightScale = Own * NearLens * InGlass * ((bMine && bInRaid) ? EyeLight[0] * (bOwnEyes ? FMath::FRandRange(0.75f, 1.25f) : 1.f) : 1.f);
	if (bInRaid)
	{
		// (No glint and a shorter reach: from half a metre the flash burnt the edge of the wall beside One into a white
		// bar a third of the screen long.)
		MuzzleLight->SetSpecularScale(0.f);
		MuzzleLight->SetAttenuationRadius(FMath::Clamp(EyeLight[1], 100.f, 3000.f));
		// (One's own: out past the hand on the handguard - at 70 cm past the muzzle it burnt a white blot into the glove
		// with every shot - but never into the wall he is firing at: right on the plaster, it lit the wall white-hot.)
		if (bMine)
		{
			float Ahead = 130.f;
			FHitResult Wall;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSMuzzleLight), false, this);
			Q.AddIgnoredActor(GetOwner());
			const FVector From = GetMuzzleWorldLocation();
			if (GetWorld()->LineTraceSingleByChannel(Wall, From, From + GetActorForwardVector() * 200.f, ECC_Visibility, Q))
			{
				Ahead = FMath::Clamp(Wall.Distance - 70.f, 0.f, 130.f);
			}
			// (Pulled back to the muzzle by a wall in front, it lit the rifle itself: dimmer the closer it has to sit.)
			OwnLightScale *= FMath::GetMappedRangeValueClamped(FVector2D(0.f, 130.f), FVector2D(0.3f, 1.f), Ahead);
			// (In world space along the barrel: on a gun whose light hangs off its mesh or a socket, the relative offset
			// was in the mesh's own axes - out to the side of a pistol, through the wall beside One.)
			MuzzleLight->SetWorldLocation(From + GetActorForwardVector() * Ahead);
		}
	}
	// 1947: the flash a powder flash, with a touch of the gun's own colour. (Was the bolt's colour lightened: the US blue
	// thrown on the reddish street at every shot came out as a lilac patch round whoever fired - a review's "purple patch".)
	const FLinearColor Tint = bInRaid ? GetWarTint(FLinearColor::Transparent) : FLinearColor::Transparent;
	MuzzleLight->SetLightColor(Tint.A > 0.f ? FMath::Lerp(FLinearColor(Tint.R, Tint.G, Tint.B, 1.f), FLinearColor(1.f, 0.62f, 0.25f), 0.7f)
		: FLinearColor(1.f, 0.62f, 0.25f));
	MuzzleLight->SetIntensity(MuzzleLightPeak * MuzzleFlashScale * ZSMapLightScale(GetWorld()) * OwnLightScale);
	// The mission: the Realistic Gun VFX flash for this class of gun, riding on the barrel.
	if (ZSRaidGunFX::FXOn(this))
	{
		FVector Aim = GetActorForwardVector();
		if (const APawn* P = Cast<APawn>(GetOwner()); P && P->GetController())
		{
			Aim = P->GetController()->GetControlRotation().Vector();
		}
		// (First person: at the muzzle as it is drawn - the view model's own lens and squash - and sized to match.)
		FVector FlashAt = GetMuzzleWorldLocation();
		float FlashDepth = 1.f;
		if (const AZSPlayerCharacter* Shooter = Cast<AZSPlayerCharacter>(GetOwner()); Shooter && Shooter->IsFirstPerson())
		{
			FlashAt = Shooter->ViewModelVisualLocation(FlashAt, &FlashDepth);
			FlashDepth = FMath::Clamp(FlashDepth, 0.4f, 1.f);
		}
		// (A sixth of its size still filled the glass at four times: there it is left out, and the light on what is near tells of the shot.)
		if (Hud && Hud->IsGlassUp()) { return; }
		if (ZSRaidGunFX::Muzzle(this, Stats.WeaponClass, FlashAt, Aim, WeaponMesh, (Stats.PelletCount > 1 ? 1.1f : 1.f) * Own * FlashDepth * InGlass * (bOwnEyes ? FMath::Lerp(0.6f, 1.f, FMath::Clamp(MuzzleFlashScale * 2.f - 1.f, 0.f, 1.f)) : 1.f), Tint))
		{
			return;
		}
	}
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

FLinearColor AZSWeaponBase::GetWarTint(const FLinearColor& Fallback) const
{
	const UWorld* World = GetWorld();
	const AZSGameMode_Raid* Raid = World ? World->GetAuthGameMode<AZSGameMode_Raid>() : nullptr;
	if (!Raid || !Raid->IsWar())
	{
		return FLinearColor::Transparent;
	}
	const EZSWarSide Make = ZSWar::GunSide(ItemId);
	if (Make != EZSWarSide::None)
	{
		return ZSWar::BoltColor(Make);
	}
	// (A gun of neither make: the colour its holder's side fires - the player's side for the player.)
	if (Fallback.A > 0.f)
	{
		return Fallback;
	}
	const APawn* P = Cast<APawn>(GetOwner());
	return (P && P->IsPlayerControlled()) ? ZSWar::BoltColor(ZSWar::PlayerSide(this)) : FLinearColor::Transparent;
}

static TAutoConsoleVariable<float> CVarZSGunGlow(TEXT("zs.Gun.Glow"), 0.03f,
	TEXT("A gun in hand: how strongly its lit (blue or red) parts glow, of the strength the model was made with (two reviews saw the Garand's lights bloom over the frame; 1 = as made; 0.55 still looked the same, the glow far past white; at 0.2 the Thompson's magazine strip still clipped to white)."));

void AZSWeaponBase::SetSightGlow(float Dim, float ScaleIs)
{
	Dim = FMath::Clamp(Dim, 0.f, 1.f);
	const float Scale = FMath::Clamp(ScaleIs >= 0.f ? ScaleIs : CVarZSGunGlow.GetValueOnGameThread(), 0.f, 2.f);
	if (FMath::Abs(Dim - SightGlowShown) < 0.03f && !(Dim <= 0.f && SightGlowShown > 0.f) && FMath::IsNearlyEqual(Scale, SightGlowScale))
	{
		return;
	}
	SightGlowScale = Scale;
	if (!bSightGlowFound)
	{
		if (Dim <= 0.f && FMath::IsNearlyEqual(Scale, 1.f))
		{
			return;   // (nothing made until the first look down the sights, unless the glow is scaled anyway)
		}
		bSightGlowFound = true;
		TInlineComponentArray<UMeshComponent*> Meshes(this);
		for (UMeshComponent* C : Meshes)
		{
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				UMaterialInterface* M = C->GetMaterial(i);
				float Was = 0.f;
				if (!M || !M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("GlowStrength")), Was) || Was <= 0.f)
				{
					continue;
				}
				UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(M);
				if (!D)
				{
					D = C->CreateDynamicMaterialInstance(i, M);
				}
				if (D)
				{
					SightGlowMIDs.Add(D);
					SightGlowBase.Add(Was);
				}
			}
		}
	}
	SightGlowShown = Dim;
	for (int32 i = 0; i < SightGlowMIDs.Num(); ++i)
	{
		if (UMaterialInstanceDynamic* D = SightGlowMIDs[i].Get())
		{
			D->SetScalarParameterValue(TEXT("GlowStrength"), SightGlowBase[i] * Scale * (1.f - 0.82f * Dim));
		}
	}
}

void AZSWeaponBase::KillMuzzleLight()
{
	MuzzleFlashTime = 0.f;
	if (MuzzleLight)
	{
		MuzzleLight->SetIntensity(0.f);
	}
}

void AZSWeaponBase::PulseMuzzleLight(const FLinearColor& Colour, float Scale)
{
	if (!MuzzleLight || !IsActorTickEnabled())
	{
		return;
	}
	MuzzleFlashTime = 0.05f;
	MuzzleFlashScale = 1.f;
	OwnLightScale = FMath::Max(Scale, 0.f);
	// (A hand's breadth from a wall or a tank's side, one round turned metres of it white: dimmer with something that close.)
	if (const UWorld* World = GetWorld())
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSMuzzleLightNear), false, this);
		Q.AddIgnoredActor(GetOwner());
		const FVector At = MuzzleLight->GetComponentLocation();
		if (World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(45.f), Q)) { OwnLightScale *= 0.12f; }
		else if (World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(100.f), Q)) { OwnLightScale *= 0.4f; }
	}
	MuzzleLight->SetSpecularScale(0.f);
	MuzzleLight->SetAttenuationRadius(260.f);
	MuzzleLight->SetLightColor(FMath::Lerp(FLinearColor(Colour.R, Colour.G, Colour.B, 1.f), FLinearColor(1.f, 0.62f, 0.25f), 0.7f));   // (as the gun's own flash: a powder flash, not a blue lamp on the street)
	MuzzleLight->SetIntensity(MuzzleLightPeak * ZSMapLightScale(GetWorld()) * OwnLightScale);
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
	Loaded.GrenadeThrow = LoadKept(A.GrenadeThrow, KeepAlive);
	Loaded.Inspect = LoadKept(A.Inspect, KeepAlive);
	Loaded.WeaponInspect = LoadKept(A.WeaponInspect, KeepAlive);
	Loaded.InspectSoundMontage = LoadKept(A.InspectSoundMontage, KeepAlive);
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
	if (!A.ReserveMagMesh.IsNull())
	{
		bRigMagInMesh = true;
		SetupRigMags(TArray<UStaticMeshComponent*>());
	}
	return true;
}

UStaticMeshComponent* AZSWeaponBase::HangOnRig(const TCHAR* MeshPath, FName Bone, const FTransform& Place, UMaterialInterface* Material)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh || !WeaponMesh || !WeaponMesh->GetSkinnedAsset()) { return nullptr; }
	const FReferenceSkeleton& RS = WeaponMesh->GetSkinnedAsset()->GetRefSkeleton();
	const int32 At = RS.FindBoneIndex(Bone);
	if (At == INDEX_NONE) { return nullptr; }
	FTransform BoneCS = FTransform::Identity;
	for (int32 b = At; b != INDEX_NONE; b = RS.GetParentIndex(b)) { BoneCS = BoneCS * RS.GetRefBonePose()[b]; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	C->SetStaticMesh(Mesh);
	if (Material) { C->SetMaterial(0, Material); }
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(WeaponMesh->CastShadow);
	C->SetOnlyOwnerSee(WeaponMesh->bOnlyOwnerSee);
	C->SetFirstPersonPrimitiveType(WeaponMesh->FirstPersonPrimitiveType);
	C->SetupAttachment(WeaponMesh, Bone);
	C->RegisterComponent();
	C->SetRelativeTransform(Place.GetRelativeTransform(BoneCS));
	PartComponents.Add(C);
	return C;
}

void AZSWeaponBase::SetupRigMags(const TArray<UStaticMeshComponent*>& MainMags)
{
	if (!WeaponMesh || !WeaponMesh->GetSkinnedAsset())
	{
		return;
	}
	// The pack's rifle skeleton has a bone for the magazine in the gun and one for the spare the hand brings.
	for (UStaticMeshComponent* Old : RigReserveMags) { if (Old) { Old->DestroyComponent(); } }
	RigReserveMags.Reset();
	for (UStaticMeshComponent* Old : RigFittedMags) { if (Old) { Old->DestroyComponent(); } }
	RigFittedMags.Reset();
	RigMainMagBone = RigReserveMagBone = NAME_None;
	const FReferenceSkeleton& RS = WeaponMesh->GetSkinnedAsset()->GetRefSkeleton();
	if (RS.FindBoneIndex(TEXT("Magazine")) != INDEX_NONE && RS.FindBoneIndex(TEXT("Magazine_Reserve")) != INDEX_NONE)
	{
		RigMainMagBone = TEXT("Magazine");
		RigReserveMagBone = TEXT("Magazine_Reserve");
	}
	for (int32 i = 0; i < RS.GetNum() && (RigMainMagBone.IsNone() || RigReserveMagBone.IsNone()); ++i)
	{
		const FString N = RS.GetBoneName(i).ToString();
		if (!N.Contains(TEXT("mag"), ESearchCase::IgnoreCase)) { continue; }
		const bool bReserve = N.Contains(TEXT("reserve"), ESearchCase::IgnoreCase) || N.Contains(TEXT("spare"), ESearchCase::IgnoreCase)
			|| N.Contains(TEXT("new"), ESearchCase::IgnoreCase);
		if (N.Contains(TEXT("release"), ESearchCase::IgnoreCase) || N.Contains(TEXT("well"), ESearchCase::IgnoreCase)) { continue; }
		if (bReserve && RigReserveMagBone.IsNone()) { RigReserveMagBone = RS.GetBoneName(i); }
		else if (!bReserve && RigMainMagBone.IsNone()) { RigMainMagBone = RS.GetBoneName(i); }
	}
	RigMainMags.Reset();
	for (UStaticMeshComponent* M : MainMags) { if (M) { RigMainMags.Add(M); } }
	if (RigReserveMagBone.IsNone() || RigMainMagBone.IsNone())
	{
		UE_LOG(LogZS, Log, TEXT("%s: no reserve-magazine bone (%s)"), *GetName(), *DescribeRigMags());
		return;
	}
	// The spare: a copy of each magazine part, on the reserve bone exactly as the original sits on the main bone.
	auto MakeSpare = [this](UStaticMesh* Mesh, const FTransform& Rel, const UStaticMeshComponent* Like)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(WeaponMesh, RigReserveMagBone);
		C->SetRelativeTransform(Rel);
		if (Like)
		{
			C->SetFirstPersonPrimitiveType(Like->FirstPersonPrimitiveType);
			for (int32 m = 0; m < Like->GetNumMaterials(); ++m) { C->SetMaterial(m, Like->GetMaterial(m)); }
		}
		else
		{
			C->SetFirstPersonPrimitiveType(WeaponMesh->FirstPersonPrimitiveType);
		}
		C->SetVisibility(false);
		C->RegisterComponent();
		RigReserveMags.Add(C);
	};
	if (bRigMagInMesh)
	{
		if (UStaticMesh* Spare = LoadKept(AnimSet.ReserveMagMesh, KeepAlive))
		{
			MakeSpare(Spare, FTransform::Identity, nullptr);
			// The gun's own magazine: the pack's gun mesh has none (its magazine is a separate piece on the magazine bone),
			// so a rifle with no magazine in it. The full one, on that bone, hidden and dropped by the reload as the
			// bone would be.
			UStaticMeshComponent* Main = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			Main->SetStaticMesh(Spare);
			Main->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Main->SetupAttachment(WeaponMesh, RigMainMagBone);
			Main->SetRelativeTransform(FTransform::Identity);
			Main->SetFirstPersonPrimitiveType(WeaponMesh->FirstPersonPrimitiveType);
			Main->SetLightingChannels(WeaponMesh->LightingChannels.bChannel0, WeaponMesh->LightingChannels.bChannel1, WeaponMesh->LightingChannels.bChannel2);
			Main->SetOverlayMaterial(WeaponMesh->GetOverlayMaterial());
			Main->RegisterComponent();
			RigFittedMags.Add(Main);
			RigMainMags.Add(Main);
		}
		RigDropMesh = LoadKept(AnimSet.DropMagMesh, KeepAlive);
	}
	else
	{
		for (UStaticMeshComponent* M : RigMainMags)
		{
			if (M->GetStaticMesh()) { MakeSpare(M->GetStaticMesh(), M->GetRelativeTransform(), M); }
		}
	}
	UE_LOG(LogZS, Log, TEXT("%s: rig magazines %s, %d spare part(s)"), *GetName(), *DescribeRigMags(), RigReserveMags.Num());
}

void AZSWeaponBase::SeatMagazinesForStill()
{
	for (const FMagHome& H : RigMagHomes)
	{
		if (UStaticMeshComponent* M = H.Mag.Get())
		{
			if (USceneComponent* P = H.Parent.Get())
			{
				M->AttachToComponent(P, FAttachmentTransformRules::KeepRelativeTransform, H.Socket);
				M->SetRelativeTransform(H.Rel);
			}
		}
	}
	for (UStaticMeshComponent* Spare : RigReserveMags)
	{
		if (Spare) { Spare->SetVisibility(false); }
	}
	// A gun whose magazine is part of its own skinned mesh: its resting pose seats it (unposed, the bone may sit
	// inside the receiver).
	if (bRigMagInMesh && WeaponMesh && WeaponMesh->GetSkinnedAsset())
	{
		if (UAnimSequence* Rest = LoadKept(AnimSet.WeaponIdle, KeepAlive))
		{
			WeaponMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			WeaponMesh->PlayAnimation(Rest, true);
			WeaponMesh->TickAnimation(0.f, false);
			WeaponMesh->RefreshBoneTransforms();
		}
		if (!RigMainMagBone.IsNone())
		{
			WeaponMesh->UnHideBoneByName(RigMainMagBone);
		}
	}
}

FString AZSWeaponBase::DescribeRigMags() const
{
	FString Bones;
	if (WeaponMesh && WeaponMesh->GetSkinnedAsset())
	{
		const FReferenceSkeleton& RS = WeaponMesh->GetSkinnedAsset()->GetRefSkeleton();
		for (int32 i = 0; i < RS.GetNum(); ++i)
		{
			const FString N = RS.GetBoneName(i).ToString();
			if (N.Contains(TEXT("mag"), ESearchCase::IgnoreCase) || N.Contains(TEXT("reserve"), ESearchCase::IgnoreCase)) { Bones += N + TEXT(" "); }
		}
	}
	return FString::Printf(TEXT("main=%s reserve=%s inmesh=%d parts=%d bones: %s"), *RigMainMagBone.ToString(), *RigReserveMagBone.ToString(),
		bRigMagInMesh ? 1 : 0, RigMainMags.Num(), *Bones);
}

void AZSWeaponBase::SetRigMagCues(bool bHideMain, bool bShowReserve)
{
	if (bShowReserve != bRigReserveShown)
	{
		bRigReserveShown = bShowReserve;
		for (int32 i = 0; i < RigReserveMags.Num(); ++i)
		{
			UStaticMeshComponent* Spare = RigReserveMags[i];
			if (!Spare) { continue; }
			// Same finish as the gun's own magazine (the camo may have changed since it was made).
			if (bShowReserve && RigMainMags.IsValidIndex(i) && RigMainMags[i])
			{
				for (int32 m = 0; m < RigMainMags[i]->GetNumMaterials(); ++m) { Spare->SetMaterial(m, RigMainMags[i]->GetMaterial(m)); }
			}
			if (bShowReserve)
			{
				// The camo / forged finish rides the overlay: the fresh magazine wears it too.
				const UMeshComponent* Like = RigMainMags.IsValidIndex(i) && RigMainMags[i] ? static_cast<const UMeshComponent*>(RigMainMags[i]) : WeaponMesh.Get();
				Spare->SetOverlayMaterial(Like ? Like->GetOverlayMaterial() : nullptr);
			}
			Spare->SetVisibility(bShowReserve);
		}
	}
	if (bHideMain != bRigMainHidden)
	{
		bRigMainHidden = bHideMain;
		for (UStaticMeshComponent* M : RigMainMags) { if (M) { M->SetVisibility(!bHideMain); } }
		if (bRigMagInMesh && WeaponMesh && !RigMainMagBone.IsNone())
		{
			if (bHideMain) { WeaponMesh->HideBoneByName(RigMainMagBone, PBO_None); }
			else { WeaponMesh->UnHideBoneByName(RigMainMagBone); }
		}
	}
}

void AZSWeaponBase::DropRigMagazine(const FVector& Velocity)
{
	if (!WeaponMesh || RigMainMagBone.IsNone())
	{
		return;
	}
	const AZSPlayerCharacter* Viewer = Cast<AZSPlayerCharacter>(GetOwner());
	auto DropOne = [&](UStaticMesh* M, const TArray<UMaterialInterface*>& Mats, const FTransform& T)
	{
		const FBox LB = M->GetBoundingBox();
		float Apparent = 1.f;
		const FVector Centre = T.TransformPosition(LB.GetCenter());
		// The gun is drawn with its own field of view: drop it from where it was seen.
		const FVector Seen = Viewer ? Viewer->ViewModelVisualLocation(Centre, &Apparent) : Centre;
		AZSDroppedMag::Drop(GetWorld(), M, Mats, FTransform(T.GetRotation(), Seen - T.GetRotation().RotateVector(LB.GetCenter() * T.GetScale3D()), T.GetScale3D()),
			LB, Apparent, Velocity, WeaponMesh->GetOverlayMaterial());
	};
	UE_LOG(LogZS, Log, TEXT("%s: old magazine dropped"), *GetName());
	if (bRigMagInMesh)
	{
		if (RigDropMesh) { DropOne(RigDropMesh, TArray<UMaterialInterface*>(), WeaponMesh->GetSocketTransform(RigMainMagBone)); }
		return;
	}
	for (const UStaticMeshComponent* C : RigMainMags)
	{
		if (!C || !C->GetStaticMesh()) { continue; }
		TArray<UMaterialInterface*> Mats;
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) { Mats.Add(C->GetMaterial(m)); }
		DropOne(C->GetStaticMesh(), Mats, C->GetComponentTransform());
	}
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
		// (Round 5, zs.Aim.OpticCheek: a mounted 3D scope sits above the old sight line - the Reich 4x on the Gewehr 41 by
		// 3.7 cm - and the head sat under it. The cheek point goes up to the eyepiece's axis, whatever scope is mounted, so
		// the eye is behind the glass: the head higher on the stock, as a rifleman holds a high scope.)
		static const IConsoleVariable* OpticCheek = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Aim.OpticCheek"));
		if (Stats.OpticPower > 0.f && !Stats.OpticEyepiece.IsZero() && (!OpticCheek || OpticCheek->GetInt() != 0))
		{
			TPEyeAnchor.Z = Stats.OpticEyepiece.Z;
		}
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
		if (bGripBarsInMeshSpace)
		{
			// (Those were for the animated gun's own mesh, which is not on this PC.)
			GripBar = GuardBar = ForeGripBar = FZSGripBar();
		}
		FillMissingGripBars();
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
	if (bGripBarsInMeshSpace)
	{
		// The gun mesh's grip and handguard, carried to where the mesh now sits in weapon space.
		const FTransform MeshToWeapon = GunRel;
		GripBar = GripBar.Moved(MeshToWeapon);
		GuardBar = GuardBar.Moved(MeshToWeapon);
		ForeGripBar = ForeGripBar.Moved(MeshToWeapon);
		if (bTriggerAt) { TriggerAt = MeshToWeapon.TransformPosition(TriggerAt); }
		bGripBarsInMeshSpace = false;
	}
	FillMissingGripBars();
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

// ---- Round 5: the per-gun hold table and the Blender-made hands ----
// Tools/Blender/hand_poses.py stands the game's soldier with each 1947 gun, puts each palm on the gun's real surface and
// poses every finger against the mesh (three fingers round the grip, the index on the trigger, the thumb over the stock's
// wrist or round the grip; the left hand round the handguard, thumb along its side). It writes ZSGunHoldTable.inl (the
// numbers below) and one two-frame clip of finger bones per gun (/Game/ZS_Imported/Animations/Hands, by
// Tools/Import/import_hand_poses.py). zs.Hold.PerGun 0 is the hold as it was (A): one set of numbers per kind of gun.
static TAutoConsoleVariable<int32> CVarZSAimOpticCheek(TEXT("zs.Aim.OpticCheek"), 1,
	TEXT("Third person, a gun with a mounted 3D scope: 1 = the cheek point is on the scope's eyepiece axis (the eye behind the glass, the head higher on the stock), 0 = on the old sight line as it was (the head under the scope). Read when the gun is taken in hand."));
static TAutoConsoleVariable<int32> CVarZSHoldPerGun(TEXT("zs.Hold.PerGun"), 1,
	TEXT("1 = each 1947 gun held by its own row of the per-gun table (ZSGunHoldTable.inl, from Blender): each hand turned about its palm for a straight wrist, each palm on the mesh's real surface, the right hand up or down its grip so the index reaches the trigger, the Gewehr 41s held by the stock's wrist (the old box sat on the trigger guard), the MG 42's left hand on its folded bipod legs and the MP 40's round its magazine housing where the meshes have them. 0 = the hold as it was (A)."));
static TAutoConsoleVariable<int32> CVarZSGripPose(TEXT("zs.Grip.Pose"), 1,
	TEXT("With zs.Hold.PerGun 1: 1 = the fingers take the gun's own pose made in Blender (the clips in /Game/ZS_Imported/Animations/Hands: right hand three fingers round the grip, index on the trigger, thumb over; left hand round the handguard) in place of the wrap worked out each frame; 0 = the wrap (A). Without the clips (a fresh checkout) it is the wrap."));
static TAutoConsoleVariable<int32> CVarZSHoldPerGunLeft(TEXT("zs.Hold.PerGunLeft"), 0,
	TEXT("With zs.Hold.PerGun 1: 1 = the support hand too takes the table's turn about its palm, its place at the carry and the Blender-made fingers. 0 (default) = the support hand is turned and closed as before, on the table's hold (in the game the turned left hand came out open under the fore-end: not yet right)."));
static TAutoConsoleVariable<FString> CVarZSHoldPerGunCarry(TEXT("zs.Hold.PerGunCarry"), TEXT("MG42"),
	TEXT("With zs.Hold.PerGun 1: the guns that take their own carry from the table even with zs.Hold.Period 0 (names apart by spaces). The MG 42: carried low on the right hip the left arm cannot reach the bipod on this body; its row carries it across the belt, where it can."));
static TAutoConsoleVariable<float> CVarZSGripLeftSlide(TEXT("zs.Grip.LeftSlide"), 12.f,
	TEXT("The support hand comes back along the handguard, up to this many cm (never past its rear end), when the arm cannot reach where it would hold - the hand stays on the gun instead of short of it. 0 = off (A)."));

static const FZSGunHold GZSGunHolds[] = {
#define ZS_GUN_HOLD(G, C0, C1, C2, C3, C4, C5, RT0, RT1, LT0, LT1, RR, LR, LB, RU, W0, W1, W2, W3, H0, H1, H2, H3, H4) \
	{ TEXT(#G), { C0, C1, C2, C3, C4, C5 }, { RT0, RT1 }, { LT0, LT1 }, RR, LR, LB, RU, { W0, W1, W2, W3 }, { H0, H1, H2, H3, H4 } },
#include "ZSGunHoldTable.inl"
#include "ZSGunHoldTableSeal.inl"
#undef ZS_GUN_HOLD
};

const FZSGunHold* AZSWeaponBase::FindGunHold(const TCHAR* Gun)
{
	for (const FZSGunHold& H : GZSGunHolds)
	{
		if (Gun && FCString::Stricmp(H.Gun, Gun) == 0) { return &H; }
	}
	return nullptr;
}

const FZSHandPoseData* AZSWeaponBase::LoadHandPose(const TCHAR* Gun)
{
	// (Game thread, when a gun is made. One static block per gun, filled once and never changed after, so the animation
	// worker may read it through the pointer.)
	static FZSHandPoseData Data[UE_ARRAY_COUNT(GZSGunHolds)];
	static bool bTried[UE_ARRAY_COUNT(GZSGunHolds)] = {};
	const FZSGunHold* Row = FindGunHold(Gun);
	if (!Row)
	{
		return nullptr;
	}
	const int32 i = int32(Row - GZSGunHolds);
	if (!bTried[i])
	{
		bTried[i] = true;
		const FString Path = FString::Printf(TEXT("/Game/ZS_Imported/Animations/Hands/A_ZS_Hand_%s.A_ZS_Hand_%s"), Row->Gun, Row->Gun);
		UAnimSequence* Seq = FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)) ? LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		const USkeleton* Skel = Seq ? Seq->GetSkeleton() : nullptr;
		if (Skel)
		{
			const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
			const double Len = Seq->GetPlayLength();
			static const TCHAR* Fingers[5] = { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
			bool bAll = true;
			// (In the editor's build the clip's own keys: its compressed data may still be in the making when a gun is made,
			// and then the reference pose came back - open hands. A cooked game has only the compressed data.)
			const bool bRaw = WITH_EDITOR != 0;
			for (int32 f = 0; f < 2; ++f)
			{
				for (int32 s = 0; s < 2; ++s)
				{
					for (int32 n = 0; n < 5; ++n)
					{
						for (int32 j = 0; j < 3; ++j)
						{
							const int32 Bone = Ref.FindBoneIndex(FName(*FString::Printf(TEXT("%s_%02d_%s"), Fingers[n], j + 1, s == 0 ? TEXT("r") : TEXT("l"))));
							FTransform T = FTransform::Identity;
							if (Bone == INDEX_NONE) { bAll = false; }
							else { Seq->GetBoneTransform(T, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(f == 0 ? 0.0 : Len), bRaw); }
							Data[i].Rot[f][s][n][j] = T.GetRotation().GetNormalized();
						}
					}
				}
			}
			// Each joint's bend from straight, worked out on the skeleton's own finger lengths: the finger laid out from the
			// hand with the clip's turns, then the angle between one bone and the next (the first from the line of the hand).
			const TArray<FTransform>& RefPose = Ref.GetRefBonePose();
			for (int32 f = 0; f < 2 && bAll; ++f)
			{
				for (int32 s = 0; s < 2; ++s)
				{
					const int32 HandBone = Ref.FindBoneIndex(s == 0 ? FName(TEXT("hand_r")) : FName(TEXT("hand_l")));
					const int32 MidBone = Ref.FindBoneIndex(s == 0 ? FName(TEXT("middle_01_r")) : FName(TEXT("middle_01_l")));
					if (HandBone == INDEX_NONE || MidBone == INDEX_NONE) { bAll = false; break; }
					auto UnderHand = [&](int32 Bone)
					{
						FTransform X = FTransform::Identity;   // (the bone's parent, in the hand's space, at the reference pose)
						for (int32 P = Ref.GetParentIndex(Bone); P != INDEX_NONE && P != HandBone; P = Ref.GetParentIndex(P)) { X = X * RefPose[P]; }
						return X;
					};
					const FVector HandDir = (RefPose[MidBone] * UnderHand(MidBone)).GetLocation().GetSafeNormal();
					for (int32 n = 0; n < 5; ++n)
					{
						int32 Chain[3];
						for (int32 j = 0; j < 3; ++j) { Chain[j] = Ref.FindBoneIndex(FName(*FString::Printf(TEXT("%s_%02d_%s"), Fingers[n], j + 1, s == 0 ? TEXT("r") : TEXT("l")))); }
						FTransform Parent = UnderHand(Chain[0]);
						FVector Prev = HandDir;
						for (int32 j = 0; j < 3; ++j)
						{
							FTransform Local = RefPose[Chain[j]];
							Local.SetRotation(Data[i].Rot[f][s][n][j]);
							const FTransform X = Local * Parent;
							const FVector EndLocal = j < 2 ? RefPose[Chain[j + 1]].GetLocation() : RefPose[Chain[j]].GetLocation();
							const FVector Dir = X.TransformVector(EndLocal).GetSafeNormal();
							Data[i].Bend[f][s][n][j] = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Prev, Dir), -1.0, 1.0)));
							Prev = Dir;
							Parent = X;
						}
					}
				}
			}
			Data[i].bValid = bAll;
		}
		UE_LOG(LogZS, Log, TEXT("Hand pose %s: %s (bends from straight at the carry: left middle %.0f %.0f %.0f, left index %.0f %.0f %.0f, right middle %.0f %.0f %.0f, right pinky %.0f %.0f %.0f)."), Row->Gun,
			Data[i].bValid ? TEXT("loaded (Blender-made fingers)") : TEXT("no clip - the fingers wrap as before (run Tools/Import/import_hand_poses.py)"),
			Data[i].Bend[0][1][2][0], Data[i].Bend[0][1][2][1], Data[i].Bend[0][1][2][2], Data[i].Bend[0][1][1][0], Data[i].Bend[0][1][1][1], Data[i].Bend[0][1][1][2],
			Data[i].Bend[0][0][2][0], Data[i].Bend[0][0][2][1], Data[i].Bend[0][0][2][2], Data[i].Bend[0][0][4][0], Data[i].Bend[0][0][4][1], Data[i].Bend[0][0][4][2]);
	}
	return Data[i].bValid ? &Data[i] : nullptr;
}

// ---- Third-person hands: the bars each hand closes round ----

static TAutoConsoleVariable<float> CVarZSGripRightDown(TEXT("zs.Grip.RightDown"), 3.6f,   // (4.2 to 2.7, 06:15: a review saw the Thompson and MP 40 hand 3 cm low, the finger under the guard; compared at 4.2/2.7/1.5. 2.7 to 3.6, 14:40: with the finger hooked on the trigger the fist sat over the guard; at 3.6 the finger goes into it - compared on the Thompson, MP 40 and BAR)
	TEXT("Third-person right hand: the palm's centre this far (cm) down the pistol grip from its top."));
static TAutoConsoleVariable<float> CVarZSGripRightBehind(TEXT("zs.Grip.RightBehind"), 0.f,
	TEXT("Third-person right hand: how far round the back of the grip the palm sits (0 = flat on its right side, 1 = 45 degrees round)."));
static TAutoConsoleVariable<float> CVarZSGripStockWrist(TEXT("zs.Grip.StockWrist"), 1.f,   // (1.5 to 1, with RightDown 2.7 the Garand hand 3 cm forward: a review saw it jammed back under the chin)
	TEXT("Third-person right hand on a rifle's raked stock wrist (the Garand, the Gewehr 41s): how far the hand goes back from the trigger guard and round under the wrist (0 = held like a pistol grip, as it was; 1 still read as a fist on top of the wrist)."));
static TAutoConsoleVariable<float> CVarZSGripRightTilt(TEXT("zs.Grip.RightTilt"), 8.f,
	TEXT("Third-person right hand: the knuckles this many degrees up the grip from square across it."));
static TAutoConsoleVariable<float> CVarZSGripRightAlong(TEXT("zs.Grip.RightAlong"), 0.72f,
	TEXT("Third-person right hand: where the grip meets the palm, as a share of the hand's length from the wrist (near the knuckles: the hand wraps it)."));
static TAutoConsoleVariable<float> CVarZSGripGuardAt(TEXT("zs.Grip.GuardAt"), 0.38f,
	TEXT("Third-person left hand: how far along the handguard it holds (0 = its rear end, 1 = its front)."));
static TAutoConsoleVariable<float> CVarZSGripGuardReach(TEXT("zs.Grip.GuardReach"), 40.f,
	TEXT("Third-person left hand: never more than this (cm) ahead of the top of the pistol grip."));
static TAutoConsoleVariable<float> CVarZSGripModernAt(TEXT("zs.Grip.ModernAt"), 0.68f,
	TEXT("30 Dec: the modern rifles' support hand this far along the handguard from its rear end (0..1), aimed; no further from the pistol grip than zs.Grip.ModernReach."));
static TAutoConsoleVariable<float> CVarZSGripModernReach(TEXT("zs.Grip.ModernReach"), 36.f,
	TEXT("30 Dec: the furthest (cm) a modern rifle's support hand goes ahead of its pistol grip."));
static TAutoConsoleVariable<float> CVarZSGripModernBack(TEXT("zs.Grip.ModernBack"), 5.f,
	TEXT("30 Dec: at the carry, cm the modern rifles' support hand comes back from there, so that arm hangs bent."));
static TAutoConsoleVariable<float> CVarZSGripGuardAngle(TEXT("zs.Grip.GuardAngle"), 45.f,   // (60 to 45, 06:45: a review saw the Garand support hand as an open claw under the stock; compared at 40, 60 and 80)
	TEXT("Third-person left hand: how far under the handguard the palm is (90 = straight under it, 0 = flat on its left side)."));
static TAutoConsoleVariable<float> CVarZSGripGuardTilt(TEXT("zs.Grip.GuardTilt"), 12.f,   // (25 to 12: at 25 and more the fingers pointed up the barrel; compared at 5, 25 and 45)
	TEXT("Third-person left hand: the fingers point this many degrees forward of square across the handguard."));
static TAutoConsoleVariable<float> CVarZSGripLeftAlong(TEXT("zs.Grip.LeftAlong"), 0.72f,
	TEXT("Third-person left hand: where the handguard meets the palm, as a share of the hand's length from the wrist (near the knuckles)."));
static TAutoConsoleVariable<float> CVarZSGripLeftBack(TEXT("zs.Grip.LeftBack"), 10.f,
	TEXT("Third-person left hand on a handguard: cm drawn back toward the receiver from where it would be (0-20; never behind the handguard's start; the MG 42's bipod hold is left alone). A Fable review, 20 Dec: aimed, the left arm locked straight out."));
static TAutoConsoleVariable<float> CVarZSGripPalmGap(TEXT("zs.Grip.PalmGap"), 0.14f,
	TEXT("Third-person hands: the palm's surface this far out from the hand's bones, as a share of the hand's length."));
static TAutoConsoleVariable<float> CVarZSGripPistolCant(TEXT("zs.Grip.PistolCant"), -20.f, TEXT("Pistols: degrees the support hand's fingers point down (-) or up from straight ahead."));
static TAutoConsoleVariable<float> CVarZSGripCup(TEXT("zs.Grip.Cup"), 1.8f,
	TEXT("Third-person pistol: the support hand wraps this much (cm) outside the grip, round the shooting hand's fingers."));
static TAutoConsoleVariable<int32> CVarZSGripDebug(TEXT("zs.Grip.Debug"), 0,
	TEXT("Draws the bars the third-person hands close round (green rings) and the wrist targets (red)."));

FZSGripBar FZSGripBar::Grip(const FVector& Min, const FVector& Max)
{
	// The box holds the rake: the top sits forward of the bottom by the box's depth less the grip's own.
	FZSGripBar G;
	const float Depth = FMath::Min(4.6f, (Max.X - Min.X) * 0.62f);
	const float Y = (Min.Y + Max.Y) * 0.5f;
	G.To = FVector(Max.X - Depth * 0.5f, Y, Max.Z);
	G.From = FVector(Min.X + Depth * 0.5f, Y, Min.Z);
	G.HalfWidth = FMath::Max((Max.Y - Min.Y) * 0.5f, 0.8f);
	G.HalfDepth = FMath::Max(Depth * 0.5f, 0.8f);
	return G;
}

FZSGripBar FZSGripBar::Guard(const FVector& Min, const FVector& Max)
{
	FZSGripBar G;
	const FVector C = (Min + Max) * 0.5f;
	G.From = FVector(Min.X, C.Y, C.Z);
	G.To = FVector(Max.X, C.Y, C.Z);
	G.HalfWidth = FMath::Max((Max.Y - Min.Y) * 0.5f, 0.8f);
	G.HalfDepth = FMath::Max((Max.Z - Min.Z) * 0.5f, 0.8f);
	return G;
}

FZSGripBar FZSGripBar::Upright(const FVector& Min, const FVector& Max)
{
	FZSGripBar G;
	const FVector C = (Min + Max) * 0.5f;
	G.From = FVector(C.X, C.Y, Min.Z);
	G.To = FVector(C.X, C.Y, Max.Z);
	G.HalfWidth = FMath::Max((Max.Y - Min.Y) * 0.5f, 0.8f);
	G.HalfDepth = FMath::Clamp((Max.X - Min.X) * 0.5f, 0.8f, 2.2f);
	return G;
}

FZSGripBar FZSGripBar::Moved(const FTransform& X) const
{
	if (!IsSet())
	{
		return *this;
	}
	FZSGripBar G = *this;
	G.From = X.TransformPosition(From);
	G.To = X.TransformPosition(To);
	const float Scale = X.GetScale3D().GetAbsMax();
	G.HalfWidth *= Scale;
	G.HalfDepth *= Scale;
	return G;
}

FVector FZSGripHold::Wrist(float HandLength) const
{
	const float Gap = FMath::Clamp(CVarZSGripPalmGap.GetValueOnGameThread(), 0.f, 0.5f) * HandLength;
	return Point - Palm * (Reach + Gap) - Fingers * (Along * HandLength);
}

void AZSWeaponBase::BeginOutsideHold()
{
	FVector* const Live[9] = { &TPEyeAnchor, &TPRightGrip, &TPLeftGrip, &TPRightFingers, &TPRightPalm, &TPLeftFingers, &TPLeftPalm, &TPRightCurl, &TPLeftCurl };
	for (int32 i = 0; i < 9; ++i) { OutsideWas[i] = *Live[i]; }
	// (As PrepareThirdPerson sets a code-built long gun.)
	TPEyeAnchor = Stats.SightPoint - FVector(Stats.ADSEyeRelief, 0.f, 0.f);
	TPRightGrip = Stats.RightHand.Location;
	TPLeftGrip = Stats.LeftHand.Location;
	TPRightFingers = FVector(1.f, 0.07f, 0.08f);
	TPRightPalm = FVector(0.07f, -0.99f, -0.08f);
	TPLeftFingers = FVector(0.99f, 0.03f, -0.13f);
	TPLeftPalm = FVector(0.05f, 0.84f, 0.54f);
	TPRightCurl = FVector(62.f, 28.f, 22.f);
	TPLeftCurl = FVector(62.f, 58.f, 22.f);
}

void AZSWeaponBase::EndOutsideHold()
{
	FVector* const Live[9] = { &TPEyeAnchor, &TPRightGrip, &TPLeftGrip, &TPRightFingers, &TPRightPalm, &TPLeftFingers, &TPLeftPalm, &TPRightCurl, &TPLeftCurl };
	for (int32 i = 0; i < 9; ++i) { *Live[i] = OutsideWas[i]; }
	// (What the stance left on the gun is the body's; the first-person hands read these too.)
	HoldTwist = HoldBackLean = HoldElbowBack = HoldPosture = HoldRest = HoldRightTurn = 0.f;
	bHoldRightTurn = false;
}

void AZSWeaponBase::FillMissingGripBars()
{
	if (!GripBar.IsSet())
	{
		// A grip of the usual size (7 deep with its rake, 10 tall, 2.8 wide) whose top front is just ahead of and above
		// the wrist the gun gives.
		const FVector R = TPRightGrip;
		GripBar = FZSGripBar::Grip(FVector(R.X + 2.f, -1.4f, R.Z + 1.5f - 10.f), FVector(R.X + 9.f, 1.4f, R.Z + 1.5f));
	}
	if (!GuardBar.IsSet())
	{
		// A handguard 4 wide and 4.4 deep, its underside just over the wrist the gun gives.
		const FVector L = TPLeftGrip;
		GuardBar = FZSGripBar::Guard(FVector(L.X - 4.f, -2.f, L.Z + 1.5f), FVector(L.X + 14.f, 2.f, L.Z + 5.9f));
	}
}

static TAutoConsoleVariable<int32> CVarZSGripTrue(TEXT("zs.Grip.True"), 1,
	TEXT("Round 6: 1 = the raid's guns are held where their grip and handguard really are (Tools/Seal/hold_boxes.py), as rounded boxes, the fingers closing until they meet them; 0 = as before (centred ovals, corrected by the hold table, the right hand's fingers posed in Blender)."));

bool AZSWeaponBase::FindTrigger(const TCHAR* Gun, FVector& Out)
{
	struct FTriggerRow { const TCHAR* Gun; FVector At; };
	static const FTriggerRow Rows[] = {
#include "ZSGunTriggers.inl"
	};
	for (const FTriggerRow& R : Rows) { if (FCString::Stricmp(R.Gun, Gun) == 0) { Out = R.At; return true; } }
	return false;
}

bool AZSWeaponBase::MakeHolds(FZSGripHold& Right, FZSGripHold& Left) const
{
	if (!GripBar.IsSet() || !GuardBar.IsSet())
	{
		return false;
	}
	// (Round 5, zs.Hold.PerGun: this gun's own row - see ZSGunHoldTable.inl.)
	const FZSGunHold* GH = (GunHold && CVarZSHoldPerGun.GetValueOnAnyThread() != 0) ? GunHold : nullptr;
	const FZSGripBar& RBar = (GH && WristBar5.IsSet()) ? WristBar5 : GripBar;
	const bool bTrue = bTrueBars && CVarZSGripTrue.GetValueOnAnyThread() != 0;
	Right.Round = bTrue ? 2.5f : 2.f;
	Left.Round = bTrue ? 3.f : 2.f;
	auto Square = [](const FVector& V, const FVector& Axis) { return (V - Axis * FVector::DotProduct(V, Axis)).GetSafeNormal(); };
	// Across the bar and across the palm, toward the muzzle (the way the fingers go round).
	auto Ahead = [](const FVector& Axis, const FVector& Palm) { const FVector T = FVector::CrossProduct(Axis, Palm).GetSafeNormal(); return T.X < 0.f ? -T : T; };
	// How far the bar's surface is from its centre line toward Dir (square to it).
	auto Radius = [](const FZSGripHold& H, const FVector& Dir)
	{
		const FVector E2 = FVector::CrossProduct(H.Axis, H.Across).GetSafeNormal();
		const float U = FVector::DotProduct(Dir, H.Across) / FMath::Max(H.A, 0.1f);
		const float V = FVector::DotProduct(Dir, E2) / FMath::Max(H.B, 0.1f);
		return 1.f / FMath::Max(FMath::Pow(FMath::Pow(FMath::Abs(U), H.Round) + FMath::Pow(FMath::Abs(V), H.Round), 1.f / H.Round), 0.01f);
	};
	auto OnBar = [&Square](FZSGripHold& H, const FZSGripBar& G)
	{
		H.Axis = (G.To - G.From).GetSafeNormal();
		H.Across = Square(FVector::RightVector, H.Axis);
		H.A = G.HalfWidth;
		H.B = G.HalfDepth;
	};
	const float Tilt = FMath::DegreesToRadians(CVarZSGripRightTilt.GetValueOnGameThread());
	const float Behind = FMath::Clamp(CVarZSGripRightBehind.GetValueOnGameThread(), -1.f, 1.f);

	// Right hand: round the pistol grip, the palm on its right side and a little behind, the knuckles round the front.
	{
		FZSGripHold& H = Right;
		OnBar(H, RBar);
		const float Len = FVector::Dist(RBar.From, RBar.To);
		// A rifle's stock wrist (raked well back, not a pistol grip - the Garand and the two Gewehr 41s): the hand
		// further back from the trigger guard, the palm round under the wrist and the fingers square across it. (A
		// Fable review, 20 Dec: the hand came at the wrist over the top, the fingers reaching forward through the guard.)
		const float Wrist = H.Axis.Z < 0.65f ? FMath::Clamp(CVarZSGripStockWrist.GetValueOnGameThread(), 0.f, 2.f) : 0.f;
		H.Point = RBar.To - H.Axis * FMath::Min(CVarZSGripRightDown.GetValueOnGameThread() + 3.f * Wrist, Len * 0.6f);
		if (GH) { H.Point += H.Axis * GH->RightUp; }   // (so the index finger reaches the trigger)
		H.Palm = Square(FVector(Behind, -1.f, 0.55f * Wrist), H.Axis);
		const float FingerTilt = Tilt - FMath::DegreesToRadians(26.f) * Wrist;
		H.Fingers = (Ahead(H.Axis, H.Palm) * FMath::Cos(FingerTilt) + H.Axis * FMath::Sin(FingerTilt)).GetSafeNormal();
		H.Reach = Radius(H, -H.Palm) + (GH && !bTrue ? GH->RightReach : 0.f);   // (the palm on the mesh's real surface)
		H.Along = CVarZSGripRightAlong.GetValueOnGameThread();
	}

	FZSGripHold& H = Left;
	if (Stats.WeaponClass == EZSWeaponClass::Pistol)
	{
		// Pistol: the support hand cups the shooting hand - palm on the grip's left, fingers over the right hand's.
		const float Cup = FMath::Clamp(CVarZSGripCup.GetValueOnGameThread(), 0.f, 5.f);
		H.Axis = Right.Axis;
		H.Across = Right.Across;
		H.A = Right.A + Cup;
		H.B = Right.B + Cup;
		H.Point = Right.Point - H.Axis * 1.2f;
		H.Palm = Square(FVector(0.15f, 1.f, 0.f), H.Axis);
		// (Canted down and forward over the other hand's fingers, as it is taught: the wrist straight behind it.)
		const float Cant = FMath::DegreesToRadians(CVarZSGripPistolCant.GetValueOnGameThread());
		H.Fingers = (Ahead(H.Axis, H.Palm) * FMath::Cos(Cant) + H.Axis * FMath::Sin(Cant)).GetSafeNormal();
		H.Reach = Radius(H, -H.Palm) - Cup * 0.6f;
		H.Along = CVarZSGripLeftAlong.GetValueOnGameThread();
	}
	else if (ForeGripBar.IsSet() && (bForeGripFixed || HasForegrip()))
	{
		// A vertical grip: held like the pistol grip, mirrored.
		OnBar(H, ForeGripBar);
		const float Len = FVector::Dist(ForeGripBar.From, ForeGripBar.To);
		// (The MP40's magazine housing: up under the receiver, the web of the hand at its top. 3.6 cm down, as a vertical
		// grip is held, a Fable review saw the magazine coming straight out of the fist.)
		H.Point = ForeGripBar.To - H.Axis * FMath::Min(bForeGripFixed ? 1.f : 3.6f, Len * 0.5f);
		if (GH && bForeGripFixed && GH->LeftHold[2] > 0.f)
		{
			// (The housing as the mesh has it - wider and shorter than its box - held at its middle, so the fingers go round its front.)
			H.Point = FVector(GH->LeftHold[0], bTrue ? ForeGripBar.From.Y : 0.f, GH->LeftHold[1]);
			H.A = GH->LeftHold[2];
			H.B = GH->LeftHold[3];
		}
		H.Palm = Square(FVector(Behind, 1.f, 0.f), H.Axis);
		H.Fingers = (Ahead(H.Axis, H.Palm) * FMath::Cos(Tilt) + H.Axis * FMath::Sin(Tilt)).GetSafeNormal();
		H.Reach = Radius(H, -H.Palm) + ((GH && bForeGripFixed && !bTrue) ? GH->LeftReach : 0.f);
		H.Along = CVarZSGripRightAlong.GetValueOnGameThread();
	}
	else
	{
		// The handguard: palm under it on the left, fingers round under and up the right side, thumb along the left.
		OnBar(H, GuardBar);
		float T = FMath::Clamp(CVarZSGripGuardAt.GetValueOnGameThread(), 0.f, 1.f);
		const float Run = GuardBar.To.X - GuardBar.From.X;
		const float MaxX = GripBar.To.X + CVarZSGripGuardReach.GetValueOnGameThread();
		if (bLeftHoldFromSpec && Run > 1.f)
		{
			T = FMath::Clamp((Stats.LeftHand.Location.X - GuardBar.From.X) / Run, 0.f, 1.f);   // (where that gun is really held)
		}
		else if (Run > 1.f && GuardBar.From.X + Run * T > MaxX)
		{
			T = FMath::Clamp((MaxX - GuardBar.From.X) / Run, 0.f, 1.f);
		}
		// (30 Dec, a modern rifle: well out on the handguard, short of its front end, the arm long - it sat back against the
		// magazine with the wrist folded.)
		const bool bModern = GH && FCString::Strncmp(GH->Gun, TEXT("SF"), 2) == 0;
		if (bModern && Run > 1.f)
		{
			const float X = FMath::Min(GuardBar.From.X + Run * CVarZSGripModernAt.GetValueOnAnyThread(), GripBar.To.X + CVarZSGripModernReach.GetValueOnAnyThread() + (FCString::Stricmp(GH->Gun, TEXT("SFShot")) == 0 ? 14.f : 0.f));   // (the shotgun's: on the pump)
			T = FMath::Clamp((X - GuardBar.From.X) / Run, 0.f, 1.f);
		}
		H.Point = FMath::Lerp(GuardBar.From, GuardBar.To, T);
		// (zs.Grip.LeftBack: slid back ALONG the handguard, never past its rear end - straight back in X took the hand off
		// the bar's centre line on a handguard that is not level. A review, 20 Dec.)
		H.Point -= (GuardBar.To - GuardBar.From).GetSafeNormal()
			* FMath::Min(bModern ? 0.f : FMath::Clamp(CVarZSGripLeftBack.GetValueOnGameThread(), 0.f, 20.f), float(FVector::Dist(GuardBar.From, H.Point)));
		// (A support hold set below the handguard - the MG 42's bipod legs, folded back under the barrel jacket: the hand
		// closes on the legs, a bundle about 5 by 3 cm, not on the jacket. A Fable review saw it round the jacket, which
		// is scalding after a belt.)
		if (bLeftHoldFromSpec && Stats.LeftHand.Location.Z < FMath::Min(GuardBar.From.Z, GuardBar.To.Z) - GuardBar.HalfDepth)
		{
			H.Point = FVector(Stats.LeftHand.Location.X, 0.f, Stats.LeftHand.Location.Z);
			H.A = 2.4f;
			H.B = 1.6f;
		}
		float UpDeg = CVarZSGripGuardAngle.GetValueOnGameThread();
		if (GH && GH->LeftHold[2] > 0.f)
		{
			// (The folded bipod legs where the mesh has them, the palm under them: the listed place was a fist in the air 5 cm below.)
			H.Point = FVector(GH->LeftHold[0], bTrue ? GuardBar.From.Y : 0.f, GH->LeftHold[1]);
			H.A = GH->LeftHold[2];
			H.B = GH->LeftHold[3];
			if (GH->LeftHold[4] > 0.f) { UpDeg = GH->LeftHold[4]; }
		}
		if (UnderX > 0.f)
		{
			// (Behind the hand stop, or round the angled grip: where that sits, and as deep as the two together.)
			H.Point.X = UnderX;
			H.Point.Z -= UnderDrop * 0.5f;
			H.B += UnderDrop * 0.5f;
		}
		const float Up = FMath::DegreesToRadians(UpDeg);
		H.Palm = Square(FVector(0.f, FMath::Cos(Up), FMath::Sin(Up)), H.Axis);
		FVector Round = FVector::CrossProduct(H.Axis, H.Palm).GetSafeNormal();
		if (Round.Z > 0.f)
		{
			Round = -Round;   // under the bar, not over it
		}
		const float Fwd = FMath::DegreesToRadians(CVarZSGripGuardTilt.GetValueOnGameThread());
		H.Fingers = (Round * FMath::Cos(Fwd) + H.Axis * FMath::Sin(Fwd)).GetSafeNormal();
		H.Reach = Radius(H, -H.Palm) + (GH && !bTrue ? GH->LeftReach : 0.f);
		H.Along = CVarZSGripLeftAlong.GetValueOnGameThread();
	}
	return true;
}

bool AZSWeaponBase::HasForegrip() const
{
	for (const TCHAR* A : { TEXT("UB_VGRIP"), TEXT("UB_STUBBY"), TEXT("UB_POD") }) { if (Attachments.Contains(FName(A))) { return true; } }
	return false;
}

static TAutoConsoleVariable<int32> CVarZSGripTriggerAlways(TEXT("zs.Grip.TriggerAlways"), 1,
	TEXT("Third-person hands: 1 = the shooting hand's index finger on the trigger always - at the ready, walking, running, aiming, the player, his squad, the enemy and the front end's soldiers (the owner, 20 Dec: \"his fingers are on the trigger always\"); 0 = laid along the receiver until the gun comes up."));

// ---- The period carry and hands, from the Blender reference (round 4, 20 Dec evening) ----
// Tools/Blender/hold_reference.py posed the soldier with each 1947 gun the way the period manuals and photographs show
// (gun-holds-research-2): the right upper arm hanging by the ribs, the forearm about level toward the buckle, the grip
// in that hand at navel height, the butt by the right hip. Measured off it: where the grip sits from the pelvis and how
// the gun is turned, per kind of gun; and how far each hand turns about its palm to keep the wrist straight (the game's
// square-across hold bent the rifle wrist 66 degrees at the carry). zs.Hold.Period 1 puts all of it on (B); 0 is carry F (A).
static TAutoConsoleVariable<int32> CVarZSHoldPeriod(TEXT("zs.Hold.Period"), 0,
	TEXT("1 = the period carry from the Blender reference (B): the long gun's grip placed from the pelvis by kind of gun (zs.Hold.PeriodRifle / SMG / AR / MG), the hands turned about their palms to keep the wrists straight (zs.Grip.PeriodTurn) and the left hand nearer the balance at the carry (zs.Grip.PeriodLeftBack). 0 = carry F, zs.Hold.LowReady (A). Everyone: the player, the squad, the Reich."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodRifle(TEXT("zs.Hold.PeriodRifle"), TEXT("17.5 1.9 -41.3 2 -28 -8"),
	TEXT("zs.Hold.Period, rifles with a stock wrist (Garand, Gewehr 41s) at the low port: the grip (the right palm's point on it) from the right collarbone's root - forward, right, up cm in the facing, at the reference's arm length (58.3 cm shoulder to wrist; scaled to the body's own) - then the gun's pitch, yaw, roll (Blender reference: Garand 15 1.9 -41.2 / 5 -30 -8, G41 20 1.8 -41.4 / -6 -26 -8)."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodSMG(TEXT("zs.Hold.PeriodSMG"), TEXT("17.7 6.8 -44.8 -5 -15 -4"),
	TEXT("zs.Hold.Period, submachine guns at the hip (Blender: Thompson 19 7 -43.4 / 2 -12 -4, MP 40 16.4 6.6 -46.3 / -12 -18 -4): grip from the right collarbone, pitch, yaw, roll."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodAR(TEXT("zs.Hold.PeriodAR"), TEXT("17.1 5.2 -49 -3 -20 -6"),
	TEXT("zs.Hold.Period, the BAR (automatic rifles) at the low port, lower and heavier: grip from the right collarbone, pitch, yaw, roll."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodMG(TEXT("zs.Hold.PeriodMG"), TEXT("20.4 -5.2 -40.2 0 -34 -4"),
	TEXT("zs.Hold.Period, the MG 42 at the hip, the butt by the right hip and trailing, the muzzle across so the left hand reaches the folded bipod (Blender: lower and further right, as the photographs show it, the arm fell 23 cm short of the bipod): grip from the right collarbone, pitch, yaw, roll."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodSprint(TEXT("zs.Hold.PeriodSprint"), TEXT("-1.1 0 6.7 0"),
	TEXT("zs.Hold.Period, running: added to the grip (forward, right, up cm) and the pitch - drawn up tighter under the chest (Blender, from the collarbone: -1 to -2 forward, +6.5 to +7 up on every gun)."));
static TAutoConsoleVariable<FString> CVarZSHoldPeriodCrouch(TEXT("zs.Hold.PeriodCrouch"), TEXT("-6.1 0 4.8"),
	TEXT("zs.Hold.Period, crouched: added to the grip (forward, right, up cm) - drawn in under the leaning chest, over the raised knee (Blender, from the collarbone: -6 forward, +4.5 to +5 up)."));
static TAutoConsoleVariable<FString> CVarZSGripPeriodTurn(TEXT("zs.Grip.PeriodTurn"), TEXT("40 55 -10 35 35 55 -30 20"),
	TEXT("zs.Hold.Period: degrees each hand turns about its palm toward the run of what it holds, to keep the wrist straight - right on a stock wrist carry / aimed, right on a pistol grip carry / aimed, left under a handguard carry / aimed, left round a magazine housing carry / aimed (the Blender search for the least wrist bend: rifle wrist 66 -> 27 degrees at the carry)."));
static TAutoConsoleVariable<FString> CVarZSGripPeriodLeftBack(TEXT("zs.Grip.PeriodLeftBack"), TEXT("6 11"),
	TEXT("zs.Hold.Period, at the carry: cm the left hand sits further back along the handguard, near the balance (period: 22-30 cm ahead of the trigger) - long guns, then automatic rifles and machine guns."));

// (Parsed again only when a setting changes: every soldier reads these every frame.)
static void ZSPeriodFloats(const TAutoConsoleVariable<FString>& Var, float* Out, int32 Num)
{
	struct FCache { FString Last; TArray<float> V; bool bSet = false; };
	static TMap<const void*, FCache> Caches;
	FCache& C = Caches.FindOrAdd(&Var);
	const FString S = Var.GetValueOnAnyThread();
	if (!C.bSet || S != C.Last)
	{
		TArray<FString> Parts;
		S.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		C.V.Reset();
		for (const FString& P : Parts) { C.V.Add(FCString::Atof(*P)); }
		C.Last = S;
		C.bSet = true;
	}
	for (int32 i = 0; i < Num && i < C.V.Num(); ++i) { Out[i] = C.V[i]; }
}

// ---- Round 6 (21 Dec): the stance of each gun - where it hangs, the chest, the lean, the elbow ----
// The owner: "they're not holding the guns correctly ... It's still not correct with the big machine guns ... Even if the
// butt of the gun has to go through their arm or their shoulder, at least they're holding it correctly ... look at the
// hands, joints, elbows, shoulders, chest, torso". Round 5 fixed fingers; the gun itself still sat in front of the belly
// like a tray on every gun, and the MG 42 was held up at the chest. Research (holds-r6-research.md): a heavy gun hangs at
// the right hip, the grip by the hip bone, the butt trailing under the forearm; fired from there the upper arm clamps the
// butt to the ribs (FM 23-15's assault fire for the BAR, the MG 42 the same with the left hand on the folded bipod legs);
// the chest is bladed, left shoulder forward, so the support arm reaches; the body leans back a little against the
// weight at the carry and into the gun when it fires. One row per gun, each a setting (zs.Hold.R6.<Gun>):
//   0-5  the carry: the grip (right palm's point) forward, right, up cm, then the gun's pitch, yaw, roll
//   6    what the carry is measured from: 0 = the round-5 table's carry is kept (this row's first six unused),
//        1 = the pelvis, 2 = the right collarbone's root (scaled by the arm, as round 4's)
//   7-9  up and pointed without its sights: the grip forward, right, up cm from the pelvis (10 = 1) or from the right shoulder joint (10 = 2)
//   10   not down its sights: 1 = fired from the hip / under the arm, 2 = the butt in the shoulder with the head up, 0 = as round 5 (held out in front of the chest)
//   11 12  at the carry: the chest's turn (degrees, + = left shoulder forward), the lean back (degrees)
//   13 14  fired from the hip: the chest's turn, the lean forward into the gun
//   15 16  shouldered: the chest's turn (the blade), added lean forward
//   17 18  the firing elbow drawn back behind the ribs, 0..1: at the carry, fired from the hip
//   19 20  degrees the right hand turns about its palm (the wrist kept straight): at this carry (6 not 0), fired from the hip (10 not 0)
static TAutoConsoleVariable<int32> CVarZSHoldR6(TEXT("zs.Hold.R6"), 1,
	TEXT("Round 6: 1 = each 1947 gun takes its own stance (zs.Hold.R6.<Gun>): heavy guns hang at the right hip and are fired from under the arm, the chest is bladed left shoulder forward, the body leans back against the weight, the firing elbow is drawn back behind the ribs. 0 = the holds as round 5 left them (A). Everyone: the player, the squad, the Reich."));
static TAutoConsoleVariable<FString> CVarZSHoldR6MG42(TEXT("zs.Hold.R6.MG42"), TEXT("3 18 12 -3 -40 -4 1 4 15 16 1 16 3 40 8 0 6 1 1 -10 -10"),
	TEXT("Round 6, the MG 42's stance: carry grip fwd right up, pitch yaw roll, base (0 table, 1 pelvis, 2 collarbone), hip grip fwd right up from the pelvis, hip on, carry twist, carry lean back, hip twist, hip lean forward, aim twist, aim lean, elbow back carry, elbow back hip."));
static TAutoConsoleVariable<FString> CVarZSHoldR6BAR(TEXT("zs.Hold.R6.BAR"), TEXT("9 15 12 2 -36 -6 1 6 16 19 1 8 1 24 4 12 6 0.6 1 -8 0"),
	TEXT("Round 6, the BAR's stance (as zs.Hold.R6.MG42): low port at the belt, the butt by the right hip; fired under the arm (FM 23-15 assault fire) when not down its sights."));
static TAutoConsoleVariable<FString> CVarZSHoldR6Garand(TEXT("zs.Hold.R6.Garand"), TEXT("9 14 12 7 -42 -8 1 28 -4 -2 2 8 0 10 2 12 6 0.6 0 35 55"),
	TEXT("Round 6, the M1 Garand's stance (as zs.Hold.R6.MG42)."));
static TAutoConsoleVariable<FString> CVarZSHoldR6G41(TEXT("zs.Hold.R6.G41"), TEXT("9 14 12 4 -42 -8 1 28 -4 -2 2 8 0 10 2 12 6 0.6 0 60 60"),
	TEXT("Round 6, the Gewehr 41's stance (as zs.Hold.R6.MG42)."));
static TAutoConsoleVariable<FString> CVarZSHoldR6G41B(TEXT("zs.Hold.R6.G41B"), TEXT("9 14 12 4 -42 -8 1 28 -4 -2 2 8 0 10 2 12 6 0.6 0 60 60"),
	TEXT("Round 6, the Gewehr 41 B's stance (as zs.Hold.R6.MG42)."));
static TAutoConsoleVariable<FString> CVarZSHoldR6Thompson(TEXT("zs.Hold.R6.Thompson"), TEXT("10 13 13 2 -32 -4 1 6 18 15 1 6 0 16 4 10 6 0.6 1 -8 -8"),
	TEXT("Round 6, the Thompson's stance (as zs.Hold.R6.MG42)."));
static TAutoConsoleVariable<FString> CVarZSHoldR6MP40(TEXT("zs.Hold.R6.MP40"), TEXT("12 11 13 0 -34 -4 1 6 18 15 1 8 0 16 4 10 6 0.6 1 -5 -8"),
	TEXT("Round 6, the MP 40's stance (as zs.Hold.R6.MG42)."));
static TAutoConsoleVariable<FString> CVarZSHoldR6Sprint(TEXT("zs.Hold.R6Sprint"), TEXT("5 0 3 0"),
	TEXT("Round 6: running, a gun carried from the hips comes this far forward, right and up (cm) and pitches this much (degrees) - out in front of the ribs, so the firing elbow does not kick up behind the back."));
static TAutoConsoleVariable<float> CVarZSHoldR6LeftBack(TEXT("zs.Hold.R6LeftBack"), 11.f,
	TEXT("Round 6: at the carry, cm the support hand sits further back along the handguard than aimed, near the balance, so that arm hangs bent (about 90 to 100 degrees at the elbow) instead of locked out. Not on a magazine housing or the MG 42's bipod legs."));
static TAutoConsoleVariable<FString> CVarZSHoldR6Crouch(TEXT("zs.Hold.R6Crouch"), TEXT("8 -3 16"),
	TEXT("Round 6: crouched, a gun carried from the hips (zs.Hold.R6.<Gun>, number 6 = 1) comes this far forward, right and up (cm), over the raised knee instead of into the thigh."));
static TAutoConsoleVariable<FString> CVarZSHoldPosture(TEXT("zs.Hold.Posture"), TEXT("0.85 0.4 0.5 0.5 0.5"),
	TEXT("Round 6: how far the back, neck and shoulders are straightened from the aiming clip's hunch to how he stands, 0..1: at rest and walking, sprinting, crouched, shouldered, fired from under the arm (0 0 0 0 0 = as the clip has them)."));
static TAutoConsoleVariable<int32> CVarZSHoldR6Log(TEXT("zs.Hold.R6Log"), 0,
	TEXT("Dev: 1 = log once a second the player's gun stance (the grip from the pelvis and from the right shoulder, the right and left wrists from their shoulders, the chest's turn)."));

static constexpr int32 ZSR6Num = 21;
/** This gun's round-6 row into Out; false when the gun has none or zs.Hold.R6 is 0. */
static bool ZSHoldR6Row(const AZSWeaponBase* W, float (&Out)[ZSR6Num])
{
	if (!W || !W->GunHold || CVarZSHoldR6.GetValueOnAnyThread() == 0 || W->Stats.WeaponClass == EZSWeaponClass::Pistol)
	{
		return false;
	}
	const TCHAR* G = W->GunHold->Gun;
	const TAutoConsoleVariable<FString>* Var = FCString::Stricmp(G, TEXT("MG42")) == 0 ? &CVarZSHoldR6MG42 : FCString::Stricmp(G, TEXT("BAR")) == 0 ? &CVarZSHoldR6BAR
		: FCString::Stricmp(G, TEXT("Garand")) == 0 ? &CVarZSHoldR6Garand : FCString::Stricmp(G, TEXT("G41")) == 0 ? &CVarZSHoldR6G41
		: FCString::Stricmp(G, TEXT("G41B")) == 0 ? &CVarZSHoldR6G41B : FCString::Stricmp(G, TEXT("Thompson")) == 0 ? &CVarZSHoldR6Thompson
		: FCString::Stricmp(G, TEXT("MP40")) == 0 ? &CVarZSHoldR6MP40 : nullptr;
	if (!Var)
	{
		return false;
	}
	for (float& V : Out) { V = 0.f; }
	ZSPeriodFloats(*Var, Out, ZSR6Num);
	return true;
}

void ZSHoldR6Stance(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, const FRotator& AimRot, float Aim, float Hip, float Sprint, FVector& Local, float& ForwardLean)
{
	// (Game thread, once a frame for each body holding a gun, after the carry and the shouldered place are blended into
	// Local - the gun's cheek point from the head, in the body's facing. Hip: how far the gun is up and pointed without
	// its sights. A gun fired from the hip goes there instead of to the shoulder; the chest, lean and elbow for
	// FillBodyHandIK are left on the gun.)
	if (!W)
	{
		return;
	}
	W->HoldTwist = W->HoldBackLean = W->HoldElbowBack = W->HoldPosture = W->HoldRest = 0.f;
	W->bHoldRightTurn = false;
	if (ZSSealHold::Stance(W, Aim, Sprint))
	{
		return;
	}
	float V[ZSR6Num];
	if (!Body || !ZSHoldR6Row(W, V) || !Body->DoesSocketExist(TEXT("pelvis")) || !Body->DoesSocketExist(TEXT("head")))
	{
		return;
	}
	Aim = FMath::Clamp(Aim, 0.f, 1.f);
	Sprint = FMath::Clamp(Sprint, 0.f, 1.f);
	const int32 Mode = FMath::RoundToInt(V[10]);   // (1 = under the arm, the grip from the pelvis; 2 = butt in the shoulder, head up, the grip from the right shoulder joint)
	const TCHAR* HipBase = (Mode == 2 && Body->DoesSocketExist(TEXT("upperarm_r"))) ? TEXT("upperarm_r") : TEXT("pelvis");
	const float K = Mode > 0 ? FMath::Clamp(Hip, 0.f, 1.f) : 0.f;
	if (K > 0.001f)
	{
		FZSGripHold R, L;
		if (W->MakeHolds(R, L))
		{
			const FRotator Yaw(0.f, BodyYawDeg, 0.f);
			const FVector GripFromHead = Yaw.UnrotateVector(Body->GetSocketLocation(HipBase) - Body->GetSocketLocation(TEXT("head"))) + FVector(V[7], V[8], V[9]);
			const FRotator Rel(FRotator::NormalizeAxis(AimRot.Pitch), FRotator::NormalizeAxis(AimRot.Yaw - BodyYawDeg), 0.f);
			Local = FMath::Lerp(Local, GripFromHead + Rel.RotateVector(W->TPEyeAnchor - R.Point), K);
		}
		ForwardLean = FMath::Lerp(ForwardLean, V[14], K);
	}
	const float Up = FMath::Max(Aim - K, 0.f);                       // (at the shoulder)
	const float Carry = (1.f - Aim) * (1.f - 0.6f * Sprint);
	W->HoldTwist = V[11] * Carry + V[13] * K + V[15] * Up;
	W->HoldBackLean = V[12] * Carry * (1.f - Sprint) - V[16] * Up;
	W->HoldElbowBack = FMath::Clamp(V[17] * (1.f - Aim) + V[18] * K, 0.f, 1.f);
	{
		// (Main: the straight back, zs.Hold.Posture - most of it at rest and walking, less bent low, running or over the gun.)
		float Po[5] = { 0.85f, 0.4f, 0.5f, 0.5f, 0.5f };
		ZSPeriodFloats(CVarZSHoldPosture, Po, 5);
		const ACharacter* Man = Cast<ACharacter>(Body->GetOwner());
		const float Rest = FMath::Lerp(Man && Man->bIsCrouched ? Po[2] : Po[0], Po[1], Sprint);
		W->HoldPosture = FMath::Clamp(FMath::Lerp(Rest, FMath::Min(Rest, FMath::Lerp(Po[3], Po[4], Mode == 1 ? K : 0.f)), Aim), 0.f, 1.f);
		W->HoldRest = 1.f - 0.5f * Aim;   // (the hips forward and the legs straight, zs.Stance.Rest: half of it over the sights or fired from under the arm)
	}
	// (The right hand's turn about its palm - the wrist kept straight - for where the gun is now: the table's turns were
	// solved for round 5's carry and for the shoulder only.)
	if (W->GunHold && (V[6] > 0.5f || Mode > 0))
	{
		const float CarryTurn = V[6] > 0.5f ? V[19] : W->GunHold->RightTurn[0];
		const float UpTurn = (K + Up) > 0.001f ? (V[20] * K + W->GunHold->RightTurn[1] * Up) / (K + Up) : W->GunHold->RightTurn[1];
		W->HoldRightTurn = FMath::Lerp(CarryTurn, UpTurn, Aim);
		W->bHoldRightTurn = true;
	}
	if (CVarZSHoldR6Log.GetValueOnGameThread() != 0 && Body->GetOwner() && Body->GetOwner()->IsA<APawn>() && static_cast<const APawn*>(Body->GetOwner())->IsPlayerControlled())
	{
		static double LastLog = 0.0;
		const double NowS = FPlatformTime::Seconds();
		if (NowS - LastLog > 1.0 && Body->DoesSocketExist(TEXT("hand_r")) && Body->DoesSocketExist(TEXT("upperarm_r")))
		{
			LastLog = NowS;
			const FRotator Yaw(0.f, BodyYawDeg, 0.f);
			auto Rel = [&](const TCHAR* A, const TCHAR* B) { return Yaw.UnrotateVector(Body->GetSocketLocation(A) - Body->GetSocketLocation(B)); };
			auto Bend = [&](const TCHAR* Fore, const TCHAR* Hand, const TCHAR* Knuckle)   // (degrees between the forearm's line and the hand's)
			{
				if (!Body->DoesSocketExist(Fore) || !Body->DoesSocketExist(Knuckle)) { return -1.f; }
				const FVector A = (Body->GetSocketLocation(Hand) - Body->GetSocketLocation(Fore)).GetSafeNormal();
				const FVector B = (Body->GetSocketLocation(Knuckle) - Body->GetSocketLocation(Hand)).GetSafeNormal();
				return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(A, B)), -1.f, 1.f)));
			};
			UE_LOG(LogZS, Log, TEXT("Hold R6 %s: aim %.2f hip %.2f; wrists bent R %.0f L %.0f, turn %.0f; chest %.0f, lean back %.0f fwd %.0f; right wrist from pelvis %s, from its shoulder %s (%.1f cm); left wrist from its shoulder %s (%.1f cm); elbow back %.2f, sprint %.2f."),
				W->GunHold ? W->GunHold->Gun : TEXT("?"), Aim, K, Bend(TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("middle_01_r")),
				Bend(TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("middle_01_l")), W->bHoldRightTurn ? W->HoldRightTurn : 0.f, W->HoldTwist, W->HoldBackLean, ForwardLean,
				*Rel(TEXT("hand_r"), TEXT("pelvis")).ToCompactString(),
				*Rel(TEXT("hand_r"), TEXT("upperarm_r")).ToCompactString(), Rel(TEXT("hand_r"), TEXT("upperarm_r")).Size(),
				*Rel(TEXT("hand_l"), TEXT("upperarm_l")).ToCompactString(), Rel(TEXT("hand_l"), TEXT("upperarm_l")).Size(),
				W->HoldElbowBack, Sprint);
			// (Round 6, main: the spine and the elbows as numbers - each joint forward, right and up from the pelvis - so a
			// crooked back or an arm folded the wrong way shows in the log, not only in a picture somebody has to look at.)
			FString Spine;
			for (const TCHAR* J : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head") })
			{
				if (Body->DoesSocketExist(J)) { const FVector P = Rel(J, TEXT("pelvis")); Spine += FString::Printf(TEXT(" %s (%.1f %.1f %.1f)"), J, P.X, P.Y, P.Z); }
			}
			auto At = [&Rel](const TCHAR* A, const TCHAR* B) { const FVector P = Rel(A, B); return FString::Printf(TEXT("(%.0f %.0f %.0f)"), P.X, P.Y, P.Z); };
			const FRotator Pel = (Yaw.Quaternion().Inverse() * Body->GetSocketQuaternion(TEXT("pelvis"))).Rotator();
			UE_LOG(LogZS, Log, TEXT("Hold body %s: forward, right, up from the pelvis:%s; shoulders L %s R %s; from its shoulder: elbow L %s hand L %s, elbow R %s hand R %s; pelvis turned %s."),
				W->GunHold ? W->GunHold->Gun : TEXT("?"), *Spine, *At(TEXT("upperarm_l"), TEXT("pelvis")), *At(TEXT("upperarm_r"), TEXT("pelvis")),
				*At(TEXT("lowerarm_l"), TEXT("upperarm_l")), *At(TEXT("hand_l"), TEXT("upperarm_l")), *At(TEXT("lowerarm_r"), TEXT("upperarm_r")), *At(TEXT("hand_r"), TEXT("upperarm_r")), *Pel.ToCompactString());
		}
	}
}

bool ZSPeriodCarry(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, float Crouch, float (&LR)[6], float (&SP)[6])
{
	// (The raid's guns: each its own way, ZSSealHoldTable.inl.)
	if (ZSSealHold::Carry(W, Body, BodyYawDeg, Crouch, LR, SP))
	{
		return true;
	}
	// (Round 5: with zs.Hold.PerGun the gun's own row of the table gives the carry; the guns in zs.Hold.PerGunCarry take it
	// even with zs.Hold.Period 0.)
	const FZSGunHold* GH = (W && W->GunHold && CVarZSHoldPerGun.GetValueOnGameThread() != 0) ? W->GunHold : nullptr;
	bool bOwnCarry = false;
	if (GH)
	{
		static FString LastList;
		static TArray<FString> Names;
		const FString List = CVarZSHoldPerGunCarry.GetValueOnGameThread();
		if (List != LastList) { LastList = List; Names.Reset(); List.Replace(TEXT(","), TEXT(" ")).ParseIntoArrayWS(Names); }
		for (const FString& N : Names) { bOwnCarry |= N.Equals(GH->Gun, ESearchCase::IgnoreCase); }
	}
	// (Round 6, zs.Hold.R6: a gun whose stance row gives its own carry - from the pelvis: the heavy guns at the hip - takes it.)
	float R6[ZSR6Num];
	const int32 R6Base = ZSHoldR6Row(W, R6) ? FMath::RoundToInt(R6[6]) : 0;
	bOwnCarry |= R6Base != 0;
	if (!W || !Body || (CVarZSHoldPeriod.GetValueOnGameThread() == 0 && !bOwnCarry) || W->Stats.WeaponClass == EZSWeaponClass::Pistol
		|| !Body->DoesSocketExist(TEXT("clavicle_r")) || !Body->DoesSocketExist(TEXT("head"))
		|| !Body->DoesSocketExist(TEXT("upperarm_r")) || !Body->DoesSocketExist(TEXT("lowerarm_r")) || !Body->DoesSocketExist(TEXT("hand_r")))
	{
		return false;
	}
	FZSGripHold R, L;
	if (!W->MakeHolds(R, L))
	{
		return false;
	}
	const EZSWeaponClass C = W->Stats.WeaponClass;
	float G[6] = { 17.5f, 1.9f, -41.3f, 2.f, -28.f, -8.f };
	ZSPeriodFloats(C == EZSWeaponClass::LMG ? CVarZSHoldPeriodMG : C == EZSWeaponClass::AssaultRifle ? CVarZSHoldPeriodAR
		: C == EZSWeaponClass::SMG ? CVarZSHoldPeriodSMG : CVarZSHoldPeriodRifle, G, 6);
	if (GH)
	{
		for (int32 i = 0; i < 6; ++i) { G[i] = GH->Carry[i]; }
	}
	if (R6Base != 0)
	{
		for (int32 i = 0; i < 6; ++i) { G[i] = R6[i]; }
	}
	float Spr[4] = { -1.1f, 0.f, 6.7f, 0.f };
	ZSPeriodFloats(CVarZSHoldPeriodSprint, Spr, 4);
	float Cr[3] = { -6.1f, 0.f, 4.8f };
	ZSPeriodFloats(CVarZSHoldPeriodCrouch, Cr, 3);
	const FRotator Yaw(0.f, BodyYawDeg, 0.f);
	// (From the right collarbone's root, not the pelvis: the arm hangs from the shoulder girdle, so placed from it the elbow
	// and the forearm keep the reference's angles whatever the stance's lean - from the pelvis the game's forward-leaning
	// idle had the forearm level and the gun held out in front. Scaled by the body's arm against the reference's 58.3 cm.)
	const FVector Head = Body->GetSocketLocation(TEXT("head"));
	const bool bFromPelvis = R6Base == 1 && Body->DoesSocketExist(TEXT("pelvis"));   // (round 6: the gun hangs at the hip, wherever the chest leans)
	const FVector BaseFromHead = Yaw.UnrotateVector(Body->GetSocketLocation(bFromPelvis ? TEXT("pelvis") : TEXT("clavicle_r")) - Head);
	const float Arm = FVector::Dist(Body->GetSocketLocation(TEXT("upperarm_r")), Body->GetSocketLocation(TEXT("lowerarm_r")))
		+ FVector::Dist(Body->GetSocketLocation(TEXT("lowerarm_r")), Body->GetSocketLocation(TEXT("hand_r")));
	const float K = bFromPelvis ? 1.f : FMath::Clamp(Arm / 58.3f, 0.8f, 1.5f);
	if (bFromPelvis)
	{
		Cr[0] = 8.f; Cr[1] = -3.f; Cr[2] = 16.f;
		ZSPeriodFloats(CVarZSHoldR6Crouch, Cr, 3);
		Spr[0] = 5.f; Spr[1] = 0.f; Spr[2] = 3.f; Spr[3] = 0.f;
		ZSPeriodFloats(CVarZSHoldR6Sprint, Spr, 4);
	}
	{
		static const IConsoleVariable* ReachLog = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Grip.ReachLog"));
		static double LastBodyLog = 0.0;
		const double NowS = FPlatformTime::Seconds();
		if (ReachLog && ReachLog->GetInt() >= 2 && NowS - LastBodyLog > 1.0)
		{
			LastBodyLog = NowS;
			UE_LOG(LogZS, Log, TEXT("Period carry: %s arm %.1f cm (x%.2f); collarbone from head %s, pelvis from head %s, shoulder from head %s."),
				*GetNameSafe(Body->GetOwner()), Arm, K, *BaseFromHead.ToCompactString(),
				*Yaw.UnrotateVector(Body->GetSocketLocation(TEXT("pelvis")) - Head).ToCompactString(),
				*Yaw.UnrotateVector(Body->GetSocketLocation(TEXT("upperarm_r")) - Head).ToCompactString());
		}
	}
	// The callers place the gun's cheek point (TPEyeAnchor) from the head: from the grip's place, through the gun.
	const FVector EyeFromGrip = W->TPEyeAnchor - R.Point;
	const FVector Grip = (FVector(G[0], G[1], G[2]) + FVector(Cr[0], Cr[1], Cr[2]) * FMath::Clamp(Crouch, 0.f, 1.f)) * K;
	auto Fill = [&](float (&Out)[6], const FVector& At, float Pitch)
	{
		const FVector S = BaseFromHead + At + FRotator(Pitch, G[4], G[5]).RotateVector(EyeFromGrip);
		Out[0] = S.X; Out[1] = S.Y; Out[2] = S.Z; Out[3] = Pitch; Out[4] = G[4]; Out[5] = G[5];
	};
	Fill(LR, Grip, G[3]);
	Fill(SP, Grip + FVector(Spr[0], Spr[1], Spr[2]) * K, G[3] + Spr[3]);
	return true;
}

static TAutoConsoleVariable<int32> CVarZSGripBlade(TEXT("zs.Grip.Blade"), 1,
	TEXT("31 Dec: 1 = aiming, the shooting finger goes to the gun's own trigger (ZSGunTriggers.inl) and the hand settles on the grip where it reaches; 0 = the fixed hook of zs.Grip.TriggerBend."));

void AZSWeaponBase::FillBodyHandIK(FZSBodyHandIK& IK, const FTransform& WeaponToWorld, const FTransform& BodyXf, float HandLength, float Trigger) const
{
	const FQuat GunQ = WeaponToWorld.GetRotation();
	auto Dir = [&](const FVector& V) { return BodyXf.InverseTransformVectorNoScale(GunQ.RotateVector(V)); };
	auto At = [&](const FVector& P) { return BodyXf.InverseTransformPosition(WeaponToWorld.TransformPosition(P)); };
	IK.Gun = BodyXf.InverseTransformRotation(GunQ);
	IK.bHasGun = true;
	IK.Right = At(TPRightGrip);
	IK.Left = At(TPLeftGrip);
	IK.RightFingers = Dir(TPRightFingers);
	IK.RightPalm = Dir(TPRightPalm);
	IK.LeftFingers = Dir(TPLeftFingers);
	IK.LeftPalm = Dir(TPLeftPalm);
	IK.RightCurl = TPRightCurl;
	IK.LeftCurl = TPLeftCurl;
	IK.Trigger = CVarZSGripTriggerAlways.GetValueOnAnyThread() != 0 ? 1.f : FMath::Clamp(Trigger, 0.f, 1.f);
	// (Round 6: the chest's turn, the lean back and the elbow drawn back that ZSHoldR6Stance left on the gun this frame.)
	IK.TorsoTwist = HoldTwist;
	IK.BackLean = HoldBackLean;
	IK.ElbowBack = HoldElbowBack;
	IK.Posture = HoldPosture;
	IK.Rest = HoldRest;

	static const IConsoleVariable* WrapVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Grip.Wrap"));
	FZSGripHold R, L;
	if ((WrapVar && WrapVar->GetInt() == 0) || !MakeHolds(R, L))
	{
		return;
	}
	// (zs.Hold.Period: each hand turned about its palm toward the run of the bar - the grip lies across the palm on a
	// slant, as real hands hold it - so the wrist stays in line with the forearm; at the carry the left hand nearer the
	// balance. Blended from the carry to the aim by Trigger, the gun coming up.)
	// (Round 5, zs.Hold.PerGun: the same turns and the carry's hand place from the gun's own row, whatever zs.Hold.Period is.)
	const FZSGunHold* GH = (GunHold && CVarZSHoldPerGun.GetValueOnAnyThread() != 0 && Stats.WeaponClass != EZSWeaponClass::Pistol) ? GunHold : nullptr;
	const bool bHousingHold = ForeGripBar.IsSet() && (bForeGripFixed || HasForegrip());
	if ((CVarZSHoldPeriod.GetValueOnAnyThread() != 0 || GH) && Stats.WeaponClass != EZSWeaponClass::Pistol)
	{
		const float Up = FMath::Clamp(Trigger, 0.f, 1.f);
		float T[8] = { 40.f, 55.f, -10.f, 35.f, 35.f, 55.f, -30.f, 20.f };
		ZSPeriodFloats(CVarZSGripPeriodTurn, T, 8);
		float Back[2] = { 6.f, 11.f };
		ZSPeriodFloats(CVarZSGripPeriodLeftBack, Back, 2);
		auto Turn = [](FZSGripHold& H, float Deg, bool bRight)
		{
			FVector UpBar = (H.Axis - H.Palm * FVector::DotProduct(H.Axis, H.Palm)).GetSafeNormal();
			if (UpBar.IsNearlyZero())
			{
				return;
			}
			if (bRight ? UpBar.Z < 0.f : UpBar.X < 0.f)
			{
				UpBar = -UpBar;   // (right: up the grip; left: toward the muzzle)
			}
			const float A = FMath::DegreesToRadians(FMath::Clamp(Deg, -80.f, 80.f));
			H.Fingers = (H.Fingers * FMath::Cos(A) + UpBar * FMath::Sin(A)).GetSafeNormal();
		};
		const bool bStock = R.Axis.Z < 0.65f;   // (a rifle's raked stock wrist, as MakeHolds tells it)
		const bool bHousing = bHousingHold;
		Turn(R, (GH && bHoldRightTurn) ? HoldRightTurn : GH ? FMath::Lerp(GH->RightTurn[0], GH->RightTurn[1], Up) : FMath::Lerp(bStock ? T[0] : T[2], bStock ? T[1] : T[3], Up), true);
		const bool bPeriodOn = CVarZSHoldPeriod.GetValueOnAnyThread() != 0;
		const bool bLeftRow = GH && CVarZSHoldPerGunLeft.GetValueOnAnyThread() != 0 && (!bHousing || bForeGripFixed);   // (a foregrip bolted on: not the hold the row was made for)
		if (bLeftRow || bPeriodOn)
		{
			Turn(L, bLeftRow ? FMath::Lerp(GH->LeftTurn[0], GH->LeftTurn[1], Up) : FMath::Lerp(bHousing ? T[6] : T[4], bHousing ? T[7] : T[5], Up), false);
		}
		if (!bHousing && GuardBar.IsSet() && (bLeftRow || bPeriodOn))   // (the MG 42's bipod hold too: back along the legs)
		{
			const bool bHeavy = Stats.WeaponClass == EZSWeaponClass::AssaultRifle || Stats.WeaponClass == EZSWeaponClass::LMG;
			const float Cm = FMath::Clamp(bLeftRow ? GH->LeftBack : (bHeavy ? Back[1] : Back[0]), 0.f, 20.f) * (1.f - Up);
			L.Point -= L.Axis * FMath::Min(Cm, float(FVector::Dist(GuardBar.From, L.Point)));   // (never behind the handguard's start)
		}
		else if (!bHousing && GuardBar.IsSet() && GH && FCString::Strncmp(GH->Gun, TEXT("SF"), 2) == 0 && GH->LeftHold[2] <= 0.f)
		{
			const float Cm = FMath::Clamp(CVarZSGripModernBack.GetValueOnAnyThread(), 0.f, 25.f) * (1.f - Up);
			L.Point -= L.Axis * FMath::Min(Cm, float(FVector::Dist(GuardBar.From, L.Point)));
		}
		else if (!bHousing && GuardBar.IsSet() && bHoldRightTurn && !(GH && GH->LeftHold[2] > 0.f))
		{
			const float Cm = FMath::Clamp(CVarZSHoldR6LeftBack.GetValueOnAnyThread(), 0.f, 25.f) * (1.f - Up);
			L.Point -= L.Axis * FMath::Min(Cm, float(FVector::Dist(GuardBar.From, L.Point)));
		}
	}
	auto Put = [&](const FZSGripHold& H, FVector& OutWrist, FVector& OutFingers, FVector& OutPalm, FZSHandWrap& OutWrap)
	{
		OutWrist = At(H.Wrist(HandLength));
		OutFingers = Dir(H.Fingers);
		OutPalm = Dir(H.Palm);
		OutWrap.Point = At(H.Point);
		OutWrap.Axis = Dir(H.Axis);
		OutWrap.Across = Dir(H.Across);
		OutWrap.A = H.A;
		OutWrap.B = H.B;
		OutWrap.Round = H.Round;
		OutWrap.Alpha = 1.f;
	};
	Put(R, IK.Right, IK.RightFingers, IK.RightPalm, IK.RightWrap);
	Put(L, IK.Left, IK.LeftFingers, IK.LeftPalm, IK.LeftWrap);
	// (Round 5: the fingers as posed in Blender on this gun, between the carry's and the aimed pose; and how far the
	// support hand may come back along the handguard when the arm cannot reach it - on the bipod legs or a housing, only
	// as far as there is something to hold.)
	if (GH && HandPose && CVarZSGripPose.GetValueOnAnyThread() != 0 && !(bTrueBars && CVarZSGripTrue.GetValueOnAnyThread() != 0))
	{
		IK.Pose = HandPose;
		IK.bPoseLeft = CVarZSHoldPerGunLeft.GetValueOnAnyThread() != 0 && (!bHousingHold || bForeGripFixed);
		IK.PoseAim = FMath::Clamp(Trigger, 0.f, 1.f);
	}
	IK.RightFit = bTrueBars && ZSSealHold::Has(this) ? 1 : 0;
	if (bTriggerAt && CVarZSGripBlade.GetValueOnAnyThread() != 0)
	{
		// (Aiming, the pad of his pointing finger is on the trigger, and the hand sits as low on the grip as that takes.)
		IK.TriggerPoint = At(TriggerAt);
		IK.OnTrigger = FMath::Clamp(Trigger, 0.f, 1.f);
		IK.HandLen = HandLength;
		if (Stats.WeaponClass == EZSWeaponClass::Pistol && ZSSealHold::Has(this)) { IK.RightFit = 1; }
	}
	IK.bThumbsForward = Stats.WeaponClass == EZSWeaponClass::Pistol && ZSSealHold::Has(this);
	IK.LeftFit = Stats.WeaponClass == EZSWeaponClass::Pistol ? 0 : (bHousingHold ? 2 : (GuardBar.IsSet() ? 1 : 0));
	if (Stats.WeaponClass != EZSWeaponClass::Pistol && !bHousingHold && GuardBar.IsSet())
	{
		const float Room = (GH && GH->LeftHold[2] > 0.f) ? 3.f * FMath::Clamp(Trigger, 0.f, 1.f) : float(FVector::Dist(GuardBar.From, L.Point));
		IK.LeftSlideMax = FMath::Min(FMath::Clamp(CVarZSGripLeftSlide.GetValueOnAnyThread(), 0.f, 25.f), Room);
	}

#if ENABLE_DRAW_DEBUG
	if (CVarZSGripDebug.GetValueOnGameThread() != 0 && GetWorld())
	{
		for (const FZSGripHold* H : { &R, &L })
		{
			const FVector E2 = FVector::CrossProduct(H->Axis, H->Across).GetSafeNormal();
			for (const float Along : { -2.f, 0.f, 2.f })
			{
				FVector Prev;
				for (int32 k = 0; k <= 16; ++k)
				{
					const float A = 2.f * PI * k / 16.f;
					const FVector P = WeaponToWorld.TransformPosition(H->Point + H->Axis * Along + H->Across * (H->A * FMath::Cos(A)) + E2 * (H->B * FMath::Sin(A)));
					if (k > 0) { DrawDebugLine(GetWorld(), Prev, P, FColor::Green, false, -1.f, SDPG_Foreground, 0.f); }
					Prev = P;
				}
			}
			const FVector W = WeaponToWorld.TransformPosition(H->Wrist(HandLength));
			DrawDebugPoint(GetWorld(), W, 6.f, FColor::Red, false, -1.f, SDPG_Foreground);
			DrawDebugLine(GetWorld(), W, WeaponToWorld.TransformPosition(H->Wrist(HandLength) + H->Fingers * HandLength), FColor::Red, false, -1.f, SDPG_Foreground, 0.f);
			DrawDebugLine(GetWorld(), WeaponToWorld.TransformPosition(H->Point), WeaponToWorld.TransformPosition(H->Point - H->Palm * 4.f), FColor::Blue, false, -1.f, SDPG_Foreground, 0.f);
		}
	}
#endif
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

void AZSWeaponBase::PlayShotEffects(bool bAimed, float Loudness)
{
	if (!bAnimated)
	{
		return;
	}
	if (Loaded.FireSounds.Num() > 0 && Loudness > 0.f)   // (0: the mission played the shot itself)
	{
		USoundBase* Sound = Loaded.FireSounds[FMath::RandRange(0, Loaded.FireSounds.Num() - 1)];
		// (The mission: the Gun Sounds pack's recording for this class of gun.)
		if (ZSRaidGunFX::SoundsOn(this))
		{
			if (USoundBase* Pack = ZSRaidGunFX::Shot(Stats.WeaponClass)) { Sound = Pack; }
		}
		UGameplayStatics::SpawnSoundAttached(Sound, WeaponMesh, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			Loudness, FMath::FRandRange(0.97f, 1.03f));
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

float AZSWeaponBase::GetButtX() const
{
	if (ButtX > 0.5f)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
		float X = 0.f;
		const FTransform ToGun = GetActorTransform().Inverse();
		for (const UStaticMeshComponent* M : Meshes)
		{
			if (M && M->GetStaticMesh() && M->IsVisible()) { X = FMath::Min(X, float(M->GetStaticMesh()->GetBoundingBox().TransformBy(M->GetComponentTransform() * ToGun).Min.X)); }
		}
		if (X > -10.f) { return X; }   // (its meshes are not on it yet)
		ButtX = X;
	}
	return ButtX;
}
