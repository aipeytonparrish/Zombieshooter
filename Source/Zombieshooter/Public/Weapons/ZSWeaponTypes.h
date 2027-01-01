#pragma once

#include "CoreMinimal.h"
#include "ZSWeaponTypes.generated.h"

class UStaticMesh;
class UMaterialInterface;
class USkeletalMesh;
class UAnimSequence;
class UAnimMontage;
class USoundBase;
class UNiagaraSystem;

/** Collision channel used by every hitscan trace (DefaultEngine.ini: GameTraceChannel1 = "Weapon"). */
#define ZS_TRACE_WEAPON ECC_GameTraceChannel1

UENUM(BlueprintType)
enum class EZSFireMode : uint8
{
	Semi,
	Burst,
	Auto
};

UENUM(BlueprintType)
enum class EZSWeaponClass : uint8
{
	Pistol,
	SMG,
	AssaultRifle,
	Shotgun,
	LMG,
	Marksman
};

UENUM(BlueprintType)
enum class EZSWeaponState : uint8
{
	Idle,
	Equipping,
	Unequipping,
	Reloading,
	Melee
};

/**
 * Where one hand holds the weapon, in weapon space (X forward along the barrel, Y right, Z up, cm).
 * The arms are posed by two-bone IK onto Location (the wrist), then the hand is turned so its fingers
 * point along FingerDirection with the palm facing PalmNormal, then the fingers curl.
 */
USTRUCT(BlueprintType)
struct FZSHandGrip
{
	GENERATED_BODY()

	/** Wrist position. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FVector Location = FVector::ZeroVector;

	/** Wrist-to-knuckles direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FVector FingerDirection = FVector::ForwardVector;

	/** Direction the palm faces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FVector PalmNormal = FVector::LeftVector;

	/** Curl per finger joint (degrees) for middle / ring / pinky. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	float FingerCurl = 55.f;

	/** Curl per index-finger joint (trigger finger is straighter). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	float IndexCurl = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	float ThumbCurl = 20.f;

	/** Where the elbow should point, relative to the wrist (weapon space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FVector ElbowHint = FVector(-30.f, 0.f, -40.f);
};

/** One mesh piece of a weapon. Modular guns (e.g. the RD-704) are several parts modelled in place. */
USTRUCT(BlueprintType)
struct FZSWeaponPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FName Name;

	/** Imported mesh. When it can't be loaded (packs not restored), PlaceholderShape is used instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Transform of the part in weapon space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FTransform Offset;

	/** Engine basic shape (/Engine/BasicShapes/Cube etc.) used if Mesh is missing or unset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	TSoftObjectPtr<UStaticMesh> PlaceholderShape;

	/** Placeholder box/cylinder transform (scale = size / 100 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FTransform PlaceholderOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FLinearColor PlaceholderColor = FLinearColor(0.05f, 0.05f, 0.05f);

	/** Part moves with the reload (drops out and back in). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	bool bIsMagazine = false;

	/** Only shown when this attachment id is fitted (None = always shown). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FName RequiredAttachment;

	/** Material for every slot of the imported mesh (e.g. a glowing dot on an engine sphere). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	TSoftObjectPtr<UMaterialInterface> MaterialOverride;

	/** Fully scoped in: 1 = hidden (a high-power scope's body), 2 = shown only then (its crosshair over the zoomed view). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	uint8 ScopedVisibility = 0;

	/** Never camo-painted (reticles, sight dots). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	bool bNoCamo = false;

	/** Hidden when this attachment id is fitted (the short magazine when the long one goes in). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FName ExcludedAttachment;

	/** Part of the gun's own sight: taken off when another optic (one in Stats.OpticSightPoints) is fitted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	bool bFactoryOptic = false;

	/** An optic housing that squashes flat against its rear face (weapon-space X = FlattenPivotX) as you aim, so its whole
	 *  rear window is clear to look through: a deep tube left only a pinhole of the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	bool bFlattenWhenAiming = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	float FlattenPivotX = 0.f;
};

/** A sound at a point (0..1) of a reload, for weapons whose animations carry no sound events. */
USTRUCT(BlueprintType)
struct FZSTimedSound
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	float Fraction = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TSoftObjectPtr<USoundBase> Sound;
};

/**
 * Real first-person animation for a weapon (owner's FPS animation packs). When every required asset loads, the
 * weapon runs in "animated" mode: a hidden driver arms mesh plays these clips, the visible gloved arms copy its pose,
 * and the weapon mesh rides a bone of the driver. Otherwise the weapon falls back to code-posed arms + Stats.Parts.
 */
USTRUCT(BlueprintType)
struct FZSWeaponAnimSet
{
	GENERATED_BODY()

	/** Arms / body mesh on the clips' own skeleton (hidden, only drives the pose). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") TSoftObjectPtr<USkeletalMesh> DriverMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") TSoftObjectPtr<USkeletalMesh> WeaponMesh;
	/** Driver bone the weapon mesh attaches to, and the offset from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FName WeaponAttachBone = TEXT("ik_hand_gun");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FTransform WeaponAttachOffset;

	/** If set, the driver is moved every frame so this socket (e.g. the head camera socket) sits on the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FName CameraSocket;
	/** Camera transform relative to CameraSocket (as authored in the pack's demo character). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FTransform CameraFromSocket;
	/** Extra view-space offset (X forward, Y right, Z up, cm) blended in while aiming: moves the sights to a comfortable eye
	 *  distance and puts the sight picture on the screen centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FVector ADSViewOffset = FVector::ZeroVector;
	/** Code-built gun on another gun's animation rig: the rig's own gun mesh is hidden and this gun's parts ride the
	 *  rig's weapon bone, placed so its grip sits in the animated right hand (ADSViewOffset is then solved per gun). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") bool bBorrowedRig = false;
	/** View-space offset of the whole rig at the hip (fades out while aiming), X forward, Y right, Z up, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FVector HipViewOffset = FVector::ZeroVector;
	/** Used when CameraSocket is None: fixed driver transform relative to the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig") FTransform DriverRelativeToCamera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Idle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Walk;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> AimIdle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> AimWalk;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Fire;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> FireAimed;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Reload;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> ReloadEmpty;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Equip;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Holster;
	/** Optional melee bash; without one the melee is a procedural lunge of the view model. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Melee;
	/** Optional grenade throw: the support hand leaves the gun and throws. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> GrenadeThrow;
	/** Optional weapon inspect (turning the gun over to look at it); the gun's own clip plays with it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arms") TSoftObjectPtr<UAnimSequence> Inspect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimSequence> WeaponInspect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimMontage> InspectSoundMontage;

	/** Weapon-mesh clips played in sync with the arms (bolt, magazine, slide). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimSequence> WeaponIdle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimSequence> WeaponFire;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimSequence> WeaponReload;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimSequence> WeaponReloadEmpty;
	/** Montages whose PlaySound notifies give the reload its sounds (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimMontage> ReloadSoundMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UAnimMontage> ReloadEmptySoundMontage;
	/** Gun meshes with the magazine skinned in: a loose full magazine for the hand on a reload, and an empty one to drop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UStaticMesh> ReserveMagMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TSoftObjectPtr<UStaticMesh> DropMagMesh;
	/** Used instead of montage notifies when the pack has none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TArray<FZSTimedSound> ReloadSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon") TArray<FZSTimedSound> ReloadEmptySounds;

	/** Fire sounds: one is picked at random per shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio") TArray<TSoftObjectPtr<USoundBase>> FireSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio") TSoftObjectPtr<USoundBase> FireTail;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio") TSoftObjectPtr<USoundBase> DryFire;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio") TSoftObjectPtr<USoundBase> EquipSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX") TSoftObjectPtr<UNiagaraSystem> MuzzleFlash;
	/** Weapon-mesh socket at the barrel end; if missing, MuzzleOffset (weapon-mesh space) is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX") FName MuzzleSocket;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX") FVector MuzzleOffset = FVector::ZeroVector;
};

/**
 * Every tunable number for one weapon. Defaults are set per weapon class in C++ (AZSWeapon_* constructors)
 * and become a DataTable row (FZSWeaponRow) when the market arrives in Milestone 8.
 */
USTRUCT(BlueprintType)
struct FZSWeaponStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Info")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Info")
	EZSWeaponClass WeaponClass = EZSWeaponClass::AssaultRifle;

	// ---- Damage ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float Damage = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float HeadshotMultiplier = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float LimbMultiplier = 0.8f;

	/** Pellets per shot (shotguns > 1). Damage is per pellet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "1"))
	int32 PelletCount = 1;

	/** Full damage up to here (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Range")
	float FalloffStart = 2000.f;

	/** MinDamageMultiplier from here on (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Range")
	float FalloffEnd = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Range")
	float MinDamageMultiplier = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Range")
	float MaxRange = 15000.f;

	/** Total material thickness (cm) a bullet can pass through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Penetration")
	float PenetrationDepth = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Penetration")
	int32 MaxPenetrations = 2;

	/** Damage kept after each surface passed through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Penetration")
	float PenetrationDamageMultiplier = 0.6f;

	// ---- Firing ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firing", meta = (ForceUnits = "RPM"))
	float FireRateRPM = 600.f;

	/** Available modes; the first is the default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firing")
	TArray<EZSFireMode> FireModes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firing")
	int32 BurstCount = 3;

	/** Fastest a semi-auto can be tapped (RPM). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firing")
	float SemiMaxRPM = 450.f;

	// ---- Ammo ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	int32 MagSize = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	int32 MaxReserve = 180;

	/** Reload with rounds left (keeps one in the chamber: mag fills to MagSize + 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	float TacticalReloadTime = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	float EmptyReloadTime = 2.6f;

	/** Point in the reload (0..1) where the ammo is actually added; cancelling before this keeps the old mag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	float ReloadCommitFraction = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo")
	bool bChamberRound = true;

	// ---- Recoil (degrees of camera kick per shot; X = yaw (right +), Y = pitch (up +)) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	TArray<FVector2D> RecoilPattern;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoilRandomYaw = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoilADSScale = 0.75f;

	/** How fast the kick is applied to the camera (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoilApplySpeed = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoilRecoveryDelay = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil", meta = (ForceUnits = "deg/s"))
	float RecoilRecoveryRate = 12.f;

	/** Fraction of the un-countered kick that recovers automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoilRecoveryFraction = 0.8f;

	// ---- Spread (degrees, cone half-angle) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float HipSpread = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float ADSSpread = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float MoveSpread = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float AirSpread = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float SpreadPerShot = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread")
	float MaxBloom = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spread", meta = (ForceUnits = "deg/s"))
	float BloomRecovery = 6.f;

	// ---- Handling ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float ADSTime = 0.25f;

	/** Camera FOV multiplier at full ADS (0.8 = 20 % zoom). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float ADSFOVMultiplier = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float ADSMoveSpeedMultiplier = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float EquipTime = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float UnequipTime = 0.3f;

	/** Delay after sprinting before the weapon can fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	float SprintToFireTime = 0.15f;

	// ---- View model (first-person placement) ----

	/** Weapon origin relative to the camera when hip firing (X forward, Y right, Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FVector HipOffset = FVector(40.f, 10.f, -24.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FRotator HipRotation = FRotator::ZeroRotator;

	/** Point on the sight that lines up with the eye when aiming (weapon space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FVector SightPoint = FVector(-10.f, 0.f, 8.f);

	/** Distance from the eye to the sight point at full ADS. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	float ADSEyeRelief = 14.f;

	/** Third person, aimed: the gun raised this much (cm) at the cheek weld. The weld goes by the sight, so a gun whose
	 *  sight stands high over its stock (the Thompson) sat with its stock under the chin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	float TPCheekUp = 0.f;
	/** Third person, aiming: the gun moved forward (+) or back (cm) - its sight stands further from the butt on some guns than others, and the butt must land in the shoulder pocket. */
	float TPCheekFwd = 0.f;

	/** The tapped sight view's eye (weapon space). Zero = the cheek weld (SightPoint less ADSEyeRelief). The 1947 guns are
	 *  one solid mesh each, their sights solid lumps: the eye goes just ahead of the lump (so it is behind the camera)
	 *  with bSightScope, or over an iron sight's rear notch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FVector SightViewEye = FVector::ZeroVector;

	/** The sight view draws a scope ring and reticle in the gun's colour (the sight itself can't be seen through). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	bool bSightScope = false;

	/** The sight view looks over the top of a solid reflex-sight lump (the eye behind it, a little over its top), so the gun
	 *  stays in the picture under a reticle the HUD draws (the owner, 20 Dec: "when you aim down sight, you can't see your gun
	 *  at all"). Set instead of bSightScope on the reflex-sighted 1947 guns; the captured G41's real scope keeps bSightScope. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	bool bSightOver = false;

	/** The sight view looks THROUGH a reflex / frame sight's window (the owner, 20 Dec: "we have to be able to actually see
	 *  through the scopes"): the eye on the sight's own axis, just past its solid glass (the 1947 guns are one mesh each, the
	 *  glass a solid part of it), the gun ahead of the sight still in view, and the HUD draws the sight's housing round a
	 *  clear window with the reticle in it (AZSHUD::DrawSightReticle). Replaces bSightOver on those guns. */
	bool bSightWindow = false;
	/** bSightWindow's housing: 0 a mini reflex (a hooded window with two guard ears), 1 an open frame sight (thin bars). */
	uint8 SightWindowStyle = 0;

	/** Round 5: one of the owner's 3D scopes mounted on the gun as a part of its own (zs.Optic.Mount): its power (0 = no
	 *  such scope), the middle of its eyepiece's glass and the glass's radius (weapon space, cm), the middle of its front
	 *  glass, and its reticle (0 the US's fine cross, 1 the Reich's post). With zs.Optic.PIP the sight view puts the eye
	 *  behind the eyepiece and the HUD draws the magnified picture in the glass; else bSightScope's full-screen scope. */
	float OpticPower = 0.f;
	/** Round 8: what a scope with a power ring can be turned up to (0 = it has none), and whether it comes turned up. */
	float OpticPowerUp = 0.f;
	bool bOpticUpFirst = false;
	FVector OpticEyepiece = FVector::ZeroVector;
	float OpticGlassRadius = 0.f;
	FVector OpticObjective = FVector::ZeroVector;
	uint8 OpticReticle = 0;
	/** Round 5: iron sights zeroed - down the sights the gun turns this many degrees nose-up about the eye, so the line from
	 *  the eye over the rear sight to the front post's tip is the line of aim (zs.Aim.IronEye). */
	float SightZeroPitch = 0.f;
	/** Round 6: real iron sights of our own on a 1947 gun (zs.Aim.Irons): the rear sight (the aperture's centre / the notch's
	 *  shoulders) and the front post's tip, weapon space. The sight view focuses past the rear sight (zs.Aim.DOF). */
	bool bIronSights = false;
	FVector IronRear = FVector::ZeroVector;
	FVector IronFront = FVector::ZeroVector;

	/** Barrel end (weapon space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FVector MuzzlePoint = FVector(30.f, 0.f, 8.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FZSHandGrip RightHand;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	FZSHandGrip LeftHand;

	/** Visual kick per shot: cm backwards and degrees of muzzle climb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	float VisualKickBack = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	float VisualKickPitch = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ViewModel")
	float SwayScale = 1.f;

	// ---- Parts ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parts")
	TArray<FZSWeaponPart> Parts;

	/** Optics that swap out the gun's own sight: attachment id -> its sight point (weapon space). Fitting one hides the
	 *  bFactoryOptic parts and moves SightPoint (the gun stays where it was at the hip). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parts")
	TMap<FName, FVector> OpticSightPoints;

	/** Rail devices: attachment id -> the front of the device (weapon space), where a laser beam starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parts")
	TMap<FName, FVector> DevicePoints;

	/** Laser sight fitted: a red beam and dot at the hip (set by the attachment). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	bool bLaser = false;

	/** Weapon light fitted: the flashlight is brighter and marks infected in the beam (set by the attachment). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handling")
	bool bTacLight = false;

	/** Ammo: how hard a body shot bites an armour plate (2.2 armour-piercing, 0.5 hollow point; set by the attachment). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float ArmorDamageScale = 1.f;

	/** Ammo: incendiary rounds - hits can set a zombie alight (set by the attachment). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bIncendiary = false;

	float GetShotInterval() const { return 60.f / FMath::Max(FireRateRPM, 1.f); }
};

/** The game's pace on top of each gun's own numbers: snappier aim-down-sights, swaps and reloads (applied once per weapon; the menus show the same). */
inline void ZSApplyGamePace(FZSWeaponStats& S)
{
	S.ADSTime *= 0.75f;
	S.EquipTime *= 0.8f;
	S.TacticalReloadTime *= 0.9f;
	S.EmptyReloadTime *= 0.9f;
}

/** One resolved bullet impact, for hit markers / damage numbers / effects. */
USTRUCT(BlueprintType)
struct FZSHitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	float Damage = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bKill = false;

	/** The target was off balance (shoved, tackled, slammed): the round did half as much again. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bExposed = false;

	/** World time the hit happened. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	float Time = 0.f;
};
