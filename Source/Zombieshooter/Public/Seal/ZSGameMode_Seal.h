#pragma once

#include "CoreMinimal.h"
#include "Raid/ZSGameMode_Raid.h"
#include "ZSGameMode_Seal.generated.h"

class AZSSealMap;

/** How far the raid has got. */
enum class EZSSealStage : uint8
{
	/** Off the helicopter, up through the terraced fields. */
	Fields,
	/** Into the village, house by house, to the compound's gate. */
	Village,
	/** Inside the wall: the main house, and the man who runs it. */
	Compound,
	/** The intel is in hand: out by the east gate, their reinforcements coming, the helicopter on its way. */
	Exfil,
	/** At the farm, the pad marked: held until the helicopter is down. */
	Hold,
	/** The helicopter is down on the pickup zone. */
	Board,
	/** Aboard and away. */
	Outro,
	Over,
};

/**
 * Operation COLD LANTERN: the SEAL raid into the Afghan valley ("?game=Seal" on /Game/ZS/Maps/L_Raid). In by helicopter,
 * up through the fields and the village into the compound, the intel off the network's commander, and out by helicopter
 * from the other side of the gully. One life. Built on the raid's own machinery (soldiers, squad, alarm, radio); the
 * valley, its houses and everyone's place come from AZSSealMap's layout file.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Seal : public AZSGameMode_Raid
{
	GENERATED_BODY()

public:
	AZSGameMode_Seal();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool HandlePlayerDeath(class AZSPlayerCharacter* Player) override;
	virtual TArray<FZSInventoryWeapon> GetLoadoutWeapons() const override;
	virtual void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer) override;
	virtual void SkipInsertion() override;
	virtual bool DevExtra(const FString& What, float A) override;
	/** The ride is skipped by holding the key: one more press on the orders page used to skip it by accident. */
	virtual bool HoldsToSkip() const override { return true; }
	EZSSealStage GetStage() const { return Stage; }
	/** The debrief's lines: what was done, and what it paid. */
	const TArray<TPair<FString, int32>>& GetPay() const { return Pay; }
	int32 GetPayTotal() const;
	/** The outfit the player chose, as an index into ZSCharacterCatalog::Bodies(). */
	int32 GetPlayerBody() const;

protected:
	virtual void SpawnSquad() override;
	/** What teammate i (Mako, Brick, Doc) wears here, as ZSSealKit::Parse reads it; empty: his own body as he was made. */
	virtual FString MateWears(int32 i) const { return FString(); }
	virtual void SpawnGarrison() override;
	virtual void SpawnCivilians() override;
	virtual void TickGarrison(float DeltaSeconds) override;
	virtual void StartMission() override;
	virtual void TickMission(float DeltaSeconds) override;
	virtual void TestEnd(bool bWon) override { Finish(bWon, bWon ? NSLOCTEXT("ZS", "SealTestWon", "The intel is out of the valley, and so are you.") : NSLOCTEXT("ZS", "SealTestLost", "Kestrel One is down.")); }
	virtual FString MakeVerdict() const override;

public:
	// ---- Which operation: 0 COLD LANTERN (his records), 1 NIGHT HERON (the valley's doctor, whom he holds) ----
	static bool IsRescue();
	static void SetOperation(int32 Which) { Operation = Which; }
	/** ...2 PAPER KITE (the city), 3 LONG DUSK (the rooftop): each its own ground and game mode. */
	static int32 GetOperation();
	/** ...4 STILL WATER (the garrison by the lake), 5 AMBER WARD (the hospital). */
	static constexpr int32 Operations = 6;
	static const TCHAR* OperationTitle();
	static const TCHAR* OperationPlace();
	static const TCHAR* OperationClock();
	static const TCHAR* OperationWon();
	/** The option that opens it: "game=Seal", "game=City", "game=Roof". */
	static const TCHAR* OperationLevel();
protected:
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual FVector BotGoal() const override;
	virtual FVector BotExfilGoal() const override;
	virtual const TArray<FVector>& GetAmmoPoints() const override;

	/** The ground it is fought on (AZSSealMap::SetPlace). */
	virtual int32 GetPlace() const { return 0; }

protected:
	static int32 Operation;
	/** The doctor: in a corner of the Quartermaster's room till he is cut loose, then behind you all the way home. */
	UPROPERTY(Transient) TObjectPtr<class AZSRaidCivilian> Doctor;
	void SpawnDoctor();
	void TickDoctor(class AZSPlayerCharacter* Me, bool bAlive);
	bool DoctorAt(const FVector& Where, float Within) const;
	double DoctorNear = 0.0;
	int32 DoctorBeat = 0;
	void SetStage(EZSSealStage New);
	/** While he reads the briefing: everybody's guns off the disk, one at a time. (All at once they stopped the game for a
	 *  second at the push of the button.) */
	void WarmNextGun(double Now);
	int32 GunsWarmed = 0;
	double WarmGunAt = 0.8;
	UPROPERTY(Transient) TObjectPtr<class AZSWeaponBase> WarmGun;
	/** The helicopter, made ready (once). Null when its model is not on this PC. */
	class AZSSealHelo* NeedHelo();
	/** "Longbow Two": the second helicopter, in formation on the way in and the way home (zs.Seal.Wing). */
	void SendWing(const TCHAR* Flight);
	/** The armed pickup, on its way up the valley with nobody in it yet (null: none on this PC, or it has been already). */
	class AZSSealTruck* SendTruck();
	UPROPERTY(Transient) TObjectPtr<class AZSSealTruck> Pickup;
	/** He sits in it: a double in his outfit, his own body out of sight, and the camera at the double's eyes. */
	void RideAlong(class AZSPlayerCharacter* Me, bool bRide);
	/** What he sees from the door: his to look round in, turned gently to what matters while he leaves it alone. */
	void SeatCamera(float DeltaSeconds, bool bCut);
	/** The helicopter from outside: a shot by number, following it. */
	void OutsideCamera(int32 Shot, float T);
	void ThroughHisEyes(bool bHisEyes);
	/** Each man he puts down is worth something at once: the kills the game has counted and he has not been paid for. */
	void CountXP();
	int32 KillsPaid = 0, XPGiven = 0;
	bool bWalkedAway = false;
	void LeaveHelo(class AZSPlayerCharacter* Me);
	void BeginOutro(class AZSPlayerCharacter* Me);
	void TickOutro();
	virtual FText WonWords() const;
	/** The two jobs nobody ordered: the radio mast (fewer men come after you) and the arms store (none of them with the
	 *  heavy guns). */
	void TickJobs(float DeltaSeconds, class AZSPlayerCharacter* Me, bool bAlive);
	int32 WaveMen(int32 Full) const;
	virtual bool BotHolds() const override { return Stage == EZSSealStage::Hold; }
	/** The main house's front door: shut, till the first man to it puts his boot to it. */
	void TickDoor(class AZSPlayerCharacter* Me, bool bAlive, float DeltaSeconds);
	/** The nearest man of the squad with nothing better to do makes one of the filmed moves. */
	AZSRaidSoldier* Film(const TCHAR* Clip, int32 Hands, const FVector& Near, float Within, float From = 0.f, const FVector* Face = nullptr);
	void TickLoot(float DeltaSeconds, class AZSPlayerCharacter* Me, bool bAlive);
	/** How many came of it (none, when there was nowhere out of his sight to start them from). */
	int32 SendWave(int32 Index, const FVector& Toward);
	virtual void EndCalledOff() override;
	/** Out of what they can see of him: a place on the NavMesh near Around that he has no line to. */
	bool HiddenSpot(const FVector& Around, float Radius, FVector& Out) const;
	void Finish(bool bWon, const FText& Reason);
	virtual void WorkOutPay(bool bWon);
	virtual void WalkedAway() override;
	AZSRaidSoldier* SpawnFighter(const struct FZSSealPost& Post, bool bPatrol);
	/** Whose body the next one of theirs has. */
	virtual int32 PickFighterBody(const struct FZSSealPost& Post, bool bPatrol);
	/** The fighters' bodies still to be dealt out (round 6). */
	TArray<int32> FighterDeck;
	bool Hold(float DeltaSeconds, bool bThere, float Seconds, const TCHAR* Label);
	FName FighterGun(const FString& Kind) const;

	UPROPERTY(Transient) TObjectPtr<AZSSealMap> Map;
	UPROPERTY(Transient) TObjectPtr<class AZSSealHelo> Helo;
	UPROPERTY(Transient) TObjectPtr<class AZSSealHelo> Wing;
	/** The player as the others see him, riding. */
	UPROPERTY(Transient) TObjectPtr<AZSRaidSoldier> Double;
	TArray<TWeakObjectPtr<AActor>> HiddenWithHim;
	FRotator Look = FRotator::ZeroRotator;
	double LookedAt = -100.0;
	int32 CameraShot = -1;
	int32 TalkBeat = 0;
	bool bSkipKeyFresh = false;
	/** Your call from the door: the gunner clears the post by the landing place, or leaves it to you (and it pays). */
	void TickDoorCall(class APlayerController* PC, float FlightTime);
	int32 DoorCall = 0;   // (0 not asked or not answered, 1 fire, 2 hold)
	bool bDoorKeysFresh = false;
	void SleepValley(bool bSleep);
	float CardTime = 0.f;      // (what is brought in while the orders are read)
	int32 CardBeat = 0;
	double DownAt = -1.0;
	int32 OutroBeat = 0;
	int32 SeatedHome = 0;
	UPROPERTY(Transient) TObjectPtr<AZSRaidSoldier> LastAboard;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> LootActors;
	TArray<int32> LootKinds;
	EZSSealStage Stage = EZSSealStage::Fields;
	double StageTime = 0.0;
	int32 Beat = 0;
	float WasStep = 0.f;
	float WasCell = 0.f;
	float WasRadius = 40.f;
	int32 WavesSent = 0;
	double NextWave = -1.0;
	double HeloDue = -1.0;
	int32 LootTaken = 0;
	bool bHadIt = false;      // (it was lost after the records were in his pocket, or the doctor at his side)
	bool bCommanderCalled = false;
	UPROPERTY(Transient) TObjectPtr<class AStaticMeshActor> FrontDoor;
	float DoorShut = 0.f, DoorOpen = 0.f, DoorTime = -1.f;
	double DoorAt = -1.0, DoorManSince = 0.0;
	bool bFilmedIntel = false;
	UPROPERTY(Transient) TObjectPtr<class AZSSealSmoke> Marker;
	/** Before dawn: the infrared strobe on the pad. */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Strobe;
	int32 RolesSent[3] = { 0, 0, 0 };
	bool bRadioCut = false;
	// Which house he is in tonight, which have been looked in (bits), and which one the marker is on.
	int32 HideoutIdx = -1, SearchIdx = -1, Searched = 0;
	bool bHideoutKnown = false;
	int32 Hideout();
	FVector IntelAt();
	FVector IntelStandAt();
	FVector SearchGoal();
	void PointAtHideout(const FVector& From);
	void TickSearch(const FVector& P, bool bAlive);
	void DressHideout();
	bool bCacheSet = false;
	bool bCacheBlown = false;
	bool bQuietIn = false;
	double CacheAt = -1.0;
	/** The radio mast coming down: the piece itself, which way, and since when. */
	UPROPERTY(Transient) TObjectPtr<class AStaticMeshActor> MastFalling;
	FVector MastAway = FVector::ForwardVector;
	FQuat MastUpright = FQuat::Identity;
	double MastSince = -1.0;
	double RadioAt = -1.0;
	float JobHeld = 0.f;
	int32 HoldAttacks = 0;
	bool bAnyShot = false;
	bool bWeaponsTight = false;
	TArray<TPair<FString, int32>> Pay;
	/** The men at the ford, whom the door gun deals with on the way in. */
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> TrackPost;
};
