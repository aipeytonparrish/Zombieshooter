#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSWarLeader.generated.h"

class UAnimSequence;
class UZSHealthComponent;
class AZSGameMode_War;

/**
 * The Dread Commander's body: unarmed clips (MovementAnimsetPro) for the stride and the stand, a right-hand strike for
 * the blade (the sword is skinned rigidly to hand_r, so a punch is a slash), a flinch when hit hard, and a fall.
 * Never the rifle clips: with a rifle pose the blade goes up through his own head.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSLeaderAnimInstance : public UZSLayeredAnimInstance
{
	GENERATED_BODY()

public:
	float Speed = 0.f;

	/** A swing of the blade; returns its length (s), 0 if no clip. */
	float PlayStrike(int32 Which);
	void PlayFlinch(bool bLeft);
	float PlayDeath(bool bForward);
	bool IsStriking() const { return Strike != nullptr; }

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;

private:
	void LoadClips();
	UAnimSequence* Load(const TCHAR* Name) const;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Run;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Strikes;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Flinches;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Strike;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Flinch;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Death;
	float IdleT = 0.f, WalkT = 0.f, RunT = 0.f, StrikeT = 0.f, FlinchT = 0.f, DeathT = 0.f;
	float IdleW = 1.f, WalkW = 0.f, RunW = 0.f, StrikeW = 0.f, FlinchW = 0.f, DeathW = 0.f;
	bool bTried = false;
};

/**
 * The last mission's quarry (Docs/War1947.md, "The campaign"): the Reich's Dread Commander, a cyborg in a black coat
 * with a red blade, two metres tall. He walks at whoever is nearest of yours (you first), swings when he is close and
 * takes a great deal of killing; plate turns most of a round. Your squad shoots at him like any of theirs
 * (AZSGameMode_Raid::GetExtraEnemy). His health is on the HUD (AZSGameState_Raid::WarBossHealth).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarLeader : public ACharacter
{
	GENERATED_BODY()

public:
	AZSWarLeader();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** His plate: a round gets zs.War.LeaderPlate of itself through; a blast all of it. */
	virtual float TakeDamage(float Damage, const struct FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	bool IsAlive() const;
	float GetHealthFraction() const;
	UZSHealthComponent* GetHealth() const { return Health; }
	/** Tests: straight to the ground. */
	void KillNow();

private:
	UFUNCTION() void HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION() void HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser);

	AActor* PickQuarry() const;
	void Swing(float Distance);
	void Land();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UZSHealthComponent> Health;
	UPROPERTY(Transient) TObjectPtr<UZSLeaderAnimInstance> BodyAnim;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> EyeGlow;
	TWeakObjectPtr<AActor> Quarry;
	TWeakObjectPtr<AZSGameMode_War> War;
	double NextThink = 0.0;
	double SwingAt = -1.0;      // (when the blade lands, mid-swing)
	double SwingEnds = 0.0;
	double NextSwing = 0.0;
	/** How long he has stood still (as near as he can get), and how far this stroke reaches. */
	float StillFor = 0.f;
	float StrikeReach = 280.f;
	double NextFlinch = 0.0;
	double NextTaunt = 0.0;
	float FlinchBank = 0.f;      // (damage since the last flinch)
	bool bDead = false;
};
