#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSStation.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UTextRenderComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UCameraComponent;

UENUM(BlueprintType)
enum class EZSStationType : uint8
{
	MapTable,     // level select + deploy
	Armory,       // inventory, loadouts, attachments
	Market,       // daily rotating shop
	Character,    // character creator
	Missions      // dailies, weeklies, story
};

/** A bunker station: walk up, press Interact, its menu opens (UZSBunkerMenus). */
UCLASS()
class ZOMBIESHOOTER_API AZSStation : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSStation();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Station")
	EZSStationType Type = EZSStationType::MapTable;
	/** Out in the field (the military front end): no furniture, only what the station shows (the operator, the gun). */
	bool bFieldDress = false;

	virtual FText GetInteractPrompt() const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;

	static FText StationName(EZSStationType Type);

	/** Locker: the camera the character menu looks through (the armory's frames the gun on display). */
	UCameraComponent* GetPreviewCamera() const { return PreviewCamera; }
	/** The floating station name (hidden in the front-end, where the stations are just scenery). */
	void SetSignHidden(bool bHideSign);

	/** Armory gunsmith: put this gun, with these attachments, on display in front of the preview camera. */
	void ShowWeaponPreview(FName ItemId, const TArray<FName>& Attachments);
	void HideWeaponPreview();
	/** The gun on the bench tries a camo on (the camo page's highlight). */
	void PreviewCamo(FName CamoId);
	void PreviewCharm(FName CharmId);
	/** Locker: the survivor tries this look on (the gear page's highlight); ClearPreviewLook goes back to the profile's. */
	void PreviewLook(const FZSCharacterLook& Look);
	void ClearPreviewLook();
	/** Dev: the gun on display, if any. */
	bool HasWeaponPreview() const { return PreviewWeapon != nullptr; }
	/** Turn the bench gun by hand (right stick / mouse): yaw round, roll to show the top or underside. The slow
	 *  automatic sway pauses while it is being turned and eases back after a couple of seconds. */
	void SpinWeaponPreview(float YawDegrees, float RollDegrees);
	/** The locker: turn the survivor round (right stick / mouse); 0 puts them back facing the camera. */
	void TurnSurvivor(float YawDegrees);
	void ResetSurvivorTurn();
	/** Gunsmith: frame one part of the bench gun (an EZSAttachmentSlot as int) - the camera closes in on the optic,
	 *  muzzle, grip, magazine, stock or rail; -1 = the whole gun. Eased. */
	void SetPreviewFocus(int32 Slot);
	/** 1947 gunsmith: the bench as a studio - the gun in the middle of the frame over a dark table, a dark wall behind it,
	 *  a lamp on it (no shadows); false puts the plain bench back. */
	void SetStudio(bool bOn);
	/** The gun on display (the gunsmith's callouts point at its parts). */
	class AZSWeaponBase* GetPreviewWeapon() const { return PreviewWeapon; }
	bool IsStudio() const { return bStudio; }
	/** The 1947 gunsmith: how far back the studio gun stands, times its own framing (1 on the bench; more on the parts
	 *  pages, where it sits between the words and the tiles). */
	void SetStudioScale(float InScale) { StudioScale = FMath::Clamp(InScale, 0.5f, 3.f); }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void ApplyVisuals();
	/** Out in the field (bFieldDress): no table or props, nothing to bump into. */
	void HideFurnitureInTheField();
	/** Locker: show the profile's survivor body. */
	void RefreshPreview();
	FDelegateHandle LookChangedHandle;
	bool bLookOverride = false;
	FZSCharacterLook LookOverride;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UBoxComponent> Collision;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> Table;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropA;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropB;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropC;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UTextRenderComponent> Sign;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<USkeletalMeshComponent> Preview;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PreviewGear;
	UPROPERTY(Transient) TObjectPtr<class UZSBodyGlovesComponent> PreviewGloves;   // the look's gloves on the survivor's hands
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UCameraComponent> PreviewCamera;
	UPROPERTY(Transient) TObjectPtr<class AZSWeaponBase> PreviewWeapon;
	FVector PreviewWeaponOffset = FVector::ZeroVector;   // actor origin to the gun's bounds centre
	float PreviewWeaponTime = 0.f;
	float PreviewWeaponDistance = 100.f;
	FName PreviewItemId;
	TArray<FName> PreviewAttachments;
	float ManualYaw = 0.f;
	float SurvivorYaw = 0.f;
	bool bSurvivorReturning = false;
	int32 FocusSlot = -1;
	FBox PreviewLocalBox = FBox(ForceInit);   // the visible gun, in its own (unrotated) space
	FVector ViewOffset = FVector::ZeroVector; // eased: the point of the gun held at the screen spot
	float ViewZoom = 1.f;                      // eased: 1 = whole gun, < 1 = closer
	bool bSnapView = true;
	FVector FocusPointFor(int32 Slot) const;
	FRotator SurvivorBaseRotation = FRotator::ZeroRotator;
	bool bSurvivorBaseKnown = false;
	float ManualRoll = 0.f;
	float LastSpinTime = -100.f;   // PreviewWeaponTime of the last hand turn
	void PlaceWeaponPreview();
	bool bStudio = false;
	float StudioScale = 1.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StudioWall;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StudioTable;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> StudioKey;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> StudioRim;
	void PlaceStudio(const FVector& Spot);
};
