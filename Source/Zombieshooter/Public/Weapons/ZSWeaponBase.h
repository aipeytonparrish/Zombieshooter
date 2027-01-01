#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSFPAnimInstance.h"
#include "Profile/ZSProfileTypes.h"
#include "Combat/ZSForgedRounds.h"
#include "ZSWeaponBase.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USoundBase;
class USkeletalMeshComponent;
class UZSFPAnimInstance;
class UAnimSequence;
struct FZSBodyHandIK;
struct FZSHandPoseData;

/** Round 5: one gun's row of the per-gun hold table (ZSGunHoldTable.inl, made by Tools/Blender/hand_poses.py from the
 *  game's soldier and that gun's mesh). Used with zs.Hold.PerGun 1. */
struct FZSGunHold
{
	const TCHAR* Gun;
	float Carry[6];        // zs.Hold.Period: the grip from the right collarbone (forward, right, up cm at a 58.3 cm arm), pitch, yaw, roll
	float RightTurn[2];    // degrees the right hand turns about its palm: the carry, aimed (the least wrist bend)
	float LeftTurn[2];
	float RightReach;      // cm the right palm sits further out from the grip's centre line than the box put it (the mesh's surface)
	float LeftReach;
	float LeftBack;        // cm the left hand comes back along the handguard at the carry
	float RightUp;         // cm the right hand sits further up (+) or down (-) its grip, so the index reaches the trigger
	float Wrist[4];        // the stock wrist really held, where the box was not it (X0 Z0 rear low, X1 Z1 front high); zeros = the box
	float LeftHold[5];     // the support hold on the mesh: X, Z, half width, half depth, palm angle (0 = the setting); zeros = the game's
};

/** A part of a gun a hand closes round, as a bar: centre line From -> To, and across it an ellipse HalfWidth to the
 *  side (Y) by HalfDepth the other way. */
struct ZOMBIESHOOTER_API FZSGripBar
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float HalfWidth = 1.5f;
	float HalfDepth = 1.5f;
	bool IsSet() const { return !From.Equals(To, 0.1f); }
	/** A pistol grip from its bounding box, raked back at the bottom as grips are (From = bottom, To = top). */
	static FZSGripBar Grip(const FVector& Min, const FVector& Max);
	/** A handguard (or the barrel or receiver the hand holds instead) from its box, along X (From = rear, To = front). */
	static FZSGripBar Guard(const FVector& Min, const FVector& Max);
	/** A vertical grip from its box (From = bottom, To = top). */
	static FZSGripBar Upright(const FVector& Min, const FVector& Max);
	FZSGripBar Moved(const FTransform& X) const;
};

/** One hand's hold, weapon space: the bar's centre line through Point along Axis, its ellipse A along Across and B along
 *  Axis x Across; the palm faces Palm (toward the bar), wrist -> knuckles along Fingers. Reach: the bar's surface from
 *  its centre line on the palm's side. Along: share of the hand's length from the wrist to where the palm meets it. */
struct ZOMBIESHOOTER_API FZSGripHold
{
	FVector Point = FVector::ZeroVector;
	FVector Axis = FVector::UpVector;
	FVector Across = FVector::RightVector;
	FVector Palm = FVector::LeftVector;
	FVector Fingers = FVector::ForwardVector;
	float A = 1.5f;
	float B = 1.5f;
	float Reach = 1.5f;
	float Along = 0.45f;
	/** Cross-section: 2 = an oval, 3 and up = a box with rounded corners. */
	float Round = 2.f;
	/** Where the wrist goes for a hand HandLength long (cm). */
	FVector Wrist(float HandLength) const;
};

/** The animation set after loading (raw pointers; kept alive by AZSWeaponBase::KeepAlive). */
struct FZSLoadedAnimSet
{
	UAnimSequence* Fire = nullptr;
	UAnimSequence* FireAimed = nullptr;
	UAnimSequence* Reload = nullptr;
	UAnimSequence* ReloadEmpty = nullptr;
	UAnimSequence* Equip = nullptr;
	UAnimSequence* Holster = nullptr;
	UAnimSequence* Melee = nullptr;
	UAnimSequence* GrenadeThrow = nullptr;
	UAnimSequence* Inspect = nullptr;
	UAnimSequence* WeaponInspect = nullptr;
	const class UAnimMontage* InspectSoundMontage = nullptr;
	UAnimSequence* WeaponFire = nullptr;
	UAnimSequence* WeaponReload = nullptr;
	UAnimSequence* WeaponReloadEmpty = nullptr;
	const class UAnimMontage* ReloadSoundMontage = nullptr;
	const class UAnimMontage* ReloadEmptySoundMontage = nullptr;
	TArray<USoundBase*> FireSounds;
	USoundBase* FireTail = nullptr;
	USoundBase* DryFire = nullptr;
	USoundBase* EquipSound = nullptr;
	class UNiagaraSystem* MuzzleFlash = nullptr;
	TArray<FZSActionSound> ReloadSounds;
	TArray<FZSActionSound> ReloadEmptySounds;
};

/**
 * A weapon: its stats, ammo and first-person visuals. Firing, recoil, ADS and aim assist live in
 * UZSWeaponComponent on the player, which owns and drives these actors.
 *
 * Visuals are built at BeginPlay from Stats.Parts. If a part's imported mesh is missing (third-party packs not
 * restored on this PC) a coloured engine-shape placeholder is used, so the game always runs.
 */
/** 1, or less in a map whose unbound post-process volume raises exposure (the bunker: 1/16): scale local lights and glows by it. */
ZOMBIESHOOTER_API float ZSMapLightScale(UWorld* World);

UCLASS(Abstract)
class ZOMBIESHOOTER_API AZSWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AZSWeaponBase();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	FZSWeaponStats Stats;

	/** Attachment ids fitted to this gun (set before BeginPlay, e.g. via SpawnActorDeferred). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	TArray<FName> Attachments;

	/** Loot: rarity and rolled bonuses (set before BeginPlay, applied after the attachments). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	EZSRarity Rarity = EZSRarity::Common;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	TArray<FZSRolledStat> Bonuses;

	/** Real first-person animation (used when its assets are present; see FZSWeaponAnimSet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	FZSWeaponAnimSet AnimSet;

	/** High-power scope: fully aimed in, the gun drops out of view and the HUD draws a round scope picture with a fine
	 *  crosshair (AZSHUD::DrawScopeOverlay). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	bool bScopeOverlay = false;
	bool IsScopedView() const { return bScopedView; }
	int8 ScopeTurned = -1;   // (its power ring: 1 up, 0 down, -1 as it came)

	/** Upgraded at the Forge (AZSUpgradeStation): harder hitting, bigger mags, glowing finish. Once per gun. */
	bool IsForged() const { return bForged; }
	/** The tracer colour its camo gives (alpha 0 = standard). */
	FLinearColor GetTracerTint() const { return TracerTint; }
	void Forge();

	/** The special round the Forge gave this gun (Cinder or Arc), rolled once when forged. */
	EZSForgedRound GetForgedRound() const { return ForgedRound; }
	double NextForgedProcTime = 0.0;

	/** True when the animated rig loaded; false = code-posed arms + Stats.Parts. */
	bool IsAnimated() const { return bAnimated; }
	USkeletalMeshComponent* GetDriverMesh() const { return DriverMesh; }

	/** Catalog id (PST_P9, AR_M4...): what levels up when this gun gets kills. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Weapon")
	FName ItemId;

	/** Pattern overlay from ZSWeaponCatalog::Camos() on the gun's meshes (not the arms); NONE / None clears it. */
	void ApplyCamo(FName CamoId);
	/** Hangs a charm from ZSWeaponCatalog::Charms() off the gun's left side (NONE / None takes it off). It swings. */
	void ApplyCharm(FName CharmId);
	USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	UZSFPAnimInstance* GetArmsAnim() const;
	UZSFPAnimInstance* GetWeaponAnim() const;
	const FZSLoadedAnimSet& GetLoadedAnims() const { return Loaded; }

	/** Animated mode: keep the camera socket on the camera (call after the pose updates). */
	void UpdateDriverPlacement();

	/** Code-built gun on the rifle animation rig (AZSWeapon_TacticalAR::ApplyRifleRig); its parts ride the rig's weapon bone. */
	void BorrowRifleRig();
	bool IsBorrowedRig() const { return bAnimated && BorrowRoot != nullptr; }
	USceneComponent* GetBorrowRoot() const { return BorrowRoot; }
	/** The bars a hand closes round (the pistol grip and the handguard) are known: the gun has holds of its own. */
	bool HasHoldBars() const { return GripBar.IsSet() && GuardBar.IsSet(); }
	/** The gun's drawn parts, for a copy of it in the hero's hands while a scene films him from outside. */
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetPartComponents() const { return PartComponents; }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetNoCamoParts() const { return NoCamoParts; }
	/** Weapon-space nudge of a borrowed rig's grip (tuning; +X moves the gun back in the hand). */
	FVector BorrowGripNudge = FVector::ZeroVector;

	// ---- Third person (the gun is held by the visible body) ----
	/** Freezes the gun's own mesh in weapon space (animated guns leave their first-person rig) and works out the points
	 *  below. Weapon space: X along the sight line, Z up. Called once after spawning. */
	void PrepareThirdPerson();
	/** Where the shooter's eye sits behind the sights (the cheek weld), weapon space. */
	FVector TPEyeAnchor = FVector::ZeroVector;
	/** The rear end of the gun (weapon space X, cm), from its meshes. */
	float GetButtX() const;
	mutable float ButtX = 1.f;   // (1 = not measured yet)
	/** Wrist positions for the body's hand IK, weapon space. */
	FVector TPRightGrip = FVector::ZeroVector;
	FVector TPLeftGrip = FVector::ZeroVector;
	/** Grip frames in weapon space (wrist -> knuckles, palm facing) and curls (middle-ring-pinky, index, thumb). */
	FVector TPRightFingers = FVector(0.85f, -0.1f, -0.5f), TPRightPalm = FVector(0.f, -1.f, 0.f);
	FVector TPLeftFingers = FVector(0.85f, 0.5f, -0.15f), TPLeftPalm = FVector(0.f, 1.f, 0.f);
	FVector TPRightCurl = FVector(60.f, 25.f, 25.f), TPLeftCurl = FVector(65.f, 60.f, 20.f);
	bool bThirdPersonReady = false;
	/** First person, his body seen from outside (a filmed scene, his shadow): the third-person grip data above for this gun,
	 *  without turning the gun into a third-person one. Begin swaps it in, End puts the first-person hold's back. */
	void BeginOutsideHold();
	void EndOutsideHold();
	FVector OutsideWas[9];
	/** The parts of the gun the hands close round in third person: the pistol grip, the handguard, and a vertical grip
	 *  (held only with UB_VGRIP fitted). The code-built guns give them in weapon space; the animated ones in their gun
	 *  mesh's own space (bGripBarsInMeshSpace), which PrepareThirdPerson moves into weapon space. Unset ones are made
	 *  from the wrist positions. */
	FZSGripBar GripBar, GuardBar, ForeGripBar;
	/** A grip that hangs under the barrel and is gripped like a handle (vertical, short, or with legs in it). */
	bool HasForegrip() const;
	/** The SEAL raid: an angled grip or a hand stop. The hand still cups the handguard, but at UnderX (0: none fitted), and
	 *  round UnderDrop cm more of it. */
	float UnderX = 0.f, UnderDrop = 0.f;
	/** Those bars are where the model really has them (the raid's guns: Tools/Seal/hold_boxes.py). */
	bool bTrueBars = false;
	/** Round 5 (zs.Hold.PerGun): this gun's row of the per-gun hold table, the stock wrist it gives in place of GripBar (the
	 *  Gewehr 41s), and the finger poses made for it in Blender (static data, never freed); null / unset = none. */
	const FZSGunHold* GunHold = nullptr;
	FZSGripBar WristBar5;
	const FZSHandPoseData* HandPose = nullptr;
	/** Round 6 (zs.Hold.R6, set each frame by ZSHoldR6Stance for the body holding the gun, read by FillBodyHandIK): the
	 *  chest's turn (degrees, + = left shoulder forward), the lean back (degrees) and the firing elbow drawn back (0..1). */
	mutable float HoldTwist = 0.f, HoldBackLean = 0.f, HoldElbowBack = 0.f, HoldPosture = 0.f, HoldRest = 0.f;
	mutable float HoldRightTurn = 0.f;
	/** Which of the gun's ways of being carried (ZSSealHold; -1 = the game's, the owner's own pick; 0 to 2 = ways A, B and C of the approval page). */
	mutable int32 HoldOption = -1;
	/** The front of the trigger's blade (weapon space), when it is known: the shooting finger goes to it. */
	FVector TriggerAt = FVector::ZeroVector;
	bool bTriggerAt = false;
	static bool FindTrigger(const TCHAR* Gun, FVector& Out);
	mutable bool bHoldRightTurn = false;
	static const FZSGunHold* FindGunHold(const TCHAR* Gun);
	static const FZSHandPoseData* LoadHandPose(const TCHAR* Gun);
	/** The gun's table gives its support hand's place (Stats.LeftHand): the hand holds the handguard there, not at zs.Grip.GuardAt. */
	bool bLeftHoldFromSpec = false;
	/** ForeGripBar is part of the gun itself (the MP40's magazine housing), not a fitted vertical grip: always held. */
	bool bForeGripFixed = false;
	/** A laser sight shows its dot and no beam. */
	bool bNoLaserBeam = false;
	bool bGripBarsInMeshSpace = false;
	/** Both hands on this gun for a body's hand IK, in the body's component space: wrists, hand frames, and the bars to
	 *  close the fingers round. HandLength: the body's wrist -> middle knuckle. Trigger: 0 = finger off it .. 1 = on it. */
	void FillBodyHandIK(FZSBodyHandIK& IK, const FTransform& WeaponToWorld, const FTransform& BodyXf, float HandLength, float Trigger) const;
	/** The two holds (weapon space) made from the bars and the zs.Grip.* settings; false when the gun has no bars. */
	bool MakeHolds(FZSGripHold& Right, FZSGripHold& Left) const;
	/** Grip and handguard bars of the usual size where the wrists were put, for guns that do not give their own. */
	void FillMissingGripBars();

	/** Fire sound (random variation) + weapon fire clip + muzzle flash. */
	void PlayShotEffects(bool bAimed, float Loudness = 1.f);
	void PlayFireTail();
	void PlayDryFire();

	// ---- Optional sounds (owner-provided assets later; silent when unset) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon|Audio")
	TObjectPtr<USoundBase> FireSound;

	/** Gunshot loaded at BeginPlay when FireSound is unset (lets C++ guns name a sound without loading it at startup). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon|Audio")
	TSoftObjectPtr<USoundBase> FireSoundAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon|Audio")
	TObjectPtr<USoundBase> DryFireSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapon|Audio")
	TObjectPtr<USoundBase> ReloadSound;

	// ---- Ammo ----
	UFUNCTION(BlueprintPure, Category = "ZS|Weapon")
	int32 GetAmmoInMag() const { return AmmoInMag; }

	UFUNCTION(BlueprintPure, Category = "ZS|Weapon")
	int32 GetReserveAmmo() const { return ReserveAmmo; }
	/** Sidearms never run dry: the reserve is unlimited (shown as an infinity sign), so you can always fight back. Round 6
	 * (the owner: "we should have unlimited ammo"): every gun, while zs.Ammo.Unlimited is 1 - magazines and reloads stay. */
	bool HasInfiniteReserve() const;
	bool IsReserveFull() const { return HasInfiniteReserve() || ReserveAmmo >= Stats.MaxReserve; }
	void RefillReserve() { ReserveAmmo = Stats.MaxReserve; }
	void AddReserveMags(int32 Mags) { ReserveAmmo = FMath::Min(Stats.MaxReserve, ReserveAmmo + FMath::Max(1, Stats.MagSize) * Mags); }

	UFUNCTION(BlueprintCallable, Category = "ZS|Weapon")
	void RefillAmmo();

	bool ConsumeRound();
	bool CanReload() const;

	/** Moves rounds from reserve into the magazine. bWasEmpty decides whether a chambered round is kept. */
	void CommitReload(bool bWasEmpty);

	// ---- Fire mode ----
	EZSFireMode GetFireMode() const;
	void CycleFireMode();

	// ---- Visuals ----
	FVector GetMuzzleWorldLocation() const;
	FTransform GetWeaponSpaceToWorld() const;
	void PlayMuzzleFlash();
	/** 1947: the colour this gun fires in - blue for a United States make, red for a Reich one, whoever holds it (alpha 0
	 *  outside the war, or for a gun of neither make: then Fallback). */
	FLinearColor GetWarTint(const FLinearColor& Fallback = FLinearColor::Transparent) const;
	/** A soldier's shot (soldiers fire without PlayMuzzleFlash): the muzzle light flashes once in Colour and fades. Only
	 *  while the gun is ticking (the fade runs in Tick). */
	void PulseMuzzleLight(const FLinearColor& Colour, float Scale = 1.f);
	/** Puts the muzzle light out now (a gun whose tick is stopping would leave it lit). */
	void KillMuzzleLight();
	/** Dims the gun's own glowing strips (the Meshy guns' GlowStrength) by Dim, 0..1: down the sights the strip right
	 *  under the eye glared across the bottom of the picture. */
	void SetSightGlow(float Dim, float ScaleIs = -1.f);   // (ScaleIs: instead of zs.Gun.Glow, for a gun in another man's hands)
	TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> SightGlowMIDs;
	TArray<float> SightGlowBase;
	float SightGlowShown = 0.f;
	float SightGlowScale = -1.f;   // (zs.Gun.Glow as last applied; -1 = never)
	bool bSightGlowFound = false;

	/** Flash size / light scale for the next shot (the weapon component shrinks it while aiming down sights). */
	float MuzzleFlashScale = 1.f;
	/** The SEAL mission's own-gun dimming (zs.Raid.OwnFlash) of the muzzle light, held through its fade. */
	float OwnLightScale = 1.f;

	/** Offsets the magazine part(s) (weapon space) - used by the procedural reload. */
	void SetMagazineOffset(const FVector& Offset, const FRotator& Rotation);
	/** The gun has separate magazine part(s) the reload can pull out, drop and put back. */
	bool HasMagazineParts() const { return MagazineComponents.Num() > 0; }
	/** Centre of the magazine (weapon space): where the left hand takes hold of it. */
	FVector GetMagazineCenter() const { return MagazineCenter; }
	/** Hides the magazine while the hand is away fetching a new one. */
	void SetMagazineHidden(bool bHide);
	/** Throws a copy of the magazine out of the gun into the world, from where the player sees it, with Velocity. */
	void DropMagazineCopy(const FVector& Velocity);
	/** Animated rigs, from the pack's reload cues: the gun's own magazine hidden, a fresh one in the hand (on the rig's
	 *  reserve-magazine bone). Both off = the normal gun. */
	void SetRigMagCues(bool bHideMain, bool bShowReserve);
	/** Animated rigs: the old magazine falls out of the gun (the pack's drop cue). */
	void DropRigMagazine(const FVector& Velocity);
	/** For a still picture (the icon studio): a gun on a borrowed rig, whose skeleton is never posed there, gets its
	 *  magazines back where the gun's own parts put them (unposed, the rig's magazine bone sits elsewhere). */
	void SeatMagazinesForStill();
	/** The rig's magazine bones (for the log). */
	FString DescribeRigMags() const;

	/** Dev: set the rounds in the magazine (the reload test). */
	void SetAmmoInMagForTest(int32 Rounds) { AmmoInMag = FMath::Clamp(Rounds, 0, Stats.MagSize); }

	/** Shows or hides all first-person visuals. */
	void SetWeaponVisible(bool bVisible);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Weapon")
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Weapon")
	TObjectPtr<UPointLightComponent> MuzzleLight;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Weapon")
	TObjectPtr<USkeletalMeshComponent> DriverMesh;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Weapon")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeepAlive;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PartComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> MagazineComponents;

	/** Helpers for subclass constructors. */
	static FZSWeaponPart MakeImportedPart(FName Name, const TCHAR* MeshPath, bool bMagazine = false);
	static FZSWeaponPart MakeBoxPart(FName Name, const FVector& Min, const FVector& Max, const FLinearColor& Color, bool bMagazine = false);
	static FZSWeaponPart MakeCylinderPart(FName Name, const FVector& Center, float Length, float Diameter, const FLinearColor& Color);

private:
	void BuildVisuals();
	bool TryBuildAnimated();
	/** Places BorrowRoot on the weapon bone so the gun's grip sits in the aimed right hand, and solves ADSViewOffset. */
	void SolveBorrowedRig();

	/** Parent of a borrowed-rig gun's parts (on the driver's weapon bone). */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BorrowRoot;

	FZSLoadedAnimSet Loaded;
	bool bAnimated = false;

	TArray<FTransform> MagazineBaseTransforms;
	TArray<TPair<TObjectPtr<UStaticMeshComponent>, uint8>> ScopedParts;   // parts that swap when fully scoped in
	bool bScopedView = false;
	bool bForged = false;
	FLinearColor TracerTint = FLinearColor::Transparent;
	EZSForgedRound ForgedRound = EZSForgedRound::None;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> ForgeMID;
	struct FFlatPart { TWeakObjectPtr<UStaticMeshComponent> Comp; FTransform Base; float PivotX = 0.f; };
	TArray<FFlatPart> FlatParts;   // optic housings squashed flat while aiming
	float FlatAlpha = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> NoCamoParts;
	// Nanite parts (the 1947 guns) draw no overlay material: a finish is painted on through their own material's tint,
	// saturation, contrast, roughness and metal. Each such part's own values, to go back to for the factory finish.
	struct FPaintedPart { TWeakObjectPtr<UStaticMeshComponent> Comp; float Sat = 1.f, Con = 1.f, Rough = 1.f, Metal = 1.f; FLinearColor Tint = FLinearColor::White; };
	TArray<FPaintedPart> PaintedParts;
	void PaintNaniteParts(FName CamoId);
	/** Laser sight: a short beam on the view model and a dot in the world where the hip shot goes. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LaserBeam;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LaserDot;
	bool bLaserDotTried = false;   // the dot's assets are looked up once, not every frame
	FVector LaserOrigin = FVector::ZeroVector;
	void TickLaser();
	FVector MagazineCenter = FVector::ZeroVector;
	bool bMagazineHidden = false;

	/** The charm: a pivot on the gun (aimed by the swing), a chain hanging from it and the trinket at its end. */
	UPROPERTY(Transient) TObjectPtr<USceneComponent> CharmPivot;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CharmChain;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CharmMesh;
	FName CharmId;
	FVector CharmHang = FVector(0.f, 0.f, -1.f);   // the chain's direction (world), swung by the gun's motion
	FVector CharmHangVel = FVector::ZeroVector;
	FVector CharmLastPos = FVector::ZeroVector;
	FVector CharmLastVel = FVector::ZeroVector;
	bool bCharmFresh = true;
	void TickCharm(float DeltaSeconds);

	/** Rig magazines: the main bone (the magazine in the gun) and the reserve bone (the fresh one the hand brings). */
	void SetupRigMags(const TArray<UStaticMeshComponent*>& MainMags);
protected:
	/** An animated gun's rig is up: a gun with a body of its own hangs it on the rig's bones here (the rig's own mesh then hidden). */
	virtual void DressRig() {}
	/** One piece of such a body, on a bone of the rig: Place is in the rig mesh's own space, as it lies in its reference pose. */
	UStaticMeshComponent* HangOnRig(const TCHAR* Mesh, FName Bone, const FTransform& Place, UMaterialInterface* Material = nullptr);
private:
	FName RigMainMagBone;
	FName RigReserveMagBone;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RigMainMags;
	/** The magazine fitted to a skinned gun whose own mesh has none (the M4's pack mesh: its magazine is separate). */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RigFittedMags;
	/** Where each magazine sat on the gun before it went on to the rig's magazine bone (SeatMagazinesForStill). */
	struct FMagHome { TWeakObjectPtr<UStaticMeshComponent> Mag; TWeakObjectPtr<USceneComponent> Parent; FName Socket; FTransform Rel; };
	TArray<FMagHome> RigMagHomes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RigReserveMags;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> RigDropMesh;   // the empty magazine dropped by a pack gun
	bool bRigMagInMesh = false;   // the pack gun's own magazine is skinned in (hidden by bone)
	bool bRigMainHidden = false;
	bool bRigReserveShown = false;

	int32 AmmoInMag = 0;
	int32 ReserveAmmo = 0;
	int32 FireModeIndex = 0;
	float MuzzleFlashTime = 0.f;
	/** Barrel smoke: heat builds per shot and bleeds off after the firing stops (see Tick). */
	float BarrelHeat = 0.f;
	float TimeSinceFlash = 0.f;
	float SmokeTimer = 0.f;
};

/** Round 6 (holds-r6, zs.Hold.R6; ZSWeaponBase.cpp): the stance of the gun W for the body holding it, once a frame after
 *  the carry and the shouldered place are blended into Local (the gun's cheek point from the head, cm, in the body's
 *  facing). Aim: 0 carried .. 1 up; Hip: how far it is up and pointed without its sights; Sprint 0..1. A gun fired from
 *  the hip or under the arm (the MG 42, the BAR) goes there; ForwardLean takes that stance's lean; the chest's turn, the
 *  lean back and the elbow are left on the gun for FillBodyHandIK. */
void ZSHoldR6Stance(const class AZSWeaponBase* W, const class USkeletalMeshComponent* Body, float BodyYawDeg, const FRotator& AimRot, float Aim, float Hip, float Sprint, FVector& Local, float& ForwardLean);
