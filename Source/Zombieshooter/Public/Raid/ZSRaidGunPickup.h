#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "ZSRaidGunPickup.generated.h"

class UBoxComponent;
class AZSWeaponBase;

/**
 * A fallen fighter's rifle where it dropped. Interact takes it: it replaces the gun in your hands (or fills the empty
 * slot) for the rest of the mission, as a wall buy does in the other modes. Nothing is saved: the loadout you deployed
 * with is the one you have next time. (zs.Raid.Pickups)
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidGunPickup : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSRaidGunPickup();

	void Setup(AZSWeaponBase* InGun, FName InGunId);

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual float GetHoldTime() const override { return 0.45f; }
	virtual bool NeedsLook() const override { return true; }
	virtual void Interact(AZSPlayerCharacter* Player) override;

protected:
	/** Knee-high box round the gun: catches the crosshair or the body standing over it, and nothing else. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Reach;
	UPROPERTY(Transient) TWeakObjectPtr<AZSWeaponBase> Gun;
	FName GunId;
	/** You already carry this rifle: the body gives up his magazines instead. */
	bool PlayerHasIt() const;
	bool bEmptied = false;
};
