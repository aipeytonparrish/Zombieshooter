#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UI/ZSMenu.h"
#include "ZSPlayerController.generated.h"

class UZSInputSet;

/**
 * Player controller: owns the C++-built input set and registers the gameplay mapping context.
 * Also hosts developer console commands for tuning (open the console with ` / ~ on keyboard).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AZSPlayerController();

	/** Lazily builds and returns all input actions / contexts. */
	UZSInputSet* GetInputSet();
	/** The next key he presses goes to this, and to nothing else (Escape: never mind). */
	void AskForKey(TFunction<void(const FKey&)> Then) { KeyAsked = MoveTemp(Then); }
	bool IsAskingForKey() const { return bool(KeyAsked); }
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	bool IsMovementDebugVisible() const { return bShowMovementDebug; }

	// ---- Menus (drawn by AZSHUD) ----
	/** Push a menu page (stations, pause). While any page is open the pawn ignores gameplay input. */
	void PushMenu(const FZSMenuPage& Page);
	void PopMenu();

	/** Menu sounds (Tools/Audio/gen_ui_sounds.py): move, select, back, open, denied. Played as UI sounds (they work paused). */
	enum class EMenuSound : uint8 { Move, Select, Back, Open, Denied, Count };
	void PlayMenuSound(EMenuSound Which);
	/** Closes every page. In the front-end the main menu stays (back to it) unless bEvenRoot (deploying, quitting). */
	void CloseAllMenus(bool bEvenRoot = false);
	bool IsMenuOpen() const { return MenuStack.Num() > 0; }
	int32 GetMenuDepth() const { return MenuStack.Num(); }
	const TArray<FZSMenuPage>& GetMenuStack() const { return MenuStack; }
	/** In the front-end (the main menu is up): no walking about, the menu camera frames the survivor. */
	bool IsFrontEnd() const { return MenuStack.Num() > 0 && MenuStack[0].bRoot; }
	/** The front-end's camera (what the view returns to when a preview page closes). */
	TWeakObjectPtr<AActor> FrontEndCamera;
	/** Bumped every time a page is pushed or popped or the menus close, so the HUD replays the slide-in exactly then. */
	uint32 GetMenuGeneration() const { return MenuGeneration; }
	/** Fires the highlighted row's OnFocus when the highlight (or the page) changes. Called by the HUD every frame. */
	void UpdateMenuFocus();
	const FZSMenuPage* GetTopMenu() const { return MenuStack.Num() > 0 ? &MenuStack.Last() : nullptr; }
	void OpenPauseMenu();
	/** Kept for the HUD / harness. */
	bool IsPauseMenuOpen() const { return MenuStack.Num() > 0 && MenuStack[0].bPausesGame; }
	void SetPauseMenuOpen(bool bOpen) { if (bOpen) { OpenPauseMenu(); } else { CloseAllMenus(); } }
	void ToggleMovementDebug() { bShowMovementDebug = !bShowMovementDebug; }

	// ---- Console commands (type in the ~ console) ----

	/** ZSFov 95  -> sets field of view (70-110) and saves it. */
	UFUNCTION(Exec)
	void ZSFov(float NewFOV);
	/** Dev: look at the armory bench with this gun on display (e.g. ZSPreviewGun AR_M4 MUZ_SUPPRESSOR UB_VGRIP). */
	UFUNCTION(Exec)
	void ZSPreviewGun(const FString& Args);

	/** Dev: turn the power on / give a perk (0-4, EZSPerk) / forge the gun in hand (run only, never saved). */
	UFUNCTION(Exec)
	void ZSPower();
	UFUNCTION(Exec)
	void ZSPerk(int32 Index);
	UFUNCTION(Exec)
	void ZSForge();
	/** Dev: light every fire trap / blow up every fuel drum within Range cm. */
	UFUNCTION(Exec)
	void ZSTraps();
	UFUNCTION(Exec)
	void ZSBoom(float Range = 3000.f);

	/** ZSSens 1.2 0.8  -> gamepad look sensitivity, mouse sensitivity. */
	UFUNCTION(Exec)
	void ZSSens(float GamepadSensitivity, float MouseSensitivity);

	/** ZSDeadZone 0.1 0.12 0.96 -> look inner, move inner, outer. */
	UFUNCTION(Exec)
	void ZSDeadZone(float LookDeadZone, float MoveDeadZone, float OuterDeadZone);

	/** ZSCurve 2 -> look response exponent (1 linear .. 4 precise). */
	UFUNCTION(Exec)
	void ZSCurve(float Exponent);

	/** ZSHeadBob 0/1 */
	UFUNCTION(Exec)
	void ZSHeadBob(bool bEnabled);
	/** ZSReduceFlashes 0/1: the blackout flicker becomes a smooth dim. */
	UFUNCTION(Exec)
	void ZSReduceFlashes(bool bEnabled);

	/** ZSInvertY 0/1 -> inverts both gamepad and mouse Y. */
	UFUNCTION(Exec)
	void ZSInvertY(bool bInvert);

	/** ZSToggleSprint 0/1 -> controller L3 toggles sprint (1) or must be held (0). */
	UFUNCTION(Exec)
	void ZSToggleSprint(bool bToggle);

	/** ZSToggleCrouch 0/1 */
	UFUNCTION(Exec)
	void ZSToggleCrouch(bool bToggle);

	/** ZSMoveDebug -> toggles the on-screen movement debug readout. */
	UFUNCTION(Exec)
	void ZSMoveDebug();

	/** ZSGiveAmmo -> refills every carried weapon. */
	UFUNCTION(Exec)
	void ZSGiveAmmo();

	/** Dev: switch to the other weapon (Index is ignored; two slots). */
	UFUNCTION(Exec)
	void ZSEquip(int32 Index);

	/** Dev: open / close the expedition's full map. */
	UFUNCTION(Exec)
	void ZSMap();

	/** Dev: start searching the container in reach. */
	UFUNCTION(Exec)
	void ZSSearchCrate();

	/** Dev: the next open-world horde's warning starts now. */
	UFUNCTION(Exec)
	void ZSHorde();
	/** Test: the blackout's warning starts now. */
	UFUNCTION(Exec)
	void ZSBlackout();

	/** ZSAimAssist 1 -> controller aim-assist strength (0 = off, 1 = default, 1.5 = strong). */
	UFUNCTION(Exec)
	void ZSAimAssist(float Strength);

	/** ZSDamageNumbers 0/1 */
	UFUNCTION(Exec)
	void ZSDamageNumbers(bool bEnabled);

	/** ZSRange -> teleports to the shooting range firing line (movement course). */
	UFUNCTION(Exec)
	void ZSRange();

	/** ZSZombies 10 2 55 -> spawn N zombies 12-25 m ahead. Type: 0 = walkers, 1 = runners, 2 = mix. Spread = +/- degrees around your aim. */
	UFUNCTION(Exec)
	void ZSZombies(int32 Count = 8, int32 Type = 2, float SpreadDegrees = 55.f);

	/** ZSKillZombies -> removes every zombie. */
	UFUNCTION(Exec)
	void ZSKillZombies();

	/** ZSRound 10 -> survival mode: jump to round N. */
	UFUNCTION(Exec)
	void ZSRound(int32 Round);

	/** ZSZombieInfo -> logs every zombie: distance, state, speed, nav path or direct steering. */
	UFUNCTION(Exec)
	void ZSZombieInfo();

	/** ZSThrow -> throws a pipe charge (dev: refills one first so tests never run dry). */
	UFUNCTION(Exec)
	void ZSThrow();

	/** ZSHoleScan [Step=60] -> logs visible floor near the zombies' NavMesh that has no player collision (fall-through
	 *  spots), and walkable ledges above it the player could stand on, grouped into 3 m cells. */
	UFUNCTION(Exec)
	void ZSHoleScan(int32 Step = 60);

	/** ZSLineup [Count=7] [Distance=420] -> one standing zombie of each appearance in a row in front of you (no AI). */
	UFUNCTION(Exec)
	void ZSLineup(int32 Count = 7, float Distance = 420.f);

	/** ZSProfile -> logs level, XP, cash, weapons and lifetime stats. */
	UFUNCTION(Exec)
	void ZSProfile();

	/** ZSResetProfile -> wipes the save (level 1, no cash, starter weapons). */
	UFUNCTION(Exec)
	void ZSResetProfile();

	/** ZSGiveCash 5000 / ZSGiveXP 10000 */
	UFUNCTION(Exec)
	void ZSGiveCash(int32 Amount);

	/** Debug: add run cash (this run only; the profile is untouched). */
	UFUNCTION(Exec)
	void ZSRunCash(int32 Amount);

	/** Debug: use every buy door in the level (pays its cost from run cash like the player would). */
	UFUNCTION(Exec)
	void ZSUseDoors();

	/** Test: buy the first wall gun with this id (needs run cash, see ZSRunCash). */
	UFUNCTION(Exec)
	void ZSBuyWall(FName ItemId);

	/** Test: pay the mystery box, then take what it offers when the spin ends. */
	UFUNCTION(Exec)
	void ZSUseBox();

	UFUNCTION(Exec)
	void ZSGiveXP(int32 Amount);

	/** ZSPrestige -1 = prestige now (needs level 55); ZSPrestige 7 = set the rank directly (testing). */
	UFUNCTION(Exec)
	void ZSPrestige(int32 Rank = -1);

	/** ZSHeightMap X0 X1 Y0 Y1 Step -> traces a floor-height grid and writes Saved/ZSHeightMap.txt (level layout work). */
	UFUNCTION(Exec)
	void ZSHeightMap(int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Step = 250);
	/** ZSFloorMap X0 X1 Y0 Y1 Step TopZ -> like ZSHeightMap but from TopZ down, and only floors with standing room
	 *  (multi-storey interiors: run once per storey). Writes Saved/ZSFloorMap_<TopZ>.txt. */
	/** ZSThumb -> hides the HUD, your body, arms and guns (clean screenshots, e.g. map thumbnails). */
	UFUNCTION(Exec)
	void ZSThumb();
	/** Presses the menu's keys, for tests: D down, U up, L left, R right, C confirm, B back. */
	UFUNCTION(Exec)
	void ZSKeys(const FString& Keys);
	/** Dev: one key down and up by its engine name, as the window sends it. */
	UFUNCTION(Exec)
	void ZSTap(const FString& Name);
	/** Dev: ZSBind Crouch K: as the keyboard page does it. */
	UFUNCTION(Exec)
	void ZSBind(const FString& Id, const FString& Name);
	/** ZSWords 1.5 -> how big the spoken words stand. */
	UFUNCTION(Exec)
	void ZSWords(float Size);
	/** Dev: 1 = record what the speakers get, 0 = write it (Saved/BouncedWavFiles/raid.wav); the raid's "rec" for the menus. */
	UFUNCTION(Exec)
	void ZSRecord(int32 bOn);
	/** The page on top again, its rows as they are now. */
	void RefreshMenu();
	UFUNCTION(Exec)
	void ZSFloorMap(int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Step, int32 TopZ);

	/** ZSWinRun -> survival: end the run as a win now (testing). */
	UFUNCTION(Exec)
	void ZSWinRun();

	/** Expedition testing: ZSWarp X Y -> stand on the ground at X,Y; ZSExfil -> call the exfil from anywhere;
	 *  ZSAddValue 2500 -> add a test valuable to the carried haul (this run only). */
	UFUNCTION(Exec)
	void ZSWarp(float X, float Y, float Yaw = -1000.f);
	/** The SEAL mission's dev / test commands: "ZSRaid <what> [a] [b] [c]" (see AZSGameMode_Raid::DevCommand and
	 *  Docs/EditorSetup.md). Does nothing outside that mode. */
	UFUNCTION(Exec)
	void ZSRaid(const FString& What, float A = 0.f, float B = 0.f, float C = 0.f);
	/** 1947's mission: "ZSWar stage|kills|orbs|wave|flak|orb [a]" (AZSGameMode_War::WarCommand). */
	UFUNCTION(Exec)
	void ZSWar(const FString& What, float A = 0.f);
	/** Dev: ZSExert 0.9 -> set how winded the survivor is (0..1); ZSTacSprint -> sprint and start a tactical sprint. */
	UFUNCTION(Exec)
	void ZSExert(float Amount);
	UFUNCTION(Exec)
	void ZSTacSprint();
	/** Dev: ZSRun 8 -> sprint straight ahead for 8 s, logging speed / exertion twice a second. */
	UFUNCTION(Exec)
	void ZSRun(float Seconds = 6.f);
	FTimerHandle DevRunTimer;
	/** Dev: ZSAim 1/0 -> hold / release the sights; ZSBreath 1/0 -> hold / release your breath (while aimed). */
	UFUNCTION(Exec)
	void ZSAim(int32 bHold);
	UFUNCTION(Exec)
	void ZSBreath(int32 bHold);
	/** Dev: a noise of this radius (cm) where you stand; logs how many lurkers woke and how many went to look. */
	UFUNCTION(Exec)
	void ZSNoise(float Radius = 3200.f);
	/** Dev: logs how many zombies lurk, investigate, chase, hold in the ring and grab right now. */
	UFUNCTION(Exec)
	void ZSHerd();
	/** Dev: swing the knife / gun butt now (as the melee button does). */
	UFUNCTION(Exec)
	void ZSMelee();
	/** Dev: dash now (as the dash button does; breaks a grab if a dash is ready). */
	UFUNCTION(Exec)
	void ZSDash();
	/** Dev: drop into a slide now (use while ZSRun has you sprinting). */
	UFUNCTION(Exec)
	void ZSSlide();
	/** Dev: throw you this many cm straight up (a hard landing when you come down). */
	UFUNCTION(Exec)
	void ZSDrop(float Height = 700.f);
	/** Screenshots of the exfil building: 0 = from the field in front, 1 = down a ramp from its top, 2 = up a ramp
	 *  from its foot, 3 = from behind and above, 4 = on the roof looking out. */
	UFUNCTION(Exec)
	void ZSTowerView(int32 View = 0);
	/** Menu testing: ZSMenuPick 3 -> highlight row 3 of the open page and select it (ZSMenuPick 3 0: highlight only). */
	UFUNCTION(Exec)
	void ZSMenuPick(int32 Index, int32 bSelect = 1);
	/** Dev: back out of the open menu page (as B / Esc). */
	UFUNCTION(Exec)
	void ZSMenuBack();
	/** Dev: turn the gun on the bench (as the right stick does in the gunsmith). */
	UFUNCTION(Exec)
	void ZSBenchSpin(float Yaw, float Roll);
	/** Dev: inspect the gun in hand (X / D-pad right in play). */
	UFUNCTION(Exec)
	void ZSInspect();
	/** Menu testing: open the pause menu as Start/Esc does. ZSPause 3: and pick RESUME 3 s later on the real clock (a test's
	 *  steps run on the game clock, which stops while paused). */
	UFUNCTION(Exec)
	void ZSPause(float ResumeAfter = 0.f);

	/** The pause menu, when he cannot be at the game: another window in front, or his controller gone. */
	void PauseWhileAway(const TCHAR* Why, bool bTest);
	/** Tests: as if the window went to the back (0) or the controller was pulled out (1). */
	UFUNCTION(Exec)
	void ZSAway(int32 Which = 0);
	/** HUD testing: 0 double kill, 1 triple, 2 excommunicated, 3 horde banner, 4 exotic drop, 5 headshot. */
	UFUNCTION(Exec)
	void ZSCallout(int32 Kind = 0);
	UFUNCTION(Exec)
	void ZSExfil();
	UFUNCTION(Exec)
	void ZSAddValue(int32 Value);
	/** Test: every Interval seconds, warp to a random open-ground spot in the city (exercises navigation and spawns
	 *  across the whole open map). ZSTour 0 stops. */
	UFUNCTION(Exec)
	void ZSTour(float Interval);
	/** Test: stand 3 m from the nearest valuable of at least this tier, looking at it. */
	UFUNCTION(Exec)
	void ZSLootWarp(int32 MinTier = 0);
	/** Test: take the valuable under the crosshair / nearest within 4 m (as if Interact was pressed). */
	UFUNCTION(Exec)
	void ZSTakeLoot();
	/** Test: take lethal damage (to check what a death costs). */
	UFUNCTION(Exec)
	void ZSDie();
	/** Test: look at the nearest lurking zombie (logs how many lurk). */
	UFUNCTION(Exec)
	void ZSFaceLurker();

	/** Dev: look at the nearest circling crow (city life). */
	UFUNCTION(Exec)
	void ZSFaceCrows();

	/** Dev: stand 14 m down the street from checkpoint Index, looking at it (Side 1: from the other end). */
	UFUNCTION(Exec)
	void ZSGoCheckpoint(int32 Index, int32 Side = 0);
	/** Dev: stand down the street from abandoned-traffic jam Index (Side 1: the other end), looking at it. */
	UFUNCTION(Exec) void ZSGoJam(int32 Index, int32 Side = 0);
	/** Dev: stand 4 m out from a street blood scene, looking at it. */
	UFUNCTION(Exec) void ZSGoBlood(int32 Index);
	FTimerHandle TourTimer;
	/** Test: hold aim-down-sights and give each catalog gun in turn, a screenshot of each (ADS audit). Logs the order. */
	UFUNCTION(Exec)
	void ZSGunSheet(float Interval = 3.f, int32 bAim = 1);
	FTimerHandle GunSheetTimer;
	int32 GunSheetIndex = 0;

	/** Dev: ZSReloadSheet all|ID,ID [Shots] - each gun in turn, empty, reloaded, with Shots screenshots across the reload. */
	UFUNCTION(Exec)
	void ZSReloadSheet(const FString& Ids, int32 Shots = 6);
	void ReloadSheetNext();
	TArray<FName> ReloadSheetIds;
	int32 ReloadSheetIndex = 0;
	int32 ReloadSheetShots = 6;

	/** Logs distances to walls in 16 directions and the floor height around the player (level layout work). */
	UFUNCTION(Exec)
	void ZSProbe();

	/** Logs whether the NavMesh joins the player to every spawn point and barricade (map layout work). */
	UFUNCTION(Exec)
	void ZSNavCheck();

	/** Debug: fires weapon-channel traces through every barricaded window (a grid over the opening) and logs what stops them. */
	UFUNCTION(Exec)
	void ZSProbeWindows();

	/**
	 * Debug: fires a dense grid of rays from the camera over every live zombie within 25 m and logs how many land on the
	 * drawn mesh, how many of those the skeleton capsules / physics bodies would have missed, and any "air" hits.
	 */
	UFUNCTION(Exec)
	void ZSHitCoverage();

	/** Debug: put a catalog gun in your hands for this run only (never touches the profile), e.g. "ZSGun AR_SCARL MUZ_SUPPRESSOR". */
	UFUNCTION(Exec)
	void ZSGun(FName ItemId, FName Attachment1 = NAME_None, FName Attachment2 = NAME_None);
	/** Dev: show the gun in hand as a loot rarity (0 Common .. 4 Exotic) - display only, for HUD checks. */
	UFUNCTION(Exec)
	void ZSRarity(int32 Rarity);
	/** Dev: lay valuables (comma-separated catalog ids) in a row 2 m in front, to look at them. Not counted anywhere until taken. */
	UFUNCTION(Exec)
	void ZSDropValuables(const FString& Ids);

	/** Dev: photograph the menu pictures (Weapons, Camos, Charms, Attachments, Gear, Valuables or All) into Saved/Icons
	 *  (AZSIconStudio); import them with Tools/Import/import_icons.py. */
	UFUNCTION(Exec)
	void ZSCaptureIcons(const FString& Kind);

	/** Dev: paint the gun in hand with a camo id from ZSWeaponCatalog::Camos() (this run only; the save is not touched). */
	UFUNCTION(Exec)
	void ZSCamo(FName CamoId);
	/** Dev: hang a charm on the held gun. */
	UFUNCTION(Exec)
	void ZSCharm(FName CharmId);

	/** Dev: flashlight on / off (as L does). */
	UFUNCTION(Exec)
	void ZSLight();

	/** Dev: empty (Rounds = 0) or part-empty the gun in hand and start a reload (pair with zs.DebugReloadT to hold a pose). */
	UFUNCTION(Exec)
	void ZSReload(int32 Rounds = 0);

	/** Gore: 0 off, 1 reduced (blood only), 2 full (dismemberment, gibs, screen blood). Saved. */
	UFUNCTION(Exec)
	void ZSGore(int32 Level);

	/** Debug: shoot every living zombie in a bone, e.g. "ZSHurtBone lowerarm_l 60". */
	UFUNCTION(Exec)
	void ZSHurtBone(const FString& Bone, float Damage);

	/** Debug: spawn the boss now (survival: jumps to the boss round). */
	UFUNCTION(Exec)
	void ZSBoss();

	/** Power-up now: 1 Overkill, 2 One Shot, 3 Scorched Earth, 4 Payday. */
	UFUNCTION(Exec)
	void ZSPowerUp(int32 Type);

	/** Start a timed task now: 1 kill rush, 2 hold the zone, 3 supply beacon. */
	UFUNCTION(Exec)
	void ZSTask(int32 Type);

	/** Swap the camera to the other shoulder. */
	UFUNCTION(Exec)
	void ZSShoulder();

	/** Take cover toward where you're looking (0) / leave it (1) / vault (2). Logs what it found. */
	UFUNCTION(Exec)
	void ZSCover(int32 Action = 0);

	/** Lie flat (1) / get up to your feet (0) / get up to a crouch (2). Logs the state. */
	UFUNCTION(Exec)
	void ZSProne(int32 Action = 1);

	/** ZSGod -> toggles player invulnerability (testing). */
	UFUNCTION(Exec)
	void ZSGod();

protected:
	virtual void SetupInputComponent() override;
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UZSInputSet> InputSet;
	TFunction<void(const FKey&)> KeyAsked;

	/** The developer's movement read-out, top left: off until F3 (or ZSMoveDebug) asks for it, in every build. */
	bool bShowMovementDebug = false;

	void SaveSettings();

	/** Dev-only automated screenshot run, driven by -ZSAutoShot=<seconds> on the command line (see .cpp). */
	void StartAutoShotIfRequested();

	void Input_Pause(const struct FInputActionValue& Value);
	void Input_MapToggle(const struct FInputActionValue& Value);
	void Input_Flashlight(const struct FInputActionValue& Value);
	void Input_NightVision(const struct FInputActionValue& Value);
	void Input_MenuConfirm(const FInputActionValue& Value);
	void Input_MenuBack(const FInputActionValue& Value);
	void Input_MenuUp(const FInputActionValue& Value);
	void Input_MenuDown(const FInputActionValue& Value);
	void Input_MenuLeft(const FInputActionValue& Value);
	void Input_MenuRight(const FInputActionValue& Value);
	/** Moves the highlight: along the list (Dy), or on a grid page by a tile (Dx) or a row (Dy). */
	void MoveMenuSelection(int32 Dx, int32 Dy);
	/** In the gunsmith / armory: the look input turns the gun on the bench (the pawn's own look is off in menus). */
	void Input_MenuLookMouse(const FInputActionValue& Value);
	void Input_MenuLookGamepad(const FInputActionValue& Value);
	void SpinBenchGun(float Yaw, float Roll);
	void ApplyMenuInputMode();

	TArray<FZSMenuPage> MenuStack;
	bool bConfirmAbandon = false;
	bool bConfirmRestart = false;
	bool bConfirmQuit = false;
	/** Whatever the pause menu was asking twice about: never mind. */
	void ForgetConfirms();
	uint32 MenuGeneration = 0;
	FString LastFocusKey;
	FString PendingFocusKey;
	double PendingFocusSince = 0.0;
	virtual void PlayerTick(float DeltaTime) override;
	void UpdateMenuMouse();
	bool bMenuMouse = false;
	FVector2D MenuMouseAt = FVector2D(-1.f, -1.f);

	UPROPERTY(Transient)
	TArray<TObjectPtr<class USoundBase>> MenuSounds;

	bool bTriedMenuSounds = false;
};
