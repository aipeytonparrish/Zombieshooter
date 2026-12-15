#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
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
	/** Dev: the gun on display, if any. */
	bool HasWeaponPreview() const { return PreviewWeapon != nullptr; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void ApplyVisuals();
	/** Locker: show the profile's survivor body. */
	void RefreshPreview();
	FDelegateHandle LookChangedHandle;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UBoxComponent> Collision;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> Table;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropA;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropB;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UStaticMeshComponent> PropC;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UTextRenderComponent> Sign;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<USkeletalMeshComponent> Preview;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PreviewGear;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Station") TObjectPtr<UCameraComponent> PreviewCamera;
	UPROPERTY(Transient) TObjectPtr<class AZSWeaponBase> PreviewWeapon;
	FVector PreviewWeaponOffset = FVector::ZeroVector;   // actor origin to the gun's bounds centre
	float PreviewWeaponTime = 0.f;
	float PreviewWeaponDistance = 100.f;
	FName PreviewItemId;
	TArray<FName> PreviewAttachments;
	void PlaceWeaponPreview();
};
