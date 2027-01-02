#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSRaidCivilian.generated.h"

class UAnimSequence;
class UStaticMeshComponent;
class UZSHealthComponent;
class AZSGameMode_Raid;

/**
 * An unarmed body: standing about (a few idles), walking, running, crouched with the head down, and a fall when shot.
 * Unarmed clips from MovementAnimsetPro (the same mannequin bones as every body in the game). Code-driven, like the
 * rest: no Anim Blueprint.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSCivilianAnimInstance : public UZSLayeredAnimInstance
{
	GENERATED_BODY()

public:
	/** Ground speed (cm/s), set by the civilian each frame. */
	float Speed = 0.f;
	/** Crouched down, head low (afraid). */
	bool bCower = false;
	bool HandsUp() const { return bHandsUp; }
	/** Sat at the wheel: only the steadiest, most upright few seconds of what he is busy with, to and fro. */
	void SitUpright();
	/** A telephone in his right hand: at his ear, or held up before his eyes (0..1 each). The arm is bent to it, whatever the rest of him does. */
	float PhoneAtEar = 0.f, PhoneAtEyes = 0.f;
	/** A woman's arms are let down to her sides as she walks and stands: the walk was filmed on a broad man, and his arms hung a foot from her. */
	bool bArmsDown = false;
	float ArmsDownWeight() const { return bArmsDown && !Death ? WalkW + (JobSeq ? 0.f : IdleW) : 0.f; }
	/** Which of the idles he stands in (any number: it wraps). */
	int32 IdleVariant = 0;
	/** What he is busy with, as filmed (EZSCivJob, 1 on): instead of an idle. False = that clip is not on this PC. */
	bool SetJob(int32 Job);
	// Into what he does standing still, with no blend (he was put there, he did not walk).
	void SettleNow() { IdleW = 1.f; WalkW = RunW = CowerW = 0.f; }
	/** How much of him is at his work (0 = running or afraid): the glass or the hoe is in his hands while this is up. */
	float JobWeight() const { return JobSeq && !Death ? IdleW : 0.f; }

	/** Falls dead: forward when shot from behind. Returns the fall's length (s); 0 = no clip loaded. */
	float PlayDeath(bool bForward);
	bool IsDying() const { return Death != nullptr; }
	bool HasClips() const { return Walk != nullptr; }

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;
	/** What he is at (EZSCivJob), for the fingers that close round it. */
	int32 GetJob() const { return JobId; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	int32 JobId = 0;
	void LoadClips();
	UAnimSequence* Load(const TCHAR* Path) const;

	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Idles;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> JobSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Run;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Cower;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Death;

	float IdleT = 0.f, WalkT = 0.f, RunT = 0.f, CowerT = 0.f, DeathT = 0.f;
	bool bClipsTried = false;   // (one try: a missing pack is not looked for again every frame)
	float IdleW = 1.f, WalkW = 0.f, RunW = 0.f, CowerW = 0.f, DeathW = 0.f;
	bool bHandsUp = false;
	float CowerDir = 1.f;
	float UprightFrom = 0.f, UprightLong = 0.f;
	float RunPace = 386.f;   // (the ground speed the run was made at)
};

/** What a villager is doing when the team comes by (filmed or made in Meshy: A_ZS_Seal_CivTea, CivTalk, CivHoe, CivStall, CivKnead, CivElder). */
enum class EZSCivJob : uint8 { None, Tea, Talk, Hoe, Stall, Knead, Elder };

UENUM()
enum class EZSCivState : uint8
{
	/** Standing about at home. */
	Idle,
	/** Walking somewhere nearby, as people do. */
	Stroll,
	/** Running for shelter: there is shooting. */
	Flee,
	/** Down low and staying there. */
	Cower,
	/** The captive, cut loose: keeps close behind whoever freed him, down when he is down. */
	Follow,
	Dead,
};

/**
 * A civilian at the target: the villagers in the hamlet outside the west wall and the few men who work inside the
 * compound. Unarmed, in plain clothes; they go about their evening until the shooting starts, then run for the
 * nearest door and get down. Neither side's fighters target them. Rules of engagement (AZSGameMode_Raid::
 * CivilianHurt): one of the leader's rounds in a civilian is a "check fire"; a second, or a dead civilian, ends the
 * operation.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidCivilian : public ACharacter
{
	GENERATED_BODY()

public:
	AZSRaidCivilian();

	// ---- Set before FinishSpawning ----
	/** Where he stands about; he walks among StrollPoints from here. */
	FVector Home = FVector::ZeroVector;
	float HomeYaw = 0.f;
	TArray<FVector> StrollPoints;
	/** Where he runs when the shooting starts (a doorway, a room). Zero = gets down where he is. */
	FVector Shelter = FVector::ZeroVector;
	/** Which clothes (0..3). */
	int32 Look = 0;
	/** A shade over the cloth of that body (white: as it was made), so that two of a kind in one street are not twins. */
	FLinearColor Cloth = FLinearColor::White;
	static void Tint(class USkinnedMeshComponent* On, const FLinearColor& Shade);
	static constexpr int32 Shades = 3;
	static FLinearColor ShadeOf(int32 i);
	/** Stays put (sits by the fire, stands at a door): never strolls. */
	bool bStays = false;
	EZSCivJob Job = EZSCivJob::None;

	/** Held by them (operation NIGHT HERON): on the floor where they keep him till he is cut loose; strays do him less harm. */
	bool bCaptive = false;
	/** Cut loose: up, and after this man from now on. */
	void Free(AActor* Who);
	void Hold();
	/** Aboard: down on the cabin's floor, and carried along. */
	void RideIn(AActor* Craft, const FVector& At, float Yaw, bool bDrives = false);

	/** Something in his hands (a hoe, a glass). */
	bool HasTool() const { return Tool.Num() > 0; }
	bool IsAlive() const { return State != EZSCivState::Dead; }
	/** Already counted among the wounded (so a man wounded and then killed is one person, not two). */
	bool bWoundCounted = false;
	/** The team has told this one to stay down. */
	bool bToldToStay = false;
	bool IsWoman() const;
	EZSCivState GetState() const { return State; }
	FVector GetChestLocation() const;

	/** A gunshot or an explosion at Where. */
	void HearShooting(const FVector& Where);
	/** Rounds are going past him, or somebody is shooting through where he runs: flat on the ground, now. */
	void GetLow();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const struct FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	UFUNCTION() void HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION() void HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser);

	void Dress();
	/** The glass or the hoe: made once, kept in his hands while he works, dropped from sight when he runs. */
	void TickTool();
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Tool;
	FVector ToolAt = FVector::ZeroVector;   // (where the board lies, or the stick is planted)
	void SetState(EZSCivState NewState);
	bool MoveTo(const FVector& Where, float Speed);
	void StopMoving();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UZSHealthComponent> Health;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Clothes;
	UPROPERTY(Transient) TObjectPtr<UZSCivilianAnimInstance> BodyAnim;
	TWeakObjectPtr<AZSGameMode_Raid> Raid;
	TWeakObjectPtr<AActor> Lead;
	double NextStep = 0.0, FearAt = -100.0;
	void TickFollow(double Now, bool bArrived);

	EZSCivState State = EZSCivState::Idle;
	double StateTime = 0.0;
	// Dead: the body goes limp at the end of its fall, and is put to rest once it has lain still.
	void GoLimp();
	void CheckRest();
	FTimerHandle LimpTimer, RestTimer;
	float StillFor = 0.f;
	float NextStroll = 0.f;
	FVector FearFrom = FVector::ZeroVector;
	FVector LastHitLocation = FVector::ZeroVector;
	FVector LastHitDirection = FVector::ForwardVector;
	FVector MoveGoal = FVector::ZeroVector;
	bool bMoving = false;
	float WantYaw = 0.f;
};
