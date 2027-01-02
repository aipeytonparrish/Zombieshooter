#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZSRaidSoldier.generated.h"

class AZSWeaponBase;
class UStaticMeshComponent;
class AZSGameMode_Raid;
class UZSHealthComponent;
class UZSPlayerBodyAnimInstance;
class USoundBase;
class USoundAttenuation;
struct FZSBodyAnimInput;
struct FZSBodyHandIK;

UENUM()
enum class EZSRaidTeam : uint8
{
	/** The player's side: the SEAL team. */
	Seal,
	/** The compound's guards (the invented Sarab Network). */
	Hostile,
};

/** What a fighter is doing. */
UENUM()
enum class EZSRaidState : uint8
{
	/** Standing a post, weapon low, looking about. */
	Guard,
	/** Walking a route between points. */
	Patrol,
	/** Heard or half-saw something: weapon up, going to look. */
	Investigate,
	/** Has (or just had) a target: shoot, move, take cover. */
	Combat,
	/** Squad: stay with the team leader in formation. */
	Follow,
	/** Squad: hold this spot and cover it. */
	Hold,
	/** Squad: go to an ordered point, then hold. */
	MoveTo,
	/** Squad: wounded, on the ground, waiting for help. */
	Down,
	Dead,
};

/**
 * An armed human fighter for the SEAL mission: one class for both sides (the three partners and the compound's guards).
 *
 * The body is one of the survivor meshes driven by the same code-driven rifle animation as the player's third-person
 * body (UZSPlayerBodyAnimInstance), holding a real gun actor from the weapon catalog with both hands pinned by IK.
 * Shots are decided by an accuracy model (so the game can be tuned to "four or five hits and you are dead" without
 * laser-accurate enemies) and drawn as tracers; misses are real traces that chew up the cover. Sight is a cone plus a
 * line-of-sight trace with a short build-up before an unalerted guard is sure; hearing comes through
 * AZSGameMode_Raid::ReportNoise. Movement uses a plain AAIController on the NavMesh. All behaviour is in Tick (no
 * behaviour tree): cheap for forty of them and easy to read.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidSoldier : public ACharacter
{
	GENERATED_BODY()

public:
	AZSRaidSoldier();

	// ---- Set before FinishSpawning ----
	EZSRaidTeam Team = EZSRaidTeam::Hostile;
	/** Index into ZSCharacterCatalog::Bodies() (0-4: the five survivor meshes). */
	int32 BodyIndex = 1;

	/** With BodyIndex KitBody: what he wears (ZSSealKit::Parse's text; empty = the player's own kit). */
	FString Wears;
	/** Changes his clothes where he stands (KitBody only). False: he cannot (another kind of body). */
	bool Rewear(const FString& NewWears);
	/** The menu's man: another gun, or the same with other parts, in his hands; he goes on breathing. */
	void Rearm(FName NewGun, const TArray<FName>& Parts);
	/** The parts he wears it in. */
	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> WornParts;
	/** Weapon catalog id of the gun carried. */
	FName GunId = TEXT("SF_AK");
	/** What is on it (ZSWeaponCatalog attachment ids, ZSSealGuns parts). */
	TArray<FName> GunParts;
	/** Radio name (squad) or role (guards). Mako, Brick and Doc wear the team's field kit (zs.Raid.SealKit). */
	FText CallSign;
	/** The target of the raid: the mission watches for his death. */
	bool bLeader = false;
	EZSRaidState StartState = EZSRaidState::Guard;
	/** A guard who does not leave his post to go and look, or to chase: a tower, a roof, the Broker's own men. */
	bool bHoldsPost = false;
	/** A tower lookout: when he is the one who sees the team, the alarm goes round at once. */
	bool bLookout = false;
	/** Sent somewhere by the alarm (the reserve): not one of the handful who go to look at a noise. */
	bool bSentOut = false;
	/** Hostile: his health is the garrison's (zs.Raid.EnemyHealth) times this. Set before FinishSpawning. */
	float Toughness = 1.f;
	/** 1947: how much bigger than a man he stands (a converted soldier), and the colour of his fire (alpha 0: the
	 *  SEAL mission's plain tracer, one round in four; else every round is a bolt of this colour). */
	float BodyScale = 1.f;
	FLinearColor BoltColor = FLinearColor::Transparent;

	// ---- Tuning (per team defaults are applied in BeginPlay unless bCustomTuning) ----
	bool bCustomTuning = false;
	float MaxHealth = 100.f;
	/** Damage of one of this fighter's bullets. */
	float ShotDamage = 22.f;
	/** Chance that an aimed shot at 15 m is on target (falls with range, movement and being shot at). */
	float BaseHitChance = 0.34f;
	float SightRange = 5500.f;
	float AlertSightRange = 9000.f;
	/** Half angle of the cone seen while not alerted (degrees). */
	float SightHalfAngle = 62.f;
	float WalkSpeed = 150.f;
	float RunSpeed = 400.f;

	// ---- Queries ----
	bool IsAlive() const { return State != EZSRaidState::Dead; }
	bool IsDown() const { return State == EZSRaidState::Down; }
	double GetDeathTime() const { return DeathTime; }
	/** Can fight right now. */
	bool IsFit() const { return State != EZSRaidState::Dead && State != EZSRaidState::Down; }
	/** A tank of his own side wants the road he stands in: he goes to Spot (the side of it) and stays there until
	 *  Until (world seconds), whatever he was doing. Called again while he is still in the way. */
	void ClearRoadFor(const FVector& Spot, double Until) { RoadSpot = Spot; RoadUntil = Until; }
	EZSRaidState GetState() const { return State; }
	bool IsAlerted() const { return bAlerted; }
	bool SeesTarget() const { return bTargetVisible; }
	AActor* GetTarget() const { return Target.Get(); }
	UZSHealthComponent* GetHealth() const { return Health; }
	FVector GetFeetLocation() const;
	FVector GetEyeLocation() const;
	/** Where others aim at this fighter (the chest; lower when crouched). */
	FVector GetChestLocation() const;
	AZSWeaponBase* GetGun() const { return Gun; }
	/** 1947: the colour his rounds burn - the make of the gun in his hands (a Reich gun fires red whoever holds it), else
	 *  BoltColor. Alpha 0 outside the war. */
	FLinearColor ShotColour() const;
	int32 GetShotsFired() const { return ShotsFired; }
	/** 0..1: how sure an unalerted guard is that he has seen someone. */
	float GetNotice() const { return Notice; }

	// ---- Orders / stimuli ----
	/** A sound at Where (gunfire, a body dropping). bGunfire: loud and unmistakable. */
	void HearNoise(const FVector& Where, bool bGunfire);
	/** Told (or shown, by being shot) where the enemy is. */
	void AlertTo(const FVector& Where, AActor* Enemy);
	/** The alarm, or a noise somebody else has gone to look at: stay where he is, weapon up, watching that way. */
	void StandTo(const FVector& Where, bool bGunfire);
	/** Rounds going past him: head down, and his own shooting suffers. */
	void Suppress(float Seconds);
	/** A flashbang went off in his face: blind for Seconds (he neither sees nor shoots), then head down. */
	void Flash(float Seconds);
	bool IsFlashed() const;
	bool IsInCover() const { return bInCover; }
	bool IsChasing() const { return bChasing; }
	/** In a fight with a man he can see right now. */
	bool HasTargetInSight() const { return State == EZSRaidState::Combat && bTargetVisible; }
	/** In a fight: a target in sight, or one that ducked out of it in the last few seconds. */
	bool IsFighting() const { return State == EZSRaidState::Combat && (bTargetVisible || TimeSinceSeen < 3.f); }
	bool IsReloading() const { return GetWorld() && GetWorld()->GetTimeSeconds() < ReloadUntil; }
	/** In the truck (or just out of it, waiting for the word): he does nothing of his own. */
	void SetRiding(bool bNowRiding) { bRiding = bNowRiding; }
	/** On a gun that stands on something (the pickup's): both hands on its upright handles (places in the gun's own space), his
	 *  own rifle put away. Null gives it back to him. */
	void SetMount(USceneComponent* On, const FVector& HandleLeft, const FVector& HandleRight);
	/** The front end: a relaxed pose held with the gun in both hands - 1 at ease, 2 at ease on the other leg, 3 sat on
	 *  a crate (46 cm), 4 down on one knee; 0 = none. Phase = seconds into the breathing loop (so no two match). */
	void SetMenuPose(int32 Pose, float Phase = 0.f);
	/** Sitting in a car he keeps his head up (the helicopter film has him bow over his knees). */
	void SetSitUp(bool bUp) { bSitUp = bUp; }
	/** Dev pictures (ZSRaid holds): he only stands there with his gun, that far up (0..1). HoldReload: and changes magazines. */
	void HoldStill(float Aim, bool bCrouch);
	void HoldReload(float Seconds);
	/** ...and runs on the spot at that speed (cm/s; 0 = stands). */
	void HoldRun(float Speed) { DevRun = Speed; }
	/** The pace he runs on the spot at for the pictures (0 = he does not). */
	float GetHoldRun() const { return DevRun; }
	int32 GetMenuPose() const { return MenuPose; }
	/** A man sent after the team (the patrol on the way out): he goes where he is told they are, however far. */
	void SetHunter(bool bNowHunter) { bHunter = bNowHunter; }
	/** One of the filmed moves (A_ZS_Seal_<Clip>), once, from that second of it: a signal, the radio, papers off a table, a door
	 *  kicked in. Hands: how many of them the film has (0 = both stay on the gun, 1 = the left, 2 = both, the gun on its sling).
	 *  False when he is busy (moving, fighting, down) or the film is not on this PC. */
	int32 GetPinRounds() const { return PinRounds; }
	bool PlayFilm(const TCHAR* Clip, int32 Hands, float From = 0.f, bool bAnyway = false);
	bool IsHunter() const { return bHunter; }
	/** Sent for one in particular (Paris: you, or the President): he counts as this much nearer (cm) when this man picks whom to
	 *  shoot at. He still fights whoever is in his face. */
	void SetPrize(AActor* Who, float Pull) { Prize = Who; PrizePull = Pull; }
	AActor* GetPrize() const { return Prize.Get(); }
	/** Whom he goes for when he has lost everybody and cannot get to where he last saw the one he was after. */
	void SetPressTo(AActor* Who) { PressTo = Who; }
	/** Coming down by jump pack: the share of their rounds the soldiers on the ground still land on him (1 = as on foot). */
	float InAirChance = 1.f;
	/** The same, once he is on his feet. */
	float OnFootChance = 1.f;
	/** How near he pushes up to the one he was sent for (cm; 0 = he fights from where he is, as everybody else): in bounds, a few
	 *  seconds' run and then a few seconds' shooting from whatever he can get behind. */
	float AssaultTo = 0.f;
	/** What he is at, in one word after another (tests: why does he stand there). */
	FString Doing() const;
	/** How much better than his fellows he hits a soldier past 30 m (from 15 m up it grows to this). Never counted at the player:
	 *  what these men are to him is their number. */
	float FarAim = 1.f;

	// ---- Down, and up again (ZSRaidCasualty.cpp) ----
	/** Seconds a downed man has left (0 when he is not down). */
	float GetBleedLeft() const;
	/** Where he lies (where he stands, if he is not down). */
	FVector GetDownLocation() const;
	double GetDownTime() const { return DownAt; }
	int32 GetTimesDown() const { return TimesDown; }
	/** How many of the team leader's rounds have hit him (the balance tests' "rounds to put a man down"). */
	int32 GetPlayerRounds() const { return PlayerRounds; }
	/** Helped up, with this share of his health. */
	void GetUp(float HealthShare);
	/** A partner sent to help a downed man up (null: nobody). */
	void SetHelping(AZSRaidSoldier* Mate);
	const AZSRaidSoldier* GetHelping() const { return HelpMate.Get(); }
	/** Into the truck: whatever he was doing is over. */
	void StandDown();
	bool IsRiding() const { return bRiding; }
	/** A filmed move, a reload on the knee or a menu pose has his body: the body watcher does not ask for hands on the gun or walking hips. */
	bool IsInOwnMove() const;
	/** He has reached the place that order sent him to (after that he fights from it as he sees fit). */
	bool HasArrived(int32 OrderSerial) const { return ArrivedSerial == OrderSerial; }
	void MarkArrived(int32 OrderSerial) { ArrivedSerial = OrderSerial; }

	// Whose turn it is to shoot to hit (AZSGameMode_Raid::ClaimAimedShot keeps these).
	TWeakObjectPtr<AActor> AimedAt;
	double AimedSince = 0.0;
	double AimedUntil = 0.0;
	double AimedRestUntil = 0.0;
	/** Waiting for a turn to shoot to hit this man (the game mode lets a holder step down for him). */
	TWeakObjectPtr<AActor> AimedWaitTarget;
	double AimedWaitTime = -100.0;
	int32 CoverFails = 0;
	bool IsDucked() const { return bDucked; }
	void SetGuardPost(const FVector& Post, float FaceYaw);
	void SetPatrol(const TArray<FVector>& Route);
	/** Walking a route whose first point is outside the compound's wall. */
	bool IsOnPatrolOutside() const;
	/** Squad: stay with this actor, at this offset in its facing frame (x forward, y right). */
	void SetFollow(AActor* Leader, const FVector2D& Offset);
	/** Squad: weapons tight (true) = do not shoot first. */
	void SetHoldFire(bool bHold) { bHoldFire = bHold; }
	/** One aimed round at this man, now, whoever's turn it is; it does not miss. False: something is in the way. */
	bool ShootNow(AActor* At);
	/** His gun has a suppressor on it: it is heard close by only. */
	bool bSuppressedGun = false;

	/** Chest and head of anything a fighter can target (a soldier or the player). */
	static bool GetTargetPoints(const AActor* Actor, FVector& OutChest, FVector& OutHead);
	static bool IsTargetAlive(const AActor* Actor);
	/** Which side an actor fights on (soldiers by their team; the player is a SEAL). False for anything else. */
	static bool GetTeamOf(const AActor* Actor, EZSRaidTeam& OutTeam);

	virtual void Tick(float DeltaSeconds) override;
	/** (Nobody takes a knee on a steep bank: he stands to it.) */
	virtual bool CanCrouch() const override;
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION() void HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION() void HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser);

	bool CanGoDown() const;
	void GoDown(AController* By);
	bool ThinkHelp(float Dt);
	float HelpPinned = 0.f;
public:
	/** Set by the leader's weapon just before one of its rounds lands on this man (1 = a single round, 2 = one
	 *  pellet of several), and taken by TakeDamage: what tells a round from a grenade or a blade in the count. */
	uint8 RoundIncoming = 0;
	/** When he last gave up the job of helping a man because he was pinned (the next pick passes him over a while). */
	double HelpGaveBackAt = -100.0;
private:
	/** Rounds fired, for one tracer in four. */
	int32 TracerCount = 0;
	TWeakObjectPtr<AZSRaidSoldier> HelpMate;
	float HelpTime = 0.f;
	float HelpClose = 0.f;      // (s spent on the last step up to him)
	bool bHelpFilm = false;     // (treating him, as filmed: over when he is up, or when the helper is called away)
	float HelpTravel = 0.f;
	double DownAt = 0.0;
	double BleedOutAt = 0.0;
	double SafeUntil = 0.0;
	double LastCheckFire = -100.0;
	int32 TimesDown = 0;
	int32 PlayerRounds = 0;

	// ---- Thinking (staggered, a few times a second) ----
	void Think(float Dt);
	void Perceive(float Dt);
	bool CanSee(const AActor* Other, float Range, float HalfAngleDeg, FVector& OutPoint, bool& bOutHeadOnly) const;
	void EnterState(EZSRaidState NewState);
	void ThinkGuard(float Dt);
	void ThinkPatrol(float Dt);
	void ThinkInvestigate(float Dt);
	void ThinkCombat(float Dt);
	void ThinkFollow(float Dt);
	/**
	 * Somewhere within MaxRadius of Centre to fight EnemyChest from: something low between him and the enemy that
	 * hides a kneeling man and lets a standing one shoot over it (a low wall, a crate, a parapet, a window sill).
	 */
	bool FindCover(const FVector& EnemyChest, const FVector& Centre, float MaxRadius, FVector& OutSpot) const;
	/** A man kneeling at Feet is hidden from that enemy by something close. */
	bool CoverHides(const FVector& Feet, const FVector& EnemyChest) const;
	/** Seen for sure: go loud and tell the others near by. */
	void Spot(AActor* Enemy, const FVector& Where);
	void Shout(AActor* Enemy, const FVector& Where);

	// ---- Acting (every frame) ----
	void UpdateFacing(float Dt);
	void UpdateFire(float Dt);
	/** The team's rifles: a faint green aiming laser along the barrel while the gun is up (zs.Raid.TeamLasers). And
	 *  every body near the camera drawn at full detail. */
	void UpdateTeamLaser();
	void UpdateDetail(float Dt);
	/** False: he held the round (a friend on the line). */
	bool FireOneShot();
	bool bSureShot = false;
	void UpdateGunAndAnim(float Dt);
	bool MoveToward(const FVector& Goal, bool bRun, float Acceptance = 80.f);
	void StopMoving();
	void SpawnGun();
	void SetGunAwake(bool bAwake);
	void Die(AController* Killer);
	/** The fall is over: the body goes to physics where it lies, with no shove, to settle on the ground (or, with
	 *  zs.Raid.DeathSettle 0, holds the clip's last frame). */
	void SettleBody();
	/** Falls (dead or wounded) through a death clip; then SettleBody. False when no clip played. */
	bool FallThroughClip(bool bHead);
	FTimerHandle SettleTimer;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UZSHealthComponent> Health;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> AimBody;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> AimHead;
	UPROPERTY(Transient) TObjectPtr<AZSWeaponBase> Gun;
	UPROPERTY(Transient) TObjectPtr<UZSPlayerBodyAnimInstance> BodyAnim;
	UPROPERTY(Transient) TObjectPtr<USoundBase> ShotSound;
	TWeakObjectPtr<AZSGameMode_Raid> Raid;

	EZSRaidState State = EZSRaidState::Guard;
	float StateTime = 0.f;
	bool bAlerted = false;
	bool bHoldFire = false;
	float ThinkTimer = 0.f;

	TWeakObjectPtr<AActor> Target;
	/** Builds up while an unalerted guard has someone in view; at 1 he has seen them. */
	float Notice = 0.f;
	FVector NoticePoint = FVector::ZeroVector;
	bool bTargetVisible = false;
	bool bTargetHeadOnly = false;
	FVector AimPoint = FVector::ZeroVector;
	float TimeSinceSeen = 1000.f;
	FVector LastKnown = FVector::ZeroVector;
	bool bHasLastKnown = false;
	/** No shooting before this (reaction time). */
	double ReactionUntil = 0.0;
	/** When the current target was first seen (the first shots are the worst). */
	double AcquiredTime = 0.0;

	FVector PostLocation = FVector::ZeroVector;
	bool bHasPost = false;
	float PostYaw = 0.f;
	TArray<FVector> PatrolRoute;
	int32 PatrolIndex = 0;
	double PatrolWaitUntil = 0.0;
	float LookYaw = 0.f;
	double NextLookTime = 0.0;
	/** How long this one waits before pushing on a target he has lost (each differs, so they do not all rush at once). */
	float PushDelay = 2.5f;
	double NextSidestepTime = 0.0;
	FVector RoadSpot = FVector::ZeroVector;
	double RoadUntil = 0.0;
	/** Standing to: the way the trouble is. */
	float WatchYaw = 0.f;
	bool bWatching = false;
	// Cover (in a fight).
	FVector CoverSpot = FVector::ZeroVector;
	/** The last cover he picked and could not reach (not picked again). */
	mutable FVector BadCoverSpot = FVector::ZeroVector;
	/** Out after an enemy he has lost sight of (the game mode lets only a few do it at once). */
	bool bChasing = false;
	bool bGoingToCover = false;
	bool bInCover = false;
	bool bDucked = false;
	double NextCoverSearch = 0.0;
	/** Flanking (AZSGameMode_Raid::MayFlank): when he next weighs going round the side, and whether he has. */
	double NextFlankCheck = 0.0;
	bool bFlanked = false;
	/** Falling back (AZSGameMode_Raid::WhereToFallBack): when he next looks round for his friends, and whether he has gone to
	 *  others (once is all he gets). */
	double NextFallBackCheck = 0.0;
	bool bFellBack = false;
	double DuckUntil = 0.0;
	double NextDuckTime = 0.0;
	double ReloadUntil = 0.0;
	float CoverRunStart = 0.f;

	TWeakObjectPtr<AActor> Leader;
	FVector2D FollowOffset = FVector2D::ZeroVector;
	/** When he started being a long way from the leader (0 = he is not). */
	double FarSince = 0.0;
	double LastHitCallout = -100.0;
public:
	/** When the team last called this man out on the radio (so he is not called twice). */
	mutable double ContactCalledAt = -100.0;
protected:
	int32 ArrivedSerial = -1;
	/** In a fight, but the leader has moved off: coming after him. */
	bool bRejoining = false;

	// Fire control.
	int32 BurstLeft = 0;
	int32 RoundsInMag = 30;
	int32 ShotsFired = 0;
	double NextShotTime = 0.0;
	double NextBurstTime = 0.0;
	double LastNoiseTime = -100.0;
	float FireAlpha = 0.f;
	float AimAlpha = 0.f;
	float KickBack = 0.f;
	double SuppressedUntil = 0.0;
	double FlashedUntil = 0.0;
	double LastHitReactTime = -100.0;
	double LastShoutTime = -100.0;
	int32 ScanCounter = 0;
	bool bLastMoveOk = true;

	// The last hit taken (for blood, the ragdoll's shove).
	FVector LastHitLocation = FVector::ZeroVector;
	FVector LastHitDirection = FVector::ForwardVector;
	FName LastHitBone;
	/** The last hit was a round (not a blast): sparks off him in the round's colour (1947), and a flinch. */
	bool bLastHitRound = false;
	/** 1947: the colour of the round that hit him (its gun's make). */
	FLinearColor LastHitColour = FLinearColor::Transparent;

	// Movement.
	FVector MoveGoal = FVector::ZeroVector;
	bool bMoving = false;
	bool bRunning = false;
	double NextRepathTime = 0.0;

	FQuat HeldRotation = FQuat::Identity;
	bool bHasHeldRotation = false;
	float DesiredYaw = 0.f;
	float LastYaw = 0.f;
	double DeathTime = 0.0;
	bool bSettled = false;
	// (The pelvis's speed while the death clip plays: the ragdoll takes it on, so a body folding at the knees keeps
	// falling instead of stopping dead in the air when physics takes over.)
	FVector DeathPelvisPrev = FVector::ZeroVector;
	FVector DeathPelvisVel = FVector::ZeroVector;
	void TrackFallSpeed(float Dt);
	// Round 6 (deaths-r6, zs.Death.R6): the hit-and-fold deaths. A short clip made in Blender, picked by where the round
	// struck, which way it was going and what he was doing; the ragdoll takes over part-way with each bone's own speed
	// and a small capped push. Nobody flies (TickHitDeath holds the hips' speed down and logs how far he went).
	bool StartHitDeath(bool bHead);
	void TickHitDeath(float Dt);
	int32 HitDeathClip = -1;
	float HitDeathT = -1.f;          // (>= 0: seconds since the ragdoll took over)
	bool bHitDeathHeavy = false;
	int32 HitDeathCapped = 0;
	TArray<FVector> DeathBonePrev;
	TArray<FVector> DeathBoneVel;
	FVector DeathFrom = FVector::ZeroVector;
	float DeathPeakSpeed = 0.f;
	float DeathRise = 0.f;
	// The rifle falling out of his hands when he is hit (it was put straight on the ground: it looked teleported).
	void DropGun(bool bPickup);
	void TickGunDrop(float Dt);
	FTransform GunDropFrom, GunDropTo;
	float GunDropT = -1.f, GunDropTime = 0.4f;
	bool bGunDropPickup = false;
	float StillFor = 0.f;
	/** A partner the camera has ended up inside: what was hidden, to show again once it has left him. */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> LensHidden;
	bool bShotHidden = false;   // (hidden for the set shot over the Broker, not for the shoulder camera)
	void UpdateLensHide();
	bool bRiding = false;
	int32 MenuPose = 0;
	TWeakObjectPtr<USceneComponent> Mount;
	FVector MountHandle[2] = { FVector::ZeroVector, FVector::ZeroVector };
	void MountHands(struct FZSBodyHandIK& IK, const FTransform& BodyXf) const;
	float MenuPhase = 0.f;
	bool bSitUp = false;
	bool bMenuPoseOn = false;
	bool UpdateMenuPose();
	/** The field kit's head and face pieces (a balaclava, a shemagh). */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> KitParts;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TeamLaser;
	float DetailTimer = 0.f;
	int32 DetailLOD = -1;
	/** Mako, Brick and Doc: the modular body in the team's field kit instead of a survivor body. */
	void PutOnFieldKit();
	/** The Sarab Network's fighters: the same body as everyone, in mismatched local clothes - face wraps and shemaghs,
	 *  head wraps, pouch belts - picked by the man (the Broker in his own dark clothes, his face bare). */
	void PutOnMilitiaKit();
	bool bHunter = false;
	TWeakObjectPtr<AActor> Prize;
	float PrizePull = 0.f;
	/** The bound he is in (AssaultTo): until when, and when the next one may start. */
	bool bBounding = false;
	TWeakObjectPtr<AActor> PressTo;
	/** How long he has stood still on the way to where he last saw someone (s), and how often he was given a new goal for it. */
	float StuckChasing = 0.f;
	/** Inside a wall, a shelf or the map's edge, walking on the spot: put on the nearest clear floor. */
	void FreeIfWedged(float Dt);
	void TickSteps(float DeltaSeconds);      // (his boots, heard: ZSRaidSteps.cpp)
	float StepRun = 0.f;
	/** When the man who leads the team first had him in view, and last (zs.Seal.Yours). */
	mutable double LeaderSawFirst = -1000.0, LeaderSawLast = -1000.0;
	FVector WedgedAt = FVector::ZeroVector;
	float WedgedFor = 0.f;
	int32 PressedOn = 0;
	double BoundUntil = 0.0;
	double NextBound = 0.0;
	bool bGunAwake = true;

	// ---- Round 5: how he moves - trained infantry, not a game bot (zs.Soldier.*, ZSRaidSoldier.cpp) ----
	/** zs.Soldier.Motion: the round 5 behaviour and motion are on (0 = round 4's soldiers, exactly). */
	static bool MotionOn();
	/** His gait by the war's tiers, from his toughness: 1 grenadier (quick, low) .. 4 machine knight (lumbering). */
	int32 GaitTier() const;
	/** The reload: a knee in the open, its timing for the hands (zs.Soldier.Reload). */
	void StartReload(double Now, double Until);
	/** Each frame: the anim's soldier inputs (the weight's lean, the stop, bent low on the run, hurt) and the carry. */
	void UpdateMotionInput(FZSBodyAnimInput& In, float Dt);
	/** Each frame: the gun's place for the reload, a gun check and a hand signal - offsets on the hold (world). */
	void MotionGunOffset(FVector& Anchor, FQuat& Rot, float Dt);
	float UpdateLoiter(float Dt);
	int32 LoiterKind = -1;
	double NextGearCheck = 0.0;
	double LoiterFrom = 0.0;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> LoiterSeq;
	/** Each frame: the left hand off the gun for the reload (to the belt and back) or a hand signal. */
	void MotionHands(FZSBodyHandIK& IK, const FTransform& BodyXf);
	/** zs.Soldier.Cam: a dev camera on one soldier for pictures; zs.Soldier.Demo makes him act (once a frame, any soldier). */
	void TickSoldierCam(float Dt);
	/** He is the one these bounding men wait for: his pair's turn to move (zs.Soldier.Bound). */
	bool IsBoundTurn(double Now);
	bool bRushing = false;
	bool bTurningInPlace = false;
	bool bReloadKnee = false;
	bool bBoundHold = false;
	int32 BoundGroup = -1;
	double ReloadStart = -100.0;
	double GunCheckStart = -100.0;
	double NextGunCheck = 0.0;
	double NextScan = 0.0;
	double StaggerUntil = 0.0;
	FVector StaggerDir = FVector::ZeroVector;
	double SignalStart = -100.0;
	uint8 SignalKind = 0;
	FVector SignalAt = FVector::ZeroVector;
	int32 SeenOrderSerial = -1;
	double OrderNoticed = -1.0;
	FVector PrevVelocity = FVector::ZeroVector;
	float HunchNow = 0.f, LowerNow = 0.f, LeanNow = 0.f;
	float RunSwing = 0.f, RunBounce = 0.f, RunLife = 0.f;   // (round 11: which foot is ahead, -1..1, and how much of it the chest and the gun answer)
	float LimpPhase = 0.f;
	float IdleSeed = 0.f;
	float ScanOff = 0.f;
	float CheckW = 0.f;
	/** The Reich's blind fire over his cover (zs.Soldier.BlindFire): until when, the next try, the shot in hand. */
	double BlindUntil = 0.0;
	double NextBlindTry = 0.0;
	bool bBlindShot = false;
	/** The SEAL raid: a machine gunner keeps his gun on the place he last saw a man; one with a launcher shoulders it, is seen
	 *  to, and fires a round slow enough to run from. */
	// ---- Round 11: how they fight (ZSRaidTactics.cpp) ----
	struct FTacSpot { FVector Feet = FVector::ZeroVector, Peek = FVector::ZeroVector; uint8 Kind = 0; };
	/** His look round for a place to fight from, a few places at a time. */
	struct FTacLook
	{
		bool bOn = false, bFar = false, bHave = false;
		FVector Centre = FVector::ZeroVector;
		float Radius = 0.f, CloserThan = 0.f, Turn = 0.f;
		int32 Next = 0;
		TArray<TPair<double, FTacSpot>> Found;
		FTacSpot Best;
	};
	bool UsesTactics() const;
	bool ThinkTactics(float Dt);
	void CountTactics();
	void TeamUp();
	void ForTeam(TFunctionRef<void(AZSRaidSoldier&)> Do) const;
	bool MayMoveNow() const;
	/** How near to his man he likes to be, by the gun in his hands. */
	float WantedRange() const;
	uint8 JudgeSpot(const FVector& Feet, const FVector& EnemyChest, FVector& OutPeek) const;
	void BeginLook(const FVector& Feet, float Radius, float CloserThan, bool bFar = false);
	bool TickLook(const FVector& EnemyChest);
	bool GoTo(const FTacSpot& Spot);
	/** Out from behind it to shoot, or back in. */
	void Out(bool bOut);
	void TickTacSlide(float Dt);
	void SearchFor(float Dt);
	FTacLook Look11;
	FVector TacPeek = FVector::ZeroVector, TacSlideTo = FVector::ZeroVector, TacSearchTo = FVector::ZeroVector;
	int32 TacTeam = -1, TacPeeks = 0, TacPeekMost = 3, TacWiden = 0, TacSearchLeg = 0;
	uint8 TacKind = 1;
	bool bPeeking = false, bTucked = false, TacSlide = false, bHaveNext = false, bFlankDone = false, bSearching = false;
	float TacSlideFor = 0.f, TacSearchSide = 0.f;
	double TacTeamCheck = 0.0, TacUntil = 0.0, TacCheckAt = 0.0, TacLookNext = 0.0, TacNextGood = 0.0, TacOpenNext = 0.0, TacRunUntil = 0.0, TacTrackNext = 0.0, TacSearchBy = 0.0, TacSearchLookUntil = -100.0;
public:
	/** What they did in their fights so far (ZSRaid tac). */
	static void PrintTactics(bool bReset);
protected:
	bool IsMachineGunner() const;
	bool IsRocketMan() const;
	/** His launcher put down, a rifle in his hands. */
	void DropLauncher();
	bool FireRocket(AActor* Enemy);
	bool bPinShot = false;
	int32 FilmHands = -1;
	bool bFilmFirst = false;   // (the move he is making comes before the men he sees: a boot through a door)
	double RocketAimFrom = -1.0;
	int32 RocketsLeft = 3;
	int32 PinRounds = 0;
	float BlindW = 0.f;

	// ---- Round 9 (motion-r9): motion matching (ZSRaidSoldierMatch.cpp) ----
	/** Tells the body where he will be and face in the next 0.7 s (his path, his speed, his turn), and lets the matcher have
	 *  his legs while zs.Soldier.MotionMatch is on. */
	static bool MatchesCrouch();
	void UpdateMatchInput(FZSBodyAnimInput& In);
	/** Dev: he runs the test course (zs.Soldier.Course) instead of thinking. True while he is on it. */
	bool TickCourse(float Dt);
public:
	static void StartCourse(const TArray<FString>& Args, UWorld* World);
	static void MeasureCourse(UWorld* World, float Dt);
protected:
	friend struct FZSSoldierCourse;
	/** Degrees a second he is turning at toward DesiredYaw (0 = his feet stay where they are). */
	float FaceRate = 0.f;
	bool bMatchMoves = false;      // (the matched legs' softer starts and stops are on his movement)
	float MoveWas[2] = { 0.f, 0.f };
	/** The path follower stops him dead the moment he arrives or is sent another way: he runs it off at MMMove's braking. */
	void KeepMomentum(float Dt);
	FVector MatchVel = FVector::ZeroVector;
	bool bOnCourse = false;
	float CourseAim = 0.f;
	bool bButtLogged = false;
	float DevAim = -1.f;   // (HoldStill)
	bool bDevCrouch = false;
	float DevRun = 0.f;    // (HoldRun)
};
