#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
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

	/** Short message near the bottom of the screen ("AMMO REFILLED", "+ARMOR PLATE"). */
	static void Toast(const APawn* Player, const FText& Message);
	void AddToast(const FText& Message);

	/** Blood splattered on the screen (gore nearby). Amount ~0.3 small .. 1 huge. */
	static void AddScreenBlood(const APawn* Player, float Amount);

private:
	void DrawSurvival(const class AZSGameState_Survival* GS, const class AZSPlayerCharacter* Char, float Scale);
	void DrawInteractPrompt(const AZSPlayerCharacter* Char, float Scale);
	void DrawToasts(float Scale);
	void DrawRunEconomy(const AZSGameState_Survival* GS, float Scale);
	void DrawResults(const AZSGameState_Survival* GS, float Scale);
	void DrawPauseMenu(float Scale);
	void DrawBunker(class AZSBunkerGameMode* GM, float Scale);
	void DrawTask(const AZSGameState_Survival* GS, float Scale);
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
	void DrawCentered(const FString& Text, float Y, class UFont* Font, float TextScale, const FLinearColor& Color);

	struct FToast
	{
		FText Text;
		float Time = 0.f;
	};
	TArray<FToast> Toasts;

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
	void DrawCrosshair(class UZSWeaponComponent* Weapons, float Scale);
	void DrawHitMarkers(UZSWeaponComponent* Weapons, float Scale);
	void DrawDamageNumbers(UZSWeaponComponent* Weapons, float Scale);
	void DrawAmmo(UZSWeaponComponent* Weapons, float Scale);
	void DrawHealth(const class AZSPlayerCharacter* Char, float Scale);

	// Left 4 Dead style plates.
	void DrawPlate(float X, float Y, float W, float H, const FLinearColor& Tint);
	void DrawSmear(float X, float Y, float W, float H, float Alpha);
	void EnsureHudTextures();
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> PlateTex;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> SmearTex;
	bool bTriedHudTextures = false;
	float HealthTrail = -1.f;     // the white "damage taken" trail behind the health bar
	float LastHealthSeen = -1.f;
	float HealthTrailHold = 0.f;
};
