#include "Raid/ZSRaidGunFX.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Core/ZSGameUserSettings.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraLightRendererProperties.h"
#include "UObject/UObjectHash.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "TimerManager.h"
#include "Zombieshooter.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSGunVoice.h"
#include "Player/ZSPlayerCharacter.h"
#include "GameFramework/Pawn.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/UObjectIterator.h"
#include "Modules/ModuleManager.h"

static TAutoConsoleVariable<int32> CVarRaidGunFX(TEXT("zs.Raid.GunFX"), 1,
	TEXT("Raid: muzzle flashes, brass and bullet strikes from the Realistic Gun VFX pack (0 = the game's own effects)."));
static TAutoConsoleVariable<int32> CVarRaidGunPack(TEXT("zs.Raid.GunPack"), 1,
	TEXT("Raid: shots, tails, bullet strikes and falling brass from the Gun Sounds pack (0 = the game's own gun sounds)."));
static TAutoConsoleVariable<int32> CVarRaidPackBlood(TEXT("zs.Raid.PackBlood"), 1,
	TEXT("Raid: 1 = blood pools and splatter use the owner's RealisticBlood pack (wet, glossy) when it is installed; 0 = the game's own."));
static TAutoConsoleVariable<int32> CVarRaidRecorded(TEXT("zs.Raid.Recorded"), 1,
	TEXT("Raid: 1 = gunshots are the owner's WeaponVerse recordings (close, 25, 100 and 300 m, each with its own echo); 0 = the Gun Sounds pack as before."));
static TAutoConsoleVariable<float> CVarRaidRecordedVolume(TEXT("zs.Raid.RecordedVolume"), 1.f,
	TEXT("Raid: loudness of the WeaponVerse gunshots (1 = about 2 dB hotter than the older shots they replace)."));
static TAutoConsoleVariable<float> CVarRaidSoundDelay(TEXT("zs.Raid.SoundDelay"), 1.f,
	TEXT("Raid: 1 = a far shot's report arrives late, at the speed of sound (0.3 s from 100 m); 0 = at once."));
static TAutoConsoleVariable<float> CVarRaidSandImpact(TEXT("zs.Raid.SandImpact"), 0.5f,
	TEXT("Raid: size of a round's strike in open sand against the pack's own (which stands taller than a man)."));
static TAutoConsoleVariable<int32> CVarRaidPrecompile(TEXT("zs.Raid.Precompile"), 1,
	TEXT("Raid, run from the editor: 1 = compile every gun, strike and grenade effect at load (about 7 s more behind the deploy card) so the first shots, strikes and grenade do not stutter; 0 = as each is first used. A packaged game has them compiled already."));
static TAutoConsoleVariable<int32> CVarRaidDustLook(TEXT("zs.Raid.DustLook"), 1,
	TEXT("Raid: 1 = a round striking the sand or a mud-brick wall throws the pack's brown dirt spurt (its sand and sandstone strikes are big cream-white puffs that read as cotton at dusk); 0 = the pack's own for each."));
static TAutoConsoleVariable<FString> CVarRaidImpactSurface(TEXT("zs.Raid.ImpactSurface"), TEXT(""),
	TEXT("Raid (tests): every bullet strike uses this one of the pack's surfaces (Sand, Dirt, Gravel, Sandstone...). Empty = by what was hit."));
static TAutoConsoleVariable<float> CVarRaidImpactScale(TEXT("zs.Raid.ImpactScale"), 1.f,
	TEXT("Raid: size of the pack's bullet strikes (1 = as made)."));
static TAutoConsoleVariable<float> CVarRaidMuzzleScale(TEXT("zs.Raid.MuzzleScale"), 1.f,
	TEXT("Raid: size of the pack's muzzle flashes (1 = as made)."));
static TAutoConsoleVariable<float> CVarWarColourFlash(TEXT("zs.War.ColourFlash"), 1.f,
	TEXT("1947: size of the charged muzzle flash in the gun's own colour (blue United States guns, red Reich guns); 0 = the pack's orange flame."));
static TAutoConsoleVariable<FString> CVarWarFlame(TEXT("zs.War.Flame"), TEXT("1 2.2 0.2"),
	TEXT("1947 (28 December): the powder flame at the muzzle (the pack's, orange) - its size for everyone else's guns, its size for your own in first person, and how much of the coloured charge is left in it (0 0 1 = the coloured sparks alone, as before)."));
static TAutoConsoleVariable<int32> CVarRaidImpactAxis(TEXT("zs.Raid.ImpactAxis"), 0,
	TEXT("Dev: which axis of the pack's strike effects points out of the surface (0 = X, 1 = Z)."));
static TAutoConsoleVariable<float> CVarRaidHitVolume(TEXT("zs.Raid.HitVolume"), 1.f,
	TEXT("Raid: loudness of the pack's bullet strikes (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarRaidBrassVolume(TEXT("zs.Raid.BrassVolume"), 1.f,
	TEXT("Raid: loudness of your brass landing (1 = as tuned, 0 = off)."));

namespace
{
	bool IsRaid(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		return World && Cast<AZSGameMode_Raid>(World->GetAuthGameMode()) != nullptr;
	}

	/** Loads once and keeps it (rooted): a firefight never waits on the disk, and a missing asset is only looked for once. */
	template <typename T>
	T* Keep(const FString& Path)
	{
		static TMap<FString, TWeakObjectPtr<UObject>> Cache;
		static TSet<FString> Missing;
		if (const TWeakObjectPtr<UObject>* Found = Cache.Find(Path))
		{
			if (Found->IsValid())
			{
				return Cast<T>(Found->Get());
			}
		}
		if (Missing.Contains(Path))
		{
			return nullptr;
		}
		T* Obj = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Obj)
		{
			Missing.Add(Path);
			UE_LOG(LogZS, Warning, TEXT("Raid gun FX: missing %s"), *Path);
			return nullptr;
		}
		Obj->AddToRoot();
		Cache.Add(Path, Obj);
		return Obj;
	}

	FString Asset(const FString& Folder, const FString& Name) { return FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name); }

	/** The WeaponVerse recording for a gun of ours (the pack's names). */
	const TCHAR* RecordedName(EZSWeaponClass Class, FName ItemId, int32 Seed)
	{
		const FString Id = ItemId.ToString();
		// 1947: older calibres, US and Reich each with their own voice.
		if (Id == TEXT("WW_THOMPSON")) { return TEXT("SMGUMP25"); }
		if (Id == TEXT("WW_GARAND")) { return TEXT("DMRM82"); }
		if (Id == TEXT("WW_BAR")) { return TEXT("MGM60"); }
		if (Id == TEXT("WW_G41B")) { return TEXT("DMRSKS"); }
		if (Id == TEXT("WW_MP40")) { return TEXT("SMGPP2000"); }
		if (Id == TEXT("WW_G41")) { return TEXT("DMRSVD"); }
		if (Id == TEXT("WW_MG42")) { return TEXT("MGPKP"); }
		if (Id == TEXT("AR_AKS74T")) { return TEXT("ARAK74U"); }
		if (Id == TEXT("AR_AKS74") || Id == TEXT("AR_MK47")) { return (Seed % 10) < 3 ? TEXT("ARAK74U") : TEXT("ARAK47"); }
		if (Id == TEXT("AR_RD704")) { return (Seed % 10) < 7 ? TEXT("ARAEK971") : TEXT("ARAK47"); }
		if (Id == TEXT("AR_M4") || Id == TEXT("SF_CQB") || Id == TEXT("SF_M4")) { return TEXT("ARM4"); }
		if (Id == TEXT("SF_SCAR")) { return TEXT("ARSCAR"); }
		if (Id == TEXT("SF_AK")) { return TEXT("ARAK47"); }
		if (Id == TEXT("SF_SMG")) { return TEXT("SMGMP7"); }
		if (Id == TEXT("SF_BLK")) { return TEXT("ARM416"); }
		if (Id == TEXT("SF_LONG")) { return TEXT("ARM16"); }
		if (Id == TEXT("SF_EBR")) { return TEXT("SRM39"); }
		if (Id == TEXT("SF_AR10")) { return TEXT("ARG3"); }
		if (Id == TEXT("SF_FIFTY")) { return TEXT("DMRM82"); }
		if (Id == TEXT("SF_MG60")) { return TEXT("MGM240"); }
		if (Id == TEXT("SF_AKS")) { return TEXT("ARAK74U"); }
		if (Id == TEXT("SF_416")) { return TEXT("ARM416"); }
		if (Id == TEXT("SF_MK48")) { return TEXT("MGM60"); }
		if (Id == TEXT("SF_BOLT")) { return TEXT("DMRM82"); }
		if (Id == TEXT("SF_PDW")) { return TEXT("SMGPP2000"); }
		if (Id == TEXT("SF_PKM")) { return TEXT("MGPKP"); }
		if (Id == TEXT("SF_SVD")) { return TEXT("DMRSVD"); }
		if (Id == TEXT("SF_RPG")) { return TEXT("DMRM82"); }
		if (Id == TEXT("AR_A15")) { return TEXT("ARM16"); }
		if (Id == TEXT("AR_T21")) { return TEXT("ARFAMAS"); }
		if (Id == TEXT("SMG_MP5")) { return TEXT("SMGPP2000"); }
		if (Id == TEXT("SMG_UMP45")) { return TEXT("SMGUMP25"); }
		if (Id == TEXT("AR_M4A1")) { return TEXT("ARM416"); }
		if (Id.StartsWith(TEXT("AR_SCAR"))) { return TEXT("ARSCAR"); }
		if (Id == TEXT("AR_SA58")) { return TEXT("ARG3"); }
		if (Id == TEXT("DMR_MK18")) { return TEXT("SRM40"); }
		if (Id == TEXT("SMG_MP7")) { return TEXT("SMGMP7"); }
		if (Id == TEXT("SMG_VECTOR") || Id == TEXT("SMG_MPX")) { return TEXT("SMGUMP25"); }
		if (Id == TEXT("SMG_EVO3") || Id == TEXT("SMG_MP9")) { return TEXT("SMGPP2000"); }
		switch (Class)
		{
		case EZSWeaponClass::Pistol: return TEXT("PSM9");
		case EZSWeaponClass::Shotgun: return TEXT("SGM1014");
		case EZSWeaponClass::SMG: return TEXT("SMGMP7");
		case EZSWeaponClass::Marksman: return TEXT("DMRMK12");
		case EZSWeaponClass::LMG: return TEXT("MGM249");
		default: return TEXT("ARM4");
		}
	}

	/** Another shooter's 1947 gun has two takes, the gun's own and a near relation of it: never the same twice running. */
	const TCHAR* OtherTake(const FString& Name)
	{
		if (Name == TEXT("DMRM82")) { return TEXT("DMRMK12"); }
		if (Name == TEXT("SMGUMP25")) { return TEXT("SMGPP19"); }
		if (Name == TEXT("MGM60")) { return TEXT("MGM240"); }
		if (Name == TEXT("DMRSKS")) { return TEXT("DMRSVD"); }
		if (Name == TEXT("SMGPP2000")) { return TEXT("SMGMP7"); }
		if (Name == TEXT("DMRSVD")) { return TEXT("DMRQBU"); }
		if (Name == TEXT("MGPKP")) { return TEXT("MGRPK74M"); }
		return nullptr;
	}

	/** The pack's folder for a recording: its class is the start of its name. */
	const TCHAR* RecordedFolder(const FString& Name)
	{
		for (const TCHAR* C : { TEXT("SMG"), TEXT("DMR"), TEXT("PS"), TEXT("SG"), TEXT("SR"), TEXT("MG"), TEXT("AR") })
		{
			if (Name.StartsWith(C)) { return C; }
		}
		return TEXT("AR");
	}

	/** Suppressed recordings are under slightly different names. */
	FString SilencedName(const FString& Name)
	{
		if (Name == TEXT("ARM4")) { return TEXT("ARM4A1"); }
		if (Name == TEXT("ARAK47")) { return TEXT("ARAK74M"); }
		if (Name == TEXT("ARAK74U")) { return TEXT("ARAKS74U"); }
		if (Name == TEXT("SMGUMP25")) { return TEXT("SMGUMP45"); }
		if (Name == TEXT("PSM9")) { return TEXT("PSGLOCK17C"); }
		if (Name == TEXT("DMRM82")) { return TEXT("DMRSKS"); }   // (the Garand's: the pack has no suppressed M82; the SKS is the nearest)
		return Name;
	}

	/** Panned to where the shot was, with no fall-off of its own: the recording already is that far away. */
	USoundAttenuation* PannedOnly()
	{
		static TWeakObjectPtr<USoundAttenuation> Cached;
		if (!Cached.IsValid())
		{
			USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
			A->Attenuation.bAttenuate = false;
			A->Attenuation.bSpatialize = true;
			A->Attenuation.bAttenuateWithLPF = false;
			A->AddToRoot();
			Cached = A;
		}
		return Cached.Get();
	}

	/** A firefight's worth of reports at once, the oldest giving way (their energy is in the first half second). */
	USoundConcurrency* ShotVoices(bool bOwn)
	{
		static TWeakObjectPtr<USoundConcurrency> Cached[2];
		TWeakObjectPtr<USoundConcurrency>& C = Cached[bOwn ? 1 : 0];
		if (!C.IsValid())
		{
			USoundConcurrency* N = NewObject<USoundConcurrency>(GetTransientPackage());
			N->Concurrency.MaxCount = bOwn ? 6 : 16;
			N->Concurrency.bLimitToOwner = false;
			N->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
			N->AddToRoot();
			C = N;
		}
		return C.Get();
	}

	const TCHAR* MuzzleFolder(EZSWeaponClass C, int32& Variants)
	{
		Variants = 3;
		switch (C)
		{
		case EZSWeaponClass::Pistol: return TEXT("Pistol");
		case EZSWeaponClass::SMG: return TEXT("SMG");
		case EZSWeaponClass::Shotgun: Variants = 2; return TEXT("Shotgun");
		case EZSWeaponClass::Marksman: return TEXT("Sniper");
		default: return TEXT("AR");
		}
	}

	/** A muzzle flash of the pack without the light it carries: a glinting one, it burnt a white star into the metal of the gun
	 *  in your hands with every round. Every gun has its own muzzle light. (In memory only; the pack is never saved.)
	 *  A light of no radius is never drawn. Switching the renderer off instead stops a packaged game dead: the order its
	 *  renderers are drawn in is fixed when it is cooked, and has to match. */
	UNiagaraSystem* MuzzleSystem(const TCHAR* Folder, const FString& Name)
	{
		UNiagaraSystem* FX = Keep<UNiagaraSystem>(Asset(FString::Printf(TEXT("/Game/GunFX/NiagaraSystem/MuzzleFlashes/%s"), Folder), Name));
		static TSet<FString> Done;
		if (FX && !Done.Contains(Name))
		{
			Done.Add(Name);
			ForEachObjectWithOuter(FX, [](UObject* Sub)
			{
				if (UNiagaraLightRendererProperties* R = Cast<UNiagaraLightRendererProperties>(Sub)) { R->RadiusScale = 0.f; }
			}, true);
		}
		return FX;
	}

	const TCHAR* EjectName(EZSWeaponClass C)
	{
		switch (C)
		{
		case EZSWeaponClass::Pistol: return TEXT("HandGun");
		case EZSWeaponClass::SMG: return TEXT("SMG");
		case EZSWeaponClass::Shotgun: return TEXT("SG");
		case EZSWeaponClass::Marksman: return TEXT("SR");
		case EZSWeaponClass::LMG: return TEXT("MG");
		default: return TEXT("AR");
		}
	}

	/** The pack's name for the surface a round struck (from the material, mesh and actor names). */
	const TCHAR* SurfaceName(const FHitResult& Hit)
	{
		FString Name;
		if (const UPrimitiveComponent* Comp = Hit.GetComponent())
		{
			// (The material at the face that was hit when the trace knows it; otherwise the first slot. ElementIndex is the
			// collision shape's number, not a material slot, so it picked an arbitrary material on a mixed mesh.)
			int32 Section = 0;
			const UMaterialInterface* M = Hit.FaceIndex >= 0 ? Comp->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
			if (!M)
			{
				M = Comp->GetMaterial(0);
			}
			if (M)
			{
				Name = M->GetName();
				// (The compound's walls wear dynamic instances: the base material says what they are made of.)
				if (const UMaterial* Base = M->GetMaterial())
				{
					Name += TEXT(" ") + Base->GetName();
				}
			}
			Name += TEXT(" ") + Comp->GetName();
		}
		if (const AActor* A = Hit.GetActor())
		{
			Name += TEXT(" ") + A->GetName();
		}
		Name.ToLowerInline();
		// (Words that hold a material's word without being it: "iron" in environment, "door" in outdoor, "van" in canvas.)
		for (const TCHAR* Not : { TEXT("environment"), TEXT("outdoor"), TEXT("indoor"), TEXT("canvas"), TEXT("advanced") })
		{
			Name.ReplaceInline(Not, TEXT(" "));
		}
		auto Has = [&Name](std::initializer_list<const TCHAR*> Words)
		{
			for (const TCHAR* W : Words) { if (Name.Contains(W)) { return true; } }
			return false;
		};
		if (Has({ TEXT("raidmud"), TEXT("adobe"), TEXT("plaster"), TEXT("stucco"), TEXT("sandstone") })) { return TEXT("Sandstone"); }
		if (Has({ TEXT("glass"), TEXT("window") })) { return TEXT("Glass"); }
		if (Has({ TEXT("rust"), TEXT("barrel"), TEXT("van"), TEXT("pickup"), TEXT("car_") })) { return TEXT("RustyMetal"); }
		if (Has({ TEXT("metal"), TEXT("steel"), TEXT("iron"), TEXT("ammobox"), TEXT("container"), TEXT("corrugated"), TEXT("truck"), TEXT("m1134") })) { return TEXT("Metal"); }
		if (Has({ TEXT("wood"), TEXT("plank"), TEXT("pallet"), TEXT("crate"), TEXT("door"), TEXT("book") })) { return TEXT("Plank"); }
		if (Has({ TEXT("tire"), TEXT("tyre"), TEXT("rubber") })) { return TEXT("Plastic"); }
		if (Has({ TEXT("brick") })) { return TEXT("Brickwall"); }
		if (Has({ TEXT("rock"), TEXT("stone"), TEXT("cliff") })) { return TEXT("Rock"); }
		if (Has({ TEXT("sand"), TEXT("terrain"), TEXT("dune"), TEXT("landscape"), TEXT("ground") })) { return TEXT("Sand"); }
		if (Has({ TEXT("dirt"), TEXT("mud"), TEXT("soil") })) { return TEXT("Dirt"); }
		return TEXT("Concrete");
	}

	FRotator SurfaceRotation(const FVector& Normal)
	{
		return CVarRaidImpactAxis.GetValueOnGameThread() == 1 ? FRotationMatrix::MakeFromZ(Normal).Rotator() : Normal.Rotation();
	}
}

bool ZSRaidGunFX::InRaid(const UObject* WorldContext)
{
	return IsRaid(WorldContext);
}

bool ZSRaidGunFX::FXOn(const UObject* WorldContext)
{
	return CVarRaidGunFX.GetValueOnGameThread() != 0 && IsRaid(WorldContext);
}

bool ZSRaidGunFX::SoundsOn(const UObject* WorldContext)
{
	return CVarRaidGunPack.GetValueOnGameThread() != 0 && IsRaid(WorldContext);
}

bool ZSRaidGunFX::Muzzle(const UObject* WorldContext, EZSWeaponClass Class, const FVector& At, const FVector& Dir, USceneComponent* Gun, float Scale,
	const FLinearColor& Tint)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	// 1947: the charged flash in the gun's own colour. Smaller close to the lens like the pack's, but less so (it is
	// sparks and a core, not a sheet of flame that fills the screen).
	float Flame[3] = { 1.f, 2.2f, 0.2f };
	{
		TArray<FString> Parts;
		CVarWarFlame.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < 3 && i < Parts.Num(); ++i) { Flame[i] = FMath::Clamp(FCString::Atof(*Parts[i]), 0.f, 10.f); }
	}
	const APawn* Shooter = Gun && Gun->GetOwner() ? Cast<APawn>(Gun->GetOwner()->GetOwner()) : nullptr;
	const AZSPlayerCharacter* Hero = Cast<AZSPlayerCharacter>(Shooter);
	const bool bOwnEyes = Hero && Hero->IsPlayerControlled() && Hero->IsFirstPerson();
	const float FlameSize = Tint.A > 0.f ? (bOwnEyes ? Flame[1] : Flame[0]) : 1.f;
	const float Coloured = CVarWarColourFlash.GetValueOnGameThread() * (Tint.A > 0.f && FlameSize > 0.f ? (bOwnEyes ? 0.f : Flame[2]) : 1.f);   // (your own: powder fire alone, the bolt has the colour)
	if (Tint.A > 0.f && Coloured > 0.f)
	{
		if (Scale <= 0.f)
		{
			return true;   // (no flash asked for: the embers and wisp were still spawned)
		}
		float NearC = 1.f;
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
		{
			NearC = FMath::GetMappedRangeValueClamped(FVector2D(60.f, 500.f), FVector2D(0.42f, 1.f), FVector::Dist(Cam->GetCameraLocation(), At));
		}
		const float Big = Class == EZSWeaponClass::LMG ? 1.2f : (Class == EZSWeaponClass::SMG ? 0.85f : 1.f);
		if (UZSBloodSubsystem* FXs = World->GetSubsystem<UZSBloodSubsystem>())
		{
			FXs->SpawnBoltFlash(At, Dir, Tint, FMath::Clamp(Coloured, 0.f, 4.f) * Scale * NearC * Big);
			if (FlameSize <= 0.f) { return true; }
		}
	}
	int32 Variants = 3;
	const TCHAR* Folder = MuzzleFolder(Class, Variants);
	const FString Name = FString::Printf(TEXT("NS_Muzzle_%s_%02d"), Class == EZSWeaponClass::Marksman ? TEXT("Sniper") : Folder, FMath::RandRange(1, Variants));
	UNiagaraSystem* FX = MuzzleSystem(Folder, Name);
	if (!FX)
	{
		return false;
	}
	// Close to the lens a flash fills the screen and the lens's bloom turns it white: a mate firing a metre from the
	// camera, or the camera tucked in behind One's own muzzle. Smaller the nearer it is (a third of its size at 1 m).
	float Near = 1.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
	{
		// (From 0.22 at 80 cm: with the gun up, One's own flash still lit the rifle's parts white-hot in a review.)
		Near = FMath::GetMappedRangeValueClamped(FVector2D(80.f, 550.f), FVector2D(0.15f, 1.f), FVector::Dist(Cam->GetCameraLocation(), At));
	}
	// (Through his own eyes the muzzle is always under a metre off: his own size for it, never the same twice.)
	if (bOwnEyes && Tint.A > 0.f) { Near = 0.3f; }
	const float S = Scale * Near * FlameSize * (Tint.A > 0.f ? FMath::FRandRange(0.8f, 1.2f) : 1.f) * FMath::Clamp(CVarRaidMuzzleScale.GetValueOnGameThread(), 0.f, 4.f);
	if (S <= 0.f)
	{
		return true;
	}
	if (Gun)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Gun, NAME_None, At, Dir.Rotation(), FVector(S), EAttachLocation::KeepWorldPosition, true,
			ENCPoolMethod::AutoRelease);
	}
	else
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FX, At, Dir.Rotation(), FVector(S), true, true, ENCPoolMethod::AutoRelease);
	}
	return true;
}

void ZSRaidGunFX::Eject(const UObject* WorldContext, EZSWeaponClass Class, const FVector& Port, const FRotator& GunRotation, bool bNearListener)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const FString Name = FString::Printf(TEXT("NS_Ejection_%s_SingleBurst"), EjectName(Class));
	if (UNiagaraSystem* FX = Keep<UNiagaraSystem>(Asset(TEXT("/Game/GunFX/NiagaraSystem/Ejections/SingleBurst"), Name)))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FX, Port, GunRotation, FVector(1.f), true, true, ENCPoolMethod::AutoRelease);
	}
	// The brass landing: only yours (a dozen guns' worth of tinkling would just be noise), a beat after the shot.
	const float Vol = CVarRaidBrassVolume.GetValueOnGameThread();
	if (bNearListener && Vol > 0.f && CVarRaidGunPack.GetValueOnGameThread() != 0)
	{
		static double LastBrass = 0.0;
		const double Now = World->GetTimeSeconds();
		if (Now - LastBrass > 0.11 || Now < LastBrass)   // (the clock starts again on a restart)
		{
			LastBrass = Now;
			if (USoundBase* Brass = Keep<USoundBase>(Asset(TEXT("/Game/Gun_Sounds_Collection_SFX/Sleeve_Fall"), TEXT("MS_Sleeve_Fall_Ground_V1"))))
			{
				const FVector Land = Port + GunRotation.RotateVector(FVector(-20.f, 70.f, 0.f)) - FVector(0.f, 0.f, 120.f);
				// (A beat later, by a timer: PlaySoundAtLocation's StartTime skips into the sound, it does not wait - and this
				// MetaSound ignores it, so the case landed with the shot. A QA pass on the logs, 20 Dec.)
				const float Pitch = FMath::FRandRange(0.94f, 1.06f);
				const float Gain = 0.55f * Vol;
				TWeakObjectPtr<UWorld> WeakWorld(World);
				TWeakObjectPtr<USoundBase> WeakBrass(Brass);
				FTimerHandle Later;
				World->GetTimerManager().SetTimer(Later, FTimerDelegate::CreateLambda([WeakWorld, WeakBrass, Land, Gain, Pitch]()
				{
					if (UWorld* W = WeakWorld.Get())
					{
						if (USoundBase* S = WeakBrass.Get())
						{
							UGameplayStatics::PlaySoundAtLocation(W, S, Land, Gain, Pitch);
						}
					}
				}), 0.42f + FMath::FRand() * 0.2f, false);
			}
		}
	}
}

bool ZSRaidGunFX::Impact(const UObject* WorldContext, const FHitResult& Hit, const FVector& Dir, float Power)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	const FString Forced = CVarRaidImpactSurface.GetValueOnGameThread();
	const TCHAR* Surface = Forced.IsEmpty() ? SurfaceName(Hit) : *Forced;
	// (Side by side at dusk the pack's sand and sandstone strikes were big cream puffs like cotton, its dirt strike a
	// brown spurt that sinks back: the desert floor and the mud-brick walls throw dirt.)
	const bool bSandHit = FCString::Strcmp(Surface, TEXT("Sand")) == 0;
	const bool bDirtLook = Forced.IsEmpty() && CVarRaidDustLook.GetValueOnGameThread() != 0 && (bSandHit || FCString::Strcmp(Surface, TEXT("Sandstone")) == 0);
	const TCHAR* Look = bDirtLook ? TEXT("Dirt") : Surface;
	const TCHAR* Size = Power >= 1.4f ? TEXT("High") : (Power < 0.7f ? TEXT("Low") : TEXT("Med"));
	// (Within 4 m of the lens, the small strike whatever the round: firing into the cover One hugs, the larger ones' white
	// star and dust cloud hung between the camera and his own hood, and the hood looked see-through.)
	float CamDist = 1.e6f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
	{
		CamDist = FVector::Dist(Cam->GetCameraLocation(), Hit.ImpactPoint);
	}
	// (To 9 m from 4: a round into the wall at 2-3 m still threw a white star the size of a man's head over the reticle.)
	if (CamDist < 900.f)
	{
		Size = TEXT("Low");
	}
	const FString Name = FString::Printf(TEXT("NS_Impact_%s_%s"), Look, Size);
	UNiagaraSystem* FX = Keep<UNiagaraSystem>(Asset(FString::Printf(TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/%s"), Look), Name));
	if (!FX)
	{
		return false;
	}
	// (The pack's sand strike stands up as a pillar taller than a man: a rifle round in sand throws a knee-high spurt.)
	const float SurfaceScale = bSandHit && !bDirtLook ? FMath::Clamp(CVarRaidSandImpact.GetValueOnGameThread(), 0.f, 2.f) : 1.f;
	float S = FMath::Clamp(CVarRaidImpactScale.GetValueOnGameThread(), 0.f, 4.f) * SurfaceScale;
	// (A round into the wall beside One - firing round a corner - threw the strike's white star across a third of the
	// screen and lit the plaster white: smaller the nearer it lands to the lens, half within 1.5 m.)
	// (From 0.3: a round into the wall at arm's length threw a dust cloud over a fifth of the screen; to 7 m: at 2-3 m it
	// still flared white over the reticle.)
	S *= FMath::GetMappedRangeValueClamped(FVector2D(150.f, 700.f), FVector2D(0.08f, 1.f), CamDist);
	if (S > 0.f)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FX, Hit.ImpactPoint + Hit.ImpactNormal * 1.f, SurfaceRotation(Hit.ImpactNormal), FVector(S), true, true,
			ENCPoolMethod::AutoRelease);
	}
	return true;
}

bool ZSRaidGunFX::FleshHit(const UObject* WorldContext, const FVector& At, const FVector& Dir, float Power)
{
	if (UZSGameUserSettings::Get()->GoreLevel <= 0) { return false; }      // (BLOOD OFF)
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	// (Close to the lens - a partner hit beside One - the spray's streaks crossed a fifth of the screen like red ribbons:
	// the small spray, smaller still, within 4 m of the camera.)
	float NearLens = 1.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
	{
		NearLens = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 400.f), FVector2D(0.45f, 1.f), FVector::Dist(Cam->GetCameraLocation(), At));
	}
	const TCHAR* Size = NearLens < 0.99f ? TEXT("Low") : (Power >= 1.4f ? TEXT("High") : (Power < 0.7f ? TEXT("Low") : TEXT("Med")));
	UNiagaraSystem* FX = Keep<UNiagaraSystem>(Asset(TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Flesh"), FString::Printf(TEXT("NS_Impact_Blood_%s"), Size)));
	if (!FX)
	{
		return false;
	}
	// (Out the far side, along the round's path: the spray leaves the exit, as it does. Never up into the sky: a blast
	// pushes "up and away", and the pack's spray then hung in the air metres over the dead - kept near level.)
	// (The slope is clamped, not the raw Z: a round from nearly straight above or below still came out steep.)
	const FVector Flat = Dir.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Dir.GetSafeNormal2D();
	const float Len2D = FVector(Dir.X, Dir.Y, 0.f).Size();
	const float Slope = Len2D > KINDA_SMALL_NUMBER ? FMath::Clamp(Dir.Z / Len2D, -0.55f, 0.15f) : (Dir.Z > 0.f ? 0.15f : -0.55f);
	const FVector Out = FVector(Flat.X, Flat.Y, Slope).GetSafeNormal();
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, FX, At, SurfaceRotation(Out), FVector(0.85f * NearLens), true, true, ENCPoolMethod::AutoRelease);
	return true;
}

/** The strikes, flashes and shells off the disk, and (in the editor's game) their compiles begun. The war calls it before its
 *  town is built: they compile on the other cores meanwhile, and Warm, after the town, has next to nothing left to wait for. */
void ZSRaidGunFX::StartEffects(const UObject* WorldContext)
{
	if (!FXOn(WorldContext))
	{
		return;
	}
	const bool bWar = AZSRaidTerrain::IsWarTheatre();
	const bool bWarFlash = bWar && CVarWarColourFlash.GetValueOnGameThread() > 0.f, bWarDust = bWar && CVarRaidDustLook.GetValueOnGameThread() != 0;
	if (FXOn(WorldContext))
	{
		for (const TCHAR* S : { TEXT("Sand"), TEXT("Sandstone"), TEXT("Concrete"), TEXT("Metal"), TEXT("RustyMetal"), TEXT("Plank"), TEXT("Dirt"), TEXT("Flesh"),
			TEXT("Glass"), TEXT("Plastic"), TEXT("Brickwall"), TEXT("Rock") })
		{
			if (bWarDust && FCString::Strncmp(S, TEXT("Sand"), 4) == 0)   // (Sand and Sandstone: they throw Dirt)
			{
				continue;
			}
			for (const TCHAR* Size : { TEXT("Low"), TEXT("Med"), TEXT("High") })
			{
				const bool bFlesh = FCString::Strcmp(S, TEXT("Flesh")) == 0;   // (its files are "Blood")
				const FString Name = FString::Printf(TEXT("NS_Impact_%s_%s"), bFlesh ? TEXT("Blood") : S, Size);
				Keep<UNiagaraSystem>(Asset(FString::Printf(TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/%s"), S), Name));
			}
		}
		for (const EZSWeaponClass C : { EZSWeaponClass::AssaultRifle, EZSWeaponClass::Pistol, EZSWeaponClass::Marksman })
		{
			// (The marksmen in the valley: their flash loaded on the first shot.)
			if (C == EZSWeaponClass::Marksman && !AZSRaidTerrain::IsSealTheatre()) { continue; }
			int32 Variants = 3;
			const TCHAR* Folder = MuzzleFolder(C, Variants);
			for (int32 i = 1; i <= Variants && !bWarFlash; ++i)
			{
				const FString Name = FString::Printf(TEXT("NS_Muzzle_%s_%02d"), Folder, i);
				MuzzleSystem(Folder, Name);
			}
		}
	}
	if (FXOn(WorldContext))
	{
		for (const TCHAR* Kind : { TEXT("AR"), TEXT("HandGun"), TEXT("SMG"), TEXT("SG"), TEXT("SR"), TEXT("MG") })
		{
			if (FCString::Strcmp(Kind, TEXT("MG")) == 0 && !AZSRaidTerrain::IsSealTheatre()) { continue; }
			if (bWar && FCString::Strcmp(Kind, TEXT("SG")) == 0) { continue; }
			Keep<UNiagaraSystem>(Asset(TEXT("/Game/GunFX/NiagaraSystem/Ejections/SingleBurst"), FString::Printf(TEXT("NS_Ejection_%s_SingleBurst"), Kind)));
		}
	}
#if WITH_EDITOR
	if (CVarRaidPrecompile.GetValueOnGameThread() != 0)
	{
		// (All of them started, then waited for in Warm: one after another they were 6 of the mission's 12 loading seconds.)
		for (TObjectIterator<UNiagaraSystem> It; It; ++It)
		{
			if (It->GetPathName().StartsWith(TEXT("/Game/GunFX/")) || It->GetPathName().StartsWith(TEXT("/Game/RealisticBlood/"))) { It->PollForCompilationComplete(true); }
		}
	}
#endif
}

void ZSRaidGunFX::Warm(const UObject* WorldContext)
{
	if (!IsRaid(WorldContext))
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	// (Round 7: the 1947 missions waited here for things they never show - the pack's muzzle flashes, where every gun fires its
	// coloured flash, the sand strikes the dust look replaces, the shotgun's shells, and the M1134 and its driver.)
	const bool bWar = AZSRaidTerrain::IsWarTheatre();
	if (SoundsOn(WorldContext) && CVarRaidRecorded.GetValueOnGameThread() != 0)
	{
		for (const TCHAR* N : { TEXT("ARAK47"), TEXT("ARAK74U"), TEXT("ARAEK971"), TEXT("ARM4"), TEXT("ARM416"), TEXT("PSM9") })
		{
			const FString Kind = RecordedFolder(N);
			for (const TCHAR* Band : { TEXT("5M"), TEXT("25M"), TEXT("100M"), TEXT("300M") })
			{
				const TCHAR* Folder = FCString::Strcmp(Band, TEXT("300M")) == 0 ? TEXT("200M") : Band;
				Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/%s/%s/Audio"), Folder, *Kind), FString::Printf(TEXT("%s_Fire_%s"), N, Band)));
			}
		}
		// The rounds striking things (a hit on the M1134's armour loaded it mid-fight: a seventh of a second).
		for (const TCHAR* Hit : { TEXT("Flesh"), TEXT("Gravel"), TEXT("Ground"), TEXT("Metal"), TEXT("Wood") })
		{
			Keep<USoundBase>(Asset(TEXT("/Game/Gun_Sounds_Collection_SFX/Bullet_Hits"), FString(TEXT("MS_Bullet_Hit_")) + Hit));
		}
		// And One's own guns, as he will hear them: the close recording, and the suppressed one. A gun of his the list
		// above does not cover (an A15, an MP5, a can on anything) loaded on its first shot, in the middle of the breach.
		if (const AZSGameMode_Raid* Raid = WorldContext->GetWorld() ? WorldContext->GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() : nullptr)
		{
			for (const FZSInventoryWeapon& W : Raid->GetLoadoutWeapons())
			{
				const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId);
				const AZSWeaponBase* CDO = E && E->Class ? E->Class->GetDefaultObject<AZSWeaponBase>() : nullptr;
				const EZSWeaponClass Class = CDO ? CDO->Stats.WeaponClass : EZSWeaponClass::AssaultRifle;
				for (int32 Seed = 0; Seed < 10; Seed += 3)   // (the guns with two recordings: both)
				{
					const FString Name = RecordedName(Class, W.ItemId, Seed);
					const FString Kind = RecordedFolder(Name);
					Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/5M/%s/Audio"), *Kind), Name + TEXT("_Fire_5M")));
					if (Kind != TEXT("SG"))
					{
						Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires_Silencer/Dry/%s/Audio"), *Kind), SilencedName(Name) + TEXT("_Fire_Sil")));
					}
				}
			}
		}
	}
	if (SoundsOn(WorldContext)) { ZSGunVoice::Preload(WorldContext); }   // (your gun's layers and its handling sounds)
	StartEffects(WorldContext);
	// (A run logged a quarter-second hitch at first contact: the editor compiling each effect on its first spawn. Done
	// here instead, behind the loading card; a packaged game has them compiled already.)
#if WITH_EDITOR
	if (FXOn(WorldContext) && CVarRaidPrecompile.GetValueOnGameThread() != 0)
	{
		const double Loaded = FPlatformTime::Seconds();
		TArray<UNiagaraSystem*> Systems;
		for (TObjectIterator<UNiagaraSystem> It; It; ++It)
		{
			if (It->GetPathName().StartsWith(TEXT("/Game/GunFX/")) || It->GetPathName().StartsWith(TEXT("/Game/RealisticBlood/")))
			{
				Systems.Add(*It);
			}
		}
		for (UNiagaraSystem* Sys : Systems)
		{
			Sys->WaitForCompilationComplete(false, false);
		}
		UE_LOG(LogZS, Log, TEXT("Raid gun FX: %d effects - %.2f s for the sounds and the loading, %.2f s waiting for their compiles."), Systems.Num(), Loaded - T0, FPlatformTime::Seconds() - Loaded);
	}
#endif
	// (And what the walk out loads: a run logged a third of a second at DELTA, Mule's model and the patrol's bodies.)
	{
		FAssetRegistryModule& RegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		TArray<FAssetData> Parts;
		if (!bWar && !AZSRaidTerrain::IsSealTheatre()) { RegistryModule.Get().GetAssetsByPath(FName(TEXT("/Game/ZS_Imported/Props/M1134/Parts")), Parts, false); }
		for (const FAssetData& A : Parts)
		{
			if (UObject* Obj = A.GetAsset())
			{
				Keep<UObject>(Obj->GetPathName());
			}
		}
		if (!bWar && !AZSRaidTerrain::IsSealTheatre()) { Keep<UObject>(TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a.SK_Post_Apo_Survivor_a")); }
		// (The first grenade: its fireball and sparks compiled and loaded mid-fight, a quarter of a second.)
		for (const TCHAR* Fx : { TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1"), TEXT("/Game/RealisticFireFX/FX/Spark/Burst/NS_Spark_01.NS_Spark_01"),
			TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_02.NS_FireFloor_02") })
		{
#if WITH_EDITOR
			if (UNiagaraSystem* Sys = Keep<UNiagaraSystem>(Fx); Sys && CVarRaidPrecompile.GetValueOnGameThread() != 0)
			{
				Sys->WaitForCompilationComplete(false, false);
			}
#else
			Keep<UNiagaraSystem>(Fx);
#endif
		}
		for (const TCHAR* Kind : { TEXT("AR"), TEXT("HandGun"), TEXT("SMG"), TEXT("SG"), TEXT("SR"), TEXT("MG") })
		{
			if (FCString::Strcmp(Kind, TEXT("MG")) == 0 && !AZSRaidTerrain::IsSealTheatre()) { continue; }
			if (bWar && FCString::Strcmp(Kind, TEXT("SG")) == 0) { continue; }
			UNiagaraSystem* Sys = Keep<UNiagaraSystem>(Asset(TEXT("/Game/GunFX/NiagaraSystem/Ejections/SingleBurst"), FString::Printf(TEXT("NS_Ejection_%s_SingleBurst"), Kind)));
#if WITH_EDITOR
			if (Sys && CVarRaidPrecompile.GetValueOnGameThread() != 0)
			{
				Sys->WaitForCompilationComplete(false, false);
			}
#endif
		}
		if (!bWar && !AZSRaidTerrain::IsSealTheatre()) { Keep<UObject>(TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a_Maskless.SK_Post_Apo_Survivor_a_Maskless")); }
	}
	UE_LOG(LogZS, Log, TEXT("Raid gun FX: warmed in %.2f s"), FPlatformTime::Seconds() - T0);
}

USoundBase* ZSRaidGunFX::Shot(EZSWeaponClass Class)
{
	const bool bPistol = Class == EZSWeaponClass::Pistol;
	const bool bShotgun = Class == EZSWeaponClass::Shotgun;
	const FString Folder = bPistol ? TEXT("/Game/Gun_Sounds_Collection_SFX/Pistol") : (bShotgun ? TEXT("/Game/Gun_Sounds_Collection_SFX/ShotGun") : TEXT("/Game/Gun_Sounds_Collection_SFX/Rifle"));
	const TCHAR* Stem = bPistol ? TEXT("WAV_Pistol_Main_") : (bShotgun ? TEXT("WAV_ShotGun_Main_") : TEXT("WAV_Rifal_Main_"));
	// (Never the same recording twice running: that is what makes automatic fire sound like a machine.)
	static int32 Last = -1;
	int32 Pick = FMath::RandRange(1, 10);
	if (Pick == Last) { Pick = Pick % 10 + 1; }
	Last = Pick;
	return Keep<USoundBase>(Asset(Folder, FString::Printf(TEXT("%s%d"), Stem, Pick)));
}

USoundBase* ZSRaidGunFX::Tail(EZSWeaponClass Class, float Distance)
{
	const bool bPistol = Class == EZSWeaponClass::Pistol;
	const bool bShotgun = Class == EZSWeaponClass::Shotgun;
	const FString Folder = bPistol ? TEXT("/Game/Gun_Sounds_Collection_SFX/Pistol") : (bShotgun ? TEXT("/Game/Gun_Sounds_Collection_SFX/ShotGun") : TEXT("/Game/Gun_Sounds_Collection_SFX/Rifle"));
	const TCHAR* Stem = bPistol ? TEXT("WAV_Pistol_Tail_") : (bShotgun ? TEXT("WAV_ShotGun_Tail_") : TEXT("WAV_Rifal_Tail_"));
	const TCHAR* Length = Distance < 1500.f ? TEXT("Short_") : (Distance < 6000.f ? TEXT("Middle_") : TEXT("Long_"));
	return Keep<USoundBase>(Asset(Folder, FString::Printf(TEXT("%s%s%d"), Stem, Length, FMath::RandRange(1, 6))));
}

bool ZSRaidGunFX::PlayRecordedShot(const UObject* WorldContext, EZSWeaponClass Class, FName ItemId, const FVector& Muzzle, bool bSuppressed, bool bOwnGun,
	float Volume, int32 Seed)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !SoundsOn(WorldContext) || CVarRaidRecorded.GetValueOnGameThread() == 0)
	{
		return false;
	}
	static IConsoleVariable* VoiceVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Gun.Voice"));
	const bool bVoice = VoiceVar && VoiceVar->GetInt() != 0;
	if (bOwnGun && bVoice)
	{
		// (The shots of a burst are counted here: more than a quarter second apart, a new one.)
		static double LastOwn = -10.0;
		static int32 InBurst = 0;
		static FName LastId;
		const double Now = World->GetRealTimeSeconds();
		InBurst = ItemId == LastId && Now >= LastOwn && Now - LastOwn < 0.25 ? InBurst + 1 : 0;
		LastOwn = Now;
		LastId = ItemId;
		int32 Left = INDEX_NONE;
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(WorldContext, 0))
		{
			if (const UZSWeaponComponent* Weapons = Me->FindComponentByClass<UZSWeaponComponent>())
			{
				if (const AZSWeaponBase* Gun = Weapons->GetCurrentWeapon()) { Left = Gun->GetAmmoInMag(); }
			}
		}
		if (ZSGunVoice::OwnShot(WorldContext, ItemId, InBurst, Left, bSuppressed, Volume * FMath::Max(CVarRaidRecordedVolume.GetValueOnGameThread(), 0.f)))
		{
			return true;
		}
	}
	FString Name = RecordedName(Class, ItemId, Seed);
	const FString Kind = RecordedFolder(Name);
	bool bOtherTake = false;
	if (!bOwnGun && bVoice && OtherTake(Name))
	{
		static TSet<FName> Turn;
		bOtherTake = Turn.Remove(ItemId) == 0;
		if (bOtherTake) { Turn.Add(ItemId); }
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0);
	const float Metres = bOwnGun || !Cam ? 0.f : FVector::Dist(Cam->GetCameraLocation(), Muzzle) / 100.f;
	USoundBase* Sound = nullptr;
	float Gain = 1.f;
	if (bSuppressed && Metres < 60.f && Kind != TEXT("SG"))   // (there is no suppressed shotgun: it plays the real thing)
	{
		const FString Sil = SilencedName(Name);
		Sound = Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires_Silencer/Dry/%s/Audio"), *Kind), Sil + TEXT("_Fire_Sil")));
		Gain = bOwnGun ? 1.f : FMath::Clamp(8.f / FMath::Max(Metres, 1.f), 0.15f, 1.f);
	}
	if (!Sound)
	{
		// The pack's distances, and the folder each is under (its 300 m set is in the "200M" folder).
		const TCHAR* Band = Metres < 12.f ? TEXT("5M") : (Metres < 50.f ? TEXT("25M") : (Metres < 180.f ? TEXT("100M") : TEXT("300M")));
		const TCHAR* Folder = Metres < 180.f ? Band : TEXT("200M");
		if (bOtherTake)
		{
			Sound = Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/%s/%s/Audio"), Folder, *Kind), FString::Printf(TEXT("%s_Fire_%s"), OtherTake(Name), Band)));
		}
		if (!Sound)
		{
			Sound = Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/%s/%s/Audio"), Folder, *Kind), FString::Printf(TEXT("%s_Fire_%s"), *Name, Band)));
		}
		if (!Sound && Kind == TEXT("SMG"))
		{
			// (The pack filed the MP7's 100 m recording with the shotguns.)
			Sound = Keep<USoundBase>(Asset(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/%s/SG/Audio"), Folder), FString::Printf(TEXT("%s_Fire_%s"), *Name, Band)));
		}
		// Between the recorded distances: measured, each of the pack's bands is about 9 dB below the last (not the 6 dB a
		// doubling a free field would give), i.e. some 4.3 dB a doubling: follow that, so a shooter walking away from you
		// only ever gets quieter, with no step where one band hands over to the next.
		const float At = Metres < 12.f ? 5.f : (Metres < 50.f ? 25.f : (Metres < 180.f ? 100.f : 300.f));
		Gain = bOwnGun ? 1.f : FMath::Clamp(FMath::Pow(At / FMath::Max(Metres, 1.f), 0.714f), 0.25f, 1.6f);
	}
	if (!Sound)
	{
		return false;
	}
	// (Measured: the pack's close shots are some 7 dB louder than the older ones; 0.5 brings them level and a touch over.)
	const float Vol = Volume * Gain * 0.5f * FMath::Max(CVarRaidRecordedVolume.GetValueOnGameThread(), 0.f);
	float Pitch = FMath::FRandRange(0.96f, 1.04f);   // (one recording a gun: never quite the same twice)
	if (bVoice)
	{
		// (And never a pitch within a step of the gun's last.)
		static TMap<FName, int32> LastStep;
		int32& Step = LastStep.FindOrAdd(ItemId);
		Step = (Step + FMath::RandRange(1, 4)) % 5;
		Pitch = 0.95f + 0.025f * Step + FMath::FRandRange(-0.006f, 0.006f);
	}
	if (bOwnGun)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Sound, Vol, Pitch, 0.f, ShotVoices(true));
		return true;
	}
	const float Delay = CVarRaidSoundDelay.GetValueOnGameThread() > 0.f && Metres > 25.f ? Metres / 343.f * CVarRaidSoundDelay.GetValueOnGameThread() : 0.f;
	if (Delay <= 0.f)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Muzzle, Vol, Pitch, 0.f, PannedOnly(), ShotVoices(false));
		return true;
	}
	FTimerHandle Handle;
	TWeakObjectPtr<UWorld> WeakWorld(World);
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld, Sound, Muzzle, Vol, Pitch]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			UGameplayStatics::PlaySoundAtLocation(W, Sound, Muzzle, Vol, Pitch, 0.f, PannedOnly(), ShotVoices(false));
		}
	}), Delay, false);
	return true;
}

USoundBase* ZSRaidGunFX::HitSound(const FHitResult& Hit, bool bFlesh)
{
	if (CVarRaidHitVolume.GetValueOnGameThread() <= 0.f)
	{
		return nullptr;
	}
	FString Kind = TEXT("Ground");
	if (bFlesh)
	{
		Kind = TEXT("Flesh");
	}
	else
	{
		const FString S = SurfaceName(Hit);
		Kind = S == TEXT("Metal") || S == TEXT("RustyMetal") ? TEXT("Metal")
			: (S == TEXT("Plank") ? TEXT("Wood") : (S == TEXT("Sand") || S == TEXT("Dirt") ? TEXT("Ground") : TEXT("Gravel")));
	}
	return Keep<USoundBase>(Asset(TEXT("/Game/Gun_Sounds_Collection_SFX/Bullet_Hits"), TEXT("MS_Bullet_Hit_") + Kind));
}
