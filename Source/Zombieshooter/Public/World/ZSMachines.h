#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "Rounds/ZSGameState_Survival.h"
#include "ZSMachines.generated.h"

class UBoxComponent;
class UPointLightComponent;
class UTextRenderComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UNiagaraComponent;
class USoundBase;
class AZSPlayerCharacter;

/**
 * Round-based survival machines for the maps (classic "turn the power on, then spend your points" loop):
 *   AZSPowerSwitch     - the generator: pull-start it once and the power comes on for the rest of the run
 *   AZSPerkMachine     - a perk for run cash (needs power), kept until the run ends (EZSPerk)
 *   AZSUpgradeStation  - the Forge: upgrades the gun in your hands once (needs power)
 *   AZSFireTrap        - a lever that floods a doorway with fire for a while (needs power, then cools down)
 *   AZSExplosiveBarrel - shoot it: a fireball that tears through the horde (back every round)
 */

/** Shared bits: an interaction box, a label and a light; power state from the survival game state. */
UCLASS(Abstract)
class ZOMBIESHOOTER_API AZSMachineBase : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSMachineBase();

	/** Run cash it costs (0 = free). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	int32 Cost = 1000;

	/** Does nothing until the generator has been started. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	bool bNeedsPower = true;

	static bool IsPowerOn(const UWorld* World);

	virtual FText GetInteractPrompt() const override { return FText::GetEmpty(); }
	virtual void Interact(AZSPlayerCharacter* Player) override {}

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	/** Called once when the power first counts as on (and at BeginPlay with the current state). */
	virtual void OnPowerChanged(bool bOn) {}
	/** Takes the cost from run cash, or toasts what's missing. */
	bool Pay(AZSPlayerCharacter* Player, int32 Price) const;
	/** Toasts "needs power" when it's off. */
	bool CheckPower(AZSPlayerCharacter* Player) const;
	void PlayBuySound(USoundBase* Sound = nullptr) const;
	static UMaterialInterface* GlowMaterial();
	UStaticMeshComponent* AddMesh(const TCHAR* Path, const FTransform& Relative, FName Name);
	UStaticMeshComponent* AddGlowPanel(const FTransform& Relative, const FLinearColor& Color, FName Name);

	UPROPERTY(VisibleAnywhere, Category = "ZS|Machine")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Machine")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Machine")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> BuySound;

	bool bPowerSeen = false;
	float PowerFlicker = 0.f;   // the lights stutter on when the power arrives
	float LightIntensity = 30.f;
};

/** The generator. Interact to pull-start it: the power comes on everywhere (machines, traps, lights tagged ZSPowerLight). */
UCLASS()
class ZOMBIESHOOTER_API AZSPowerSwitch : public AZSMachineBase
{
	GENERATED_BODY()

public:
	AZSPowerSwitch();

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void OnPowerChanged(bool bOn) override;

private:
	void TurnOn(AZSPlayerCharacter* Player);

	/** Lights tagged ZSPowerLight and their full brightness: dimmed and flickering until the power comes on. */
	struct FPowerLight { TWeakObjectPtr<class ULightComponent> Light; float Full = 0.f; };
	TArray<FPowerLight> PowerLights;
	float FlickerTimer = 0.f;
	float WarmUp = -1.f;   // seconds of stutter as the lights come up
	int32 TipRound = 0;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Machine")
	TObjectPtr<USkeletalMeshComponent> Generator;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Exhaust;

	bool bStarting = false;
};

/** A perk machine: a tall cabinet with a glowing sign. */
UCLASS()
class ZOMBIESHOOTER_API AZSPerkMachine : public AZSMachineBase
{
	GENERATED_BODY()

public:
	AZSPerkMachine();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	EZSPerk Perk = EZSPerk::IronHide;

	virtual FText GetInteractPrompt() const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;

	/** Give a perk's effect (also used by dev commands). */
	static void ApplyPerk(AZSPlayerCharacter* Player, EZSPerk Perk);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void OnPowerChanged(bool bOn) override;

private:
	void BuildLook();
	static void SecondWindBlast(AZSPlayerCharacter* Player);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Sign;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Strips;
};

/** The Forge: the gun in your hands comes out harder hitting with bigger mags and a molten finish (once per gun). */
UCLASS()
class ZOMBIESHOOTER_API AZSUpgradeStation : public AZSMachineBase
{
	GENERATED_BODY()

public:
	AZSUpgradeStation();

	virtual FText GetInteractPrompt() const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void OnPowerChanged(bool bOn) override;

private:
	void BuildLook();
	bool bBuilt = false;
};

/**
 * A fire trap across a doorway / corridor: the box (TrapExtent, centred TrapOffset from the actor) fills with fire for
 * ActiveTime seconds when the lever is pulled, burning every zombie in it (the player too, a little). Then CooldownTime.
 * The actor itself is the lever; place it on a wall beside the doorway.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSFireTrap : public AZSMachineBase
{
	GENERATED_BODY()

public:
	AZSFireTrap();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	FVector TrapOffset = FVector(150.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	FVector TrapExtent = FVector(100.f, 100.f, 120.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	float ActiveTime = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Machine")
	float CooldownTime = 45.f;

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Dev: light it now, free (ZSTraps). */
	void DevIgnite(AController* By) { Owner = By; SetBurning(true); }

protected:
	virtual void BeginPlay() override;

private:
	void SetBurning(bool bOn);
	FBox TrapBox() const;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Machine")
	TObjectPtr<USkeletalMeshComponent> Lever;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Flames;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> FireLight;

	TWeakObjectPtr<AController> Owner;
	float ActiveLeft = 0.f;
	float CooldownLeft = 0.f;
	float PlayerBurnTimer = 0.f;
	float BurnTimer = 0.f;
};

/** A fuel drum: a few bullets and it goes up, killing what's near it. It's back at the start of every round. */
UCLASS()
class ZOMBIESHOOTER_API AZSExplosiveBarrel : public AActor
{
	GENERATED_BODY()

public:
	AZSExplosiveBarrel();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Barrel")
	float Toughness = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Barrel")
	float Radius = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Barrel")
	float Damage = 700.f;

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;

	void Explode(AController* By);

protected:
	virtual void BeginPlay() override;

private:
	void Restore();

	UPROPERTY(VisibleAnywhere, Category = "ZS|Barrel")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Barrel")
	TObjectPtr<UPointLightComponent> Flash;

	float Taken = 0.f;
	bool bGone = false;
	int32 GoneRound = 0;
	float FlashLeft = 0.f;
	float ChainDelay = -1.f;
	TWeakObjectPtr<AController> ChainBy;
};
