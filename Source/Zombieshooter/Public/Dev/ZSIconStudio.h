#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSIconStudio.generated.h"

class USceneCaptureComponent2D;
class UPointLightComponent;
class UTextureRenderTarget2D;
class UPrimitiveComponent;

/**
 * Dev tool: a photo studio high above the level for the menus' item pictures. Each subject is shot alone (only its own
 * components are drawn), lit by the studio's three lights on lighting channel 2 (the level's sun and lamps don't reach
 * it), from a fixed angle, and written to Saved/Icons/<Kind>/<Name>.png with a transparent background. The pictures are
 * then imported as textures (Tools/Import/import_icons.py) and drawn on the menu tiles (UI/ZSIcons.h).
 * Started by ZSCaptureIcons (AZSPlayerController); never in a shipping build.
 */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSIconStudio : public AActor
{
	GENERATED_BODY()

public:
	AZSIconStudio();

	/** Where subjects stand (world space): far above anything in the level. */
	static FVector StudioPoint() { return FVector(0.f, 0.f, 60000.f); }

	/** One picture: Spawn puts the subject up (returns the components to shoot); after a moment for its textures to
	 *  stream in, it is shot and Cleanup takes it down. */
	struct FJob
	{
		FString File;   // Saved/Icons/<Kind>/<Name>.png
		int32 W = 512, H = 512;
		float Fill = 0.86f;
		FRotator View = FRotator(-4.f, -90.f, 0.f);
		float ExtraEV = 0.f;   // brighter for dark subjects (black metal parts, night-dark clothes)
		TFunction<bool(AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& OutComps)> Spawn;
		TFunction<void()> Cleanup;
		/** Optional: frame this box (world space) instead of the whole subject (a glove's hand on a full arms rig). */
		TFunction<FBox()> Focus;
	};
	/** Queue the pictures of a kind: Weapons, Camos, Charms, Attachments, Gear, Valuables, Bodies, Gloves, or All (several:
	 *  comma-separated). */
	void Start(const FString& Kind);

	/** The visible primitive components of an actor (the borrowed first-person arms rig and hidden parts left out). */
	static void VisibleComponents(AActor* Subject, TArray<UPrimitiveComponent*>& Out);

	/** The menus' live pictures (no files): the 1947 gunsmith's guns, each in its finish (NAME_None = factory), shot on
	 *  demand by a studio that leaves the level's lights alone and stays for the level's life. Null until it is ready
	 *  (half a second or so a gun; bRequest false: only look). */
	static class UTexture2D* LivePicture(UWorld* World, FName Gun, FName Finish, bool bRequest = true);
	bool IsLive() const { return bLive; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "ZS|Icons") TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Icons") TObjectPtr<UPointLightComponent> KeyLight;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Icons") TObjectPtr<UPointLightComponent> FillLight;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Icons") TObjectPtr<UPointLightComponent> RimLight;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> ColorTarget;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> DepthTarget;
	/** Whatever the current job spawned (kept alive until it is shot). */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Held;

	TArray<FJob> Jobs;
	/** The level's own lights, off while the studio works (the camo layer is see-through and the sun's colour got
	 *  into it), back on when it's done. */
	TArray<TWeakObjectPtr<class ULightComponentBase>> DimmedLights;
	void SetLevelLights(bool bOn);
	int32 JobIndex = -1;
	float JobWait = 0.f;
	bool bJobUp = false;
	TArray<UPrimitiveComponent*> JobComps;
	int32 Written = 0;
	bool bLive = false;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<class UTexture2D>> Pictures;
	TSet<FString> Pending;
	void QueueLiveGun(FName Gun, FName Finish, const FString& Key);

	void QueueWeapons();
	void QueueCamos();
	void QueueCharms();
	void QueueAttachments();
	void QueueGear();
	void QueueValuables();
	void QueueBodies();
	void QueueGloves();
	void QueueZombies();

	/** Shoots Comps from View and writes a W x H PNG (see the class comment). False if nothing was seen. */
	bool Shoot(const TArray<UPrimitiveComponent*>& Comps, const FRotator& View, int32 W, int32 H, float Fill, const FString& File, float ExtraEV = 0.f, const FBox* FocusBox = nullptr);
	void EnsureTargets(int32 W, int32 H);
	void PlaceLights(const FVector& Center, const FRotator& View, float Radius);
	/** A weapon of the catalog, factory finish or painted, at the studio point. */
	class AZSWeaponBase* SpawnGun(FName ItemId, const TArray<FName>& Attachments, FName Camo);

public:
	/** Keep an object alive while its job runs (meshes spawned as components, etc.). */
	void Hold(UObject* O) { Held.Add(O); }
	/** Destroy what the current job spawned. */
	void ReleaseHeld();
};
