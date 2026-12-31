#include "Bunker/ZSStation.h"
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Profile/ZSProfileTypes.h"
#include "Profile/ZSSaveGame.h"
#include "Core/ZSGearCatalog.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequence.h"
#include "Core/ZSCharacterCatalog.h"
#include "Player/ZSBodyGlovesComponent.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealMenus.h"

namespace
{
	UStaticMesh* Mesh(const TCHAR* Path) { return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }
	UMaterialInterface* Mat(const TCHAR* Path) { return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }

	/** A worn-metal material from the owner's industrial kit if it's there, else our paint in a flat colour. */
	UMaterialInterface* KitOrPaint(UObject* Outer, const TCHAR* KitPath, const FLinearColor& Fallback, float Emissive = 0.f)
	{
		if (Emissive <= 0.f)
		{
			if (UMaterialInterface* Kit = Mat(KitPath))
			{
				return Kit;
			}
		}
		UMaterialInterface* Paint = Mat(TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"));
		if (!Paint)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, Outer);
		MID->SetVectorParameterValue(TEXT("Color"), Fallback);
		MID->SetScalarParameterValue(TEXT("Emissive"), Emissive);
		return MID;
	}
	const TCHAR* Rust = TEXT("/Game/IndustrialKit/SM_Ceiling_Beams_2x2/Materials/M_Rust_Heavy.M_Rust_Heavy");
	const TCHAR* Steel = TEXT("/Game/IndustrialKit/SM_Floor_TreadPlate_2x2/Materials/M_Steel_Worn.M_Steel_Worn");
	const TCHAR* Tread = TEXT("/Game/IndustrialKit/SM_Floor_TreadPlate_2x2/Materials/M_Tread_Plate.M_Tread_Plate");
	const TCHAR* Corrugated = TEXT("/Game/IndustrialKit/SM_Wall_Corrugated_2x3/Materials/M_Corrugated_Metal.M_Corrugated_Metal");

	/** The owner's Hong Kong city pack (market stalls, tables, clothes racks): what the camp's stations are built from. */
	UStaticMesh* HK(const TCHAR* Rel)
	{
		const FString Name = FPaths::GetBaseFilename(Rel);
		return Mesh(*FString::Printf(TEXT("/Game/CityCore_HongKong/Models/%s.%s"), Rel, *Name));
	}

	constexpr float FloorZ = -50.f;   // the station's root sits 50 cm above the roof

	/** Lays a weapon part flat on a table: of the three right-angle orientations, the one whose height is smallest. */
	FRotator LayFlat(const UStaticMesh* M, float Yaw)
	{
		FRotator Best(0.f, Yaw, 0.f);
		if (!M)
		{
			return Best;
		}
		float BestZ = BIG_NUMBER;
		for (const FRotator& R : { FRotator(0.f, 0.f, 0.f), FRotator(0.f, 0.f, 90.f), FRotator(90.f, 0.f, 0.f) })
		{
			const float Z = M->GetBoundingBox().TransformBy(FTransform(R)).GetSize().Z;
			if (Z < BestZ - 0.5f)
			{
				BestZ = Z;
				Best = (FRotator(0.f, Yaw, 0.f).Quaternion() * R.Quaternion()).Rotator();
			}
		}
		return Best;
	}

	/**
	 * Puts Mesh on C standing on the floor at At (XY), turned by Yaw. Uniform: scaled by the tightest of the Box axes
	 * that are > 0. Otherwise stretched to Box exactly (tables). Returns the top's height (relative Z).
	 */
	float Fit(UStaticMeshComponent* C, UStaticMesh* M, const FVector& Box, bool bUniform, const FVector2D& At = FVector2D::ZeroVector, float Yaw = 0.f, float BaseZ = FloorZ)
	{
		C->EmptyOverrideMaterials();
		C->SetStaticMesh(M);
		if (!M)
		{
			return BaseZ;
		}
		const FBox Bounds = M->GetBoundingBox();
		const FVector Size = Bounds.GetSize().ComponentMax(FVector(1.f));
		FVector Scale(1.f);
		if (bUniform)
		{
			float K = 1000.f;
			for (int32 i = 0; i < 3; ++i) { if (Box[i] > 0.f) { K = FMath::Min(K, Box[i] / Size[i]); } }
			Scale = FVector(K);
		}
		else
		{
			Scale = FVector(Box.X / Size.X, Box.Y / Size.Y, Box.Z / Size.Z);
		}
		const FRotator Rot(0.f, Yaw, 0.f);
		const FVector Centre = Bounds.GetCenter();
		const FVector Off = Rot.RotateVector(FVector(-Centre.X * Scale.X, -Centre.Y * Scale.Y, 0.f));
		C->SetRelativeScale3D(Scale);
		C->SetRelativeRotation(Rot);
		C->SetRelativeLocation(FVector(At.X + Off.X, At.Y + Off.Y, BaseZ - Bounds.Min.Z * Scale.Z));
		return BaseZ + Size.Z * Scale.Z;
	}
}

AZSStation::AZSStation()
{
	PrimaryActorTick.bCanEverTick = true;   // the sign turns to face the player (a fixed sign read edge-on from half the camp)

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->SetBoxExtent(FVector(90.f, 55.f, 50.f));
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);
	RootComponent = Collision;

	auto MakeMesh = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Collision);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return M;
	};
	Table = MakeMesh(TEXT("Table"));
	PropA = MakeMesh(TEXT("PropA"));
	PropB = MakeMesh(TEXT("PropB"));
	PropC = MakeMesh(TEXT("PropC"));

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Collision);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Sign->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(26.f);
	Sign->SetTextRenderColor(FColor(255, 205, 90));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Collision);
	Lamp->SetRelativeLocation(FVector(-60.f, 0.f, 170.f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(60.f);
	Lamp->SetAttenuationRadius(500.f);
	Lamp->SetLightColor(FLinearColor(1.f, 0.82f, 0.6f));
	Lamp->SetCastShadows(false);   // shadowed local lights + Nanite VSM hang this GPU

	// Locker only: a survivor standing beside the bench, and a camera framing them on the right of the screen.
	Preview = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Preview"));
	Preview->SetupAttachment(Collision);
	Preview->SetRelativeLocationAndRotation(FVector(0.f, -150.f, -50.f), FRotator(0.f, 90.f, 0.f));
	Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Preview->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	PreviewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("PreviewCamera"));
	PreviewCamera->SetupAttachment(Collision);
	PreviewCamera->SetRelativeLocationAndRotation(FVector(-250.f, -180.f, 75.f), FRotator(-6.f, 0.f, 0.f));   // the survivor just right of centre, clear of the menu and the card
	PreviewCamera->SetFieldOfView(70.f);
	PreviewCamera->SetAutoActivate(false);
}

void AZSStation::SetSignHidden(bool bHideSign)
{
	if (Sign)
	{
		Sign->SetHiddenInGame(bHideSign);
	}
}

FText AZSStation::StationName(EZSStationType InType)
{
	switch (InType)
	{
	case EZSStationType::MapTable:  return NSLOCTEXT("ZS", "St_Map", "MAP TABLE");
	case EZSStationType::Armory:    return NSLOCTEXT("ZS", "St_Armory", "ARMORY");
	case EZSStationType::Market:    return NSLOCTEXT("ZS", "St_Market", "MARKET");
	case EZSStationType::Character: return NSLOCTEXT("ZS", "St_Character", "LOCKER");
	case EZSStationType::Missions:  return NSLOCTEXT("ZS", "St_Missions", "MISSION BOARD");
	}
	return FText::GetEmpty();
}

FText AZSStation::GetInteractPrompt() const
{
	return StationName(Type);
}

void AZSStation::Interact(AZSPlayerCharacter* Player)
{
	if (AZSPlayerController* PC = Player ? Cast<AZSPlayerController>(Player->GetController()) : nullptr)
	{
		ZSBunkerMenus::Open(PC, Type);
	}
}

void AZSStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisuals();
}

void AZSStation::PreviewCamo(FName CamoId)
{
	FocusSlot = -1;   // a finish is judged on the whole gun (also covers a fast select from a part row)
	if (PreviewWeapon)
	{
		PreviewWeapon->ApplyCamo(CamoId);
	}
}

void AZSStation::PreviewCharm(FName CharmId)
{
	FocusSlot = -1;
	if (PreviewWeapon)
	{
		PreviewWeapon->ApplyCharm(CharmId);
	}
}

static TAutoConsoleVariable<float> CVarGunsmithFill(TEXT("zs.Gunsmith.Fill"), 1.9f,
	TEXT("1947 gunsmith: how far the camera stands from the gun in the studio, as the bench's 2.7 (smaller = the gun bigger on screen; 1.9 = about half the screen wide)."));
static TAutoConsoleVariable<float> CVarGunsmithKey(TEXT("zs.Gunsmith.Key"), 60.f,
	TEXT("1947 gunsmith: the studio lamp's brightness (candelas; no shadows). 0 = the sun and sky only."));
static TAutoConsoleVariable<float> CVarGunsmithWall(TEXT("zs.Gunsmith.Wall"), 0.012f,
	TEXT("1947 gunsmith: the studio wall's grey (0..1, linear) behind the gun; the table is twice it."));
static TAutoConsoleVariable<float> CVarGunsmithTall(TEXT("zs.Gunsmith.Tall"), 0.28f,
	TEXT("1947 gunsmith: the most of the screen's height the gun may take (it stands further back if it is taller: the MP 40's magazine); the callout rows leave about a third."));
static TAutoConsoleVariable<int32> CVarGunsmithWarm(TEXT("zs.Gunsmith.Warm"), 1,
	TEXT("1947 gunsmith (round 6): 1 = the studio in the Bionic 47 colours - a warm umber wall and bench and a lamp-warm rim light, so the gun sits in the menus' brass-and-olive world (the guns' blue glow stands out against it); 0 = the round-5 cool grey studio with a blue rim."));

void AZSStation::SetStudio(bool bOn)
{
	bStudio = bOn;
	if (!bOn)
	{
		StudioScale = 1.f;
		if (StudioWall) { StudioWall->DestroyComponent(); }
		if (StudioTable) { StudioTable->DestroyComponent(); }
		if (StudioKey) { StudioKey->DestroyComponent(); }
		if (StudioRim) { StudioRim->DestroyComponent(); }
		StudioWall = nullptr; StudioTable = nullptr; StudioKey = nullptr; StudioRim = nullptr;
		return;
	}
	if (StudioWall)
	{
		return;
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const float Grey = FMath::Clamp(CVarGunsmithWall.GetValueOnGameThread(), 0.f, 1.f);
	auto Slab = [this, Cube, Base](const TCHAR* Name, const FLinearColor& Color)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name);
		C->SetStaticMesh(Cube);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		if (Base)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, C);
			M->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, M);
		}
		C->RegisterComponent();
		return C;
	};
	// (Round 6, zs.Gunsmith.Warm: umber and lamp light, the menus' colours; 0 = the cool grey of round 5.)
	const bool bWarm = CVarGunsmithWarm.GetValueOnGameThread() != 0;
	StudioWall = Slab(TEXT("StudioWall"), bWarm ? FLinearColor(Grey * 1.25f, Grey, Grey * 0.7f) : FLinearColor(Grey, Grey * 1.06f, Grey * 1.2f));
	StudioTable = Slab(TEXT("StudioTable"), bWarm ? FLinearColor(Grey * 2.3f, Grey * 1.95f, Grey * 1.45f) : FLinearColor(Grey * 2.f, Grey * 2.f, Grey * 2.1f));
	auto Lamp2 = [this](const TCHAR* Name, const FLinearColor& Color)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this, Name);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetAttenuationRadius(900.f);
		L->SetLightColor(Color);
		L->RegisterComponent();
		return L;
	};
	StudioKey = Lamp2(TEXT("StudioKey"), FLinearColor(1.f, 0.94f, 0.86f));
	StudioRim = Lamp2(TEXT("StudioRim"), bWarm ? FLinearColor(1.f, 0.8f, 0.56f) : FLinearColor(0.7f, 0.82f, 1.f));
}

void AZSStation::PlaceStudio(const FVector& Spot)
{
	if (!StudioWall || !StudioTable || !PreviewCamera)
	{
		return;
	}
	// In the camera's frame, level (its yaw only): the wall square-on behind the gun, the table under it reaching back to
	// the wall, the lamp above and in front, a cool rim light behind and above.
	const FTransform Cam = PreviewCamera->GetComponentTransform();
	const FRotator Yaw(0.f, Cam.Rotator().Yaw, 0.f);
	const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	const float HalfH = PreviewLocalBox.IsValid ? PreviewLocalBox.GetExtent().Z : 12.f;
	const float HalfL = PreviewLocalBox.IsValid ? PreviewLocalBox.GetExtent().GetMax() : 50.f;
	StudioWall->SetWorldLocationAndRotation(Spot + Fwd * (HalfL * 2.f + 220.f), Yaw);
	StudioWall->SetWorldScale3D(FVector(0.05f, 16.f, 9.f));
	const float Depth = HalfL * 2.f + 420.f;
	StudioTable->SetWorldLocationAndRotation(Spot - FVector(0.f, 0.f, HalfH + 26.f) + Fwd * (HalfL * 2.f + 220.f - Depth * 0.5f), Yaw);
	StudioTable->SetWorldScale3D(FVector(Depth / 100.f, 16.f, 0.05f));
	const float Key = FMath::Max(0.f, CVarGunsmithKey.GetValueOnGameThread());
	StudioKey->SetIntensity(Key);
	StudioKey->SetWorldLocation(Spot - Fwd * (HalfL + 60.f) + FVector(0.f, 0.f, HalfL + 50.f) - Right * HalfL * 0.6f);
	StudioRim->SetIntensity(Key * 0.6f);
	StudioRim->SetWorldLocation(Spot + Fwd * (HalfL + 40.f) + FVector(0.f, 0.f, HalfL + 30.f) + Right * HalfL * 0.8f);
}

void AZSStation::ShowWeaponPreview(FName ItemId, const TArray<FName>& Attachments)
{
	// The page refreshes after every selection: keep the same gun turning if nothing on it changed.
	if (PreviewWeapon && PreviewItemId == ItemId && PreviewAttachments == Attachments)
	{
		if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
		{
			PreviewWeapon->ApplyCamo(Profile->GetWeaponCamo(ItemId));
			PreviewWeapon->ApplyCharm(Profile->GetWeaponCharm(ItemId));
		}
		return;
	}
	if (PreviewItemId != ItemId)
	{
		PreviewWeaponTime = 0.f;
		ManualYaw = ManualRoll = 0.f;   // a different gun starts side-on
		LastSpinTime = -100.f;
		FocusSlot = -1;
		bSnapView = true;
	}
	HideWeaponPreview();
	PreviewItemId = ItemId;
	PreviewAttachments = Attachments;
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId);
	if (!E || !E->Class || !PreviewCamera)
	{
		return;
	}
	AZSWeaponBase* W = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(E->Class, FTransform::Identity, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!W)
	{
		return;
	}
	W->Attachments = Attachments;
	W->ItemId = ItemId;
	W->FinishSpawning(FTransform::Identity);
	W->PrepareThirdPerson();
	W->SetActorEnableCollision(false);
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this)) { W->ApplyCamo(Profile->GetWeaponCamo(ItemId)); }
	PreviewWeapon = W;
	ON_SCOPE_EXIT
	{
		// The charm goes on after the gun is measured and placed (it shouldn't shift the framing).
		if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this); Profile && PreviewWeapon) { PreviewWeapon->ApplyCharm(Profile->GetWeaponCharm(ItemId)); }
	};
	// Centre the visible gun (actor origins sit at the grip or the rig root; the borrowed hand rig is hidden but has
	// bounds of its own, so only visible parts count) and back the camera off far enough to fit its length.
	FBox Box(ForceInit);
	TArray<UPrimitiveComponent*> Prims;
	W->GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		// The driver rig (the borrowed first-person arms skeleton) is not part of the gun.
		if (Prim && Prim->IsRegistered() && Prim->IsVisible() && !Prim->bHiddenInGame && Prim->GetFName() != TEXT("DriverMesh"))
		{
			Prim->SetCastShadow(false);
			// Undo any inflated bounds (the animated gun mesh uses a bounds scale of 3 for its swinging rig).
			const FBoxSphereBounds B = Prim->Bounds;
			Box += FBox::BuildAABB(B.Origin, B.BoxExtent / FMath::Max(1.f, Prim->BoundsScale));
		}
	}
	if (!Box.IsValid)
	{
		W->GetActorBounds(false, Box.Min, Box.Max);
		Box = FBox::BuildAABB(Box.Min, Box.Max);
	}
	PreviewWeaponOffset = Box.GetCenter() - W->GetActorLocation();
	PreviewLocalBox = Box.ShiftBy(-W->GetActorLocation());   // spawned unrotated: world axes are the gun's
	if (bSnapView)
	{
		// A new gun: framed at once, not swum to from the last gun's framing.
		ViewOffset = FocusSlot >= 0 ? FocusPointFor(FocusSlot) : PreviewWeaponOffset;
		ViewZoom = FocusSlot >= 0 ? 0.5f : 1.f;
		bSnapView = false;
	}
	const float HalfLen = FMath::Max(Box.GetExtent().GetMax(), 15.f);
	PreviewWeaponDistance = FMath::Clamp(HalfLen / FMath::Tan(FMath::DegreesToRadians(PreviewCamera->FieldOfView * 0.5f)) * 2.7f, 70.f, 480.f);   // fills the open middle of the screen
	PlaceWeaponPreview();   // no frame at the world origin
}

void AZSStation::PlaceWeaponPreview()
{
	if (!PreviewWeapon || !PreviewCamera)
	{
		return;
	}
	// On display: side-on to the camera, barrel to the right, turning slowly to show both sides of the receiver.
	const FTransform Cam = PreviewCamera->GetComponentTransform();
	// Lower right of the screen: the menu list fills the left and the stat card the upper right.
	float Frame = PreviewWeaponDistance;
	if (bStudio)
	{
		// The gunsmith: by length (zs.Gunsmith.Fill), and back far enough that its height fits between the rows of callouts
		// (zs.Gunsmith.Tall of the screen's height; the MP 40's long magazine ran into the lower boxes).
		Frame *= FMath::Clamp(CVarGunsmithFill.GetValueOnGameThread(), 1.2f, 4.f) / 2.7f;
		const float TanH = FMath::Tan(FMath::DegreesToRadians(PreviewCamera->FieldOfView * 0.5f)) / 1.7778f;
		const float Tall = FMath::Clamp(CVarGunsmithTall.GetValueOnGameThread(), 0.1f, 1.f);
		Frame = FMath::Max(Frame, PreviewLocalBox.GetExtent().Z / FMath::Max(Tall * TanH, 0.01f));
		Frame *= StudioScale;
	}
	const float D = Frame * ViewZoom;
	// The middle of the frame, a little right and low: the menu list is on the left, the cards in the right column. (The
	// 1947 gunsmith's studio: dead centre, a touch high - its callouts are above and below the gun.)
	const FVector Spot = bStudio ? Cam.GetLocation() + Cam.GetUnitAxis(EAxis::X) * D + Cam.GetUnitAxis(EAxis::Z) * D * 0.02f
		: Cam.GetLocation() + Cam.GetUnitAxis(EAxis::X) * D + Cam.GetUnitAxis(EAxis::Y) * D * 0.085f - Cam.GetUnitAxis(EAxis::Z) * D * 0.08f;
	if (bStudio) { PlaceStudio(Spot); }
	// The slow sway stops while the gun is turned by hand and eases back in 2-3.5 s after.
	const float Sway = FMath::SmoothStep(2.f, 3.5f, PreviewWeaponTime - LastSpinTime) * FMath::Lerp(0.35f, 1.f, FMath::Clamp((ViewZoom - 0.5f) * 2.f, 0.f, 1.f));
	const FRotator Rot(0.f, Cam.Rotator().Yaw + 90.f + ManualYaw + Sway * 28.f * FMath::Sin(PreviewWeaponTime * 0.7f),
		ManualRoll + Sway * 6.f * FMath::Sin(PreviewWeaponTime * 0.5f));
	PreviewWeapon->SetActorRotation(Rot);
	PreviewWeapon->SetActorLocation(Spot - Rot.RotateVector(ViewOffset));   // the offset was measured unrotated
}

void AZSStation::SpinWeaponPreview(float YawDegrees, float RollDegrees)
{
	if (!PreviewWeapon || (FMath::IsNearlyZero(YawDegrees, 0.01f) && FMath::IsNearlyZero(RollDegrees, 0.01f)))
	{
		return;
	}
	ManualYaw = FRotator::NormalizeAxis(ManualYaw + YawDegrees);
	ManualRoll = FMath::Clamp(ManualRoll + RollDegrees, -40.f, 40.f);
	LastSpinTime = PreviewWeaponTime;
	PlaceWeaponPreview();
}

void AZSStation::SetPreviewFocus(int32 Slot)
{
	FocusSlot = Slot;
}

FVector AZSStation::FocusPointFor(int32 Slot) const
{
	if (!PreviewLocalBox.IsValid)
	{
		return PreviewWeaponOffset;
	}
	// Rough spots on a gun lying barrel-forward (+X), top up (+Z): good enough to frame the part.
	const FVector C = PreviewLocalBox.GetCenter();
	const FVector S = PreviewLocalBox.GetSize();
	const FVector Lo = PreviewLocalBox.Min, Hi = PreviewLocalBox.Max;
	switch ((EZSAttachmentSlot)Slot)
	{
	case EZSAttachmentSlot::Optic:       return FVector(C.X - 0.05f * S.X, C.Y, Hi.Z - 0.22f * S.Z);
	case EZSAttachmentSlot::Muzzle:      return FVector(Hi.X - 0.1f * S.X, C.Y, C.Z + 0.12f * S.Z);
	case EZSAttachmentSlot::Underbarrel: return FVector(C.X + 0.2f * S.X, C.Y, C.Z - 0.12f * S.Z);
	case EZSAttachmentSlot::Laser:       return FVector(C.X + 0.22f * S.X, C.Y, C.Z + 0.05f * S.Z);
	case EZSAttachmentSlot::Magazine:
	case EZSAttachmentSlot::Ammo:        return FVector(C.X + 0.03f * S.X, C.Y, Lo.Z + 0.32f * S.Z);
	case EZSAttachmentSlot::Stock:       return FVector(Lo.X + 0.14f * S.X, C.Y, C.Z);
	default:                             return PreviewWeaponOffset;
	}
}

void AZSStation::TurnSurvivor(float YawDegrees)
{
	if (!Preview || FMath::IsNearlyZero(YawDegrees, 0.01f))
	{
		return;
	}
	if (!bSurvivorBaseKnown)
	{
		SurvivorBaseRotation = Preview->GetRelativeRotation();
		bSurvivorBaseKnown = true;
	}
	bSurvivorReturning = false;
	SurvivorYaw = FRotator::NormalizeAxis(SurvivorYaw + YawDegrees);
	Preview->SetRelativeRotation(SurvivorBaseRotation + FRotator(0.f, SurvivorYaw, 0.f));
}

void AZSStation::ResetSurvivorTurn()
{
	if (Preview && bSurvivorBaseKnown && !FMath::IsNearlyZero(SurvivorYaw))
	{
		bSurvivorReturning = true;   // eased in Tick
	}
}

void AZSStation::HideWeaponPreview()
{
	if (PreviewWeapon)
	{
		PreviewWeapon->Destroy();
		PreviewWeapon = nullptr;
	}
	PreviewItemId = NAME_None;
	PreviewAttachments.Reset();
}

void AZSStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PreviewWeapon)
	{
		PreviewWeaponTime += DeltaSeconds;
		const FVector TargetOffset = FocusSlot >= 0 ? FocusPointFor(FocusSlot) : PreviewWeaponOffset;
		const float TargetZoom = FocusSlot >= 0 ? 0.5f : 1.f;
		if (bSnapView)
		{
			ViewOffset = TargetOffset;
			ViewZoom = TargetZoom;
			bSnapView = false;
		}
		else
		{
			ViewOffset = FMath::VInterpTo(ViewOffset, TargetOffset, DeltaSeconds, 6.f);
			ViewZoom = FMath::FInterpTo(ViewZoom, TargetZoom, DeltaSeconds, 6.f);
		}
		PlaceWeaponPreview();
	}
	if (bSurvivorReturning && Preview)
	{
		// Back to facing the camera, eased (not a snap while the view is still blending away).
		SurvivorYaw = FMath::FInterpTo(SurvivorYaw, 0.f, DeltaSeconds, 8.f);
		if (FMath::Abs(SurvivorYaw) < 0.5f)
		{
			SurvivorYaw = 0.f;
			bSurvivorReturning = false;
		}
		Preview->SetRelativeRotation(SurvivorBaseRotation + FRotator(0.f, SurvivorYaw, 0.f));
	}
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector ToCam = Cam->GetCameraLocation() - Sign->GetComponentLocation();
		Sign->SetWorldRotation(FRotator(0.f, ToCam.Rotation().Yaw, 0.f));   // text faces its +X
	}
}

void AZSStation::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisuals();   // construction doesn't re-run when a saved level loads in game
	if (Type == EZSStationType::Character)
	{
		RefreshPreview();
		if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
		{
			LookChangedHandle = Profile->OnLookChanged.AddUObject(this, &AZSStation::RefreshPreview);
		}
	}
}

void AZSStation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideWeaponPreview();
	if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		Profile->OnLookChanged.Remove(LookChangedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AZSStation::PreviewLook(const FZSCharacterLook& Look)
{
	bLookOverride = true;
	LookOverride = Look;
	RefreshPreview();
}

void AZSStation::ClearPreviewLook()
{
	if (bLookOverride)
	{
		bLookOverride = false;
		RefreshPreview();
	}
}

void AZSStation::RefreshPreview()
{
	const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	FZSCharacterLook Worn = bLookOverride ? LookOverride : Profile ? ZSBunkerMenus::WornLook(Profile->GetLook()) : FZSCharacterLook();
	float WarScale = 1.f;
	if (!bLookOverride && ZSBunkerMenus::IsMilitary() && ZSWar::IsOn())
	{
		// 1947: the soldier of your side at your tier (a US rifleman before a side is chosen).
		const FZSWarState* War = ZSWar::State(this);
		const EZSWarSide Side = War && War->Side != 0 ? static_cast<EZSWarSide>(War->Side) : EZSWarSide::US;
		const int32 Tier = War ? FMath::Clamp<int32>(War->Tier, 1, ZSWar::MaxTier) : 1;
		Worn = FZSCharacterLook();
		Worn.Body = ZSWar::BodyFor(Side, Tier);
		WarScale = ZSWar::ScaleFor(Side, Tier);
		if (AZSFrontEndGameMode* Front = Type == EZSStationType::Character && GetWorld() ? GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr)
		{
			const FName Gun = War ? ZSWarGear::CarriedGun(*War) : ZSWar::GunFor(Side, 0);   // (20 Dec: the captured Reich guns too, once unlocked)
			Front->ShowWarOperator(static_cast<uint8>(Side), Tier, Gun, true);
			return;
		}
	}
	else if (!bLookOverride && AZSRaidTerrain::IsSealTheatre() && Type == EZSStationType::Character)
	{
		if (AZSFrontEndGameMode* Front = GetWorld() ? GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr)
		{
			Front->ShowSealOperator(FString(), ZSSealGuns::Primary(this), ZSSealGuns::Fitted(this, ZSSealGuns::Primary(this)));
			return;
		}
	}
	else if (bLookOverride && LookOverride.Body >= ZSCharacterCatalog::WarUSBody)
	{
		WarScale = LookOverride.Body == ZSCharacterCatalog::WarReichBody ? ZSWar::ScaleFor(EZSWarSide::Reich, ZSWar::MaxTier) : 1.f;
	}
	Preview->SetRelativeScale3D(FVector(WarScale));
	const int32 Body = Worn.Body;
	USkeletalMesh* BodyMesh = ZSCharacterCatalog::LoadBody(Body);
	if (!BodyMesh) { BodyMesh = ZSCharacterCatalog::LoadBody(0); }
	if (USkeletalMesh* Mesh = ZSGearCatalog::OutfitMesh(BodyMesh, Worn.Face))
	{
		// Only restart the idle when the mesh really changes (trying pieces on shouldn't make the survivor twitch).
		if (Preview->GetSkeletalMeshAsset() != Mesh)
		{
			Preview->SetSkeletalMeshAsset(Mesh);
			Preview->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (UAnimSequence* Idle = ZSCharacterCatalog::LoadIdle(Body))
			{
				Preview->PlayAnimation(Idle, true);
			}
		}
	}
	{
		const FZSCharacterLook Look = Worn;
		ZSGearCatalog::ApplyOutfit(Preview, Look);
		auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
		ZSGearCatalog::ApplyToBody(this, Preview, BoltOn(Look.Face), BoltOn(Look.Head), PreviewGear);
		PreviewGloves = ZSCharacterCatalog::ApplyBodyGloves(Preview, PreviewGloves, Look);
	}
}

void AZSStation::ApplyVisuals()
{
	Sign->SetText(StationName(Type));

	// Each station is a real piece of camp furniture with props that say what it is (they used to be plain boxes).
	for (UStaticMeshComponent* C : { PropA.Get(), PropB.Get(), PropC.Get() })
	{
		C->EmptyOverrideMaterials();
		C->SetStaticMesh(nullptr);
		C->SetRelativeRotation(FRotator::ZeroRotator);
		C->SetRelativeScale3D(FVector(1.f));
	}
	Preview->SetVisibility(Type == EZSStationType::Character);
	if (PreviewGloves) { PreviewGloves->SetVisibility(Type == EZSStationType::Character && PreviewGloves->GetSkinnedAsset() != nullptr); }
	if (AZSRaidTerrain::IsSealTheatre())      // (the SEAL menus stand in the open: a station there is a place, with nothing on it)
	{
		Table->SetStaticMesh(nullptr);
		HideFurnitureInTheField();
		return;
	}
	UStaticMesh* WoodTable = HK(TEXT("Props/SM_TableRestaurant_01"));
	UMaterialInterface* Wood = Mat(TEXT("/Game/MS_NewYorkCityKitbash_Assets/Materials/M_Wood01.M_Wood01"));   // planks, not the pack's orange
	if (!WoodTable)
	{
		// Hong Kong pack missing: the old plain workbench.
		Table->EmptyOverrideMaterials();
		Table->SetStaticMesh(Mesh(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Table->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -5.f), FRotator::ZeroRotator);
		Table->SetRelativeScale3D(Type == EZSStationType::MapTable ? FVector(2.4f, 1.6f, 0.9f) : FVector(1.8f, 1.f, 0.9f));
		Table->SetMaterial(0, KitOrPaint(this, Steel, FLinearColor(0.08f, 0.07f, 0.06f)));
		Collision->SetBoxExtent(Type == EZSStationType::MapTable ? FVector(120.f, 80.f, 50.f) : FVector(90.f, 50.f, 50.f));
		if (Type == EZSStationType::MapTable)
		{
			PropA->SetStaticMesh(Mesh(TEXT("/Engine/BasicShapes/Plane.Plane")));
			PropA->SetRelativeLocation(FVector(0.f, 0.f, 41.f));
			PropA->SetRelativeScale3D(FVector(2.f, 1.3f, 1.f));
			PropA->SetMaterial(0, KitOrPaint(this, TEXT(""), FLinearColor(0.05f, 0.2f, 0.08f), 0.6f));
		}
		HideFurnitureInTheField();
		return;
	}
	switch (Type)
	{
	case EZSStationType::Armory:
	{
		// Gunsmith's bench: the rifle laid out on a long table, ammo cans beside it.
		const float Top = Fit(Table, WoodTable, FVector(180.f, 95.f, 92.f), false);
		Table->SetMaterial(0, Wood);
		// The rifle laid flat on the bench (receiver and stock share a pivot, so one transform keeps them together).
		UStaticMesh* Receiver = Mesh(TEXT("/Game/ZS_Imported/Weapons/RD704/SM_RD704_Receiver.SM_RD704_Receiver"));
		const FRotator Flat = LayFlat(Receiver, 0.f);
		const float Lift = Receiver ? -Receiver->GetBoundingBox().TransformBy(FTransform(Flat)).Min.Z : 4.f;
		PropA->SetStaticMesh(Receiver);
		PropA->SetRelativeLocationAndRotation(FVector(0.f, -10.f, Top + Lift + 4.f), Flat);
		PropB->SetStaticMesh(Mesh(TEXT("/Game/ZS_Imported/Weapons/RD704/SM_RD704_Stock.SM_RD704_Stock")));
		PropB->SetRelativeLocationAndRotation(FVector(0.f, -10.f, Top + Lift + 4.f), Flat);
		Fit(PropC, Mesh(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed")), FVector(40.f, 0.f, 0.f), true, FVector2D(-62.f, 26.f), 15.f, Top);
		Collision->SetBoxExtent(FVector(90.f, 50.f, 50.f));
		break;
	}
	case EZSStationType::Market:
	{
		// The trader's counter under her tarp: crates of produce and a can of rounds on the planks, more stock below.
		const float Top = Fit(Table, WoodTable, FVector(180.f, 90.f, 90.f), false);
		Table->SetMaterial(0, Wood);
		Fit(PropA, HK(TEXT("Market/SM_BoxLimes_01")), FVector(50.f, 0.f, 0.f), true, FVector2D(-45.f, -5.f), 8.f, Top);
		Fit(PropB, HK(TEXT("Market/SM_BoxPotatos_01")), FVector(50.f, 0.f, 0.f), true, FVector2D(15.f, 10.f), -10.f, Top);
		Fit(PropC, Mesh(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_9mm_Closed.SM_Ammobox_9mm_Closed")), FVector(38.f, 0.f, 0.f), true, FVector2D(65.f, -10.f), 80.f, Top);
		Collision->SetBoxExtent(FVector(95.f, 65.f, 50.f));
		break;
	}
	case EZSStationType::Character:
	{
		// The wardrobe: a clothes rack and a folded pile on a crate.
		Fit(Table, HK(TEXT("Market/SM_HK_MarketClothesHanger_01")), FVector(170.f, 100.f, 150.f), true);
		const float CrateTop = Fit(PropA, HK(TEXT("Market/SM_HK_MarketBox_01")), FVector(55.f, 0.f, 0.f), true, FVector2D(10.f, 95.f), 5.f);
		Fit(PropB, HK(TEXT("Market/SM_StackClothes_01")), FVector(36.f, 0.f, 0.f), true, FVector2D(10.f, 95.f), 30.f, CrateTop);
		Collision->SetBoxExtent(FVector(85.f, 50.f, 50.f));
		break;
	}
	case EZSStationType::Missions:
	{
		// Ops desk: a table with papers, the job list chalked on a board behind it.
		const float Top = Fit(Table, WoodTable, FVector(150.f, 75.f, 90.f), false);
		Table->SetMaterial(0, Wood);
		Fit(PropA, HK(TEXT("Props/StreetProps/SM_FrameChalkboard")), FVector(0.f, 0.f, 175.f), true, FVector2D(70.f, 0.f), 90.f);
		Fit(PropB, HK(TEXT("Trash/SM_CardboardBox_01")), FVector(38.f, 0.f, 0.f), true, FVector2D(-15.f, 25.f), 20.f, Top);
		Fit(PropC, HK(TEXT("Props/SM_CoffeeCupWithPlate_02")), FVector(14.f, 0.f, 0.f), true, FVector2D(-20.f, -30.f), 0.f, Top);
		Collision->SetBoxExtent(FVector(80.f, 45.f, 50.f));
		break;
	}
	case EZSStationType::MapTable:
	{
		// Planning table with the city map glowing on it.
		const float Top = Fit(Table, WoodTable, FVector(240.f, 160.f, 90.f), false);
		Table->SetMaterial(0, Wood);
		PropA->SetStaticMesh(Mesh(TEXT("/Engine/BasicShapes/Plane.Plane")));
		PropA->SetRelativeLocation(FVector(0.f, 0.f, Top + 0.6f));
		PropA->SetRelativeScale3D(FVector(2.f, 1.3f, 1.f));
		PropA->SetMaterial(0, KitOrPaint(this, TEXT(""), FLinearColor(0.05f, 0.2f, 0.08f), 0.6f));   // glowing tactical map
		Fit(PropB, HK(TEXT("Props/SM_CoffeeCupWithPlate_02")), FVector(14.f, 0.f, 0.f), true, FVector2D(-105.f, 65.f), 0.f, Top);
		Fit(PropC, Mesh(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_50_Closed.SM_Ammobox_50_Closed")), FVector(38.f, 0.f, 0.f), true, FVector2D(100.f, -62.f), 30.f, Top);
		Collision->SetBoxExtent(FVector(120.f, 80.f, 50.f));
		break;
	}
	}
	HideFurnitureInTheField();
}

void AZSStation::HideFurnitureInTheField()
{
	if (bFieldDress)
	{
		for (UStaticMeshComponent* C : { Table.Get(), PropA.Get(), PropB.Get(), PropC.Get() })
		{
			C->SetVisibility(false);
		}
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}
