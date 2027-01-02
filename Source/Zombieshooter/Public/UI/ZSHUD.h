#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSHUD.generated.h"

/**
 * Milestone 3 gameplay HUD drawn with the canvas: dynamic crosshair (shows spread), hit markers
 * (white = hit, red = kill, gold tick = headshot), optional damage numbers, ammo / fire mode / weapon name,
 * and a reload bar. Sized for a TV at couch distance. The CommonUI HUD replaces it in a later milestone.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;

	/** Deploying from the SEAL front end: a title card over black (the operation, where and when) while it loads. */
	void ShowDeployCard(const FString& InTitle, const FString& InPlace, const FString& InLine);
	/** The card is up: the menu behind it is out of reach. */
	bool IsDeploying() const { return DeployCardAt >= 0.0; }
	/** His eye is at a scope: the picture is the glass. */
	bool IsGlassUp() const { return bGlassUp; }
	/** The pad was touched last, not the keys: every prompt names the button he has under his hand. */
	static bool PadInHand(const APlayerController* PC);
	/** When "SPOTTED" went up (below 0: it is not up). */
	float SpottedSince = -1.f;
private:
	FString DeployTitle, DeployPlace, DeployLine;
	double DeployCardAt = -1.0;
	void DrawDeployCard();
public:

	/** Short message near the bottom of the screen ("AMMO REFILLED", "+ARMOR PLATE"). */
	static void Toast(const APawn* Player, const FText& Message);
	void AddToast(const FText& Message);

	/** Blood splattered on the screen (gore nearby). Amount ~0.3 small .. 1 huge. */
	static void AddScreenBlood(const APawn* Player, float Amount);

	/** You were hit from somewhere: a red arc round the crosshair points the way for a second. */
	static void NotifyDamageFrom(const APawn* Player, const FVector& From, float Damage);
	void AddDamageDirection(const FVector& From, float Damage);

private:
	void DrawSurvival(const class AZSGameState_Survival* GS, const class AZSPlayerCharacter* Char, float Scale);
	void DrawInteractPrompt(const AZSPlayerCharacter* Char, float Scale);
	void DrawToasts(float Scale);
	void DrawRunEconomy(const AZSGameState_Survival* GS, float Scale);
	void DrawResults(const AZSGameState_Survival* GS, float Scale);
	/** The expedition debrief: stat tiles, the haul item by item, earnings, gear lost, level. */
	void DrawExpeditionResults(const AZSGameState_Survival* GS, float Scale);
	/** A dark panel with a coloured top rule and a small caps title. Returns the Y to write from. */
	float DrawPanel(float X, float Y, float W, float H, const FString& Title, const FLinearColor& Accent, float Scale);
	/** Real time the debrief first drew (its tiles and panels deal in from there). */
	float ResultsShownAt = -1.f;
	void DrawPauseMenu(float Scale);
	/** The SEAL game's menus, front end and pause (ZSHUD_SealMenu.cpp). */
	void DrawSealMenu(const struct FZSMenuPage& Page, class AZSPlayerController* PC);
	/** The overhead photograph with the plan on it. */
	void DrawSealMap(const struct FZSMenuPage& Page, float MX, float MY, float MS, float In, float Age);
	/** The SEAL raid's orders (Ready 0-1: how far the valley is made ready). */
	void DrawSealOrders(float Age, float Ready);
	/** The gun, bottom right, in the SEAL raid: no box - the count, the magazine as a hairline, the gun's name, two grenades. */
	void DrawSealAmmo(class UZSWeaponComponent* Weapons, float Scale);
	/** A shade that fades out to one side, behind words over the world (Side 1: dark at the left; -1: dark at the right). */
	void DrawSealShade(float X, float Y, float W, float H, float Alpha, int32 Side);
	/** Where each row or tile was drawn, for the mouse. */
	TArray<TPair<int32, FBox2D>> MenuHot;
	void DrawBunker(class AZSBunkerGameMode* GM, float Scale);
	void DrawTask(const AZSGameState_Survival* GS, float Scale);
	/** Expeditions: the operation card (objectives, threat, haul), the LZ marker and the exfil hold. */
	/** Returns true while the insertion intro owns the screen (the rest of the match HUD waits). */
	bool DrawExpedition(const AZSGameState_Survival* GS, float Scale);
	/** bPinToEdge: when off screen, pin it to the screen edge (else only drawn while on screen). */
	/** Something solid within 6 m overhead: indoors. */
	bool IsUnderRoof(const AActor* Who) const;
	void DrawWorldMarker(const FVector& World, const FString& Label, const FLinearColor& Color, float Scale, bool bPinToEdge = true);
	/** Open-world compass strip along the top: heading, the LZ and anything else worth steering by. */
	void DrawCompass(const AZSGameState_Survival* GS, float Scale);
	/** Expeditions: the round radar in the top-right corner (heading-up; caches, crates, loot, zombies, the exfil). */
	void DrawMinimap(const AZSGameState_Survival* GS, float Scale);
	/** Expeditions: the whole city, north-up, with every marker and a legend (toggled with the map key). */
	void DrawFullMap(const AZSGameState_Survival* GS, float Scale);
	/** A flat-coloured triangle (markers, arrows). */
	void DrawTri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color);
public:
	/** The menu item under this point of the screen, or none. */
	int32 MenuItemAt(const FVector2D& At) const;
	void ToggleFullMap() { bFullMap = !bFullMap; }
	bool IsFullMapOpen() const { return bFullMap; }
private:
	bool bFullMap = false;
	uint8 LastExfilState = 0;
	void DrawPowerUps(const AZSGameState_Survival* GS, float Scale);
	void DrawBoss(const AZSGameState_Survival* GS, float Scale);
	void DrawScreenBlood(float DeltaTime);

	struct FBloodBlob
	{
		FVector2D Pos;
		float Radius = 40.f;
		float Life = 0.f;
		float MaxLife = 2.f;
		TArray<float> Shape;   // per-segment radius jitter
		int32 Pool = -1;       // its material in BloodPool (a real splatter texture), -1 = plain shape
		float Rot = 0.f;
	};
	TArray<FBloodBlob> BloodBlobs;
	UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> BloodPool;
	int32 NextBloodPool = 0;
	bool bBloodPoolTried = false;
	int32 TakeBloodMaterial();
	float LastDrawTime = 0.f;
	void DrawMissionTracker(float Scale);
	/** The SEAL mission: objective, radio, code words, the end screens. */
	void DrawRaid(const class AZSGameState_Raid* GS, const class AZSPlayerCharacter* Char, float Scale);
	/** The city's and the rooftop's own: the clock, the man they look for, the wind (ZSHUD_Ops.cpp). */
	void DrawOps(const class AZSGameState_Raid* GS, const class AZSPlayerCharacter* Char, float Scale);
	void DrawXP(const class AZSGameState_Raid* GS, float Scale);
	/** What was last said on the radio, that far down the screen. */
	void DrawRadioLine(const class AZSGameState_Raid* GS, float Scale, float YShare);
	/** A scope's glass had the screen in the last frame. */
	bool bGlassUp = false;
	/** 1947: a bar over each tank in sight (its name, its armour, a warning when it is about to blow) and, after a round
	 *  of yours strikes one, whether it glanced off or found the engine deck. */
	void DrawTankBars(const class AZSGameState_Raid* GS, const FVector& CamAt, float Scale);
	/** The armour each tank had a moment ago: the bar shows what a hit took, draining away behind what is left. */
	TMap<TWeakObjectPtr<const AActor>, float> TankGhost;
	/** Where the holographic sight was drawn (screen), and on which frame: a tank's bar that would fall in it goes above it. */
	FBox2D SightHoloRect = FBox2D(ForceInit);
	uint64 SightHoloFrame = 0;
	void DrawRaidBriefing(const class AZSGameState_Raid* GS, float Scale);
	/** The cover prompt (a wall in reach / what the buttons do in cover), eased in and out. */
	float CoverPromptAlpha = 0.f;
	/** The raid's "CIVILIAN / HOLD FIRE" under the sights, faded in and out. */
	float CivilianTagAlpha = 0.f;
	FString CoverPromptText;
public:
	/** Seconds it takes to read out a page of the raid's briefing (the game mode times the pages by it). */
	static float RaidBriefingPageLength(int32 PageIndex, const class AZSGameState_Raid* GS = nullptr);
	/** 1947's briefing map: the village, the road, the drop zone, the objectives (ZSHUD_RaidBriefing.cpp). */
	void DrawWarBriefingMap(const class AZSGameState_Raid* GS, int32 PageIndex, float Scale);
	// The 1947 brief on the Bionic 47 plates: the war art behind, page tabs, the read-out on a riveted panel, the rules
	// of the mission as lit chips, the town map in a lamp-lit frame with the pack's markers (zs.Hud.B47).
	void DrawWarBriefingB47(const class AZSGameState_Raid* GS, int32 PageIndex, const FString& PageHead, const TArray<FString>& PageParas, float Scale);
	// (Round 6, ui-r6) The 1947 debrief on the Bionic 47 plates: the rewards as lit plates that count up, the mission and the
	// squad on riveted panels, HQ's word, the way on as buttons (ZSHUD_Raid.cpp; zs.Hud.DebriefB47).
	void DrawSealDebrief(const class AZSGameState_Raid* GS, bool bWon, float A, float Scale);
	void DrawWarDebriefB47(const class AZSGameState_Raid* GS, const TArray<TPair<FString, FString>>& Left, const TArray<TPair<FString, FString>>& Right, bool bWon, float A, float Top, float Scale);
	// (Round 6, ui-r6) The 1947 kill feed under the war panel, right-aligned to Right from Top (ZSHUD_Raid.cpp; zs.Hud.KillFeed).
	void DrawKillFeed(const class AZSGameState_Raid* GS, float Right, float Top, float Scale);
private:
	void DrawCentered(const FString& Text, float Y, class UFont* Font, float TextScale, const FLinearColor& Color);
	/** AHUD's text calls, corrected for the HUD fonts' large raster size (see ZSFonts::ScaleFor). Hides the base ones. */
	void DrawText(const FString& Text, FLinearColor TextColor, float ScreenX, float ScreenY, class UFont* Font = nullptr, float Scale = 1.f, bool bScalePosition = false);
	void GetTextSize(const FString& Text, float& OutWidth, float& OutHeight, class UFont* Font = nullptr, float Scale = 1.f) const;

	/** One message at a time in one slot: the first is showing (Time = when it started), the rest wait their turn. */
	struct FToast
	{
		FText Text;
		float Time = -1.f;   // when it started showing (-1 = still waiting)
		float End = -1.f;    // when it goes
	};
	TArray<FToast> Toasts;

	/** What the last searched container gave up (expeditions): shown as a short list on the right. */
	struct FLootReveal
	{
		FText Title;
		TArray<FZSValuable> Items;
		float Start = -100.f;
		bool bPickup = false;   // things picked up off the street (a running list), not a container searched
		int32 Total = 0;        // everything this card has added to the haul (rows can drop off a running list)
		bool bAppended = false; // something joined the card after it opened (its total stays up from then on)
	};
	FLootReveal LootReveal;
	void DrawLootReveal(float Scale);
	void DrawCrates(const AZSGameState_Survival* GS, float Scale);
public:
	static void ShowLootReveal(const APawn* Player, const FText& Title, const TArray<FZSValuable>& Items);
	/** A valuable picked up: added to the card on the right (its picture, name and worth), a running list while it shows. */
	static void ShowPickup(const APawn* Player, const FZSValuable& Item);
	static FLinearColor CrateColor(uint8 Kind);
private:

	void DrawScopeOverlay(float Scale);

	// Arcade layer: announcer call-outs, cash popping out of kills, health bars over hit / special zombies.
	void DrawAnnouncement(const AZSGameState_Survival* GS, float Scale);
	void DrawCombo(const AZSGameState_Survival* GS, float Scale);
	int32 LastDrawnCombo = 0;
	float ComboBumpTime = -10.f;
	void DrawWorldPopups(const AZSGameState_Survival* GS, float Scale);
	void DrawEnemyBars(float Scale);
	/** Outlined arcade text (4-way black outline + drop shadow). */
	void DrawPunchText(const FString& Text, float X, float Y, class UFont* Font, float TextScale, const FLinearColor& Color, bool bCenter = true);
	/** Each bar's trailing "chip" (the white part that drains after a hit). */
	TMap<TWeakObjectPtr<const AActor>, float> BarChip;
	float LastBarTime = 0.f;
	/** Where the shots go, on screen: the centre, except under the SEAL mission's body cam. */
	FVector2D GetAimScreenPoint() const;
	void DrawCrosshair(class UZSWeaponComponent* Weapons, float Scale);
	/** The tapped sight view's scope on a gun whose sight is a solid lump (Stats.bSightScope; zs.Hud.SightScope). */
	void DrawSightScope(const class AZSWeaponBase* Gun, float Alpha, float Scale);
	void DrawSightHolo(const class AZSWeaponBase* Gun, float Alpha, float Scale);
	/** The sight view over a reflex-sighted 1947 gun (Stats.bSightOver): only the projected reticle, the gun in view under it. */
	void DrawSightReticle(const class AZSWeaponBase* Gun, float Alpha, float Scale);
	/** Round 5: the magnified picture in a mounted 3D scope's eyepiece (Stats.OpticPower, zs.Optic.PIP): a scene capture
	 *  drawn in the glass where it is on screen, the reticle over it. False if the glass is not in view. */
	/** Round 8: the scope drawn round the one, magnified view (zs.Optic.View): its glass, housing and reticle. */
	bool DrawScopeView(const class AZSWeaponBase* Gun, float Alpha, float Scale);
	bool DrawOpticPIP(const class AZSWeaponBase* Gun, float Alpha, float Scale);
	UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> OpticCapture;
	/** How far below the screen's middle the crosshair's bottom tick reached last drawn (the reload bar keeps under it). */
	float CrossBottom = 0.f;
	/** The markers' labels already on the screen this frame: the next one is put under them, not over them. */
	TArray<FBox2D> MarkPlates;
	/** Where the words said over the radio stood, and in which frame: no marker's name lies under them. */
	FBox2D WordsPlate = FBox2D(ForceInit);
	uint64 WordsFrame = 0;
	uint64 MarkFrame = 0;
	/** Where the reload bar goes, below the screen's middle (pixels): under the crosshair however far it opens. */
	float ReloadBarDrop(float Scale) const;
	void DrawHitMarkers(UZSWeaponComponent* Weapons, float Scale);
	/** Where the last hits came from (arcs round the crosshair). */
	void DrawDamageDirections(float Scale);
	struct FDamageDir { FVector From = FVector::ZeroVector; float Time = -10.f; float Strength = 1.f; };
	TArray<FDamageDir> DamageDirs;
	/** Runners closing in from outside your view: chevrons on the screen edge, the way to turn. */
	void DrawRunnerWarning(float Scale);
	/** The breath strip over the health card: how winded you are, and whether the tactical sprint is ready. */
	void DrawStamina(const class AZSPlayerCharacter* Char, float Scale);
	/** Aimed: the air left while you hold your breath, "WINDED" after, and the hint to hold it when the sights swing. */
	void DrawBreath(class UZSWeaponComponent* Weapons, float Scale);
	/** The front-end's air: ash drifting down and embers rising across the scene behind the menu. */
	void DrawMenuAir(float W, float H, float K, double RealNow, float Alpha);
	float StaminaShow = 0.f;
	/** Grabbed: red at the edges, what to do about it, and how long it has you. */
	void DrawGrab(const class AZSPlayerCharacter* Char, float Scale);
	/** TACKLE / BARGE / SLAM: the body hit that just connected, how many it threw, and the sprint it gave back. */
	void DrawMomentum(const class AZSPlayerCharacter* Char, float Scale);
	void DrawDamageNumbers(UZSWeaponComponent* Weapons, float Scale);
	void DrawAmmo(UZSWeaponComponent* Weapons, float Scale);
	void DrawHealth(const class AZSPlayerCharacter* Char, float Scale);

	// Left 4 Dead style plates.
	void DrawPlate(float X, float Y, float W, float H, const FLinearColor& Tint);
	/** 1947's panel: dark blue-black glass (opaque enough to read against a white sky), fine scanlines, a hairline
	 *  edge and bright corner brackets in Accent, and a short tab on its top edge (zs.Hud.Holo). */
	void DrawHolo(float X, float Y, float W, float H, const FLinearColor& Accent, float Alpha, float Scale);
	/** The war's look is on (a 1947 mission, zs.Hud.Holo 1). */
	bool IsWarHud() const;
	/** 1947: the frame of the visor round the screen - four corner brackets and a read-out along the bottom edge. */
	void DrawVisorFrame(const class AZSGameState_Raid* GS, float Scale);
	void DrawSmear(float X, float Y, float W, float H, float Alpha);
	void EnsureHudTextures();
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> PlateTex;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> SmearTex;
	/** Menu pictures (map thumbnails), loaded once each. */
	UPROPERTY(Transient) TMap<FString, TObjectPtr<class UTexture2D>> MenuImages;
	class UTexture2D* GetMenuImage(const FString& Path);
	/** 1947's Bionic 47 art (Content/ZS_Imported/Bionic47, Tools/Import/import_bionic47.py), by asset name; null when
	 *  the pack isn't imported (the drawing falls back to the flat look). */
	class UTexture2D* B47(const TCHAR* Name);
	/** Draws Tex as a nine-slice: the source margins (texels) keep their shape at Scale screen pixels per texel, the
	 *  edges and the middle stretch. Margins of 0 make it a three-slice (a button plate stretched along its length). */
	void DrawNine(class UTexture2D* Tex, float X, float Y, float W, float H, float L, float T, float R, float B, float Scale, const FLinearColor& Tint, bool bSkipCentre = false);
	/** The Bionic 47 look is on for 1947's screens (zs.Menu.B47 / zs.Hud.B47, and the art is imported). */
	bool IsB47Menu();
	bool IsB47Hud();
	/** Word-wraps Text into MaxW; returns the height used. */
	float DrawWrapped(const FString& Text, float X, float Y, float MaxW, class UFont* Font, float TextScale, float LineH, const FLinearColor& Color);
	bool bTriedHudTextures = false;
	// Front-end menu art (painted stroke, grunge, splatter) and the menu's animation state.
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> MenuStrokeTex;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> MenuGrungeTex;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> MenuSplatterTex;
	bool bTriedMenuTextures = false;
	FString MenuPageKey;
	double MenuOpenTime = 0.0;
	double MenuLastDraw = 0.0;
	float MenuSelY = -1.f;
	/** Collection pages: the first row of tiles shown (scrolls to keep the highlight in view). */
	int32 GridFirstRow = 0;
	FString MenuGridKey;
	/** A painted brush stroke from X to X+W (falls back to a slanted quad if the texture is missing). */
	void DrawStroke(float X, float Y, float W, float H, const FLinearColor& Tint);
	/** Load the menu / toast brush art once (at BeginPlay, so the first toast doesn't hitch). */
	void EnsureMenuTextures();
	float HealthTrail = -1.f;     // the white "damage taken" trail behind the health bar
	/** The SEAL mission's squad list: each partner's last status and when it changed (it is loud for a few seconds, then quiet). */
	TMap<FString, TPair<int32, float>> MateStatusSeen;
	/** The mission's squad panel: full while something changes, faded back when the team is quiet. */
	float SquadPanelAlpha = 1.f;
	float SquadPanelLastTime = -1.f;
	float LastHealthSeen = -1.f;
	float HealthTrailHold = 0.f;

	// Round dial (top left): a ring that fills as the round's infected die, a stencilled numeral that stamps in.
	void DrawRoundDial(const AZSGameState_Survival* GS, float Scale);

	/**
	 * Paints a number in the blood-brush digits (T_BloodDigits: 0-9 and a splatter, 256x384 cells). X is the centre,
	 * Y the top, H the cell height. Reveal 0..1 grows the drips; bSplat paints a blood blot behind it.
	 */
	void DrawBloodNumber(int32 Number, float X, float Y, float H, float Alpha, float Reveal, bool bSplat);
	/** Big banner words painted in blood (T_BloodLetters: A-Z ! - ' . ?), centred on X, top at Y, letters H tall. Returns the width. */
	float DrawBloodText(const FString& Text, float X, float Y, float H, float Alpha, float Reveal = 1.f);
	int32 DialRound = -1;
	int32 DialTotal = 0;
	float DialStampTime = -100.f;
	/** When the HUD first saw the current round phase (banner animations). */
	uint8 SeenPhase = 255;
	float PhaseSeenTime = -100.f;

	// Shapes.
	void DrawQuad(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, const FLinearColor& Color);
	void DrawThickLine(float X1, float Y1, float X2, float Y2, float Thick, const FLinearColor& Color);

	/**
	 * The centre event band (task, power-up, boss call-outs): every message posts here during the frame and only the
	 * newest one is drawn, so they can never pile on top of each other.
	 */
	struct FBandMsg
	{
		FString Text;
		FString SubText;
		FLinearColor Color = FLinearColor::White;
		float TextScale = 1.f;
		float Start = 0.f;
	};
	TArray<FBandMsg> BandMsgs;
	void PostBand(const FString& Text, const FLinearColor& Color, float TextScale, float Start, const FString& SubText = FString());
	void DrawBand(float Scale);
};
