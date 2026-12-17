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
	void DrawBunker(class AZSBunkerGameMode* GM, float Scale);
	void DrawTask(const AZSGameState_Survival* GS, float Scale);
	/** Expeditions: the operation card (objectives, threat, haul), the LZ marker and the exfil hold. */
	/** Returns true while the insertion intro owns the screen (the rest of the match HUD waits). */
	bool DrawExpedition(const AZSGameState_Survival* GS, float Scale);
	/** bPinToEdge: when off screen, pin it to the screen edge (else only drawn while on screen). */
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
	void DrawRaidBriefing(const class AZSGameState_Raid* GS, float Scale);
public:
	/** Seconds it takes to read out a page of the raid's briefing (the game mode times the pages by it). */
	static float RaidBriefingPageLength(int32 PageIndex);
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
	void DrawSmear(float X, float Y, float W, float H, float Alpha);
	void EnsureHudTextures();
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> PlateTex;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> SmearTex;
	/** Menu pictures (map thumbnails), loaded once each. */
	UPROPERTY(Transient) TMap<FString, TObjectPtr<class UTexture2D>> MenuImages;
	class UTexture2D* GetMenuImage(const FString& Path);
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
