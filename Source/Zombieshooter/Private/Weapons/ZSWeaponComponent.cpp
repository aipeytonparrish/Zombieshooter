#include "Weapons/ZSWeaponComponent.h"
#include "Core/ZSCost.h"
#include "Seal/ZSSealAnimal.h"
#include "Seal/ZSStreetLife.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Zombies/ZSPackSubsystem.h"
#include "Weapons/ZSGunAcoustics.h"
#include "EngineUtils.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeapon_RD704.h"
#include "Weapons/ZSWeapon_TacticalAR.h"
#include "Weapons/ZSFPAnimInstance.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCivilian.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Weapons/ZSWeapon_Pistol.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "GameFramework/Character.h"
#include "Player/ZSFirstPersonArmsComponent.h"
#include "Player/ZSCoverComponent.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Movement/ZSMovementComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "UI/ZSHUD.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Sound/SoundBase.h"
#include "Combat/ZSAimAssistSubsystem.h"
#include "Core/ZSGameUserSettings.h"
#include "CommonInputSubsystem.h"
#include "Weapons/ZSBallistics.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Zombies/ZSZombieBase.h"
#include "HAL/IConsoleManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Raid/ZSRaidGunFX.h"
#include "Weapons/ZSGunVoice.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify_PlaySound.h"
#include "War/ZSWar.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarZSRaidGunVolume(TEXT("zs.Raid.GunVolume"), 1.35f,
	TEXT("SEAL mission: loudness of your own gun's shot (1 = as in the other modes)."));
static TAutoConsoleVariable<float> CVarZSRaidHandling(TEXT("zs.Raid.Handling"), 1.2f,
	TEXT("Raid: how heavy the guns handle - aiming in, firing out of a sprint and reloading take this many times as long (1 = as the gun's stats say; 1.2 = the default; reloads take half the extra)."));
static TAutoConsoleVariable<float> CVarZSRaidSightTap(TEXT("zs.Raid.SightTap"), 0.22f,
	TEXT("Mission, over the shoulder: aim pressed and let go inside this many seconds is a tap, and looks down the gun's own sights until tapped again (holding aim stays over the shoulder). 0 = aim is only ever held."));
static TAutoConsoleVariable<float> CVarZSOpticEyeRide(TEXT("zs.Optic.EyeRide"), 0.75f,
	TEXT("Round 5: the share of a shot's kick-back the eye rides with in a mounted scope (the head on the stock), so the glass does not swell toward the eye (0 = the eye stays, the gun comes back at it)."));
static TAutoConsoleVariable<float> CVarZSOpticInTime(TEXT("zs.Optic.InTime"), 0.08f,
	TEXT("Round 5: the sight view's time in grows by this share per power of a mounted scope (x4: 0.24 s -> 0.32 s; the eye has to find the eyepiece). 0 = as any sight."));
static TAutoConsoleVariable<float> CVarZSRaidSightTime(TEXT("zs.Raid.SightTime"), 0.24f,
	TEXT("Mission: seconds the eye takes to go down onto the sights after a tap (0.16 before 20 Dec: a snap; 0.24 lets the eye travel onto the stock, the Division 2 pace)."));
static TAutoConsoleVariable<float> CVarZSRaidHoldZoom(TEXT("zs.Raid.HoldZoom"), 0.3f,
	TEXT("Mission, over the shoulder: how much of the gun's aiming zoom holding aim gives (0 = none, 1 = all of it, as before)."));
static TAutoConsoleVariable<float> CVarZSRaidSightZoom(TEXT("zs.Raid.SightZoom"), 0.88f,
	TEXT("Mission: the zoom down the sights, times the gun's own (below 1 zooms further in)."));
static TAutoConsoleVariable<float> CVarZSAimScopeZoom(TEXT("zs.Aim.ScopeZoom"), 3.f,
	TEXT("Mission: the magnification down a real scope (a gun with Stats.bSightScope - the captured Gewehr 41; never a machine gun), times the plain view (1.5-5; 0 = the gun's own aiming zoom, as before 20 Dec)."));
static TAutoConsoleVariable<float> CVarZSOpticViewZoom(TEXT("zs.Optic.ViewZoom"), 0.8f,
	TEXT("Round 5: looking into a mounted 3D scope (zs.Optic.PIP 1), the view's own zoom - its field of view times this (0.4-1); the magnified picture is in the glass."));
static TAutoConsoleVariable<float> CVarZSOpticLook(TEXT("zs.Optic.Look"), 1.6f,
	TEXT("Round 5: looking into a mounted 3D scope, the aim turns this much divided by the scope's power as fast as over the shoulder (1.6: a 4x scope 0.4, a 2x 0.8; never under 0.2 or over 1)."));
static TAutoConsoleVariable<FString> CVarZSAimIronZoom(TEXT("zs.Aim.IronZoom"), TEXT("1.15 1.3 1.25 1.3"),
	TEXT("Round 6: how much the view magnifies down real iron sights (zs.Aim.Irons), by kind of gun: submachine gun, rifle, automatic rifle, machine gun (spaces, commas or underscores; 1 = no zoom; the hip view's field of view over this). Live."));
static TAutoConsoleVariable<FString> CVarZSAimIronIn(TEXT("zs.Aim.IronIn"), TEXT("0.2 0.28 0.32 0.42"),
	TEXT("Round 6: seconds the eye takes to come onto real iron sights, by kind of gun: submachine gun, rifle, automatic rifle, machine gun (it was zs.Raid.SightTime, 0.24, on every gun). Live."));
static TAutoConsoleVariable<float> CVarZSAimIronReturn(TEXT("zs.Aim.IronReturn"), 0.75f,
	TEXT("Round 6: down the sights, how much of the climb the gun left standing after a burst comes back as well (0 = each gun's own share, as from the shoulder; 1 = all of it: the post returns to the mark it left). Live."));
static TAutoConsoleVariable<float> CVarZSAimGunLift(TEXT("zs.Aim.GunLift"), 0.f,
	TEXT("Round 6: down the sights a small soft light of the eye's own lifts the gun and its sights out of the dark (candelas; it lights only the held gun, casts no shadow, and comes up with the eye - in sun it does not show, in shade the sights still read; 0 = none). Live."));
static TAutoConsoleVariable<float> CVarZSRaidShotWeight(TEXT("zs.Raid.ShotWeight"), 1.3f,
	TEXT("SEAL mission: how heavy each of your shots feels - the echo's loudness and depth, the dust it kicks up and the camera's jolt (1 = as in the other modes)."));
static TAutoConsoleVariable<FString> CVarZSReloadPose(TEXT("zs.ReloadPose"), TEXT("-4 -6 7 -32 10 -8"),
	TEXT("First-person reload pose at full tilt: X Y Z (cm) roll pitch yaw (deg) - the gun comes up and turns its magazine well to you."));
static TAutoConsoleVariable<int32> CVarZSFPHolds(TEXT("zs.FP.Holds"), 1,
	TEXT("First person in the missions: 1 = both hands closed on each gun by its own hold; 0 = the borrowed rifle clip's hands, the left pulled to the handguard."));
static TAutoConsoleVariable<float> CVarZSDebugReloadT(TEXT("zs.DebugReloadT"), -1.f,
	TEXT("Dev: pin the reload at this fraction (0..1) for a screenshot; -1 off."));
static TAutoConsoleVariable<int32> CVarZSLogHits(TEXT("zs.LogHits"), 0, TEXT("Log what every bullet segment hits (actor, component, bone)."));
static TAutoConsoleVariable<int32> CVarZSLogBlocked(TEXT("zs.LogBlocked"), 0,
	TEXT("Log every bullet stopped by scenery while a live zombie stood behind it on the same line (what ate the shot)."));
static TAutoConsoleVariable<FString> CVarZSFPArmsMesh(TEXT("zs.FPArmsMesh"), TEXT(""),
	TEXT("Dev: arms mesh for animated guns. Empty = the profile's arms; 'driver' = the animation pack's own arms; or an asset path."));
static TAutoConsoleVariable<FString> CVarZSVMOffset(TEXT("zs.VMOffset"), TEXT(""),
	TEXT("Dev: extra view-model offset for animated rigs at the hip, 'x,y,z' cm (X forward, Y right, Z up; '_' also separates)."));
static TAutoConsoleVariable<int32> CVarZSRaidLefty(TEXT("zs.Raid.Lefty"), 1,
	TEXT("Raid: swapping to the left shoulder also swaps hands - the gun goes to the left shoulder, held left-handed (0 = right-handed on either shoulder)."));
static TAutoConsoleVariable<int32> CVarZSRaidLeftyAxis(TEXT("zs.Raid.LeftyAxis"), 1,
	TEXT("Dev: the body mesh's side-to-side axis for the left-handed mirror (1 = X, 2 = Y, 3 = Z)."));
static TAutoConsoleVariable<float> CVarZSRaidLeftyTime(TEXT("zs.Raid.LeftyTime"), 0.3f,
	TEXT("Raid: seconds the hand swap takes (the gun dips across the chest)."));
static TAutoConsoleVariable<float> CVarZSSlidePort(TEXT("zs.Slide.Port"), 1.f,
	TEXT("Third person: in a slide the rifle is carried up in front of the chest, muzzle high, and the body leans back a little (0 = the sprint's carry). Live."));
static TAutoConsoleVariable<float> CVarZSHoldMGHip(TEXT("zs.Hold.MGHip"), 1.f,
	TEXT("Third person: the MG 42 aimed from the hip, stock under the arm and the body bent over it (1); 0 = shouldered like a rifle. Its sight view and prone still shoulder it."));
// (zs.Hold.Period, round 4: the period carry measured off the Blender reference - ZSWeaponBase.cpp.)
bool ZSPeriodCarry(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, float Crouch, float (&LR)[6], float (&SP)[6]);
static TAutoConsoleVariable<FString> CVarZSLowReady(TEXT("zs.Hold.LowReady"), TEXT("4 12 -36 8 -25 -5"),
	TEXT("(20 Dec, 16:40: F, from a Fable review against the period research - D \"12 9 -46 4 -15 -5\" hung the gun at the crotch, arms straight; F has it at the belt, butt by the right hip, elbows bent at the ribs.) Third person, a long gun at the low ready: where its sight sits from the head (forward, right, up, cm) and how it points (pitch, yaw, roll); spaces or underscores between. 20 Dec, evening: the period low port from the research - level at the belt, butt by the right hip, muzzle across to the left, both elbows at the ribs (was 4 15 -30 -34 12 -6, the modern muzzle-down low ready; before that 18 17 -40 -24 16 -8)."));
static TAutoConsoleVariable<FString> CVarZSHoldSprint(TEXT("zs.Hold.Sprint"), TEXT("6 12 -34 10 -30 -10"),
	TEXT("(20 Dec, 16:40: F; was \"16 8 -44 0 -20 -10\", a wheelbarrow push with locked arms.) Third person, a long gun carried at the sprint: where its sight sits from the head (forward, right, up, cm) and how it points (pitch, yaw, roll), as zs.Hold.LowReady. 20 Dec, evening: run with it at port, across the belt (was 14 12 -38 -30 38 -24, muzzle down and out)."));
static TAutoConsoleVariable<FString> CVarZSHoldCrouch(TEXT("zs.Hold.Crouch"), TEXT("-8 0 12"),
	TEXT("Third person, a long gun at the low ready crouched: added to zs.Hold.LowReady's place (forward, right, up, cm) as he crouches, not aimed or sprinting. A Fable review, 20 Dec: crouched, the gun hung at the shin ahead of the knee, the butt in the raised thigh."));
static TAutoConsoleVariable<FString> CVarZSAimShoulder(TEXT("zs.Aim.Shoulder"), TEXT("7 5 3"),
	TEXT("Third person, aiming a long gun: where its sight sits from the head bone (forward, right, up, cm; each gun's own cheek height is added to the last). Was 9 7 -3: the sights at the jaw, the eye well over them; then 9 5 3, 2 back: the Gewehr 41 head craned forward to it. Each gun also has its own forward offset, from where its sight sits on it.)"));
static TAutoConsoleVariable<int32> CVarZSLogHeld(TEXT("zs.LogHeld"), 0, TEXT("Log where the held gun and the hand targets are (third person), every second."));
static TAutoConsoleVariable<int32> CVarZSShowImpacts(TEXT("zs.ShowImpacts"), 0,
	TEXT("Draw bullet impact points (1) and tracers (2)."));

namespace
{
	float EaseInOut(float A) { return A * A * (3.f - 2.f * A); }

	float SpringStep(float& Value, float& Velocity, float Stiffness, float Damping, float DeltaTime)
	{
		// (Round 4: in steps of at most 1/60 s. One long frame - a hitch - in a single step blew the gun's kick spring up and
		//  flung the gun across the sight picture in a long MG 42 burst. At 60 a second and up it is one step, as before.)
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime * 60.f - 0.01f), 1, 30);
		const float Dt = DeltaTime / Steps;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float Accel = -Stiffness * Value - Damping * Velocity;
			Velocity += Accel * Dt;
			Value += Velocity * Dt;
		}
		return Value;
	}

	/** Bell curve 0 -> 1 -> 0 over [Start, End] of a 0..1 timeline. */
	float Window(float T, float Start, float End, float Blend = 0.12f)
	{
		const float In = FMath::Clamp((T - Start) / Blend, 0.f, 1.f);
		const float Out = FMath::Clamp((End - T) / Blend, 0.f, 1.f);
		return EaseInOut(FMath::Min(In, Out));
	}

	// Round 4 gunplay (the player's one gun component): the test trigger, the sharper picture down the sights, the
	// barrel's heat (smoke off it after a long burst).
	double GTestBurstEnd = -1.0;
	double GTestSettleAt = -1.0;
	FRotator GTestStartRot = FRotator::ZeroRotator;
	int32 GTestShots = 0;
	float GSharpenBase = -1.f;
	float GSharpenSet = -1.f;
	float GBarrelHeat = 0.f;
	float GBarrelSmokeClock = 0.f;

	void RestoreSightSharpen()
	{
		if (GSharpenSet >= 0.f)
		{
			if (IConsoleVariable* Sharp = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
			{
				if (FMath::IsNearlyEqual(Sharp->GetFloat(), GSharpenSet, 0.001f))
				{
					Sharp->Set(GSharpenBase, ECVF_SetByCode);   // (only if nobody else has set it since)
				}
			}
			GSharpenSet = -1.f;
		}
	}
}

static TAutoConsoleVariable<float> CVarZSGunTestBurst(TEXT("zs.Gun.TestBurst"), 0.f,
	TEXT("Tests: hold the trigger this many seconds, then let go (resets to 0)."));
static TAutoConsoleVariable<int32> CVarZSGunTestAim(TEXT("zs.Gun.TestAim"), 0,
	TEXT("Tests: while zs.Gun.TestBurst holds the trigger, keep the aim on the nearest standing guard within 30 m (1 = his chest, 2 = his head; 0 = where it points)."));
static TAutoConsoleVariable<float> CVarZSAimSightSharpen(TEXT("zs.Aim.SightSharpen"), 0.3f,
	TEXT("The mission's sight view (scope, reflex window, iron sights): this much more tonemapper sharpening while the eye is on the sights, for a crisp picture through the glass (0 = none)."));
static TAutoConsoleVariable<float> CVarZSGunBarrelSmoke(TEXT("zs.Gun.BarrelSmoke"), 1.f,
	TEXT("A hot barrel smokes: after a long burst a thin wisp rises off the muzzle for a second or two (0 = none, 2 = twice as thick)."));
static TAutoConsoleVariable<int32> CVarZSGunFeel(TEXT("zs.Gun.Feel"), 1,
	TEXT("Round 4 recoil: 1 = each 1947 gun kicks in its own way (the Garand's single heavy shove, the MG 42's fast hammering, the MP 40's easy climb) and the aim eases back after a shot; 0 = the shared pattern and the even return of before (A/B). Read when the gun is made (the recovery live)."));

UZSWeaponComponent::UZSWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the character's own tick (movement input, camera feel) so the view model uses this frame's camera.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	DefaultWeapons.Add(AZSWeapon_TacticalAR::StaticClass());
	DefaultWeapons.Add(AZSWeapon_Pistol::StaticClass());
	DefaultWeapons.Add(AZSWeapon_RD704::StaticClass());
}

AZSPlayerCharacter* UZSWeaponComponent::GetCharacter() const
{
	return Cast<AZSPlayerCharacter>(GetOwner());
}

APlayerController* UZSWeaponComponent::GetPC() const
{
	const AZSPlayerCharacter* Char = GetCharacter();
	return Char ? Cast<APlayerController>(Char->GetController()) : nullptr;
}

AZSWeaponBase* UZSWeaponComponent::GetCurrentWeapon() const
{
	return Weapons.IsValidIndex(CurrentIndex) ? Weapons[CurrentIndex].Get() : nullptr;
}

// =============================================================================================
// Setup
// =============================================================================================

void UZSWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	ZSGunAcoustics::Preload();   // the echo set, now: not a hitch on the first shot

	if (AZSPlayerCharacter* Char = GetCharacter())
	{
		ViewModelRoot = Char->GetViewModelRoot();
		Arms = Char->GetFirstPersonArms();
		AnimatedArms = Char->GetAnimatedArms();
	}
	SpawnDefaultWeapons();
}

void UZSWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W)
		{
			W->Destroy();
		}
	}
	Weapons.Reset();
	RestoreSightSharpen();
	GTestBurstEnd = -1.0;
	GBarrelHeat = 0.f;
	Super::EndPlay(EndPlayReason);
}

void UZSWeaponComponent::SpawnDefaultWeapons()
{
	UWorld* World = GetWorld();
	AZSPlayerCharacter* Char = GetCharacter();
	if (!World || !Char || !ViewModelRoot)
	{
		return;
	}

	// Survival: the profile's deployed loadout (with attachments). Bunker: nothing. Sandbox: the default test weapons.
	TArray<TPair<TSubclassOf<AZSWeaponBase>, TArray<FName>>> ToSpawn;
	TArray<FName> ToSpawnIds;
	TArray<FZSInventoryWeapon> ToSpawnLoot;   // parallel to ToSpawn when it comes from the profile
	for (const TSubclassOf<AZSWeaponBase>& Class : DefaultWeapons)
	{
		ToSpawn.Emplace(Class, TArray<FName>());
		const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::All().FindByPredicate([&Class](const ZSWeaponCatalog::FEntry& X) { return X.Class == Class; });
		ToSpawnIds.Add(E ? E->ItemId : NAME_None);
	}
	if (World->GetAuthGameMode<AZSBunkerGameMode>())
	{
		ToSpawn.Reset();
	}
	else if (AZSGameMode_Survival* GM = World->GetAuthGameMode<AZSGameMode_Survival>())
	{
		const TArray<FZSInventoryWeapon> Deployed = GM->GetDeployedWeapons();
		if (Deployed.Num() > 0)
		{
			ToSpawn.Reset();
			ToSpawnIds.Reset();
			for (const FZSInventoryWeapon& W : Deployed)
			{
				if (const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId))
				{
					ToSpawn.Emplace(E->Class, W.Attachments);
					ToSpawnIds.Add(W.ItemId);
					ToSpawnLoot.Add(W);
				}
			}
		}
	}
	else if (const AZSGameMode_Raid* Raid = World->GetAuthGameMode<AZSGameMode_Raid>())
	{
		// The SEAL mission: the active loadout's guns, read without deploying (nothing is at risk there).
		ToSpawn.Reset();
		ToSpawnIds.Reset();
		auto Carry = [&](const FZSInventoryWeapon& W)
		{
			if (const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId))
			{
				ToSpawn.Emplace(E->Class, W.Attachments);
				ToSpawnIds.Add(W.ItemId);
				ToSpawnLoot.Add(W);
			}
		};
		for (const FZSInventoryWeapon& W : Raid->GetLoadoutWeapons())
		{
			Carry(W);
		}
		// Nothing usable in the loadout (empty, or guns this PC's catalog doesn't have): a carbine and a sidearm.
		if (ToSpawn.Num() == 0)
		{
			for (const TCHAR* Id : { TEXT("AR_M4"), TEXT("PST_P9") })
			{
				FZSInventoryWeapon W;
				W.ItemId = FName(Id);
				Carry(W);
			}
		}
	}

#if !UE_BUILD_SHIPPING
	// Tests: -ZSAutoGuns=AR_M4,DMR_G28 carries those guns instead of the profile's loadout (nothing is saved in tests).
	FString AutoGuns;
	if (FParse::Value(FCommandLine::Get(), TEXT("ZSAutoGuns="), AutoGuns, false) && !World->GetAuthGameMode<AZSBunkerGameMode>())
	{
		TArray<FString> Ids;
		AutoGuns.ParseIntoArray(Ids, TEXT(","));
		ToSpawn.Reset();
		ToSpawnIds.Reset();
		ToSpawnLoot.Reset();
		for (const FString& Id : Ids)
		{
			TArray<FString> Bits;   // ("SF_M4+OPT_ELCAN+UB_VGRIP": with those parts on)
			Id.ParseIntoArray(Bits, TEXT("+"));
			TArray<FName> Parts;
			for (int32 b = 1; b < Bits.Num(); ++b) { Parts.Add(FName(*Bits[b])); }
			if (const ZSWeaponCatalog::FEntry* E = Bits.Num() > 0 ? ZSWeaponCatalog::Find(FName(*Bits[0])) : nullptr)
			{
				ToSpawn.Emplace(E->Class, Parts);
				ToSpawnIds.Add(E->ItemId);
			}
		}
	}
#endif
	for (int32 i = 0; i < ToSpawn.Num(); ++i)
	{
		if (AZSWeaponBase* Weapon = SpawnWeapon(ToSpawn[i].Key, ToSpawnIds.IsValidIndex(i) ? ToSpawnIds[i] : NAME_None, ToSpawn[i].Value,
			ToSpawnLoot.IsValidIndex(i) ? &ToSpawnLoot[i] : nullptr))
		{
			Weapons.Add(Weapon);
		}
	}

	if (Weapons.Num() > 0)
	{
		EquipIndex(0, false);
	}
}

AZSWeaponBase* UZSWeaponComponent::SpawnWeapon(TSubclassOf<AZSWeaponBase> Class, FName ItemId, const TArray<FName>& Attachments, const FZSInventoryWeapon* Loot)
{
	AZSPlayerCharacter* Char = GetCharacter();
	if (!Class || !Char || !ViewModelRoot)
	{
		return nullptr;
	}
	AZSWeaponBase* Weapon = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(Class, FTransform::Identity, Char, Char, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Weapon)
	{
		return nullptr;
	}
	Weapon->Attachments = Attachments;
	Weapon->ItemId = ItemId;
	if (Loot)
	{
		Weapon->Rarity = Loot->Rarity;
		Weapon->Bonuses = Loot->Bonuses;
	}
	Weapon->FinishSpawning(FTransform::Identity);
	Weapon->AttachToComponent(ViewModelRoot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	if (!Char->IsFirstPerson())
	{
		Weapon->PrepareThirdPerson();
	}
	else
	{
		// Drawn with the view-model field of view (see AZSPlayerCharacter::ApplyViewMode).
		TArray<UPrimitiveComponent*> Prims;
		Weapon->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* Prim : Prims)
		{
			Prim->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		}
	}
	Weapon->SetWeaponVisible(false);
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		Weapon->ApplyCamo(Profile->GetWeaponCamo(ItemId));
		Weapon->ApplyCharm(Profile->GetWeaponCharm(ItemId));
	}
	return Weapon;
}

bool UZSWeaponComponent::HasWeapon(FName ItemId) const
{
	return Weapons.ContainsByPredicate([ItemId](const AZSWeaponBase* W) { return W && W->ItemId == ItemId; });
}

void UZSWeaponComponent::RefillWeapon(FName ItemId)
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W && W->ItemId == ItemId) { W->RefillAmmo(); }
	}
}

bool UZSWeaponComponent::IsReserveFullFor(FName ItemId) const
{
	for (const AZSWeaponBase* W : Weapons)
	{
		if (W && W->ItemId == ItemId) { return W->IsReserveFull(); }
	}
	return false;
}

void UZSWeaponComponent::AddMagsTo(FName ItemId, int32 Mags)
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W && W->ItemId == ItemId) { W->AddReserveMags(Mags); }
	}
}

void UZSWeaponComponent::GiveWeapon(FName ItemId, const TArray<FName>& Attachments)
{
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId);
	if (!E)
	{
		return;
	}
	if (State == EZSWeaponState::Reloading)
	{
		CancelReload();
	}
	AZSWeaponBase* New = SpawnWeapon(E->Class, ItemId, Attachments);
	if (!New)
	{
		return;
	}
	int32 Slot = Weapons.Num();
	if (Weapons.Num() >= 2)
	{
		// Both hands full: the gun you're holding goes.
		Slot = CurrentIndex;
		if (AZSWeaponBase* Old = Weapons[Slot]) { Old->Destroy(); }
		Weapons[Slot] = New;
	}
	else
	{
		Weapons.Add(New);
	}
	// The gun in hand goes away (EquipIndex hides the current one, but the current one is cleared first below).
	if (AZSWeaponBase* Held = GetCurrentWeapon(); Held && Held != New)
	{
		Held->SetWeaponVisible(false);
	}
	CurrentIndex = INDEX_NONE;
	EquipIndex(Slot, false);
}

void UZSWeaponComponent::AwardWeaponKill(AZSWeaponBase* W, bool bHead)
{
	UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	if (!W || !Profile || W->ItemId.IsNone() || !GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		return;
	}
	for (const FText& Msg : Profile->AddWeaponXP(W->ItemId, bHead ? 150 : 100))
	{
		AZSHUD::Toast(GetCharacter(), Msg);
	}
}

void UZSWeaponComponent::ReviveHold()
{
	SetComponentTickEnabled(true);
	// (A reload cut off by the fall, and a shot asked for as he went down, both stay behind with him.)
	CancelReload();
	bFireQueued = false;
	BurstRemaining = 0;
	SetTriggerHeld(false);
	SetADSHeld(false);
	RefillAllAmmo();
	if (Weapons.IsValidIndex(CurrentIndex))
	{
		EquipIndex(CurrentIndex, true);
	}
}

void UZSWeaponComponent::EquipIndex(int32 Index, bool bInstant)
{
	if (!Weapons.IsValidIndex(Index))
	{
		return;
	}
	if (AZSWeaponBase* Old = GetCurrentWeapon())
	{
		Old->SetWeaponVisible(false);
	}
	CurrentIndex = Index;
	PendingIndex = INDEX_NONE;
	AZSWeaponBase* W = Weapons[Index];
	W->SetWeaponVisible(true);

	SetupArmsFor(W);

	State = EZSWeaponState::Equipping;
	StateTime = 0.f;
	StateDuration = bInstant ? 0.01f : W->Stats.EquipTime * (AZSGameState_Survival::HasPerkIn(GetWorld(), EZSPerk::QuickHands) ? 0.6f : 1.f);
	if (!bInstant)
	{
		if (AZSPlayerCharacter* EquipChar = GetCharacter())
		{
			if (UZSPlayerBodyAnimInstance* Body = EquipChar->GetBodyAnim())
			{
				Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Equip, FMath::Max(StateDuration * 1.3f, 0.35f));
			}
		}
	}
	if (W->IsAnimated() && !bInstant)
	{
		const FZSLoadedAnimSet& L = W->GetLoadedAnims();
		if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim(); ArmsAnim && L.Equip)
		{
			ArmsAnim->PlayAction(L.Equip, L.Equip->GetPlayLength() / FMath::Max(StateDuration, 0.1f), 0.01f, 0.2f);
		}
		if (UsesGunVoice())
		{
			ZSGunVoice::Cue(this, W->ItemId, ZSGunVoice::ECue::Draw);
		}
		else if (L.EquipSound)
		{
			UGameplayStatics::PlaySound2D(this, L.EquipSound);
		}
	}
	EquipAlpha = 0.f;
	Bloom = 0.f;
	ShotsInSequence = 0;
	BurstRemaining = 0;
	OnWeaponChanged.Broadcast(W);
}

// =============================================================================================
// Input
// =============================================================================================

void UZSWeaponComponent::SetTriggerHeld(bool bHeld)
{
	if (bHeld && !bTriggerHeld)
	{
		bFireQueued = true;
		FireQueuedTime = 0.f;
		bDryFired = false;

		// Pulling the trigger while sprinting ends the sprint (fires after SprintToFireTime).
		if (AZSPlayerCharacter* Char = GetCharacter())
		{
			if (Char->GetZSMovement() && Char->GetZSMovement()->IsSprinting())
			{
				Char->CancelSprint();
			}
		}
		// Firing interrupts a reload that hasn't committed yet only if the mag still has rounds.
		if (State == EZSWeaponState::Reloading && !bReloadCommitted)
		{
			if (const AZSWeaponBase* W = GetCurrentWeapon(); W && W->GetAmmoInMag() > 0)
			{
				CancelReload();
			}
		}
	}
	bTriggerHeld = bHeld;
}

bool UZSWeaponComponent::UsesSightTap() const
{
	const AZSPlayerCharacter* Char = GetCharacter();
	return Char && Char->IsRaid() && !Char->IsFirstPerson() && CVarZSRaidSightTap.GetValueOnGameThread() > 0.f;
}

bool UZSWeaponComponent::UsesFPSights() const
{
	const AZSPlayerCharacter* Char = GetCharacter();
	return Char && Char->IsRaid() && Char->IsFirstPerson();
}

float UZSWeaponComponent::GetScopeAlpha() const
{
	return UsesSightTap() ? FMath::Min(ADSAlpha, SightAlpha) : ADSAlpha;
}

void UZSWeaponComponent::SetADSHeld(bool bHeld, bool bPressed)
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	if (bHeld && !bADSHeld)
	{
		if (AZSPlayerCharacter* Char = GetCharacter())
		{
			if (Char->GetZSMovement() && Char->GetZSMovement()->IsSprinting())
			{
				Char->CancelSprint();
			}
		}
		ADSPressedAt = bPressed ? Now : -100.0;
		// (A press while looking down the sights takes the eye off them: let go, and it is the shoulder view again.)
		bPressLeftSight = bSightView && bPressed;
		if (bPressed)
		{
			bSightView = false;
		}
	}
	else if (!bHeld && bADSHeld)
	{
		// A quick tap - pressed and let go inside zs.Raid.SightTap seconds - puts the eye down the sights and keeps it there.
		if (bPressed && UsesSightTap() && !bPressLeftSight && Now - ADSPressedAt <= CVarZSRaidSightTap.GetValueOnGameThread() && GetCurrentWeapon())
		{
			bSightView = true;
		}
		bPressLeftSight = false;
	}
	else if (!bHeld && !bPressed)
	{
		// (The game letting go for him - a cutscene, going down: off the sights too.)
		bSightView = false;
	}
	bADSHeld = bHeld;
}

void UZSWeaponComponent::RequestReload()
{
	BeginReload();
}

void UZSWeaponComponent::RequestMelee()
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	if (Char && Char->IsGrabbed())
	{
		Char->EndGrab(true);   // the button throws off what has hold of you, whatever your hands were doing
	}
	if (!W || !Char || State == EZSWeaponState::Melee || State == EZSWeaponState::Equipping || State == EZSWeaponState::Unequipping || IsThrowing())
	{
		return;
	}
	if (State == EZSWeaponState::Reloading)
	{
		CancelReload();
	}
	State = EZSWeaponState::Melee;
	StateTime = 0.f;
	StateDuration = MeleeDuration;
	bMeleeHitDone = false;
	// Knife lunge: a zombie just out of reach in front pulls you in to it.
	if (GetPC() && Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsMovingOnGround())
	{
		const FVector Eye = Char->GetActorLocation();
		const FVector Look = FVector(GetPC()->GetControlRotation().Vector().X, GetPC()->GetControlRotation().Vector().Y, 0.f).GetSafeNormal();
		AZSZombieBase* Best = nullptr;
		float BestDist = 300.f;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) { continue; }
			FVector To = It->GetActorLocation() - Eye;
			if (FMath::Abs(To.Z) > 60.f) { continue; }   // same floor only (no lunging down to a lower tier)
			To.Z = 0.f;
			const float D = To.Size();
			if (D > 140.f && D < BestDist && FVector::DotProduct(To / D, Look) > 0.9f) { Best = *It; BestDist = D; }
		}
		if (Best)
		{
			FHitResult Block;
			FCollisionQueryParams LP(SCENE_QUERY_STAT(ZSLunge), false, Char);
			LP.AddIgnoredActor(Best);
			// There has to be floor the whole way (no lunging across a gap or off a ledge).
			bool bFloor = true;
			for (float F = 0.33f; F < 1.f && bFloor; F += 0.33f)
			{
				FHitResult Ground;
				const FVector P = FMath::Lerp(Eye, Best->GetActorLocation(), F);
				bFloor = GetWorld()->LineTraceSingleByChannel(Ground, P, P - FVector(0.f, 0.f, 160.f), ECC_Visibility, LP);
			}
			if (bFloor && !GetWorld()->LineTraceSingleByChannel(Block, Eye, Best->GetActorLocation(), ECC_Pawn, LP))
			{
				const FVector Dir = (Best->GetActorLocation() - Eye).GetSafeNormal2D();
				Char->LaunchCharacter(Dir * FMath::Clamp((BestDist - 100.f) * 4.f, 350.f, 750.f), true, false);
			}
		}
	}
	bMeleeAnimated = false;
	Char->HoldAim(MeleeDuration + 0.3f);
	if (Char->IsFirstPerson() && W->IsAnimated())
	{
		const FZSLoadedAnimSet& L = W->GetLoadedAnims();
		if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim(); ArmsAnim && L.Melee)
		{
			// Play the bash at a speed that fits our melee window.
			const float Rate = FMath::Clamp(L.Melee->GetPlayLength() / (MeleeDuration * 1.15f), 1.f, 2.2f);
			ArmsAnim->PlayAction(L.Melee, Rate, 0.04f, 0.12f);
			bMeleeAnimated = true;
		}
	}
	if (UZSPlayerBodyAnimInstance* Body = Char->GetBodyAnim())
	{
		Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Melee, MeleeDuration * 1.2f);
	}
	USoundBase* Whoosh = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Whoosh_Cue.A_TFA_Melee_Whoosh_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Whoosh)
	{
		UGameplayStatics::PlaySound2D(this, Whoosh, 0.8f);
	}
}

void UZSWeaponComponent::DoMeleeHit()
{
	AZSPlayerCharacter* Char = GetCharacter();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	// From the chest, along the crosshair (the body has turned to face it).
	const bool bFPMelee = Char->IsFirstPerson();
	const FVector Eye = bFPMelee ? Char->GetFirstPersonCamera()->GetComponentLocation() : Char->GetActorLocation() + FVector(0.f, 0.f, 35.f);
	FVector Fwd = GetPC()->GetControlRotation().Vector();
	if (!bFPMelee)
	{
		Fwd = FVector(Fwd.X, Fwd.Y, FMath::Clamp(Fwd.Z, -0.5f, 0.5f)).GetSafeNormal();
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSMelee), false, Char);
	for (AZSWeaponBase* Carried : Weapons) { Params.AddIgnoredActor(Carried); }

	// Generous sweep (it's a panic button): best target is the closest thing with health in front.
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Eye, Eye + Fwd * MeleeRange, FQuat::Identity, ZS_TRACE_WEAPON, FCollisionShape::MakeSphere(32.f), Params);
	const FHitResult* Best = nullptr;
	const FHitResult* Wall = nullptr;
	for (const FHitResult& H : Hits)
	{
		// (Never one of his own, on his feet or lying wounded: it hurt them, threw them back and marked it as a hit.)
		if (const AZSRaidSoldier* Mate = Cast<AZSRaidSoldier>(H.GetActor()); Mate && Mate->Team == EZSRaidTeam::Seal) { continue; }
		if (UZSHealthComponent* HC = UZSHealthComponent::FindOn(H.GetActor()); HC && !HC->IsDead())
		{
			if (!Best || H.Distance < Best->Distance) { Best = &H; }
		}
		else if (!Wall && H.bBlockingHit)
		{
			Wall = &H;
		}
	}
	// (The people of the city's streets have no bodies to sweep: asked after as a round does.)
	if (AZSStreetLife* Street = Best ? nullptr : AZSStreetLife::Get(World))
	{
		int32 Who = INDEX_NONE;
		FHitResult Passer;
		if (Street->TraceBody(Eye, Fwd, Wall ? Wall->Distance : MeleeRange, Passer, Who)) { Street->Strike(Who, Fwd, Char->GetController(), GetCurrentWeapon()); return; }
	}
	UZSCameraComponent* Cam = Char->GetFirstPersonCamera();
	USoundBase* Impact = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Impact_Cue.A_TFA_Melee_Impact_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Best)
	{
		AActor* Target = Best->GetActor();
		UZSHealthComponent* HC = UZSHealthComponent::FindOn(Target);
		FHitResult Hit = *Best;
		if (Hit.ImpactPoint.IsZero()) { Hit.ImpactPoint = Hit.Location; }
		const bool bWasAlive = !HC->IsDead();
		AZSZombieBase* KnifedZombie = Cast<AZSZombieBase>(Target);
		if (KnifedZombie) { KnifedZombie->bMeleeHit = true; }
		// Finisher: a zombie reeling from a wound, or down on its belly, takes the blade three times as hard. (One you
		// only shoved is off balance, not open.)
		const bool bFinisher = KnifedZombie && !KnifedZombie->IsBoss() && KnifedZombie->ZombieType != EZSZombieType::Brute
			&& KnifedZombie->IsFinishable();
		// (From behind, on a man who knows nothing of it: one is enough, and he makes no sound.)
		const AZSRaidSoldier* Sentry = Cast<AZSRaidSoldier>(Target);
		const bool bTakedown = Sentry && Sentry->Team == EZSRaidTeam::Hostile && Sentry->IsFit() && !Sentry->HasTargetInSight() && (Sentry->GetActorForwardVector() | Fwd) > 0.1;
		if (bTakedown) { UE_LOG(LogZS, Log, TEXT("Takedown: %s, from behind."), *Sentry->GetName()); }
		const FVector FinishAt = KnifedZombie ? KnifedZombie->GetActorLocation() + FVector(0.f, 0.f, 70.f) : FVector::ZeroVector;
		UGameplayStatics::ApplyPointDamage(Target, MeleeDamage * (bTakedown ? 100.f : bFinisher ? 3.f : 1.f), Fwd, Hit, GetPC(), GetCurrentWeapon(), UDamageType::StaticClass());
		if (bFinisher && HC->IsDead())
		{
			if (AZSGameState_Survival* GS = World->GetGameState<AZSGameState_Survival>())
			{
				GS->AddWorldPopup(FinishAt, NSLOCTEXT("ZS", "Finisher", "FINISHER"), FLinearColor(1.f, 0.42f, 0.07f), 1.15f);
			}
			if (UZSCameraComponent* FinishCam = Char->GetFirstPersonCamera()) { FinishCam->AddShotPunch(0.9f); }
			UE_LOG(LogZS, Log, TEXT("Finisher: %s (%s)"), *KnifedZombie->GetName(), KnifedZombie->IsCrawling() ? TEXT("crawling") : TEXT("staggered"));
		}
		if (IsValid(KnifedZombie)) { KnifedZombie->bMeleeHit = false; }
		if (Impact) { UGameplayStatics::PlaySoundAtLocation(this, Impact, Hit.ImpactPoint, 1.f, FMath::FRandRange(0.85f, 1.f)); }
		if (bWasAlive && !Cast<AZSRaidCivilian>(Target))   // (as with a round: nothing about hitting a civilian should feel like a score)
		{
			FZSHitInfo Info;
			Info.Location = Hit.ImpactPoint;
			Info.Damage = MeleeDamage;
			Info.bKill = HC->IsDead();
			Info.Time = World->GetTimeSeconds();
			RecentHits.Add(Info);
			LastHitTime = Info.Time;
			OnWeaponHit.Broadcast(Info);
			PlayHitConfirm(Info.bKill, false);
			if (Info.bKill) { AwardWeaponKill(GetCurrentWeapon(), false); KillFeel(Target, Fwd, true); }
		}
		// Shove what's left of it back.
		if (ACharacter* Victim = Cast<ACharacter>(Target); Victim && !HC->IsDead())
		{
			// A zombie that takes the blade and stands is knocked off balance like the ones beside it (exposed to the
			// next rounds); one that was shoved a moment ago, or anything else, is only pushed.
			AZSZombieBase* Struck = Cast<AZSZombieBase>(Victim);
			if (!Struck || !Struck->Shove(Fwd, false, 380.f))
			{
				Victim->LaunchCharacter(FVector(Fwd.X, Fwd.Y, 0.f).GetSafeNormal() * 380.f + FVector(0.f, 0.f, 80.f), true, false);
			}
		}
		if (Cam) { Cam->AddShotPunch(1.4f); }
		Rumble(0.8f, 0.15f);
	}
	else if (Wall)
	{
		if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>()) { FX->SpawnImpact(*Wall, Fwd, true); }
		if (Impact) { UGameplayStatics::PlaySoundAtLocation(this, Impact, Wall->ImpactPoint, 0.6f, 1.2f); }
		if (Cam) { Cam->AddShotPunch(0.8f); }
		Rumble(0.5f, 0.1f);
	}
	// The shove carries through the crowd: everything else on its feet inside arm's reach in front of you is pushed
	// back a step and staggers (no damage) - room to breathe, not a kill. Five bodies at most.
	{
		const AActor* Struck = Best ? Best->GetActor() : nullptr;
		const FVector Fwd2D = FVector(Fwd.X, Fwd.Y, 0.f).GetSafeNormal();
		const FVector Origin = Char->GetActorLocation();
		TArray<TPair<float, AZSZombieBase*>, TInlineAllocator<16>> Near;
		for (TActorIterator<AZSZombieBase> It(World); It; ++It)
		{
			AZSZombieBase* Z = *It;
			if (Z == Struck || Z->IsDead() || Z->IsDormant())
			{
				continue;
			}
			const FVector To = Z->GetActorLocation() - Origin;
			if (To.SizeSquared2D() > FMath::Square(MeleeRange + 40.f) || FMath::Abs(To.Z) > 130.f || FVector::DotProduct(To.GetSafeNormal2D(), Fwd2D) < 0.4f)
			{
				continue;
			}
			Near.Emplace(To.SizeSquared2D(), Z);
		}
		Near.Sort([](const TPair<float, AZSZombieBase*>& A, const TPair<float, AZSZombieBase*>& B) { return A.Key < B.Key; });
		int32 Shoved = 0;
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams ShoveQuery(SCENE_QUERY_STAT(ZSShove), false, Char);
		for (const TPair<float, AZSZombieBase*>& N : Near)
		{
			if (Shoved >= 5)
			{
				break;
			}
			// Nothing through a wall or a boarded window: the arm has to reach it.
			if (World->LineTraceTestByObjectType(Origin + FVector(0.f, 0.f, 30.f), N.Value->GetActorLocation() + FVector(0.f, 0.f, 30.f), Solid, ShoveQuery))
			{
				continue;
			}
			const FVector To = N.Value->GetActorLocation() - Origin;
			if (N.Value->Shove((To.GetSafeNormal2D() + Fwd2D).GetSafeNormal())) { ++Shoved; }
		}
		if (Shoved > 0)
		{
			if (Cam && !Best) { Cam->AddShotPunch(0.9f); }
			if (Impact && !Best) { UGameplayStatics::PlaySoundAtLocation(this, Impact, Origin + Fwd2D * 80.f, 0.7f, 0.8f); }
			UE_LOG(LogZS, Log, TEXT("Melee shove: %d pushed back"), Shoved);
		}
	}
}

void UZSWeaponComponent::RequestSwitchWeapon()
{
	if (Weapons.Num() < 2 || State == EZSWeaponState::Unequipping)
	{
		return;
	}
	if (IsThrowing())
	{
		bSwitchAfterThrow = true;   // (the holster's clip cut the throw short and the grenade came out of nowhere)
		return;
	}
	if (State == EZSWeaponState::Reloading)
	{
		CancelReload();
	}
	PendingIndex = (CurrentIndex + 1) % Weapons.Num();
	State = EZSWeaponState::Unequipping;
	StateTime = 0.f;
	const AZSWeaponBase* W = GetCurrentWeapon();
	StateDuration = W ? W->Stats.UnequipTime : 0.2f;
	if (AZSPlayerCharacter* HolsterChar = GetCharacter(); HolsterChar && StateDuration >= 0.15f)
	{
		if (UZSPlayerBodyAnimInstance* Body = HolsterChar->GetBodyAnim())
		{
			Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Holster, StateDuration + 0.25f);
		}
	}
	if (W && W->IsAnimated())
	{
		const FZSLoadedAnimSet& L = W->GetLoadedAnims();
		if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim(); ArmsAnim && L.Holster)
		{
			ArmsAnim->PlayAction(L.Holster, L.Holster->GetPlayLength() / FMath::Max(StateDuration, 0.1f), 0.05f, 0.05f);
		}
	}
}

void UZSWeaponComponent::RequestCycleFireMode()
{
	if (AZSWeaponBase* W = GetCurrentWeapon())
	{
		W->CycleFireMode();
		BurstRemaining = 0;
	}
}

void UZSWeaponComponent::RefillAllAmmo()
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W)
		{
			W->RefillAmmo();
		}
	}
}

void UZSWeaponComponent::RefillAllReserves()
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W) { W->RefillReserve(); }
	}
}

void UZSWeaponComponent::AddReserveMags(int32 Mags)
{
	for (AZSWeaponBase* W : Weapons)
	{
		if (W && !W->HasInfiniteReserve()) { W->AddReserveMags(Mags); }
	}
}

bool UZSWeaponComponent::AreReservesFull() const
{
	for (const AZSWeaponBase* W : Weapons)
	{
		if (W && !W->IsReserveFull()) { return false; }
	}
	return true;
}

float UZSWeaponComponent::GetLookInputScale(bool bGamepad) const
{
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	const float ADSSens = bGamepad ? Settings->GamepadADSSensitivity : Settings->MouseADSSensitivity;
	float Scale = FMath::Lerp(1.f, ADSSens, ADSAlpha);
	Scale *= FMath::Clamp(ScopeLookScale, 0.1f, 1.f);
	if (bGamepad)
	{
		Scale *= FrictionScale;
	}
	return Scale;
}

float UZSWeaponComponent::GetReloadProgress() const
{
	return State == EZSWeaponState::Reloading && StateDuration > 0.f ? FMath::Clamp(StateTime / StateDuration, 0.f, 1.f) : 0.f;
}

bool UZSWeaponComponent::IsWeaponLowered() const
{
	return SprintAlpha > 0.5f || LowerAlpha > 0.5f;
}

// =============================================================================================
// Tick
// =============================================================================================

void UZSWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	const FZSCost CostHere(TEXT("his gun"));
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AZSPlayerCharacter* Char = GetCharacter();
	APlayerController* PC = GetPC();
	if (!Char || !PC || !GetCurrentWeapon() || DeltaTime <= 0.f)
	{
		return;
	}

	// Player look input this frame = control rotation change since we last touched it.
	const FRotator Control = PC->GetControlRotation();
	FRotator LookDelta = FRotator::ZeroRotator;
	if (bHasLastControlRotation)
	{
		LookDelta.Pitch = FMath::FindDeltaAngleDegrees(LastControlRotation.Pitch, Control.Pitch);
		LookDelta.Yaw = FMath::FindDeltaAngleDegrees(LastControlRotation.Yaw, Control.Yaw);
	}
	LastControlRotation = Control;
	bHasLastControlRotation = true;

	const UZSMovementComponent* Move = Char->GetZSMovement();
	const bool bSprinting = Move && Move->IsSprinting();
	TimeSinceSprint = bSprinting ? 0.f : TimeSinceSprint + DeltaTime;
	if (bInspecting && (State != EZSWeaponState::Idle || ADSAlpha > 0.05f || bSprinting || GetWorld()->GetTimeSeconds() >= InspectEndTime))
	{
		StopInspect();   // aiming, sprinting, reloading, switching or melee takes the gun back
	}
	SprintAlpha = FMath::FInterpTo(SprintAlpha, bSprinting && State != EZSWeaponState::Reloading ? 1.f : 0.f, DeltaTime, 10.f);
	LowerAlpha = FMath::FInterpTo(LowerAlpha, (Move && Move->IsMantling()) ? 1.f : 0.f, DeltaTime, 12.f);
	TacAlpha = FMath::FInterpTo(TacAlpha, bSprinting && Move->IsTacSprinting() && State != EZSWeaponState::Reloading ? 1.f : 0.f, DeltaTime, 8.f);

	TickRounds(DeltaTime);
	UpdateStateMachine(DeltaTime);
	UpdateADS(DeltaTime);
	if (Char->IsFirstPerson()) { Char->UpdateScopeHide(this); }
	UpdateFiring(DeltaTime);
	UpdateSpread(DeltaTime);
	UpdateRecoil(DeltaTime, LookDelta);
	UpdateAimSway(DeltaTime);
	UpdateAimAssist(DeltaTime, LookDelta);
	UpdateViewModel(DeltaTime, LookDelta);

	// ---- Round 4: the test trigger, a crisp picture down the sights, the hot barrel ----
	{
		const double NowT = GetWorld()->GetTimeSeconds();
		const float Burst = CVarZSGunTestBurst.GetValueOnGameThread();
		if (Burst > 0.f)
		{
			CVarZSGunTestBurst.AsVariable()->Set(0.f, ECVF_SetByConsole);
			GTestBurstEnd = NowT + Burst;
			SetTriggerHeld(true);
			GTestStartRot = PC->GetControlRotation();
			GTestShots = 0;
			GTestSettleAt = -1.0;
		}
		else if (GTestBurstEnd > 0.0 && (NowT >= GTestBurstEnd || NowT < GTestBurstEnd - 60.0))
		{
			GTestBurstEnd = -1.0;
			SetTriggerHeld(false);
			if (CVarZSGunTestAim.GetValueOnGameThread() == 0)
			{
				// (Tests: how far the burst walked the aim, and where it settles - the recoil, gun by gun.)
				const FRotator D = (PC->GetControlRotation() - GTestStartRot).GetNormalized();
				UE_LOG(LogZS, Log, TEXT("Test burst: %s (feel %d, sights %s), %d rounds, aim up %.2f deg, sideways %.2f deg"), *GetNameSafe(GetCurrentWeapon()),
					CVarZSGunFeel.GetValueOnGameThread(), SightAlpha > 0.5f ? TEXT("on") : TEXT("off"), GTestShots, D.Pitch, D.Yaw);
				GTestSettleAt = NowT + 0.8;
			}
		}
		if (GTestSettleAt > 0.0 && NowT >= GTestSettleAt)
		{
			GTestSettleAt = -1.0;
			const FRotator D = (PC->GetControlRotation() - GTestStartRot).GetNormalized();
			UE_LOG(LogZS, Log, TEXT("Test burst: 0.8 s later the aim is up %.2f deg, sideways %.2f deg"), D.Pitch, D.Yaw);
		}
		if (GTestBurstEnd > 0.0 && CVarZSGunTestAim.GetValueOnGameThread() != 0 && PC->PlayerCameraManager)
		{
			// (Tests: the burst on the nearest standing guard, chest or head, so a run can show what a hit does.)
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const AZSRaidSoldier* Mark = nullptr;
			float Best = FMath::Square(3000.f);
			for (const AZSRaidSoldier* G : TActorRange<AZSRaidSoldier>(GetWorld()))
			{
				const float D2 = G && G->Team == EZSRaidTeam::Hostile && G->IsFit() ? FVector::DistSquared(G->GetActorLocation(), Eye) : FLT_MAX;
				if (D2 < Best) { Best = D2; Mark = G; }
			}
			if (Mark && Mark->GetMesh())
			{
				const FName Part = CVarZSGunTestAim.GetValueOnGameThread() == 2 ? FName(TEXT("head")) : FName(TEXT("spine_03"));
				const FVector At = Mark->GetMesh()->GetBoneIndex(Part) != INDEX_NONE ? Mark->GetMesh()->GetBoneLocation(Part) : Mark->GetActorLocation() + FVector(0.f, 0.f, 30.f);
				PC->SetControlRotation((At - Eye).Rotation());
			}
		}
		// Sharper through the glass: the tonemapper's sharpening raised while the eye is on the sights, put back after.
		const float SharpenWant = Char->IsRaid() && SightAlpha > 0.5f ? FMath::Clamp(CVarZSAimSightSharpen.GetValueOnGameThread(), 0.f, 1.5f) : 0.f;
		if (SharpenWant > 0.f && GSharpenSet < 0.f)
		{
			if (IConsoleVariable* Sharp = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
			{
				GSharpenBase = Sharp->GetFloat();
				GSharpenSet = GSharpenBase + SharpenWant;
				Sharp->Set(GSharpenSet, ECVF_SetByCode);
			}
		}
		else if (SharpenWant <= 0.f)
		{
			RestoreSightSharpen();
		}
		// A long burst heats the barrel: a thin wisp rises off the muzzle once the firing stops.
		GBarrelHeat = FMath::Max(0.f, GBarrelHeat - DeltaTime * 0.3f);
		const float SmokeK = FMath::Clamp(CVarZSGunBarrelSmoke.GetValueOnGameThread(), 0.f, 3.f);
		GBarrelSmokeClock -= DeltaTime;
		if (SmokeK > 0.f && GBarrelHeat > 0.25f && TimeSinceLastShot > 0.12f && GBarrelSmokeClock <= 0.f && State != EZSWeaponState::Reloading)
		{
			GBarrelSmokeClock = 0.07f;
			if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
			{
				const AZSWeaponBase* Hot = GetCurrentWeapon();
				const FVector At = Hot->GetMuzzleWorldLocation() + FMath::VRand() * 1.5f;
				const float H = FMath::Clamp(GBarrelHeat, 0.f, 1.5f);
				FX->SpawnSmoke(At, FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(28.f, 46.f)) + Char->GetVelocity() * 0.5f,
					1.6f, FMath::FRandRange(10.f, 16.f), FMath::FRandRange(1.1f, 1.7f), FLinearColor(0.5f, 0.5f, 0.52f), FMath::Min(0.11f * H * SmokeK, 0.22f));
			}
		}
	}

	// Our own control changes this frame are not "player look" next frame.
	LastControlRotation = PC->GetControlRotation();

	// Prune hit markers.
	const float Now = GetWorld()->GetTimeSeconds();
	RecentHits.RemoveAll([Now](const FZSHitInfo& H) { return Now - H.Time > 1.2f; });
}

void UZSWeaponComponent::ApplyControlDelta(const FRotator& Delta)
{
	if (APlayerController* PC = GetPC())
	{
		FRotator R = PC->GetControlRotation();
		R.Pitch = FRotator::ClampAxis(R.Pitch + Delta.Pitch);
		R.Yaw += Delta.Yaw;
		// Respect the camera manager's pitch limits.
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->LimitViewPitch(R, PC->PlayerCameraManager->ViewPitchMin, PC->PlayerCameraManager->ViewPitchMax);
		}
		PC->SetControlRotation(R);
	}
}

// ---- State machine --------------------------------------------------------------------------

void UZSWeaponComponent::UpdateStateMachine(float DeltaTime)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	StateTime += DeltaTime;

	switch (State)
	{
	case EZSWeaponState::Equipping:
		EquipAlpha = FMath::Clamp(StateTime / FMath::Max(StateDuration, 0.01f), 0.f, 1.f);
		if (StateTime >= StateDuration)
		{
			State = EZSWeaponState::Idle;
			EquipAlpha = 1.f;
		}
		break;

	case EZSWeaponState::Unequipping:
		EquipAlpha = 1.f - FMath::Clamp(StateTime / FMath::Max(StateDuration, 0.01f), 0.f, 1.f);
		if (StateTime >= StateDuration)
		{
			EquipIndex(PendingIndex != INDEX_NONE ? PendingIndex : CurrentIndex, false);
		}
		break;

	case EZSWeaponState::Melee:
	{
		const float T = StateTime / FMath::Max(StateDuration, 0.01f);
		// Procedural bash curve: snap out fast, hold, ease back.
		MeleeAlpha = bMeleeAnimated ? 0.f : (T < 0.22f ? EaseInOut(T / 0.22f) : (T < 0.4f ? 1.f : 1.f - EaseInOut(FMath::Min(1.f, (T - 0.4f) / 0.6f))));
		if (!bMeleeHitDone && StateTime >= MeleeHitTime)
		{
			bMeleeHitDone = true;
			DoMeleeHit();
		}
		if (StateTime >= StateDuration)
		{
			State = EZSWeaponState::Idle;
			MeleeAlpha = 0.f;
		}
		break;
	}

	case EZSWeaponState::Reloading:
		while (ReloadCues.Num() > 0 && StateTime >= ReloadCues[0].Key * StateDuration)
		{
			ZSGunVoice::Cue(this, W->ItemId, ZSGunVoice::ECue(ReloadCues[0].Value));
			ReloadCues.RemoveAt(0);
		}
		// Pack rigs: their reload montage says when the old magazine is hidden or dropped and the fresh one is in hand.
		if (W->IsAnimated())
		{
			if (const UZSFPAnimInstance* G = W->GetWeaponAnim())
			{
				W->SetRigMagCues(G->IsMainMagHiddenCue(), G->IsReserveMagCue());
				if (G->GetMagDropCount() != ReloadMagDrops)
				{
					ReloadMagDrops = G->GetMagDropCount();
					const AZSPlayerCharacter* Holder = GetCharacter();
					const FVector Fwd = Holder ? Holder->GetControlRotation().Vector() : FVector::ForwardVector;
					W->DropRigMagazine((Holder ? Holder->GetVelocity() : FVector::ZeroVector) + Fwd * 30.f + FVector(0.f, 0.f, -90.f));
				}
			}
		}
		if (const float Pin = CVarZSDebugReloadT.GetValueOnGameThread(); Pin >= 0.f)
		{
			StateTime = FMath::Clamp(Pin, 0.f, 0.99f) * StateDuration;   // held there for a screenshot
			break;
		}
		if (!bReloadCommitted && StateTime >= StateDuration * W->Stats.ReloadCommitFraction)
		{
			W->CommitReload(bReloadWasEmpty);
			bReloadCommitted = true;
		}
		if (StateTime >= StateDuration)
		{
			State = EZSWeaponState::Idle;
			W->SetMagazineOffset(FVector::ZeroVector, FRotator::ZeroRotator);
			W->SetMagazineHidden(false);
			W->SetRigMagCues(false, false);
			if (UZSFPAnimInstance* G = W->GetWeaponAnim()) { G->StopAction(0.1f); }
		}
		break;

	default:
		break;
	}

	// Auto-reload shortly after running dry.
	if (State == EZSWeaponState::Idle && W->GetAmmoInMag() == 0 && W->CanReload())
	{
		EmptyTime += DeltaTime;
		if (EmptyTime > 0.25f)
		{
			BeginReload();
		}
	}
	else
	{
		EmptyTime = 0.f;
	}
}

bool UZSWeaponComponent::UsesGunVoice() const
{
	static IConsoleVariable* Voice = nullptr;
	if (!Voice) { Voice = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Gun.Voice")); }
	const AZSWeaponBase* W = GetCurrentWeapon();
	const AZSPlayerCharacter* Char = GetCharacter();
	return W && Char && Char->IsFirstPerson() && Voice && Voice->GetInt() != 0 && (W->ItemId.ToString().StartsWith(TEXT("WW_")) || W->ItemId.ToString().StartsWith(TEXT("SF_"))) && ZSRaidGunFX::SoundsOn(this);
}

void UZSWeaponComponent::BeginReload()
{
	if (IsThrowing())
	{
		return;   // (the hand that would fetch the magazine is throwing a grenade)
	}
	AZSWeaponBase* W = GetCurrentWeapon();
	if (!W || State != EZSWeaponState::Idle || !W->CanReload())
	{
		return;
	}
	if (AZSPlayerCharacter* Char = GetCharacter(); Char && Char->GetZSMovement() && Char->GetZSMovement()->IsSprinting())
	{
		// Reloading is allowed while sprinting; the sprint pose blends out for the reload motion.
	}
	bReloadWasEmpty = W->GetAmmoInMag() == 0;
	bReloadCommitted = false;
	bReloadMagOut = bReloadMagDropped = bReloadMagIn = bReloadRacked = false;
	if (!MagOutSound)
	{
		MagOutSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Mag_Out.ZS_Mag_Out"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		MagInSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Mag_In.ZS_Mag_In"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		BoltRackSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Bolt_Rack.ZS_Bolt_Rack"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		// Held here so the dropped magazine finds it already loaded.
		MagDropSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Mag_Drop.ZS_Mag_Drop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	State = EZSWeaponState::Reloading;
	// The pack reads a reload as an opening: the ones hanging back commit.
	if (UZSPackSubsystem* Pack = GetWorld()->GetSubsystem<UZSPackSubsystem>()) { Pack->NotifyOpening(); }
	StateTime = 0.f;
	StateDuration = (bReloadWasEmpty ? W->Stats.EmptyReloadTime : W->Stats.TacticalReloadTime) *
		(AZSGameState_Survival::HasPerkIn(GetWorld(), EZSPerk::QuickHands) ? 0.6f : 1.f) * FMath::Lerp(1.f, RaidHandling(), 0.5f);
	BurstRemaining = 0;
	if (AZSPlayerCharacter* Char = GetCharacter())
	{
		if (UZSPlayerBodyAnimInstance* Body = Char->GetBodyAnim())
		{
			Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Reload, StateDuration);
		}
	}
	if (W->IsAnimated())
	{
		const FZSLoadedAnimSet& L = W->GetLoadedAnims();
		UAnimSequence* ArmsClip = bReloadWasEmpty && L.ReloadEmpty ? L.ReloadEmpty : L.Reload;
		UAnimSequence* GunClip = bReloadWasEmpty && L.WeaponReloadEmpty ? L.WeaponReloadEmpty : L.WeaponReload;
		const UAnimMontage* SoundSource = bReloadWasEmpty && L.ReloadEmptySoundMontage ? L.ReloadEmptySoundMontage : L.ReloadSoundMontage;
		const TArray<FZSActionSound>& Timed = bReloadWasEmpty ? L.ReloadEmptySounds : L.ReloadSounds;
		if (ArmsClip)
		{
			// The 1947 guns speak for themselves: the clip's sounds are read for when the hand does what, and each is the
			// gun's own (the clip's are a modern rifle's).
			ReloadCues.Reset();
			const bool bVoice = UsesGunVoice();
			if (bVoice)
			{
				using ZSGunVoice::ECue;
				float Out = -1.f, In = -1.f, Back = -1.f, Home = -1.f;
				const float Length = FMath::Max(ArmsClip->GetPlayLength(), 0.1f);
				FString Heard;
				if (SoundSource)
				{
					for (const FAnimNotifyEvent& Event : SoundSource->Notifies)
					{
						const UAnimNotify_PlaySound* P = Cast<UAnimNotify_PlaySound>(Event.Notify);
						if (!P || !P->Sound) { continue; }
						const FString Name = P->Sound->GetName();
						const float At = Event.GetTriggerTime() / Length;
						Heard += FString::Printf(TEXT(" %s@%.2f"), *Name, At);
						const bool bBolt = Name.Contains(TEXT("Bolt")) || Name.Contains(TEXT("Charg")) || Name.Contains(TEXT("Rack")) || Name.Contains(TEXT("Slide"));
						if (bBolt) { (Back < 0.f && !Name.Contains(TEXT("Release")) ? Back : Home) = At; }
						else if (Out < 0.f && (Name.Contains(TEXT("Out")) || Name.Contains(TEXT("Remove")) || Name.Contains(TEXT("Eject")))) { Out = At; }
						else if (In < 0.f && (Name.Contains(TEXT("Insert")) || Name.Contains(TEXT("MagIn")) || Name.Contains(TEXT("_In")))) { In = At; }
					}
				}
				UE_LOG(LogZS, Verbose, TEXT("ZSGun reload clip %s:%s"), *ArmsClip->GetName(), *Heard);
				Out = Out < 0.f ? 0.2f : Out;
				In = In <= Out ? 0.55f : In;
				ReloadCues.Emplace(Out, uint8(ECue::MagOut));
				ReloadCues.Emplace(In, uint8(ECue::MagIn));
				if (bReloadWasEmpty)
				{
					Back = Back <= In ? FMath::Min(In + 0.16f, 0.85f) : Back;
					Home = Home <= Back ? FMath::Min(Back + 0.08f, 0.95f) : Home;
					ReloadCues.Emplace(Back, uint8(ECue::BoltBack));
					ReloadCues.Emplace(Home, uint8(ECue::BoltRelease));
				}
			}
			// Play the pack clip at whatever rate fits the weapon's reload time.
			const float Rate = ArmsClip->GetPlayLength() / FMath::Max(StateDuration, 0.1f);
			if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim())
			{
				ArmsAnim->bMuteClipSounds = bVoice;
				ArmsAnim->PlayAction(ArmsClip, Rate, 0.12f, 0.25f, nullptr, &Timed);
			}
			if (UZSFPAnimInstance* GunAnim = W->GetWeaponAnim())
			{
				GunAnim->bMuteClipSounds = bVoice;
				GunAnim->PlayAction(GunClip, Rate, 0.05f, 0.2f, SoundSource);
				ReloadMagDrops = GunAnim->GetMagDropCount();
			}
		}
	}
	if (W->ReloadSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, W->ReloadSound, W->GetActorLocation());
	}
}

void UZSWeaponComponent::CancelReload()
{
	if (State == EZSWeaponState::Reloading)
	{
		State = EZSWeaponState::Idle;
		if (AZSPlayerCharacter* Char = GetCharacter())
		{
			if (UZSPlayerBodyAnimInstance* Body = Char->GetBodyAnim(); Body && Body->IsPlayingAction(UZSPlayerBodyAnimInstance::EAction::Reload))
			{
				Body->StopActions();
			}
		}
		if (AZSWeaponBase* W = GetCurrentWeapon())
		{
			if (W->IsAnimated())
			{
				if (UZSFPAnimInstance* A = W->GetArmsAnim()) { A->StopAction(0.15f); }
				if (UZSFPAnimInstance* G = W->GetWeaponAnim()) { G->StopAction(0.1f); }
			}
			W->SetMagazineOffset(FVector::ZeroVector, FRotator::ZeroRotator);
			W->SetRigMagCues(false, false);
			W->SetMagazineHidden(false);   // a reload cut short keeps the old mag and its rounds (if it was cut after the drop, the dropped copy stays on the floor: accepted, it is a fallback path)
		}
	}
}

// ---- ADS ------------------------------------------------------------------------------------

namespace
{
	/** Round 6: the Nth number of a per-kind list ("submachine gun, rifle, automatic rifle, machine gun") for this gun. */
	float ZSIronKindValue(const FString& List, const FZSWeaponStats& S, float Default)
	{
		TArray<FString> Parts;
		List.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		const int32 Kind = S.WeaponClass == EZSWeaponClass::SMG || S.WeaponClass == EZSWeaponClass::Pistol ? 0
			: (S.WeaponClass == EZSWeaponClass::Marksman ? 1 : (S.WeaponClass == EZSWeaponClass::LMG ? 3 : 2));
		return Parts.IsValidIndex(Kind) ? FCString::Atof(*Parts[Kind]) : Default;
	}
}

static TAutoConsoleVariable<int32> CVarZSOpticView(TEXT("zs.Optic.View"), 1,
	TEXT("Magnified scopes: 1 = the one view is the magnified picture, at the screen's own sharpness, with the scope drawn round it; 0 = a second, smaller picture in the glass (round 7: soft, and it cost a third of the frame rate)."));

bool ZSScopeIsView() { return CVarZSOpticView.GetValueOnGameThread() != 0; }

float UZSWeaponComponent::GetScopePower() const
{
	const AZSWeaponBase* W = GetCurrentWeapon();
	if (!W) { return 0.f; }
	const bool bUp = W->Stats.OpticPowerUp > 0.f && (W->ScopeTurned < 0 ? W->Stats.bOpticUpFirst : W->ScopeTurned > 0);
	return bUp ? W->Stats.OpticPowerUp : W->Stats.OpticPower;
}

bool UZSWeaponComponent::CanTurnScope() const
{
	const AZSWeaponBase* W = GetCurrentWeapon();
	return W && W->Stats.OpticPowerUp > 0.f && !W->Stats.bSightScope && ZSScopeIsView() && bADSHeld && SightAlpha > 0.6f;
}

bool UZSWeaponComponent::TurnScope()
{
	if (!CanTurnScope()) { return false; }
	AZSWeaponBase* W = GetCurrentWeapon();
	W->ScopeTurned = GetScopePower() > W->Stats.OpticPower + 0.1f ? 0 : 1;
	return true;
}

float UZSWeaponComponent::ScopeThrough(float Sight) { return FMath::SmoothStep(0.52f, 0.72f, Sight); }

void UZSWeaponComponent::UpdateADS(float DeltaTime)
{
	ScopeLookScale = 1.f;   // (set again below when a scope is up; an early return leaves no stale slow look)
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	const bool bSprinting = Char->GetZSMovement() && Char->GetZSMovement()->IsSprinting();
	// The sight view ends with a sprint, a reload, the gun lowered or put away (or the shoulder camera gone).
	if (bSightView && (bSprinting || LowerAlpha >= 0.5f || State == EZSWeaponState::Reloading || State == EZSWeaponState::Unequipping
		|| State == EZSWeaponState::Equipping || !UsesSightTap()))
	{
		bSightView = false;
	}
	// (On the missions' first-person sights a bash or a gun coming up takes the eye off them too: the gun was held on the
	// eye's line while its clip swung it, and the arms swung the other way.)
	const bool bCanADS = (bADSHeld || bSightView) && !bSprinting && LowerAlpha < 0.5f &&
		State != EZSWeaponState::Reloading && State != EZSWeaponState::Unequipping && !IsThrowing()
		&& !(UsesFPSights() && (State == EZSWeaponState::Melee || State == EZSWeaponState::Equipping));
	if (AwayForThrow.IsValid() && GetWorld()->GetTimeSeconds() > ThrowUntil - 0.12) { AwayForThrow->SetHiddenInGame(false, true); AwayForThrow.Reset(); }
	if (bSwitchAfterThrow && !IsThrowing())
	{
		bSwitchAfterThrow = false;
		RequestSwitchWeapon();
	}

	// The eye goes to the sights a little behind the gun coming up, and comes off them quicker.
	// (Round 5: a mounted scope takes a moment longer to find - the eye has to come onto its small eyepiece.)
	const float ScopeIn = W->Stats.OpticPower > 0.f ? 1.f + FMath::Clamp(CVarZSOpticInTime.GetValueOnGameThread(), 0.f, 0.3f) * W->Stats.OpticPower : 1.f;
	// (Round 6: real iron sights come to the eye in their kind's own time - a submachine gun quick, a machine gun slow.)
	const float SightIn = W->Stats.bIronSights ? FMath::Clamp(ZSIronKindValue(CVarZSAimIronIn.GetValueOnGameThread(), W->Stats, 0.24f), 0.08f, 1.f) * RaidHandling()
		: CVarZSRaidSightTime.GetValueOnGameThread() * ScopeIn;
	// (First person: one movement, the gun up to the eye in its sights' own time.)
	const bool bFPSights = UsesFPSights();
	const float AdsTime = bFPSights && (W->Stats.bIronSights || W->Stats.OpticPower > 0.f) ? SightIn
		: W->Stats.ADSTime * (AZSGameState_Survival::HasPerkIn(GetWorld(), EZSPerk::FleetFoot) ? 0.7f : 1.f) * RaidHandling();
	const float Rate = DeltaTime / FMath::Max(AdsTime, 0.05f);
	ADSAlpha = FMath::Clamp(ADSAlpha + (bCanADS ? Rate : -Rate * 1.3f), 0.f, 1.f);
	SightAlpha = bFPSights ? ADSAlpha : FMath::FInterpConstantTo(SightAlpha, bSightView && bCanADS ? 1.f : 0.f, DeltaTime,
		bSightView && bCanADS ? 1.f / FMath::Max(SightIn, 0.03f) : 9.f);
	// (The gun's own glowing strips fade with the eye down the sights; a gun put away is lit again.)
	W->SetSightGlow(SightAlpha);
	if (SightGlowGun.IsValid() && SightGlowGun.Get() != W)
	{
		SightGlowGun->SetSightGlow(0.f);
	}
	SightGlowGun = W;

	// ADS snap (aim assist) on the frame aiming starts.
	if (bCanADS && !bWasADSActive && IsUsingGamepad())
	{
		const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
		FVector Point; float Angle, Cone;
		if (Settings->bAimAssist && FindAimAssistTarget(Point, Angle, Cone) && Angle <= SnapAngle)
		{
			const FVector Eye = Char->GetFirstPersonCamera()->GetComponentLocation();
			const FRotator Want = (Point - Eye).Rotation();
			const FRotator Have = GetPC()->GetControlRotation();
			SnapRemaining = FRotator(FMath::FindDeltaAngleDegrees(Have.Pitch, Want.Pitch), FMath::FindDeltaAngleDegrees(Have.Yaw, Want.Yaw), 0.f)
				* (SnapStrength * FMath::Clamp(Settings->AimAssistStrength, 0.f, 1.5f));
			SnapTimeLeft = SnapTime;
		}
	}
	// Gear rustle as the gun comes up to the eye, and a softer one as it drops (like the Black Ops aim-in).
	if (bCanADS != bWasADSActive && (bCanADS || ADSAlpha > 0.35f) && GetWorld()->GetTimeSeconds() >= NextRustleTime)
	{
		NextRustleTime = GetWorld()->GetTimeSeconds() + 0.15;
		if (UsesGunVoice()) { ZSGunVoice::Cue(this, W->ItemId, bCanADS ? ZSGunVoice::ECue::AimIn : ZSGunVoice::ECue::AimOut); }
		static USoundBase* Rustle[3] = { nullptr, nullptr, nullptr };
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			const TCHAR* Paths[3] = {
				TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-1_Cue.Handle_Ammo_1-1_Cue"),
				TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-7_Cue.Handle_Ammo_1-7_Cue"),
				TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-10_Cue.Handle_Ammo_1-10_Cue") };
			for (int32 i = 0; i < 3; ++i)
			{
				Rustle[i] = LoadObject<USoundBase>(nullptr, Paths[i], nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (Rustle[i]) { Rustle[i]->AddToRoot(); }
			}
		}
		if (USoundBase* S = Rustle[FMath::RandRange(0, 2)])
		{
			UGameplayStatics::PlaySound2D(this, S, bCanADS ? 0.32f : 0.18f, bCanADS ? FMath::FRandRange(1.05f, 1.2f) : FMath::FRandRange(0.9f, 1.f));
		}
	}
	bWasADSActive = bCanADS;

	// Over the shoulder, holding aim only closes in a little (the gun's whole zoom was too much: you could not see round
	// you); down the sights it is the gun's own.
	ScopeLookScale = 1.f;
	float Zoomed = W->Stats.ADSFOVMultiplier;
	bool bScopeSetView = false;
	if (UsesSightTap() || bFPSights)
	{
		const float Hold = FMath::Lerp(1.f, W->Stats.ADSFOVMultiplier, FMath::Clamp(CVarZSRaidHoldZoom.GetValueOnGameThread(), 0.f, 1.f));
		float Sight = W->Stats.ADSFOVMultiplier * FMath::Clamp(CVarZSRaidSightZoom.GetValueOnGameThread(), 0.4f, 1.5f);
		// (A real scope - the captured G41's - magnifies as one: zs.Aim.ScopeZoom times, the HUD's black ring round it.)
		// (Round 5: a mounted 3D scope magnifies by its own power - zs.Optic.Mount.)
		const float ScopeX = W->Stats.OpticPower > 0.f ? W->Stats.OpticPower : CVarZSAimScopeZoom.GetValueOnGameThread();
		if (W->Stats.bSightScope && ScopeX > 0.f && W->Stats.WeaponClass != EZSWeaponClass::LMG)
		{
			const float WasSight = FMath::Max(Sight, 0.05f);
			Sight = 1.f / FMath::Clamp(ScopeX, 1.5f, 5.f);
			// (And the look slows with it: at 3x the aim swept the screen 1.8 times as fast as before. A review, 20 Dec.)
			ScopeLookScale = FMath::Lerp(1.f, Sight / WasSight, EaseInOut(SightAlpha) * ADSAlpha);
		}
		else if (W->Stats.OpticPower > 0.f && ZSScopeIsView())
		{
			// Round 8: the one view is the magnified picture, drawn once at the screen's full size, and the HUD lays the scope round it
			// (AZSHUD::DrawScopeView). It goes from the plain view to the magnified one while the eye passes the dark edge of the glass.
			const float BaseFOV = FMath::Clamp(UZSGameUserSettings::Get()->FieldOfView, 40.f, 120.f);
			ScopeZoomNow = SightAlpha < 0.5f || ScopeZoomNow < 1.f ? GetScopePower() : FMath::FInterpTo(ScopeZoomNow, GetScopePower(), DeltaTime, 12.f);   // (the ring takes a moment to turn)
			const float In = 2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(40.f)) / FMath::Max(ScopeZoomNow, 1.f)));
			const float Near = FMath::Clamp(CVarZSOpticViewZoom.GetValueOnGameThread(), 0.4f, 1.f);
			const float Through = ScopeThrough(SightAlpha);
			const float Slow = FMath::Clamp(CVarZSOpticLook.GetValueOnGameThread() / ScopeZoomNow, 0.1f, 1.f);
			ScopeLookScale = FMath::Lerp(1.f, Slow, EaseInOut(SightAlpha) * ADSAlpha);
			Char->GetFirstPersonCamera()->SetADSFOVMultiplier(FMath::Lerp(FMath::Lerp(1.f, Near, EaseInOut(ADSAlpha)), In / BaseFOV, Through), ADSAlpha);
			bScopeSetView = true;
		}
		else if (W->Stats.OpticPower > 0.f)
		{
			// Round 5, looking INTO a mounted scope (zs.Optic.PIP): the view itself only closes in a little, the scope and
			// the gun in it, and the HUD draws the magnified picture in the eyepiece's glass. The look slows with the
			// scope's power (zs.Optic.Look / power), as through any glass that magnifies.
			Sight = FMath::Clamp(CVarZSOpticViewZoom.GetValueOnGameThread(), 0.4f, 1.f);
			const float Slow = FMath::Clamp(CVarZSOpticLook.GetValueOnGameThread() / W->Stats.OpticPower, 0.2f, 1.f);
			ScopeLookScale = FMath::Lerp(1.f, Slow, EaseInOut(SightAlpha) * ADSAlpha);
		}
		else
		{
			ScopeLookScale = 1.f;
			if (W->Stats.bIronSights)
			{
				// Round 6, real iron sights: a small magnification by kind of gun (zs.Aim.IronZoom) - the hip view's field of
				// view over it, worked out on the tangent so 1.25 is 1.25 at any field of view.
				const float Mag = FMath::Clamp(ZSIronKindValue(CVarZSAimIronZoom.GetValueOnGameThread(), W->Stats, 1.2f), 1.f, 2.f);
				const float BaseFOV = FMath::Clamp(UZSGameUserSettings::Get()->FieldOfView, 40.f, 120.f);
				Sight = 2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(BaseFOV * 0.5f)) / Mag)) / BaseFOV;
			}
		}
		Zoomed = bFPSights ? Sight : FMath::Lerp(Hold, Sight, EaseInOut(SightAlpha));
	}
	if (!bScopeSetView) { Char->GetFirstPersonCamera()->SetADSFOVMultiplier(FMath::Lerp(1.f, Zoomed, EaseInOut(ADSAlpha)), ADSAlpha); }
	if (UZSMovementComponent* Move = Char->GetZSMovement())
	{
		// (Leaning out, the SEAL mission: a careful shuffle, not a walk.)
		Move->SetExternalSpeedScale(FMath::Lerp(1.f, W->Stats.ADSMoveSpeedMultiplier, ADSAlpha) * (1.f - 0.45f * FMath::Abs(Char->GetLean())));
	}
}

// ---- Firing ---------------------------------------------------------------------------------

float UZSWeaponComponent::RaidHandling() const
{
	return GetWorld() && GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() ? FMath::Clamp(CVarZSRaidHandling.GetValueOnGameThread(), 0.5f, 2.f) : 1.f;
}

bool UZSWeaponComponent::CanFireNow() const
{
	const AZSWeaponBase* W = GetCurrentWeapon();
	const AZSPlayerCharacter* Char = GetCharacter();
	if (!W || !Char || State != EZSWeaponState::Idle || IsThrowing())
	{
		return false;
	}
	const UZSMovementComponent* Move = Char->GetZSMovement();
	if (Move && (Move->IsSprinting() || Move->IsMantling()))
	{
		return false;
	}
	if (Char->GetCover() && Char->GetCover()->IsVaulting())
	{
		return false;
	}
	return TimeSinceSprint >= W->Stats.SprintToFireTime * RaidHandling();
}

void UZSWeaponComponent::UpdateFiring(float DeltaTime)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	TimeSinceLastShot += DeltaTime;
	if (bFireQueued)
	{
		FireQueuedTime += DeltaTime;
		if (FireQueuedTime > 0.2f && !bTriggerHeld)
		{
			bFireQueued = false;   // stale tap
		}
	}

	if (bTailPending && TimeSinceLastShot > W->Stats.GetShotInterval() * 1.6f)
	{
		bTailPending = false;
		W->PlayFireTail();
	}

	if (TimeSinceLastShot > FMath::Max(W->Stats.GetShotInterval() * 2.5f, 0.25f))
	{
		ShotsInSequence = 0;
	}

	if (!CanFireNow())
	{
		return;
	}

	const float PerkRate = AZSGameState_Survival::HasPerkIn(GetWorld(), EZSPerk::RapidFire) ? 1.33f : 1.f;
	const float Interval = W->Stats.GetShotInterval() / PerkRate;

	// Continue an active burst.
	if (BurstRemaining > 0)
	{
		if (TimeSinceLastShot >= Interval)
		{
			if (W->GetAmmoInMag() > 0)
			{
				FireShot();
				--BurstRemaining;
			}
			else
			{
				BurstRemaining = 0;
			}
		}
		return;
	}

	const EZSFireMode Mode = W->GetFireMode();
	bool bWantsShot = false;
	switch (Mode)
	{
	case EZSFireMode::Auto:
		bWantsShot = bTriggerHeld && TimeSinceLastShot >= Interval;
		break;
	case EZSFireMode::Semi:
		bWantsShot = bFireQueued && TimeSinceLastShot >= FMath::Max(Interval, 60.f / FMath::Max(W->Stats.SemiMaxRPM * PerkRate, 1.f));
		break;
	case EZSFireMode::Burst:
		bWantsShot = bFireQueued && TimeSinceLastShot >= Interval * 2.f;
		break;
	}

	if (!bWantsShot)
	{
		return;
	}

	if (W->GetAmmoInMag() <= 0)
	{
		if (!bDryFired)
		{
			bDryFired = true;
			if (UsesGunVoice()) { ZSGunVoice::Cue(this, W->ItemId, ZSGunVoice::ECue::DryFire); }
			else { W->PlayDryFire(); }
			BeginReload();
		}
		bFireQueued = false;
		return;
	}

	bFireQueued = false;
	FireShot();
	if (Mode == EZSFireMode::Burst)
	{
		BurstRemaining = FMath::Max(0, W->Stats.BurstCount - 1);
	}
}

static TAutoConsoleVariable<int32> CVarZSGunShotPic(TEXT("zs.Gun.ShotPic"), 0,
	TEXT("Tests: a screenshot this many frames after each of your rounds (0 = none): a muzzle flash is over in a twentieth of a second."));
static int32 GShotPicIn = 0;
static TAutoConsoleVariable<FString> CVarFPKick(TEXT("zs.FP.Kick"), TEXT("1 1 1 1"),
	TEXT("First person: how much each round twists the gun (roll), slews it (yaw), lifts it, and how much of that is left down the sights (0 = none; 1 = as tuned)."));
static TAutoConsoleVariable<float> CVarFPCarry(TEXT("zs.FP.Carry"), 1.f,
	TEXT("First person: the gun's weight in the hands - it hangs back as he starts, leans into a sidestep, dips on landing, and rises and falls with his breath (0 = none)."));
static TAutoConsoleVariable<FString> CVarFPReloadPose(TEXT("zs.FP.ReloadPose"), TEXT("0 0 0 0 0 0"),
	TEXT("First person: what is added to the reload clip - forward, right, up (cm), pitch, yaw, roll (degrees) - so the hand and the magazine are in the picture."));
static TAutoConsoleVariable<float> CVarFPSightRelief(TEXT("zs.FP.SightRelief"), 9.f,
	TEXT("First person, real iron sights: how much further from the eye the gun is held than the sight line was measured (cm): the rear sight smaller and sharper, more of the target round it."));
static TAutoConsoleVariable<FString> CVarFPSprintPose(TEXT("zs.FP.SprintPose"), TEXT("0 0 -4 -42 0 0"),
	TEXT("First person: what is added to the rig's sprint carry - forward, right, up (cm), pitch, yaw, roll (degrees). The clip stands the rifle upright through the whole right side of the picture; leaned 30 degrees forward it runs low on the right, under the checklist, the way ahead clear. 0 0 0 0 0 0 = the clip alone."));
static TAutoConsoleVariable<int32> CVarFPSprintGrip(TEXT("zs.FP.SprintGrip"), 1,
	TEXT("First person: 1 = the left hand stays on the gun's handguard at a sprint (0 = the clip's own hand, out of the picture: the gun ran along by itself)."));
static TAutoConsoleVariable<float> CVarFPThrowTime(TEXT("zs.FP.ThrowTime"), 0.95f,
	TEXT("First person: how long the arms take to throw a grenade (s)."));
static TAutoConsoleVariable<float> CVarFPThrowRelease(TEXT("zs.FP.ThrowRelease"), 0.45f,
	TEXT("First person: how far into the throw the grenade leaves the hand (0..1)."));

float UZSWeaponComponent::PlayGrenadeThrow()
{
	AZSWeaponBase* W = GetCurrentWeapon();
	const AZSPlayerCharacter* Char = GetCharacter();
	if (!W || !Char || !Char->IsFirstPerson() || !W->IsAnimated() || State == EZSWeaponState::Equipping || State == EZSWeaponState::Unequipping
		|| State == EZSWeaponState::Melee)
	{
		return 0.f;
	}
	UAnimSequence* Clip = W->GetLoadedAnims().GrenadeThrow;
	UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim();
	if (!Clip || !ArmsAnim)
	{
		return 0.f;
	}
	StopInspect();
	if (State == EZSWeaponState::Reloading)
	{
		CancelReload();
	}
	const float Time = FMath::Clamp(CVarFPThrowTime.GetValueOnGameThread(), 0.3f, 3.f);
	ArmsAnim->PlayAction(Clip, FMath::Clamp(Clip->GetPlayLength() / Time, 0.5f, 3.f), 0.06f, 0.18f);
	if (W->Stats.WeaponClass == EZSWeaponClass::Pistol && W->GetWeaponMesh())
	{
		// (Both hands are wanted for it: the pistol is out of them until it has gone.)
		AwayForThrow = W->GetWeaponMesh();
		AwayForThrow->SetHiddenInGame(true, true);
	}
	UE_LOG(LogZS, Log, TEXT("Grenade: thrown with %s in hand, a clip of %.2f s in %.2f s."), *W->Stats.DisplayName.ToString(), Clip->GetPlayLength(), Time);
	ThrowUntil = GetWorld()->GetTimeSeconds() + Time;
	return Time * FMath::Clamp(CVarFPThrowRelease.GetValueOnGameThread(), 0.05f, 0.95f);
}

bool UZSWeaponComponent::IsThrowing() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < ThrowUntil;
}

bool UZSWeaponComponent::Inspect()
{
	AZSWeaponBase* W = GetCurrentWeapon();
	const AZSPlayerCharacter* Char = GetCharacter();
	if (!W || !Char || bInspecting || IsThrowing() || State != EZSWeaponState::Idle || ADSAlpha > 0.05f || SprintAlpha > 0.3f || !W->IsAnimated())
	{
		return false;
	}
	const FZSLoadedAnimSet& L = W->GetLoadedAnims();
	UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim();
	if (!L.Inspect || !ArmsAnim)
	{
		return false;
	}
	const float Duration = ArmsAnim->PlayAction(L.Inspect, 1.f, 0.25f, 0.35f);
	if (UZSFPAnimInstance* GunAnim = W->GetWeaponAnim(); GunAnim && L.WeaponInspect)
	{
		GunAnim->PlayAction(L.WeaponInspect, 1.f, 0.25f, 0.35f, L.InspectSoundMontage);
	}
	bInspecting = true;
	InspectEndTime = GetWorld()->GetTimeSeconds() + Duration;
	UE_LOG(LogZS, Log, TEXT("Inspect: %s (%.1f s)"), *W->GetName(), Duration);
	return true;
}

void UZSWeaponComponent::StopInspect()
{
	if (!bInspecting)
	{
		return;
	}
	bInspecting = false;
	if (GetWorld()->GetTimeSeconds() < InspectEndTime - 0.05)
	{
		// Cut short: hand the arms and the gun back to the loops quickly.
		if (AZSWeaponBase* W = GetCurrentWeapon())
		{
			if (UZSFPAnimInstance* A = W->GetArmsAnim()) { A->StopAction(0.15f); }
			if (UZSFPAnimInstance* G = W->GetWeaponAnim()) { G->StopAction(0.15f); }
		}
	}
}

void UZSWeaponComponent::FireShot()
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	if (!W || !Char || !W->ConsumeRound())
	{
		return;
	}
	StopInspect();
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
	{
		const FVector AimDir = Char->GetControlRotation().Vector();
		Raid->NotifyPlayerRound(Char->GetAimRayStart(AimDir), AimDir);
	}
	// Gunfire carries: lurking zombies within 32 m come to it. Checked a few times a second.
	if (const double Now = GetWorld()->GetTimeSeconds(); Now - LastNoiseTime > 0.3)
	{
		LastNoiseTime = Now;
		AZSZombieBase::AlertNoise(GetWorld(), Char->GetActorLocation(), 3200.f);
		if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
		{
			Raid->NotifyPlayerShot(Char->GetActorLocation(), Char->GetControlRotation().Vector(), W->Attachments.Contains(FName(TEXT("MUZ_SUPPRESSOR"))));
		}
	}
	// Running dry: the last few rounds of a mag each give a light mechanical tick that rises in pitch, so you hear the
	// reload coming before the click. Not on pump/bolt guns with tiny mags.
	if (const int32 Cap = W->Stats.MagSize; Cap >= 8 && Char->IsFirstPerson())
	{
		const int32 Left = W->GetAmmoInMag();
		const int32 Warn = FMath::Clamp(FMath::RoundToInt(Cap * 0.2f), 3, 8);   // LMGs don't chatter
		if (Left <= Warn)
		{
			if (!bLowAmmoSoundTried)
			{
				bLowAmmoSoundTried = true;
				LowAmmoSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Foley/cue/Dry_Fire_1-1_Cue.Dry_Fire_1-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (LowAmmoSound)
			{
				const float T = 1.f - float(Left) / float(Warn);
				UGameplayStatics::PlaySound2D(this, LowAmmoSound, FMath::Lerp(0.18f, 0.32f, T), FMath::Lerp(1.25f, 1.6f, T));
			}
		}
	}

	TimeSinceLastShot = 0.f;
	++ShotsInSequence;
	++GTestShots;
	++RoundsOut;
	if (GShotPicIn <= 0) { GShotPicIn = CVarZSGunShotPic.GetValueOnGameThread(); }
	// (Round 4: each round heats the barrel a little - a full-power rifle round more; the smoke comes once it is hot.)
	GBarrelHeat = FMath::Min(2.f, GBarrelHeat + FMath::Clamp(W->Stats.Damage / 300.f, 0.06f, 0.2f));

	const FZSWeaponStats& S = W->Stats;
	const FVector Forward = GetPC()->GetControlRotation().Vector();
	const UZSCoverComponent* Cover = Char->GetCover();
	// Blind fire from cover sprays.
	const float SpreadDeg = CurrentSpread * (Cover && Cover->IsBlindFiring() ? 2.6f : 1.f) + (Cover && Cover->IsBlindFiring() ? 1.5f : 0.f);
	const float SpreadRad = FMath::DegreesToRadians(SpreadDeg);
	Char->HoldAim(1.4f);

	// Third person: the crosshair ray (from the camera, started where it passes the player) decides what you hit, so
	// you hit what you see. But if something solid sits between the muzzle and that point (a wall at your shoulder, the
	// lip of the cover you're behind) the bullet hits that instead.
	FVector Muzzle = W->GetMuzzleWorldLocation();
	FCollisionQueryParams WallParams(SCENE_QUERY_STAT(ZSMuzzleCheck), false, Char);
	for (AZSWeaponBase* Carried : Weapons) { WallParams.AddIgnoredActor(Carried); }
	{
		// A muzzle poked through a thin wall must not shoot from the far side of it.
		const FVector Chest = Char->GetActorLocation() + FVector(0.f, 0.f, 45.f);
		FHitResult Poke;
		if (GetWorld()->LineTraceSingleByChannel(Poke, Chest, Muzzle, ECC_Visibility, WallParams) && !Cast<APawn>(Poke.GetActor()))
		{
			Muzzle = Poke.ImpactPoint - (Muzzle - Chest).GetSafeNormal() * 2.f;
		}
	}
	const bool bFirstPersonShot = Char->IsFirstPerson();
	const FVector EyeShot = Char->GetFirstPersonCamera()->GetComponentLocation();
	// First person: a crosshair that only just missed a zombie is bent onto its edge, once per trigger pull (the spread
	// and the pellets still scatter around it).
	// (The missions: the round goes where the sights point, no bending toward a man, as it was over the shoulder.)
	const FVector Aim = bFirstPersonShot && !Char->IsRaid() ? MagnetizeShot(EyeShot, Forward, S.MaxRange) : Forward;
	const AZSGameMode_Raid* ShotRaid = Char->IsRaid() ? GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() : nullptr;
	const bool bWarShot = ShotRaid && ShotRaid->IsWar();
	for (int32 Pellet = 0; Pellet < FMath::Max(1, S.PelletCount); ++Pellet)
	{
		const FVector Dir = SpreadRad > KINDA_SMALL_NUMBER ? FMath::VRandCone(Aim, SpreadRad) : Aim;
		if (bFirstPersonShot)
		{
			TraceBullet(EyeShot, Dir, S.Damage);
			// A visible streak from the muzzle to where the shot landed (every shot on semi guns, every other on full
			// auto, three pellets of a shotgun blast).
			const bool bAutoGun = W->GetFireMode() == EZSFireMode::Auto;
			if (Pellet < 3 && !(FZSBallistics::Get().bFly && Char->IsRaid()) && (bWarShot || !bAutoGun || ShotsInSequence % 2 == 1 || S.PelletCount > 1))
			{
				FHitResult TracerHit;
				FCollisionQueryParams TP(SCENE_QUERY_STAT(ZSTracer), true, Char);
				for (AZSWeaponBase* Carried : Weapons) { TP.AddIgnoredActor(Carried); }
				const FVector TracerEnd = GetWorld()->LineTraceSingleByChannel(TracerHit, EyeShot, EyeShot + Dir * S.MaxRange, ZS_TRACE_WEAPON, TP)
					? TracerHit.ImpactPoint : EyeShot + Dir * FMath::Min(S.MaxRange, 8000.f);
				if (UZSTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UZSTracerSubsystem>())
				{
					// (1947: a bolt in the colour of the gun's make, as over the shoulder.)
					if (bWarShot)
					{
						Tracers->Fire(Char->ViewModelVisualLocation(Muzzle), TracerEnd, false, 26000.f, 210.f, W->GetWarTint(ZSWar::BoltColor(ZSWar::PlayerSide(this))));
					}
					else
					{
						Tracers->Fire(Char->ViewModelVisualLocation(Muzzle), TracerEnd, W->IsForged(), 32000.f, 260.f, W->GetTracerTint());
					}
				}
			}
			continue;
		}
		const FVector RayStart = Char->GetAimRayStart(Dir);
		FHitResult AimHit;
		FCollisionQueryParams AimParams(SCENE_QUERY_STAT(ZSAimRay), true, Char);
		for (AZSWeaponBase* Carried : Weapons) { AimParams.AddIgnoredActor(Carried); }
		const bool bAimHit = GetWorld()->LineTraceSingleByChannel(AimHit, RayStart, RayStart + Dir * S.MaxRange, ZS_TRACE_WEAPON, AimParams);
		const FVector Target = bAimHit ? AimHit.ImpactPoint : RayStart + Dir * S.MaxRange;
		const float ToTarget = FVector::Dist(Muzzle, Target);
		FHitResult Block;
		const bool bBlocked = ToTarget > 40.f && GetWorld()->LineTraceSingleByChannel(Block, Muzzle, Target, ECC_Visibility, WallParams) &&
			!Cast<APawn>(Block.GetActor()) && Block.Distance < ToTarget - 30.f;
		if (bBlocked)
		{
			TraceBullet(Muzzle, (Target - Muzzle).GetSafeNormal(), S.Damage);
		}
		else
		{
			TraceBullet(RayStart, Dir, S.Damage);
		}
		// The SEAL mission (always this camera): one round in four is a tracer, as in a loaded magazine - counted by the
		// rounds left, so it holds at any rate of fire, and the last round is one - a short plain streak (a stream of
		// long ones read as lasers; no camo colours in this mission). Only the first pellet of a shotgun blast.
		const AZSGameMode_Raid* RaidMode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
		if (Char->IsRaid() && Pellet == 0 && RaidMode && RaidMode->IsWar())
		{
			// 1947: every round a bolt in the colour of the gun's make (blue for a United States gun, red for a Reich one -
			// a Reich rifle picked up off the street fires red in American hands).
			if (UZSTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UZSTracerSubsystem>())
			{
				Tracers->Fire(Muzzle, bBlocked ? Block.ImpactPoint : Target, false, 26000.f, 210.f, W->GetWarTint(ZSWar::BoltColor(ZSWar::PlayerSide(this))));
			}
		}
		else if (Char->IsRaid() && Pellet == 0 && W->GetAmmoInMag() % 4 == 0)
		{
			if (UZSTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UZSTracerSubsystem>())
			{
				Tracers->Fire(Muzzle, bBlocked ? Block.ImpactPoint : Target, false, 32000.f, 170.f, FLinearColor::Transparent);
			}
		}
		if (CVarZSShowImpacts.GetValueOnGameThread() >= 2)
		{
			DrawDebugLine(GetWorld(), Muzzle, bBlocked ? Block.ImpactPoint : Target, bBlocked ? FColor::Red : FColor::Cyan, false, 0.5f, 0, 0.6f);
		}
	}

	// Recoil: next step of the pattern, scaled down while aiming.
	FVector2D Step(0.f, 0.5f);
	if (S.RecoilPattern.Num() > 0)
	{
		Step = S.RecoilPattern[(ShotsInSequence - 1) % S.RecoilPattern.Num()];
	}
	Step.X += FMath::FRandRange(-S.RecoilRandomYaw, S.RecoilRandomYaw);
	Step *= FMath::Lerp(1.f, S.RecoilADSScale, ADSAlpha);
	PendingRecoil += Step;

	Bloom = FMath::Min(Bloom + S.SpreadPerShot, S.MaxBloom);

	// View-model kick.
	LastShotTime = GetWorld()->GetTimeSeconds();
	KickBackVel += S.VisualKickBack * 60.f * FMath::Lerp(1.f, 0.5f, ADSAlpha);
	KickPitchVel += S.VisualKickPitch * 60.f * FMath::Lerp(1.f, 0.4f, ADSAlpha);
	if (Char->IsFirstPerson())
	{
		float K[4] = { 1.f, 1.f, 1.f, 1.f };
		TArray<FString> Parts;
		CVarFPKick.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < 4 && i < Parts.Num(); ++i) { K[i] = FMath::Clamp(FCString::Atof(*Parts[i]), 0.f, 5.f); }
		// (Never the same way twice: a twist to one side or the other, more often against the last one, and a slew of its own.)
		const float Twist = (KickRoll > 0.f ? -1.f : 1.f) * (FMath::FRand() < 0.75f ? 1.f : -1.f) * FMath::FRandRange(0.6f, 1.25f);
		KickRollVel += Twist * S.VisualKickPitch * 62.f * K[0] * FMath::Lerp(1.f, 0.35f * K[3], ADSAlpha);
		KickYawVel += FMath::FRandRange(-1.f, 1.f) * S.VisualKickPitch * 26.f * K[1] * FMath::Lerp(1.f, 0.2f * K[3], ADSAlpha);
		KickUpVel += S.VisualKickBack * FMath::FRandRange(11.f, 16.f) * K[2] * FMath::Lerp(1.f, 0.2f * K[3], ADSAlpha);
	}

	W->MuzzleFlashScale = FMath::Lerp(1.f, 0.5f, ADSAlpha);   // down the sights the flash sits in the middle of the view
	W->PlayMuzzleFlash();
	if (W->Stats.WeaponClass != EZSWeaponClass::Shotgun && Char->IsFirstPerson())
	{
		EjectCasing(W);
	}
	else if (!Char->IsFirstPerson() && ZSRaidGunFX::FXOn(this))
	{
		// Over the shoulder in the mission: the pack's brass out of the port (a hand's width behind the magazine well).
		const FRotator AimRot = GetPC() ? GetPC()->GetControlRotation() : Char->GetActorRotation();
		const FVector Port = W->GetMuzzleWorldLocation() - AimRot.Vector() * (W->Stats.WeaponClass == EZSWeaponClass::Pistol ? 14.f : 48.f);
		ZSRaidGunFX::Eject(this, W->Stats.WeaponClass, Port, AimRot, true);
	}
	AZSGameMode_Raid* RaidMode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	const bool bSuppressedShot = W->Attachments.Contains(FName(TEXT("MUZ_SUPPRESSOR")));
	const float RaidWeight = RaidMode ? FMath::Clamp(CVarZSRaidShotWeight.GetValueOnGameThread(), 0.5f, 2.f) : 1.f;
	// The mission: the owner's recording of this gun, close up, in your head (the gun's own sounds below stand down).
	const bool bRecorded = RaidMode && ZSRaidGunFX::PlayRecordedShot(this, W->Stats.WeaponClass, W->ItemId, Muzzle, bSuppressedShot, true,
		FMath::Clamp(CVarZSRaidGunVolume.GetValueOnGameThread(), 0.f, 2.5f));
	if (W->IsAnimated())
	{
		const bool bAimed = ADSAlpha > 0.5f;
		W->PlayShotEffects(bAimed, bRecorded ? 0.f : (RaidMode ? FMath::Clamp(CVarZSRaidGunVolume.GetValueOnGameThread(), 0.f, 2.5f) : 1.f));
		const FZSLoadedAnimSet& L = W->GetLoadedAnims();
		if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim())
		{
			UAnimSequence* FireAnim = bAimed && L.FireAimed ? L.FireAimed : L.Fire;
			ArmsAnim->PlayAction(FireAnim, 1.f, 0.025f, 0.18f);
		}
		bTailPending = !bRecorded;
	}
	if (!bRecorded && (!W->IsAnimated() || W->IsBorrowedRig()) && W->FireSound)
	{
		USoundBase* Sound = W->FireSound;
		float Vol = 1.f;
		if (RaidMode && ZSRaidGunFX::SoundsOn(this))
		{
			if (USoundBase* Pack = ZSRaidGunFX::Shot(W->Stats.WeaponClass))
			{
				Sound = Pack;
				Vol = FMath::Clamp(CVarZSRaidGunVolume.GetValueOnGameThread(), 0.f, 2.5f);
			}
		}
		UGameplayStatics::PlaySoundAtLocation(this, Sound, W->GetMuzzleWorldLocation(), Vol, FMath::FRandRange(0.97f, 1.03f));
	}
	// What the place does with the shot: a rolling return on open ground, slap-backs in a street, a boom indoors.
	{
		const float ShotWeight = FMath::Clamp(S.Damage * FMath::Max(1, S.PelletCount) / 45.f, 0.5f, 1.7f) * RaidWeight;
		// The space is read from the head (a muzzle can poke through a thin wall); the blast from the muzzle FireShot corrected.
		ZSGunAcoustics::PlayShotEcho(GetWorld(), Char->GetActorLocation() + FVector(0.f, 0.f, Char->BaseEyeHeight), Char, ShotWeight,
			W->Attachments.Contains(FName(TEXT("MUZ_SUPPRESSOR"))));
		ZSGunAcoustics::ShotConcussion(GetWorld(), Muzzle, GetPC()->GetControlRotation().Vector(), Char, ShotWeight);
		if (RaidMode)
		{
			RaidMode->AudioGunshot(Muzzle, true, bSuppressedShot, ShotWeight / RaidWeight);   // the thump in your chest and the desert's answer
		}
	}
	Rumble(S.WeaponClass == EZSWeaponClass::Pistol ? 0.3f : 0.4f, 0.08f);
	if (UZSCameraComponent* PunchCam = Cast<UZSCameraComponent>(Char->GetFirstPersonCamera()))
	{
		const float Heavy = FMath::Clamp(S.Damage * FMath::Max(1, S.PelletCount) / 40.f, 0.6f, 2.f);
		// First person reads the punch straight through the eye, so it carries more of the gun's weight.
		const float FPBoost = Char->IsFirstPerson() && !RaidMode ? 1.35f : 1.f;   // (the missions keep the camera calm)
		PunchCam->AddShotPunch(0.32f * FPBoost * Heavy * FMath::Lerp(1.f, 0.55f, ADSAlpha) * (RaidMode ? FMath::Lerp(1.f, RaidWeight, 0.8f) : 1.f));
	}
}

void UZSWeaponComponent::PlayHitConfirm(bool bKill, bool bHead)
{
	// Crisp 2D confirm: a tick on every hit, a heavy thud on kills (louder for headshot kills).
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bKill && Now - LastConfirmSoundTime < 0.06)
	{
		return;
	}
	LastConfirmSoundTime = Now;
	if (!HitConfirmSound)
	{
		HitConfirmSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/RealWeaponSoundFX/Bullet_Sound_FX/Combained_Cues/Cue_Bullet_on_soft.Cue_Bullet_on_soft"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		KillConfirmSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Impact_Cue.A_TFA_Melee_Impact_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		FleshHitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/RealWeaponSoundFX/Bullet_Sound_FX/Combained_Cues/Cue_Bullet_on_body.Cue_Bullet_on_body"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		HeadPingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/RealWeaponSoundFX/Bullet_Sound_FX/Combained_Cues/Cue_Bullet_on_tinplate.Cue_Bullet_on_tinplate"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	// Three tiers you can tell apart with your eyes shut: a wet body thud, a bright ping for the head, a heavy thump for the kill.
	if (FleshHitSound)
	{
		UGameplayStatics::PlaySound2D(this, FleshHitSound, bKill ? 0.7f : 0.5f, FMath::FRandRange(0.9f, 1.05f));
	}
	if (bHead && HeadPingSound)
	{
		UGameplayStatics::PlaySound2D(this, HeadPingSound, 0.45f, 1.7f);
	}
	if (bKill && KillConfirmSound)
	{
		// The thud climbs in pitch as the combo builds.
		const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
		const float ComboPitch = 1.f + 0.03f * FMath::Min(GS ? GS->Combo : 0, 20);
		UGameplayStatics::PlaySound2D(this, KillConfirmSound, bHead ? 1.f : 0.8f, (bHead ? 0.8f : 1.f) * ComboPitch);
	}
	if (HitConfirmSound)
	{
		UGameplayStatics::PlaySound2D(this, HitConfirmSound, bHead ? 0.5f : 0.35f, bHead ? 1.9f : 1.6f);
	}
	// (Round 4: felt in the hands on a pad - a short tap on a hit, a heavier knock on a kill.)
	if (APlayerController* Pad = GetPC())
	{
		Pad->PlayDynamicForceFeedback(bKill ? 0.5f : (bHead ? 0.32f : 0.2f), bKill ? 0.13f : 0.05f, false, true, bKill, true);
	}
}

void UZSWeaponComponent::StepSway(const FRotator& Target, float DeltaTime)
{
	// Damped spring, ratio ~0.65: the gun trails a flick, overshoots a hair and settles - weight, not rubber.
	// Stiffness follows SwayInterpSpeed (9 -> omega ~14 rad/s). Sub-stepped so a hitch can't blow it up.
	const float Omega = FMath::Max(SwayInterpSpeed, 1.f) * 1.55f;
	const float Zeta = 0.65f;
	float Remaining = FMath::Min(DeltaTime, 0.1f);
	while (Remaining > 0.f)
	{
		const float Dt = FMath::Min(Remaining, 1.f / 120.f);
		Remaining -= Dt;
		auto Step = [&](double& X, double& V, double T)
		{
			V += (Omega * Omega * (T - X) - 2.f * Zeta * Omega * V) * Dt;
			X += V * Dt;
		};
		Step(SwayRotation.Pitch, SwayVelocity.Pitch, Target.Pitch);
		Step(SwayRotation.Yaw, SwayVelocity.Yaw, Target.Yaw);
		Step(SwayRotation.Roll, SwayVelocity.Roll, Target.Roll);
	}
}

void UZSWeaponComponent::EjectCasing(AZSWeaponBase* Weapon)
{
	AZSPlayerCharacter* Char = GetCharacter();
	APlayerController* PC = GetPC();
	if (!Weapon || !Char || !PC)
	{
		return;
	}
	if (!bCasingAssetsTried)
	{
		bCasingAssetsTried = true;
		CasingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Meshes/SM_TFA_AR_Bullet_Casing.SM_TFA_AR_Bullet_Casing"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		CasingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Audio/Firing/A_TFA_AR_EmptyCasing_Cue.A_TFA_AR_EmptyCasing_Cue"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!CasingMesh)
	{
		return;
	}
	// A small pool of physics casings: the oldest one is reused.
	constexpr int32 PoolSize = 14;
	if (CasingPool.Num() < PoolSize)
	{
		UStaticMeshComponent* New = NewObject<UStaticMeshComponent>(Char, NAME_None);
		New->SetStaticMesh(CasingMesh);
		// Bounces off the level only: never blocks bullets, interaction traces, pawns or the camera.
		New->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		New->SetCollisionObjectType(ECC_PhysicsBody);
		New->SetCollisionResponseToAllChannels(ECR_Ignore);
		New->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		New->SetCastShadow(false);
		New->SetUsingAbsoluteLocation(true);
		New->SetUsingAbsoluteRotation(true);
		New->SetUsingAbsoluteScale(true);
		New->SetupAttachment(Char->GetRootComponent());
		New->RegisterComponent();
		New->SetSimulatePhysics(true);
		New->SetMassOverrideInKg(NAME_None, 0.02f, true);
		New->SetLinearDamping(0.4f);
		New->SetAngularDamping(1.f);
		CasingPool.Add(New);
	}
	UStaticMeshComponent* Casing = CasingPool[NextCasing % CasingPool.Num()];
	NextCasing = (NextCasing + 1) % PoolSize;
	if (!Casing)
	{
		return;
	}
	// Out of the ejection port: right of the sight line, a little ahead of the eye and below it.
	const FRotator View = PC->GetControlRotation();
	const FVector Fwd = View.Vector();
	const FVector Right = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
	const FVector Up = FRotationMatrix(View).GetUnitAxis(EAxis::Z);
	const FVector Eye = Char->GetFirstPersonCamera()->GetComponentLocation();
	const float AdsT = ADSAlpha;
	// (Round 4, zs.Gun.Feel: down the sights the brass goes out low and to the right, off the sight picture, instead of up
	//  through the window in front of the eye; the MG 42 throws it down, as the real one does.)
	const bool bFeel = CVarZSGunFeel.GetValueOnGameThread() != 0;
	const bool bDown = bFeel && GetNameSafe(Weapon).Contains(TEXT("MG42"));
	const FVector Port = bFeel
		? Eye + Fwd * FMath::Lerp(32.f, 24.f, AdsT) + Right * FMath::Lerp(9.f, 8.f, AdsT) - Up * FMath::Lerp(9.f, 11.f, AdsT)
		: Eye + Fwd * FMath::Lerp(32.f, 26.f, AdsT) + Right * FMath::Lerp(9.f, 4.f, AdsT) - Up * FMath::Lerp(9.f, 5.f, AdsT);
	if (Char->IsRaid())
	{
		// (The gun is drawn squashed toward the lens and the brass is not: at full size a round looked as long as the sights.)
		Casing->SetWorldScale3D(FVector(Weapon->Stats.WeaponClass == EZSWeaponClass::SMG ? 0.42f : 0.62f));
	}
	Casing->SetWorldLocationAndRotation(Port, (Right).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	const float UpLo = bDown ? -90.f : (bFeel ? FMath::Lerp(90.f, 0.f, AdsT) : 90.f);
	const float UpHi = bDown ? -40.f : (bFeel ? FMath::Lerp(150.f, 45.f, AdsT) : 150.f);
	const FVector Vel = Char->GetVelocity() + Right * FMath::FRandRange(170.f, 240.f) + Up * FMath::FRandRange(UpLo, UpHi) - Fwd * FMath::FRandRange(10.f, 50.f);
	Casing->SetPhysicsLinearVelocity(Vel);
	Casing->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(600.f, 1400.f), FMath::FRandRange(-900.f, 900.f)));
	if (CasingSound && FMath::FRand() < 0.6f)
	{
		// The tinkle as it lands, a beat later.
		FTimerHandle T;
		TWeakObjectPtr<UStaticMeshComponent> WeakCasing(Casing);
		TWeakObjectPtr<USoundBase> Sound = CasingSound.Get();
		GetWorld()->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [this, WeakCasing, Sound]()
		{
			if (WeakCasing.IsValid() && Sound.IsValid())
			{
				UGameplayStatics::PlaySoundAtLocation(this, Sound.Get(), WeakCasing->GetComponentLocation(), 0.45f, FMath::FRandRange(0.9f, 1.1f));
			}
		}), FMath::FRandRange(0.45f, 0.65f), false);
	}
}

void UZSWeaponComponent::KillFeel(AActor* Victim, const FVector& Direction, bool bHead)
{
	AZSPlayerCharacter* Char = GetCharacter();
	if (Char && Char->GetFirstPersonCamera())
	{
		Char->GetFirstPersonCamera()->AddKillPunch(bHead);
	}
#if !UE_BUILD_SHIPPING
	// Test harness: -ZSAutoShotOnKill=0.2,0.5,1 screenshots that long after the first gun kill (checks death motion).
	static bool bKillShotsQueued = false;
	FString KillShots;
	if (!bKillShotsQueued && FParse::Value(FCommandLine::Get(), TEXT("ZSAutoShotOnKill="), KillShots, false))
	{
		bKillShotsQueued = true;
		TArray<FString> Delays;
		KillShots.ParseIntoArray(Delays, TEXT(","));
		APlayerController* PC = Char ? Cast<APlayerController>(Char->GetController()) : nullptr;
		for (const FString& D : Delays)
		{
			FTimerHandle H;
			GetWorld()->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(PC, [PC]() { PC->ConsoleCommand(TEXT("HighResShot 1")); }),
				FMath::Max(0.02f, FCString::Atof(*D)), false);
		}
		for (int32 k = 0; k <= 15; ++k)
		{
			FTimerHandle H;
			GetWorld()->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(PC, [PC, k]()
			{
				const ACharacter* P = Cast<ACharacter>(PC->GetPawn());
				const APlayerCameraManager* Cam = PC->PlayerCameraManager;
				UE_LOG(LogZS, Warning, TEXT("KillShot t=%.1f pawn %s ctrl %s cam %s %s mode %d"), k * 0.1f, P ? *P->GetActorLocation().ToCompactString() : TEXT("-"),
					*PC->GetControlRotation().ToCompactString(), Cam ? *Cam->GetCameraLocation().ToCompactString() : TEXT("-"),
					Cam ? *Cam->GetCameraRotation().ToCompactString() : TEXT("-"), P ? int32(P->GetCharacterMovement()->MovementMode.GetValue()) : -1);
			}), 0.02f + k * 0.1f, false);
		}
	}
#endif
	// Knock the body back along the shot (lifted a little so it isn't driven into the floor), once per 0.12 s.
	// (Headshot kills also hold their pose for a few frames before going limp: AZSZombieBase::HandleDeath.)
	const double Now = GetWorld()->GetRealTimeSeconds();
	const ACharacter* C = Cast<ACharacter>(Victim);
	if (!C || !C->GetMesh() || !C->GetMesh()->IsSimulatingPhysics() || Now - LastKillFeelTime < 0.12)
	{
		return;
	}
	LastKillFeelTime = Now;
	// A nudge, not a throw: the death clip and the per-bone push in AZSZombieBase::EnterRagdoll carry the fall; a big
	// whole-body velocity here carried the dying pose backwards and hopped it up ("bodies just fly away").
	FVector Push = Direction.GetSafeNormal2D() * (bHead ? 90.f : 70.f);
	C->GetMesh()->SetAllPhysicsLinearVelocity(Push, true);
}

namespace
{
	/**
	 * Skeleton hit test for every live zombie the segment passes: catches shots that land on the drawn body where the
	 * physics asset has a gap (shoulders, torso edges). Returns the nearest such hit closer than MaxDist, skipping the
	 * actor the physics trace already hit (its own hit is the precise one) and anything already passed through.
	 */
	bool TraceZombieBodies(UWorld* World, const FVector& Start, const FVector& Dir, float MaxDist, const AActor* PhysicsHitActor,
		const TArray<AActor*>& Passed, FHitResult& OutHit)
	{
		UZSAimAssistSubsystem* Registry = World->GetSubsystem<UZSAimAssistSubsystem>();
		if (!Registry)
		{
			return false;
		}
		bool bFound = false;
		float Best = MaxDist;
		for (const FZSAimTarget& T : Registry->GetTargets())
		{
			AZSZombieBase* Z = Cast<AZSZombieBase>(T.Actor.Get());
			if (!Z || Z == PhysicsHitActor || Z->IsDead() || Passed.Contains(Z))
			{
				continue;
			}
			// Cheap reject first (a city holds hundreds): nowhere near the shot's line.
			if (const USkeletalMeshComponent* ZM = Z->GetMesh(); ZM && FMath::PointDistToSegmentSquared(ZM->Bounds.Origin, Start, Start + Dir * Best) > FMath::Square(ZM->Bounds.SphereRadius + 20.f))
			{
				continue;
			}
			FHitResult H;
			if (Z->TraceBody(Start, Start + Dir * Best, H) && H.Distance < Best)
			{
				Best = H.Distance;
				OutHit = H;
				bFound = true;
			}
		}
		return bFound;
	}
}

FVector UZSWeaponComponent::MagnetizeShot(const FVector& Eye, const FVector& Dir, float Range) const
{
	UWorld* World = GetWorld();
	UZSAimAssistSubsystem* Registry = World ? World->GetSubsystem<UZSAimAssistSubsystem>() : nullptr;
	const AZSPlayerCharacter* Char = GetCharacter();
	// The aim-assist option governs the shot bend too (OFF = none, STRONG = a little more).
	const UZSGameUserSettings* AssistSettings = UZSGameUserSettings::Get();
	const float AssistScale = (AssistSettings && AssistSettings->bAimAssist) ? FMath::Clamp(AssistSettings->AimAssistStrength, 0.f, 1.5f) : 0.f;
	if (!Registry || !Char || MagnetAngleHip <= 0.f || AssistScale <= 0.f)
	{
		return Dir;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSMagnet), true, Char);
	for (AZSWeaponBase* Carried : Weapons) { Params.AddIgnoredActor(Carried); }
	FHitResult Hit;
	bool bHit = World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * Range, ZS_TRACE_WEAPON, Params);
	// Already on a zombie - but only if the ray crosses its drawn body, not just the rough physics box around it (the
	// bullet trace drops those), and not a corpse. Otherwise look past it.
	for (int32 Guard = 0; bHit && Guard < 4; ++Guard)
	{
		AZSZombieBase* PZ = Cast<AZSZombieBase>(Hit.GetActor());
		if (!PZ)
		{
			break;
		}
		FHitResult Exact;
		bool bMeshAvailable = false;
		if (!PZ->IsDead() && (PZ->TraceMesh(Eye, Hit.ImpactPoint + Dir * 120.f, Exact, &bMeshAvailable) || !bMeshAvailable))
		{
			return Dir;
		}
		Params.AddIgnoredActor(PZ);
		bHit = World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * Range, ZS_TRACE_WEAPON, Params);
	}
	const float WallDist = bHit ? Hit.Distance : Range;
	const float Allow = FMath::Lerp(MagnetAngleHip, MagnetAngleADS, ADSAlpha) * AssistScale;
	float Best = TNumericLimits<float>::Max();
	FVector BestDir = Dir;
	for (const FZSAimTarget& T : Registry->GetTargets())
	{
		if (!T.Actor.IsValid())
		{
			continue;
		}
		const UZSHealthComponent* Health = UZSHealthComponent::FindOn(T.Actor.Get());
		if (Health && Health->IsDead())
		{
			continue;
		}
		USceneComponent* Points[2] = { T.Head.Get(), T.Body.Get() };
		for (int32 k = 0; k < 2; ++k)
		{
			USceneComponent* P = Points[k];
			if (!P) { continue; }
			const FVector To = P->GetComponentLocation() - Eye;
			const float D = To.Size();
			if (D < 60.f || D > FMath::Min(Range, WallDist + 80.f))
			{
				continue;
			}
			// The head is a small target: it only pulls when you were already almost on it.
			const float Size = FMath::RadiansToDegrees(FMath::Atan((k == 0 ? 14.f : T.Radius) / D));
			const float Cone = (k == 0 ? 0.35f : 1.f) * Allow + Size;
			const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, To / D), -1.f, 1.f)));
			if (Ang <= Cone && Ang < Best)
			{
				FHitResult Block;
				FCollisionQueryParams LOS(SCENE_QUERY_STAT(ZSMagnetLOS), false, Char);
				LOS.AddIgnoredActor(T.Actor.Get());
				for (AZSWeaponBase* Carried : Weapons) { LOS.AddIgnoredActor(Carried); }
				if (!World->LineTraceSingleByChannel(Block, Eye, P->GetComponentLocation(), ECC_Visibility, LOS))
				{
					// Bend only as far as just inside the target's edge, not to its centre. Already inside its outline but
					// the trace slipped through a gap (between the legs, under an arm): take the point itself.
					Best = Ang;
					// The aim-assist radius (40 cm) is wider than a torso: stop the body bend well inside the chest.
					const float Inside = k == 0 ? Size * 0.7f : FMath::RadiansToDegrees(FMath::Atan(FMath::Min(T.Radius, 22.f) * 0.6f / D));
					const float Bend = Ang <= KINDA_SMALL_NUMBER ? 0.f : (Ang <= Inside ? 1.f : (Ang - Inside) / Ang);
					BestDir = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Dir, To / D), Bend).RotateVector(Dir);
				}
			}
		}
	}
	return BestDir;
}

void UZSWeaponComponent::TraceBullet(const FVector& Start, const FVector& Direction, float BaseDamage)
{
	UWorld* World = GetWorld();
	AZSPlayerCharacter* Char = GetCharacter();
	AZSWeaponBase* W = GetCurrentWeapon();
	const FZSWeaponStats& S = W->Stats;

	FRound R;
	R.Gun = W;
	R.At = Start;
	R.Damage = BaseDamage;
	R.DepthLeft = S.PenetrationDepth;
	R.Params = FCollisionQueryParams(SCENE_QUERY_STAT(ZSWeaponTrace), true, Char);
	for (AZSWeaponBase* Carried : Weapons)
	{
		R.Params.AddIgnoredActor(Carried);
	}
	const FZSBallistics& Air = FZSBallistics::Get();
	if (!Air.bFly || !Char->IsRaid())
	{
		FlyRound(R, Direction, S.MaxRange);
		return;
	}
	// (Zeroed: thrown up by as much as it will have fallen at the zero.)
	const float Speed = GetMuzzleSpeed();
	const float T = FZSBallistics::FlightTime(Air.ZeroMetres, Speed);
	FVector Out = Direction * Speed * 100.f;
	Out.Z += 0.5f * 981.f * Air.Drop * T;
	R.Velocity = Out;
	Rounds.Add(MoveTemp(R));
	TickRounds(1.f / 120.f);   // (its first dozen metres at once: nothing close by waits for a frame)
}

float UZSWeaponComponent::GetMuzzleSpeed() const
{
	const AZSWeaponBase* W = GetCurrentWeapon();
	if (!W) { return 800.f; }
	switch (W->Stats.WeaponClass)
	{
	case EZSWeaponClass::Pistol: return 370.f;
	case EZSWeaponClass::SMG: return 400.f;
	case EZSWeaponClass::Shotgun: return 400.f;
	case EZSWeaponClass::Marksman: return 850.f;
	default: return 880.f;
	}
}

void UZSWeaponComponent::TickRounds(float DeltaTime)
{
	const FZSBallistics& Air = FZSBallistics::Get();
	for (int32 i = Rounds.Num() - 1; i >= 0; --i)
	{
		FRound R = MoveTemp(Rounds[i]);   // (a hit can end the mission and with it this list)
		Rounds.RemoveAt(i);
		bool bAlive = R.Gun.IsValid();
		float Left = FMath::Min(DeltaTime, 0.25f);
		while (bAlive && Left > 0.f)
		{
			const float Dt = FMath::Min(Left, 1.f / 120.f);
			Left -= Dt;
			const FVector Move = R.Velocity * Dt;
			R.Velocity += (FVector(0.f, 0.f, -981.f * Air.Drop) + Air.Wind * 100.f * Air.WindGrip) * Dt;
			bAlive = FlyRound(R, Move.GetSafeNormal(), Move.Size());
		}
		if (bAlive) { Rounds.Add(MoveTemp(R)); }
	}
}

FZSBallistics& FZSBallistics::Get()
{
	static FZSBallistics One;
	return One;
}

float FZSBallistics::DropMils(float Metres, float Speed) const
{
	const float T = FlightTime(Metres, Speed), T0 = FlightTime(ZeroMetres, Speed);
	// (Thrown up at 4.9 T0 metres a second, pulled down at 9.81 each second.)
	return bFly && Metres > 1.f ? (0.5f * 9.81f * Drop * T * T - 0.5f * 9.81f * Drop * T0 * T) / Metres * 1000.f : 0.f;
}

float FZSBallistics::DriftMils(float Metres, float Speed, const FVector& Dir) const
{
	const float T = FlightTime(Metres, Speed);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir.GetSafeNormal2D());
	return bFly && Metres > 1.f ? 0.5f * WindGrip * FVector::DotProduct(Wind, Right) * T * T / Metres * 1000.f : 0.f;
}

bool UZSWeaponComponent::FlyRound(FRound& R, const FVector& Direction, float Distance)
{
	UWorld* World = GetWorld();
	AZSPlayerCharacter* Char = GetCharacter();
	AZSWeaponBase* W = R.Gun.Get();
	if (!World || !Char || !W) { return false; }
	const FZSWeaponStats& S = W->Stats;
	FCollisionQueryParams& Params = R.Params;
	const int32 DebugMode = CVarZSShowImpacts.GetValueOnGameThread();
	FVector& SegmentStart = R.At;
	float& Travelled = R.Travelled;
	float& Damage = R.Damage;
	float& DepthLeft = R.DepthLeft;
	int32& Penetrations = R.Penetrations;
	TArray<AActor*>& Passed = R.Passed;   // bodies the bullet already went through
	const float Until = FMath::Min(S.MaxRange, Travelled + Distance);

	while (Travelled < Until)
	{
		const FVector End = SegmentStart + Direction * (Until - Travelled);
		FHitResult Hit;
		bool bHit = World->LineTraceSingleByChannel(Hit, SegmentStart, End, ZS_TRACE_WEAPON, Params);
		if (bHit)
		{
			// The physics bodies are rough boxes around the zombie: when one is hit and the ray also crosses the drawn mesh,
			// use the exact spot and body part on the mesh (blood and wounds land where the bullet visibly went in).
			// A ray that touches a physics body but misses the drawn body passes by (no hits on thin air).
			if (AZSZombieBase* PZ = Cast<AZSZombieBase>(Hit.GetActor()); PZ && !PZ->IsDead())
			{
				FHitResult Exact;
				bool bMeshAvailable = false;
				const FVector MeshEnd = Hit.ImpactPoint + Direction * 120.f;   // not past whatever stands just behind the body
				if (PZ->TraceMesh(SegmentStart, MeshEnd, Exact, &bMeshAvailable))
				{
					Exact.Distance = FVector::Dist(SegmentStart, Exact.ImpactPoint);
					Hit = Exact;
				}
				else if (bMeshAvailable)
				{
					Params.AddIgnoredActor(PZ);
					Passed.Add(PZ);
					continue;   // trace this segment again without it
				}
			}
		}
		FHitResult BodyHit;
		if (TraceZombieBodies(World, SegmentStart, Direction, bHit ? Hit.Distance : (Until - Travelled), bHit ? Hit.GetActor() : nullptr, Passed, BodyHit))
		{
			if (CVarZSLogHits.GetValueOnGameThread())
			{
				UE_LOG(LogZS, Warning, TEXT("Skeleton hit %s bone %s (physics trace: %s)"), *GetNameSafe(BodyHit.GetActor()), *BodyHit.BoneName.ToString(),
					bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("nothing"));
			}
			Hit = BodyHit;
			bHit = true;
		}
		// The people of the city's streets have no bodies to trace: asked after one by one. The round stays in whoever it meets.
		if (AZSStreetLife* Street = AZSStreetLife::Get(World))
		{
			int32 Who = INDEX_NONE;
			FHitResult Passer;
			const AZSGameMode_Raid* Judge = World->GetAuthGameMode<AZSGameMode_Raid>();
			while (Street->TraceBody(SegmentStart, Direction, bHit ? Hit.Distance : (Until - Travelled), Passer, Who, &R.PassedInStreet))
			{
				if (!Judge || R.PassedInStreet.Num() > 12 || !Judge->RoundGoesBy(SegmentStart - Direction * Travelled, Direction, Travelled + Passer.Distance))
				{
					Street->Strike(Who, Direction, Char->GetController(), W);
					return false;
				}
				R.PassedInStreet.Add(Who);      // (it was for the man with the rifle: it goes by, and this one throws himself down)
				Street->GetLow(Who, 9.f);
			}
		}
		if (!bHit)
		{
			if (DebugMode >= 2)
			{
				DrawDebugLine(World, SegmentStart, End, FColor::Yellow, false, 0.05f, 0, 0.5f);
			}
			SegmentStart = End;
			Travelled = Until;
			return Until < S.MaxRange;
		}

		Travelled += Hit.Distance;
		if (CVarZSLogHits.GetValueOnGameThread())
		{
			UE_LOG(LogZS, Warning, TEXT("Bullet hit %s / %s bone %s at %.0f cm"), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), *Hit.BoneName.ToString(), Travelled);
		}
		if (DebugMode >= 2)
		{
			DrawDebugLine(World, SegmentStart, Hit.ImpactPoint, FColor::Yellow, false, 0.05f, 0, 0.5f);
		}

		// Range falloff on total distance from the eye.
		const float FalloffAlpha = FMath::GetMappedRangeValueClamped(FVector2D(S.FalloffStart, FMath::Max(S.FalloffEnd, S.FalloffStart + 1.f)), FVector2D(0.f, 1.f), Travelled);
		const float RangeMultiplier = FMath::Lerp(1.f, S.MinDamageMultiplier, FalloffAlpha);

		AActor* HitActor = Hit.GetActor();
		UZSHealthComponent* Health = UZSHealthComponent::FindOn(HitActor);

		if (AZSSealAnimal* Beast = Cast<AZSSealAnimal>(HitActor))
		{
			// The village's goats, dogs and hens: no mark and no credit for it, but it does not go through them like air.
			Beast->Struck(Direction);
			if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>()) { FX->SpawnHitBlood(Hit.ImpactPoint, Direction, 0.6f); }
			return false;
		}
		if (const AZSRaidSoldier* Mate = Cast<AZSRaidSoldier>(HitActor); Mate && Mate->Team == EZSRaidTeam::Seal)
		{
			// The SEAL mission: a round of yours that hits one of your own men stops in him and hurts him
			// (zs.Raid.FriendlyFire of its damage: his TakeDamage takes the share and he tells you). No hit marker and
			// no kill credit. With friendly fire off, or a man already lying wounded, the round is not his to stop: it
			// carries on to whoever is behind him.
			if (AZSGameMode_Raid::FriendlyFireScale() > 0.f && Mate->IsFit())
			{
				const_cast<AZSRaidSoldier*>(Mate)->RoundIncoming = S.PelletCount > 1 ? 2 : 1;
				UGameplayStatics::ApplyPointDamage(HitActor, Damage * RangeMultiplier, Direction, Hit, GetPC(), W, UDamageType::StaticClass());
				return false;
			}
			Params.AddIgnoredActor(HitActor);
			Passed.Add(HitActor);
			SegmentStart = Hit.ImpactPoint + Direction * 1.f;
			continue;
		}
		if (AZSRaidCivilian* Bystander = Cast<AZSRaidCivilian>(HitActor))
		{
			const AZSGameMode_Raid* Judge = World->GetAuthGameMode<AZSGameMode_Raid>();
			if (Judge && Bystander->IsAlive() && !Bystander->bCaptive && !Judge->IsQuarry(Bystander) && Judge->RoundGoesBy(Hit.ImpactPoint - Direction * Travelled, Direction, Travelled))
			{
				Bystander->GetLow();
				Params.AddIgnoredActor(HitActor);
				Passed.Add(HitActor);
				SegmentStart = Hit.ImpactPoint + Direction * 1.f;
				continue;
			}
		}
		if (Health && Health->IsDead() && HitActor->IsA<AZSZombieBase>())
		{
			// A corpse (or a body still falling): a splash of blood, and the bullet carries on at full strength. Corpses
			// used to cost a penetration and 40% damage, so a pile of bodies could swallow shots at the live zombie behind.
			if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
			{
				FX->SpawnHitBlood(Hit.ImpactPoint, Direction, 0.5f);
			}
			Cast<AZSZombieBase>(HitActor)->OnCorpseShot(Hit, Direction, Damage);
			Params.AddIgnoredActor(HitActor);
			Passed.Add(HitActor);
			SegmentStart = Hit.ImpactPoint + Direction * 1.f;
			continue;
		}
		if (Health)
		{
			// Hit zone from bone name or component tag.
			const FString Bone = Hit.BoneName.ToString().ToLower();
			const UPrimitiveComponent* Comp = Hit.GetComponent();
			const bool bHead = Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck")) || (Comp && Comp->ComponentHasTag(TEXT("Head")));
			const bool bLimb = !bHead && (Bone.Contains(TEXT("arm")) || Bone.Contains(TEXT("hand")) || Bone.Contains(TEXT("thigh")) ||
				Bone.Contains(TEXT("calf")) || Bone.Contains(TEXT("foot")) || (Comp && Comp->ComponentHasTag(TEXT("Limb"))));
			const float ZoneMultiplier = bHead ? S.HeadshotMultiplier : (bLimb ? S.LimbMultiplier : 1.f);
			const float Final = Damage * RangeMultiplier * ZoneMultiplier;

			const bool bWasAlive = !Health->IsDead();
			if (AZSRaidSoldier* RaidMan = Cast<AZSRaidSoldier>(HitActor))
			{
				// (The SEAL mission's count of rounds on target, and its floor under a rifle round's damage.)
				RaidMan->RoundIncoming = S.PelletCount > 1 ? 2 : 1;
			}
			// (Round 4: the blood his hit spills knows the bone, the round's weight and a head shot.)
			UZSBloodSubsystem* BloodFX = World->GetSubsystem<UZSBloodSubsystem>();
			if (BloodFX)
			{
				BloodFX->NoteRound(HitActor, Hit.BoneName, Hit.ImpactPoint, Direction, Final, bHead);
			}
			UGameplayStatics::ApplyPointDamage(HitActor, Final, Direction, Hit, GetPC(), W, UDamageType::StaticClass());
			if (!bWasAlive && BloodFX && Cast<AZSRaidSoldier>(HitActor))
			{
				// A body on the ground still bleeds where it is shot (it takes no more damage, so nothing else would).
				BloodFX->SpawnHitBlood(Hit.ImpactPoint, Direction, 0.7f);
			}

			if (bWasAlive && W->IsForged())
			{
				ZSForgedRounds::OnHit(W, HitActor, Hit.ImpactPoint, Final, GetPC());
			}
			else if (bWasAlive && S.bIncendiary)
			{
				ZSForgedRounds::OnIncendiaryHit(W, HitActor, Hit.ImpactPoint, GetPC());
			}
			// (No hit marker, kill sound or kill feel for a round into a civilian: nothing about it should feel like a score.)
			if (bWasAlive && !Cast<AZSRaidCivilian>(HitActor))
			{
				FZSHitInfo Info;
				Info.Location = Hit.ImpactPoint;
				const AZSZombieBase* ShotZombie = Cast<AZSZombieBase>(HitActor);
				Info.bExposed = ShotZombie && ShotZombie->bLastHitExposed;
				Info.Damage = Final * (Info.bExposed ? 1.5f : 1.f);
				Info.bHeadshot = bHead;
				Info.bKill = Health->IsDead();
				Info.Time = World->GetTimeSeconds();
				RecentHits.Add(Info);
				LastHitTime = Info.Time;
				OnWeaponHit.Broadcast(Info);
				Rumble(Info.bKill ? 0.6f : 0.25f, Info.bKill ? 0.15f : 0.06f);
				++RoundsIn;
				PlayHitConfirm(Info.bKill, bHead);
				if (Info.bKill) { AwardWeaponKill(W, bHead); KillFeel(HitActor, Direction, bHead); }
			}

			// Bullets pass through bodies (zombie piles), losing damage.
			Params.AddIgnoredActor(HitActor);
			Passed.Add(HitActor);
			SegmentStart = Hit.ImpactPoint + Direction * 1.f;
			Damage *= S.PenetrationDamageMultiplier;
			if (++Penetrations > S.MaxPenetrations)
			{
				return false;
			}
			continue;
		}

		if (DebugMode >= 1)
		{
			DrawDebugPoint(World, Hit.ImpactPoint, 6.f, FColor(255, 180, 40), false, 2.5f);
		}
		if (CVarZSLogBlocked.GetValueOnGameThread())
		{
			FHitResult Behind;
			if (TraceZombieBodies(World, Hit.ImpactPoint, Direction, 2500.f, nullptr, Passed, Behind))
			{
				const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(Hit.GetComponent());
				UE_LOG(LogZS, Warning, TEXT("Blocked shot: %s / %s (%s) at %.0f cm stopped a bullet %.0f cm short of %s bone %s"),
					*GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), SM ? *GetNameSafe(SM->GetStaticMesh()) : TEXT("-"),
					Travelled, Behind.Distance, *GetNameSafe(Behind.GetActor()), *Behind.BoneName.ToString());
			}
		}
		if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
		{
			FX->SpawnImpact(Hit, Direction, Penetrations == 0);
		}
		if (HitActor && HitActor->ActorHasTag(TEXT("ZSShootable")))
		{
			UGameplayStatics::ApplyPointDamage(HitActor, Damage * RangeMultiplier, Direction, Hit, GetPC(), W, UDamageType::StaticClass());
			return false;
		}

		// World geometry: measure thickness by tracing back from the far side.
		if (Penetrations >= S.MaxPenetrations || DepthLeft <= 0.f || !Hit.GetComponent())
		{
			return false;
		}
		const FVector BackStart = Hit.ImpactPoint + Direction * DepthLeft;
		FHitResult Exit;
		FCollisionQueryParams BackParams(SCENE_QUERY_STAT(ZSWeaponExit), true);
		if (!Hit.GetComponent()->LineTraceComponent(Exit, BackStart, Hit.ImpactPoint + Direction * 0.1f, BackParams))
		{
			return false;   // thicker than what's left
		}
		const float Thickness = FVector::Dist(Hit.ImpactPoint, Exit.ImpactPoint);
		DepthLeft -= Thickness;
		Damage *= S.PenetrationDamageMultiplier;
		++Penetrations;
		Travelled += Thickness;
		SegmentStart = Exit.ImpactPoint + Direction * 0.5f;
		if (DebugMode >= 1)
		{
			DrawDebugPoint(World, Exit.ImpactPoint, 5.f, FColor(120, 200, 255), false, 2.5f);
		}
	}
	return Until < S.MaxRange;
}

// ---- Spread ---------------------------------------------------------------------------------

void UZSWeaponComponent::UpdateSpread(float DeltaTime)
{
	const AZSWeaponBase* W = GetCurrentWeapon();
	const AZSPlayerCharacter* Char = GetCharacter();
	const UZSMovementComponent* Move = Char->GetZSMovement();
	const FZSWeaponStats& S = W->Stats;

	if (TimeSinceLastShot > 0.05f)
	{
		Bloom = FMath::Max(0.f, Bloom - S.BloomRecovery * DeltaTime);
	}

	const float SpeedAlpha = Move ? FMath::Clamp(Move->Velocity.Size2D() / FMath::Max(Move->JogSpeed, 1.f), 0.f, 1.f) : 0.f;
	const bool bAir = Move && Move->IsFalling() && !Move->IsWallRunning();
	const float Base = FMath::Lerp(S.HipSpread, S.ADSSpread, ADSAlpha);
	// (The missions: down the sights the round goes where the dot is. The kick moves the gun, and that is seen; a scatter on top of it that
	// nobody sees put the sixth round of a burst a metre and a half off the dot at 100 m. The owner, 2 January: "making sure we can hit people downrange".)
	const bool bTrue = Char->IsRaid();
	const float MoveTerm = S.MoveSpread * SpeedAlpha * FMath::Lerp(1.f, bTrue ? 0.08f : 0.25f, ADSAlpha);
	const float AirTerm = bAir ? S.AirSpread * FMath::Lerp(1.f, 0.4f, ADSAlpha) : 0.f;
	const float BloomTerm = Bloom * FMath::Lerp(1.f, bTrue ? 0.04f : 0.35f, ADSAlpha);
	const float Target = Base + MoveTerm + AirTerm + BloomTerm;
	CurrentSpread = FMath::FInterpTo(CurrentSpread, Target, DeltaTime, 18.f);
}

// ---- Recoil ---------------------------------------------------------------------------------

static TAutoConsoleVariable<float> CVarZSAimSway(TEXT("zs.AimSway"), 1.f,
	TEXT("Scales how much the sights drift while aimed (more when winded). 0 = rock steady."));

static TAutoConsoleVariable<float> CVarZSOpticSway(TEXT("zs.Optic.Sway"), 0.1f,
	TEXT("Round 5: degrees the aim drifts at rest with the eye in a mounted 3D scope, on top of the usual sway (a rifle held standing never sits still; at x4 it shows a few pixels each way - holding the breath takes it to a tenth). 0 = the usual sway only."));

bool UZSWeaponComponent::CanHoldBreath() const
{
	const AZSPlayerCharacter* Char = GetCharacter();
	const AZSWeaponBase* W = GetCurrentWeapon();
	const UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
	// (In the sight view only on a high-power scope - or, round 5, with the eye in a mounted 3D scope: on any other gun the
	// sprint key still sprints out of it.)
	const bool bInScope = W && (W->IsScopedView() || (W->Stats.OpticPower > 0.f && SightAlpha > 0.8f));
	return W && (bADSHeld || (bSightView && bInScope)) && ADSAlpha > 0.6f && State != EZSWeaponState::Reloading && BreathLockout <= 0.f
		&& (!Move || Move->GetExertion() < 0.85f) && (bInScope || AimSwayAmp > 0.09f);
}

void UZSWeaponComponent::UpdateAimSway(float DeltaTime)
{
	const AZSPlayerCharacter* Char = GetCharacter();
	const AZSWeaponBase* W = GetCurrentWeapon();
	const UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
	const float Exertion = Move ? Move->GetExertion() : 0.f;
	const bool bAimed = ADSAlpha > 0.6f && State != EZSWeaponState::Reloading;

	// Breath: held while the key is down and there is air left; run dry and you gasp for three seconds, sights swinging.
	if (!bAimed) { bBreathInput = false; }
	BreathLockout = FMath::Max(0.f, BreathLockout - DeltaTime);
	bHoldingBreath = bAimed && bBreathInput && BreathLockout <= 0.f && Exertion < 0.85f;
	if (bHoldingBreath)
	{
		BreathHeld += DeltaTime * FMath::Lerp(1.f, 2.2f, Exertion);   // winded lungs empty faster
		if (BreathHeld >= HoldBreathTime)
		{
			BreathLockout = 3.f;
			bHoldingBreath = false;
			bBreathInput = false;
		}
	}
	else
	{
		BreathHeld = FMath::Max(0.f, BreathHeld - DeltaTime * 1.1f);
	}

	// The drift, in degrees of real aim (so it matters at range, not only on screen): scaled by the sight's zoom so it
	// looks the same through any optic, a little more through a scope.
	const float Master = FMath::Clamp(CVarZSAimSway.GetValueOnGameThread(), 0.f, 3.f);
	const float Zoom = W ? FMath::Clamp(W->Stats.ADSFOVMultiplier, 0.2f, 1.f) : 1.f;
	// (Open sights top out near 0.3 degrees - a head at 20 m, not at 10; a scope shows it half as much again.)
	// (Round 5: the eye in a mounted 3D scope counts as a scope - its picture shows the drift at the scope's power.)
	const bool bScoped = W && (W->IsScopedView() || (W->Stats.OpticPower > 0.f && SightAlpha > 0.8f));
	float Amp = (0.05f + (bScoped ? 0.85f : 0.38f) * FMath::Pow(Exertion, 1.3f)) * Zoom;
	if (W && W->Stats.OpticPower > 0.f && SightAlpha > 0.8f)
	{
		Amp += FMath::Clamp(CVarZSOpticSway.GetValueOnGameThread(), 0.f, 0.5f);
	}
	Amp *= bHoldingBreath ? 0.1f : (BreathLockout > 0.f ? 1.6f : 1.f);
	Amp *= ADSAlpha * Master * (IsUsingGamepad() ? 0.6f : 1.f);
	AimSwayAmp = FMath::FInterpTo(AimSwayAmp, Amp, DeltaTime, 4.f);
	AimSwayPhase = FMath::Fmod(AimSwayPhase + DeltaTime * 2.f * PI * FMath::Lerp(0.32f, 0.7f, Exertion), 4.f * PI);
	const FRotator Target(FMath::Sin(AimSwayPhase * 2.f) * 0.55f * AimSwayAmp, FMath::Sin(AimSwayPhase) * AimSwayAmp, 0.f);
	const FRotator Delta = Target - AimSwayApplied;
	if (!Delta.IsNearlyZero(0.00005f))
	{
		// (Booked as applied only when it is, and only as far as the pitch limits let it go: no creep off a limit.)
		const FRotator Before = GetPC()->GetControlRotation();
		ApplyControlDelta(FRotator(Delta.Pitch, Delta.Yaw, 0.f));
		const FRotator After = GetPC()->GetControlRotation();
		AimSwayApplied.Pitch += FMath::FindDeltaAngleDegrees(Before.Pitch, After.Pitch);
		AimSwayApplied.Yaw += FMath::FindDeltaAngleDegrees(Before.Yaw, After.Yaw);
	}
}

void UZSWeaponComponent::UpdateRecoil(float DeltaTime, const FRotator& PlayerLookDelta)
{
	const FZSWeaponStats& S = GetCurrentWeapon()->Stats;

	// Player pulling against the recoil cancels it (so it won't "recover" past where they aimed).
	if (RecoilOffset.Y > 0.f && PlayerLookDelta.Pitch < 0.f)
	{
		RecoilOffset.Y = FMath::Max(0.f, RecoilOffset.Y + PlayerLookDelta.Pitch);
	}
	if (!FMath::IsNearlyZero(RecoilOffset.X) && FMath::Sign(PlayerLookDelta.Yaw) == -FMath::Sign(RecoilOffset.X))
	{
		RecoilOffset.X = FMath::Sign(RecoilOffset.X) * FMath::Max(0.f, FMath::Abs(RecoilOffset.X) - FMath::Abs(PlayerLookDelta.Yaw));
	}

	// Apply pending kick quickly.
	if (!PendingRecoil.IsNearlyZero(0.001f))
	{
		const FVector2D Apply = PendingRecoil * FMath::Min(1.f, S.RecoilApplySpeed * DeltaTime);
		PendingRecoil -= Apply;
		RecoilOffset += Apply;
		RecoilPeak.X = FMath::Abs(RecoilOffset.X) > FMath::Abs(RecoilPeak.X) ? RecoilOffset.X : RecoilPeak.X;
		RecoilPeak.Y = FMath::Max(RecoilPeak.Y, RecoilOffset.Y);
		ApplyControlDelta(FRotator(Apply.Y, Apply.X, 0.f));
		return;
	}

	// Recover after the player stops firing.
	if (TimeSinceLastShot < S.RecoilRecoveryDelay || RecoilOffset.IsNearlyZero(0.001f))
	{
		return;
	}
	// (Round 6, down the sights: more of the climb comes back - the post returns to the mark it left, zs.Aim.IronReturn.)
	const float ReturnShare = FMath::Lerp(S.RecoilRecoveryFraction, 1.f, FMath::Clamp(CVarZSAimIronReturn.GetValueOnGameThread(), 0.f, 1.f) * EaseInOut(SightAlpha));
	const float Floor = RecoilPeak.Y * (1.f - ReturnShare);
	float StepPitch = FMath::Min(S.RecoilRecoveryRate * DeltaTime, FMath::Max(0.f, RecoilOffset.Y - Floor));
	float StepYaw = FMath::Sign(RecoilOffset.X) * FMath::Min(S.RecoilRecoveryRate * 0.5f * DeltaTime, FMath::Abs(RecoilOffset.X));
	if (CVarZSGunFeel.GetValueOnGameThread() != 0)
	{
		// Round 4: the aim eases back - quick at first, settling gently onto the mark (a shoulder letting the gun come
		// down), not at an even speed that stops dead.
		const float Excess = FMath::Max(0.f, RecoilOffset.Y - Floor);
		const float Ease = 1.f - FMath::Exp(-DeltaTime * S.RecoilRecoveryRate * 0.55f);
		StepPitch = FMath::Min(Excess, FMath::Max(Excess * Ease, S.RecoilRecoveryRate * 0.12f * DeltaTime));
		const float YawLeft = FMath::Abs(RecoilOffset.X);
		StepYaw = FMath::Sign(RecoilOffset.X) * FMath::Min(YawLeft, FMath::Max(YawLeft * Ease * 0.8f, S.RecoilRecoveryRate * 0.06f * DeltaTime));
	}
	RecoilOffset.Y -= StepPitch;
	RecoilOffset.X -= StepYaw;
	ApplyControlDelta(FRotator(-StepPitch, -StepYaw, 0.f));

	if (StepPitch <= KINDA_SMALL_NUMBER && FMath::Abs(StepYaw) <= KINDA_SMALL_NUMBER)
	{
		RecoilOffset = FVector2D::ZeroVector;
		RecoilPeak = FVector2D::ZeroVector;
	}
}

// ---- Aim assist -----------------------------------------------------------------------------

bool UZSWeaponComponent::IsUsingGamepad() const
{
	if (const APlayerController* PC = GetPC())
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (const UCommonInputSubsystem* Input = LP->GetSubsystem<UCommonInputSubsystem>())
			{
				return Input->GetCurrentInputType() == ECommonInputType::Gamepad;
			}
		}
	}
	return false;
}

bool UZSWeaponComponent::FindAimAssistTarget(FVector& OutPoint, float& OutAngle, float& OutCone) const
{
	UWorld* World = GetWorld();
	UZSAimAssistSubsystem* Registry = World ? World->GetSubsystem<UZSAimAssistSubsystem>() : nullptr;
	const AZSPlayerCharacter* Char = GetCharacter();
	if (!Registry || !Char)
	{
		return false;
	}

	const FVector Eye = Char->GetFirstPersonCamera()->GetComponentLocation();
	const FVector Forward = GetPC()->GetControlRotation().Vector();
	const float BaseAngle = FMath::Lerp(AssistAngleHip, AssistAngleADS, ADSAlpha);

	float BestScore = 1.f;
	bool bFound = false;
	for (const FZSAimTarget& T : Registry->GetTargets())
	{
		if (const UZSHealthComponent* H = UZSHealthComponent::FindOn(T.Actor.Get()); H && H->IsDead())
		{
			continue;
		}
		// Prefer the head in ADS when it is close to the reticle; otherwise centre mass.
		USceneComponent* Points[2] = { T.Head.Get(), T.Body.Get() };
		for (USceneComponent* P : Points)
		{
			if (!P)
			{
				continue;
			}
			const FVector ToPoint = P->GetComponentLocation() - Eye;
			const float Dist = ToPoint.Size();
			if (Dist > AssistMaxRange || Dist < 50.f)
			{
				continue;
			}
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, ToPoint / Dist), -1.f, 1.f)));
			const float Cone = BaseAngle + FMath::RadiansToDegrees(FMath::Atan(T.Radius / Dist));
			const float Score = Angle / Cone;
			if (Score >= BestScore)
			{
				continue;
			}
			// Line of sight.
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSAimAssist), false, Char);
			if (World->LineTraceSingleByChannel(Hit, Eye, P->GetComponentLocation(), ZS_TRACE_WEAPON, Params) && Hit.GetActor() != T.Actor.Get())
			{
				continue;
			}
			BestScore = Score;
			OutPoint = P->GetComponentLocation();
			OutAngle = Angle;
			OutCone = Cone;
			bFound = true;
		}
	}
	return bFound;
}

void UZSWeaponComponent::UpdateAimAssist(float DeltaTime, const FRotator& PlayerLookDelta)
{
	FrictionScale = 1.f;

	// ADS snap plays out over SnapTime.
	if (SnapTimeLeft > 0.f)
	{
		const float Step = FMath::Min(DeltaTime, SnapTimeLeft) / FMath::Max(SnapTimeLeft, KINDA_SMALL_NUMBER);
		const FRotator Apply = SnapRemaining * Step;
		SnapRemaining -= Apply;
		SnapTimeLeft -= DeltaTime;
		ApplyControlDelta(Apply);
	}

	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	if (!Settings->bAimAssist || Settings->AimAssistStrength <= 0.f || !IsUsingGamepad())
	{
		return;
	}

	FVector Point; float Angle, Cone;
	if (!FindAimAssistTarget(Point, Angle, Cone))
	{
		return;
	}
	const float Strength = FMath::Clamp(Settings->AimAssistStrength, 0.f, 1.5f);
	const float Closeness = 1.f - FMath::Clamp(Angle / Cone, 0.f, 1.f);

	// Friction: slow the stick near the target.
	FrictionScale = 1.f - FrictionStrength * Strength * Closeness;

	// Tracking: only while the player is actively moving or aiming, never on its own.
	const AZSPlayerCharacter* Char = GetCharacter();
	const bool bPlayerActive = !PlayerLookDelta.IsNearlyZero(0.01f) || Char->GetVelocity().Size2D() > 50.f;
	if (!bPlayerActive)
	{
		return;
	}
	const FVector Eye = Char->GetFirstPersonCamera()->GetComponentLocation();
	const FRotator Want = (Point - Eye).Rotation();
	const FRotator Have = GetPC()->GetControlRotation();
	const FRotator Error(FMath::FindDeltaAngleDegrees(Have.Pitch, Want.Pitch), FMath::FindDeltaAngleDegrees(Have.Yaw, Want.Yaw), 0.f);
	const float Rate = FMath::Lerp(TrackingRateHip, TrackingRateADS, ADSAlpha) * Strength * Closeness;
	ApplyControlDelta(Error * FMath::Min(1.f, Rate * DeltaTime));
}

// ---- View model -----------------------------------------------------------------------------

bool UZSWeaponComponent::HoldOnBody(float Aim, FTransform& OutWeaponToWorld)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	USkeletalMeshComponent* Body = Char ? Char->GetMesh() : nullptr;
	UZSPlayerBodyAnimInstance* BodyAnim = Char ? Char->GetBodyAnim() : nullptr;
	if (!W || !BodyAnim || !GetPC() || !W->HasHoldBars() || W->Stats.WeaponClass == EZSWeaponClass::Pistol || !Body->DoesSocketExist(TEXT("head")))
	{
		return false;
	}
	auto Numbers = [](const TAutoConsoleVariable<FString>& Var, float* Out, int32 Num)
	{
		TArray<FString> Parts;
		Var.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < Num && i < Parts.Num(); ++i) { Out[i] = FCString::Atof(*Parts[i]); }
	};
	const float Yaw = Char->GetActorRotation().Yaw;
	const FRotator BodyYaw(0.f, Yaw, 0.f);
	const FRotator AimRot = GetPC()->GetControlRotation();
	const FVector Head = Body->GetSocketLocation(TEXT("head"));
	Aim = FMath::Clamp(Aim, 0.f, 1.f);
	float LR[6] = { 4.f, 12.f, -36.f, 8.f, -25.f, -5.f }, SP[6] = { 6.f, 12.f, -34.f, 10.f, -30.f, -10.f }, Sh[3] = { 7.f, 5.f, 3.f };
	Numbers(CVarZSLowReady, LR, 6);
	Numbers(CVarZSHoldSprint, SP, 6);
	Numbers(CVarZSAimShoulder, Sh, 3);
	W->BeginOutsideHold();
	float PeriodSP[6] = {};
	if (ZSPeriodCarry(W, Body, Yaw, BodyAnim->GetCrouchAlpha(), LR, PeriodSP))
	{
		for (int32 i = 0; i < 6; ++i) { SP[i] = PeriodSP[i]; }
	}
	FVector Local = FMath::Lerp(FVector(LR[0], LR[1], LR[2]), FVector(Sh[0] + W->Stats.TPCheekFwd, Sh[1], Sh[2] + W->Stats.TPCheekUp), Aim);
	float Lean = 0.f;
	ZSHoldR6Stance(W, Body, Yaw, AimRot, Aim, W->Stats.WeaponClass == EZSWeaponClass::LMG ? Aim * (1.f - BodyAnim->GetProneAlpha()) : 0.f, SprintAlpha, Local, Lean);
	const float Run = SprintAlpha * (1.f - Aim);
	Local = FMath::Lerp(Local, FVector(SP[0], SP[1], SP[2]), Run);
	FQuat Q = FQuat::Slerp(FRotator(LR[3], Yaw + LR[4], LR[5]).Quaternion(), AimRot.Quaternion(), Aim);
	Q = FQuat::Slerp(Q, FRotator(SP[3], Yaw + SP[4], SP[5]).Quaternion(), Run);
	const FVector Anchor = Head + BodyYaw.RotateVector(Local);
	OutWeaponToWorld = FTransform(Q, Anchor - Q.RotateVector(W->TPEyeAnchor));
	FZSBodyHandIK IK;
	W->FillBodyHandIK(IK, OutWeaponToWorld, Body->GetComponentTransform(), BodyAnim->GetHandLength(), FMath::Clamp((Aim - 0.4f) / 0.4f, 0.f, 1.f));
	// (A little forward from the hips, the head kept level: under his jump pack and on landing he stood tipped back.)
	IK.ForwardLean = Lean + 8.f * (1.f - Aim) * (1.f - SprintAlpha) * (1.f - BodyAnim->GetProneAlpha());
	IK.RightAlpha = 1.f;
	IK.LeftAlpha = 1.f - BodyAnim->GetLeftHandFree();
	BodyAnim->SetHandIK(IK);
	W->EndOutsideHold();
	return true;
}

void UZSWeaponComponent::UpdateViewModel(float DeltaTime, const FRotator& PlayerLookDelta)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	// (Last frame's eye stays valid while this frame's is worked out: the aim point below rays from it. Cleared on the
	// ways out that hold no gun in third person.)
	if (Char && Char->IsFirstPerson())
	{
		bSightEyeValid = false;
		UpdateViewModelFP(DeltaTime, PlayerLookDelta);
		return;
	}
	USkeletalMeshComponent* Body = Char ? Char->GetMesh() : nullptr;
	if (!ViewModelRoot || !W || !Body || !Body->GetSkinnedAsset())
	{
		bSightEyeValid = false;
		return;
	}
	if (!W->bThirdPersonReady)
	{
		W->PrepareThirdPerson();
	}
	const FZSWeaponStats& S = W->Stats;
	const float AdsEase = EaseInOut(ADSAlpha);
	const float Aim = Char->GetAimAlpha();
	const UZSCoverComponent* Cover = Char->GetCover();
	// Left shoulder in the mission: left-handed. Everything below is worked out right-handed (toward the mirror image of
	// the target), then the gun is placed at the mirror of that hold and the body's finished pose is mirrored with it.
	{
		const bool bWantLefty = Char->IsRaid() && !Char->IsRightShoulder() && CVarZSRaidLefty.GetValueOnGameThread() != 0;
		LeftyAlpha = FMath::FInterpConstantTo(LeftyAlpha, bWantLefty ? 1.f : 0.f, DeltaTime, 1.f / FMath::Max(CVarZSRaidLeftyTime.GetValueOnGameThread(), 0.05f));
	}
	const float Lefty = EaseInOut(LeftyAlpha);
	const FTransform BodyMirrorXf = Body->GetComponentTransform();
	const FVector MirrorN = BodyMirrorXf.GetUnitAxis(CVarZSRaidLeftyAxis.GetValueOnGameThread() == 2 ? EAxis::Y : (CVarZSRaidLeftyAxis.GetValueOnGameThread() == 3 ? EAxis::Z : EAxis::X));
	const FVector MirrorO = BodyMirrorXf.GetLocation();
	auto MirrorPoint = [&MirrorN, &MirrorO](const FVector& P) { return P - 2.f * FVector::DotProduct(P - MirrorO, MirrorN) * MirrorN; };
	auto MirrorDir = [&MirrorN](const FVector& V) { return V - 2.f * FVector::DotProduct(V, MirrorN) * MirrorN; };
	const UZSMovementComponent* Move = Char->GetZSMovement();
	const float Comfort = FMath::Clamp(UZSGameUserSettings::Get()->CameraEffectsScale, 0.f, 1.f);

	// ---- Where the gun sits: the cheek weld (weapon-space TPEyeAnchor) goes to a point by the head, in the body's frame ----
	const FRotator BodyYaw(0.f, Char->GetActorRotation().Yaw, 0.f);
	const FVector Head = Body->DoesSocketExist(TEXT("head")) ? Body->GetSocketLocation(TEXT("head")) : Char->GetActorLocation() + FVector(0.f, 0.f, 70.f);
	// (A pistol's anchor is its sight picture, about 40 cm out along the slide: at its low ready, both hands hold it
	// low in front of the chest, muzzle down and ahead.)
	const bool bPistol = S.WeaponClass == EZSWeaponClass::Pistol;
	// (The long guns' low ready is zs.Hold.LowReady: six numbers, the place then the angles.)
	float LR[6] = { 4.f, 15.f, -30.f, -34.f, 12.f, -6.f };
	{
		TArray<FString> Parts;
		CVarZSLowReady.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);   // (spaces, commas or underscores: the console keeps only the first word of a list)
		for (int32 i = 0; i < 6 && i < Parts.Num(); ++i) { LR[i] = FCString::Atof(*Parts[i]); }
	}
	// (zs.Hold.Period 1, round 4: the period carry measured off the Blender reference - the grip placed from the pelvis by
	// kind of gun, so the butt is by the right hip on every gun whatever its length; crouched and sprinting included.)
	float PeriodSP[6] = {};
	const bool bPeriod = ZSPeriodCarry(W, Body, BodyYaw.Yaw, Char->GetBodyAnim() ? Char->GetBodyAnim()->GetCrouchAlpha() : 0.f, LR, PeriodSP);
	const FVector Relaxed = bPistol && !bPeriod ? FVector(2.f, 5.f, -13.f) : FVector(LR[0], LR[1], LR[2]);     // low ready
	const FVector Ready(14.f, 11.f, -17.f);       // up and pointed, hip fire
	// (Cheek on the stock, aiming: 4 cm higher than it was, the sights at the eye and not at the chin - and the head
	// comes over and down onto the comb, zs.Aim.Cheek.)
	// (A Fable review, 20 Dec: still no cheek weld - the gun under the chin and right of the face, the head bowed down to
	// it. Up 6 cm and 2 in: the sight line at the right eye; zs.Aim.Shoulder.)
	FVector Shouldered(7.f, 5.f, 3.f);
	{
		TArray<FString> Parts;
		CVarZSAimShoulder.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < 3 && i < Parts.Num(); ++i) { Shouldered[i] = FMath::Clamp(FCString::Atof(*Parts[i]), -40.f, 40.f); }
		Shouldered.Z += S.TPCheekUp;
		Shouldered.X += S.TPCheekFwd;
	}
	FVector Local = FMath::Lerp(Relaxed, FMath::Lerp(Ready, Shouldered, AdsEase), Aim);
	// Prone: the rifle stays at the shoulder, as the prone clips hold it (a low ready would put it in the dirt).
	const float ProneHold = Char->GetBodyAnim() ? Char->GetBodyAnim()->GetProneAlpha() : 0.f;
	// The MG 42 aimed from the hip, as it was carried in the assault: the stock clamped under the right arm, the gun at
	// the belt and the body over it. Through its sight (the sight view), or lying down, it goes to the shoulder.
	// (A Fable review: shouldered standing, like a rifle, it was the least true hold in the game.)
	const float MGHip = S.WeaponClass == EZSWeaponClass::LMG && !bPistol
		? FMath::Clamp(CVarZSHoldMGHip.GetValueOnGameThread(), 0.f, 1.f) * (1.f - EaseInOut(SightAlpha)) * (1.f - ProneHold) * Aim : 0.f;
	Local = FMath::Lerp(Local, FVector(18.f, 13.f, -44.f), MGHip);
	HipLean = 10.f * MGHip;   // (16 hunched him over the gun with his head down: assault fire was near upright)
	ZSHoldR6Stance(W, Body, BodyYaw.Yaw, GetPC()->GetControlRotation(), Aim, FMath::Max(MGHip, Aim * (1.f - AdsEase) * (1.f - ProneHold)), SprintAlpha, Local, HipLean);   // (holds-r6's one-line hook: the heavy guns at the hip / under the arm, the chest, the lean - ZSWeaponBase.cpp)
	Local = FMath::Lerp(Local, Shouldered, ProneHold);
	// (Crouched, the knee comes up under the gun: zs.Hold.Crouch lifts it and draws it in. The period carry has its own.)
	if (!bPistol && !bPeriod)
	{
		const float CrouchK = (Char->GetBodyAnim() ? Char->GetBodyAnim()->GetCrouchAlpha() : 0.f) * (1.f - Aim) * (1.f - ProneHold);
		if (CrouchK > 0.f)
		{
			TArray<FString> Parts;
			CVarZSHoldCrouch.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
			FVector CR = FVector::ZeroVector;
			for (int32 i = 0; i < 3 && i < Parts.Num(); ++i) { CR[i] = FMath::Clamp(FCString::Atof(*Parts[i]), -40.f, 40.f); }
			Local += CR * CrouchK;
		}
	}
	// (The long guns' sprint carry is zs.Hold.Sprint, read as the low ready is.)
	float SP[6] = { 14.f, 12.f, -38.f, -30.f, 38.f, -24.f };
	{
		TArray<FString> Parts;
		CVarZSHoldSprint.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		for (int32 i = 0; i < 6 && i < Parts.Num(); ++i) { SP[i] = FCString::Atof(*Parts[i]); }
	}
	if (bPeriod)
	{
		for (int32 i = 0; i < 6; ++i) { SP[i] = PeriodSP[i]; }
	}
	Local = FMath::Lerp(Local, bPistol && !bPeriod ? FVector(0.f, 6.f, -16.f) : FVector(SP[0], SP[1], SP[2]), SprintAlpha * (1.f - Aim));
	// Sliding (not aiming): the rifle comes up in front of the chest, muzzle high - kept out of the dirt and ready. Under
	// the sprint's carry it pointed at the ground by the knee.
	{
		const bool bSlideHold = !bPistol && Move && Move->IsSliding() && CVarZSSlidePort.GetValueOnGameThread() > 0.f;
		SlideHold = FMath::FInterpTo(SlideHold, bSlideHold ? 1.f : 0.f, DeltaTime, bSlideHold ? 9.f : 5.f);
	}
	const float SlideK = EaseInOut(SlideHold) * (1.f - Aim);
	Local = FMath::Lerp(Local, FVector(16.f, 8.f, -32.f), SlideK);
	// (Left-handed, the body's pose is already mirrored, so its head is on the left: the right-handed hold is worked out
	// from where the head would be right-handed - its mirror - and the gun mirrored back with it at the end. From the
	// head as it is, the gun was mirrored twice and stayed on the right shoulder.)
	FVector Anchor = FMath::Lerp(Head, MirrorPoint(Head), Lefty) + BodyYaw.RotateVector(Local);

	// Blind fire: held up over the top of low cover, or round the edge of high cover.
	if (Cover && Cover->IsBlindFiring())
	{
		if (Cover->IsLowCover())
		{
			Anchor.Z = FMath::Max(Anchor.Z, Cover->GetCoverTopZ() + 26.f);
			Anchor += BodyYaw.Vector() * 12.f;
		}
		else
		{
			const FVector Right = FRotationMatrix(BodyYaw).GetUnitAxis(EAxis::Y);
			Anchor += Right * Cover->GetEdgeSide() * (Lefty > 0.5f ? -48.f : 48.f);   // (worked out right-handed: mirrored after)
		}
	}

	// ---- Which way it points: at the crosshair's target when up; ahead and down when relaxed ----
	const FVector AimPoint = FMath::Lerp(Char->GetAimPoint(), MirrorPoint(Char->GetAimPoint()), Lefty);
	FRotator AimRot = FMath::Lerp(GetPC()->GetControlRotation().Vector(), MirrorDir(GetPC()->GetControlRotation().Vector()), Lefty).Rotation();
	if (FVector::Dist(AimPoint, Anchor) > 120.f)
	{
		AimRot = (AimPoint - Anchor).Rotation();
	}
	// (Round 6, real iron sights: down the sights the gun lies along the look, not from the cheek weld at the point the
	// shoulder camera's ray struck - the line over the sights is then the line of aim at any range, a wall at two metres
	// as well as a man at fifty.)
	if (S.bIronSights && SightAlpha > 0.f && Lefty < 0.001f)
	{
		// (The eye looks along the control rotation and sits on the sight line: the gun laid along the look is on aim.)
		AimRot = FQuat::Slerp(AimRot.Quaternion(), GetPC()->GetControlRotation().Quaternion(), EaseInOut(SightAlpha)).Rotator();
	}
	const float LookPitch = FMath::Clamp(FRotator::NormalizeAxis(AimRot.Pitch), -30.f, 30.f) * 0.3f;
	const FRotator RelaxedRot = bPistol && !bPeriod ? FRotator(-40.f + LookPitch, BodyYaw.Yaw + 4.f, 0.f) : FRotator(LR[3] + LookPitch, BodyYaw.Yaw + LR[4], LR[5]);
	FQuat Q = FQuat::Slerp(RelaxedRot.Quaternion(), AimRot.Quaternion(), FMath::Max(Aim, ProneHold));
	Q = FQuat::Slerp(Q, (bPistol && !bPeriod ? FRotator(-50.f, BodyYaw.Yaw + 8.f, 0.f) : FRotator(SP[3], BodyYaw.Yaw + SP[4], SP[5])).Quaternion(), SprintAlpha * (1.f - Aim));
	Q = FQuat::Slerp(Q, FRotator(28.f, BodyYaw.Yaw - 14.f, 0.f).Quaternion(), SlideK);
	// A touch of lag so fast turns swing the gun instead of snapping it.
	if (!bHasHeldRotation)
	{
		HeldRotation = Q;
		bHasHeldRotation = true;
	}
	HeldRotation = FQuat::Slerp(HeldRotation, Q, FMath::Min(1.f, DeltaTime * FMath::Lerp(16.f, 40.f, Aim)));
	FRotator Rot = HeldRotation.Rotator();

	// Melee bash, equip / unequip, reload tilt, firing kick (all procedural; the hands follow by IK).
	const float MeleeT = State == EZSWeaponState::Melee ? FMath::Clamp(StateTime / FMath::Max(StateDuration, 0.01f), 0.f, 1.f) : 1.f;
	const float Bash = MeleeT < 0.22f ? EaseInOut(MeleeT / 0.22f) : (MeleeT < 0.4f ? 1.f : 1.f - EaseInOut(FMath::Min(1.f, (MeleeT - 0.4f) / 0.6f)));
	Anchor += Rot.Vector() * 28.f * Bash - FVector(0.f, 0.f, 6.f) * Bash;
	Rot.Pitch -= 12.f * Bash;
	Rot.Roll -= 50.f * Bash;

	const float Hidden = 1.f - EaseInOut(EquipAlpha);
	Anchor.Z -= 26.f * Hidden;
	Rot.Pitch -= 50.f * Hidden;
	// (Changing hands: the gun dips a little as it crosses the chest.)
	Anchor.Z -= 9.f * FMath::Sin(PI * Lefty);
	Rot.Pitch -= 14.f * FMath::Sin(PI * Lefty);

	FVector MagOffset = FVector::ZeroVector;
	float LeftHandToMag = 0.f;
	if (State == EZSWeaponState::Reloading)
	{
		const float T = GetReloadProgress();
		const float Tilt = Window(T, 0.05f, 0.95f, 0.15f);
		Rot.Roll += 28.f * Tilt;
		Rot.Pitch += 12.f * Tilt;
		Anchor += FVector(0.f, 0.f, -10.f) * Tilt + BodyYaw.Vector() * -4.f * Tilt;
		const float Commit = S.ReloadCommitFraction;
		const float Out = FMath::Clamp((T - 0.12f) / 0.18f, 0.f, 1.f);
		const float In = FMath::Clamp((T - (Commit - 0.22f)) / 0.2f, 0.f, 1.f);
		const float MagDown = T < Commit - 0.22f ? EaseInOut(Out) : 1.f - EaseInOut(In);
		MagOffset = FVector(0.f, 0.f, -30.f) * MagDown;
		LeftHandToMag = Window(T, 0.1f, Commit + 0.08f, 0.1f);
	}
	if (!W->IsAnimated())
	{
		W->SetMagazineOffset(MagOffset, FRotator::ZeroRotator);
	}

	// (The sight view's eye: where the cheek weld is before the shot's kick, so the gun comes back at the eye with each
	// round rather than the eye riding with it.)
	// (A gun with its own sight-view eye - the 1947 guns' solid sights - moves it off the cheek weld, in the gun's frame.)
	FVector EyeAt = Anchor;
	if (!W->IsAnimated() && !S.SightViewEye.IsZero())
	{
		EyeAt += Rot.Quaternion().RotateVector(S.SightViewEye - W->TPEyeAnchor);
	}
	SightEye = FMath::Lerp(EyeAt, MirrorPoint(EyeAt), Lefty);
	bSightEyeValid = true;

	// Round 6 (zs.Aim.GunLift): the sights read in shade. A small light just behind and over the eye, on a lighting
	// channel of its own that only the held gun's parts take, so nothing else in the world is lit by it.
	{
		static TWeakObjectPtr<UPointLightComponent> Lift;
		static TWeakObjectPtr<AZSWeaponBase> LiftGun;
		const float Cd = S.bIronSights ? FMath::Clamp(CVarZSAimGunLift.GetValueOnGameThread(), 0.f, 200.f) * EaseInOut(SightAlpha) : 0.f;
		if (Cd > 0.01f && !Lift.IsValid())
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(Char, TEXT("ZSSightLift"));
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetCastShadows(false);
			L->SetAttenuationRadius(160.f);
			L->SetSourceRadius(6.f);
			L->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
			L->SetLightingChannels(false, true, false);
			L->bAffectTranslucentLighting = false;
			L->SetVolumetricScatteringIntensity(0.f);
			L->SetupAttachment(Char->GetRootComponent());
			L->RegisterComponent();
			Lift = L;
		}
		if (UPointLightComponent* L = Lift.Get())
		{
			L->SetIntensity(Cd);
			L->SetVisibility(Cd > 0.01f);
			if (Cd > 0.01f)
			{
				L->SetWorldLocation(SightEye - Rot.Vector() * 14.f + FVector(0.f, 0.f, 7.f));
				if (LiftGun.Get() != W)
				{
					LiftGun = W;
					TInlineComponentArray<UPrimitiveComponent*> Prims(W);
					for (UPrimitiveComponent* P : Prims) { P->SetLightingChannels(true, true, false); }
				}
			}
		}
	}

	// Round 5 (zs.Aim.IronEye): iron sights zeroed. Down the sights the gun turns about the eye by its zero, so the line
	// from the eye over the rear sight to the front post's tip is the line of aim - the post sits in the rear sight on the
	// point of aim (a real rifle's bore points a little above its line of sight; on these one-mesh guns the rear sight
	// stands higher than the front post, and the post sat under the aim).
	if (S.SightZeroPitch != 0.f && !W->IsAnimated() && !S.SightViewEye.IsZero())
	{
		const FVector E = S.SightViewEye - W->TPEyeAnchor;
		const FQuat Q0 = Rot.Quaternion();
		Rot.Pitch += S.SightZeroPitch * EaseInOut(SightAlpha);
		Anchor += Q0.RotateVector(E) - Rot.Quaternion().RotateVector(E);
	}

	SpringStep(KickBack, KickBackVel, 380.f, 24.f, DeltaTime);
	SpringStep(KickPitch, KickPitchVel, 300.f, 20.f, DeltaTime);
	Anchor -= Rot.Vector() * KickBack * 1.4f;
	Rot.Pitch += KickPitch * 1.3f * Comfort;
	// (Round 5: in a mounted scope the head rides back with the stock - the eye keeps its distance from the eyepiece
	// instead of the glass swelling toward it with each shot.)
	if (S.OpticPower > 0.f && !S.bSightScope)
	{
		SightEye -= Rot.Vector() * KickBack * 1.4f * FMath::Clamp(CVarZSOpticEyeRide.GetValueOnGameThread(), 0.f, 1.f) * EaseInOut(SightAlpha);
	}

	// ---- Weapon space -> world ----
	const FQuat Final = Rot.Quaternion();
	const FTransform WeaponToWorld(Final, Anchor - Final.RotateVector(W->TPEyeAnchor));
	if (Lefty > 0.001f)
	{
		// The mirror of the right-handed hold: the barrel, up and the place mirrored, the gun's own side axis turned
		// round so it is the same gun (not a mirror image of it) held in the left hand.
		const FQuat R = WeaponToWorld.GetRotation();
		const FMatrix M(MirrorDir(R.GetAxisX()), -MirrorDir(R.GetAxisY()), MirrorDir(R.GetAxisZ()), FVector::ZeroVector);
		const FQuat MirroredQ = M.ToQuat().GetNormalized();
		ViewModelRoot->SetWorldTransform(FTransform(FQuat::Slerp(R, MirroredQ, Lefty).GetNormalized(),
			FMath::Lerp(WeaponToWorld.GetLocation(), MirrorPoint(WeaponToWorld.GetLocation()), Lefty), WeaponToWorld.GetScale3D()));
	}
	else
	{
		ViewModelRoot->SetWorldTransform(WeaponToWorld);
	}
	if (CVarZSLogHeld.GetValueOnGameThread() > 0 && GFrameCounter % 60 == 0)
	{
		UE_LOG(LogZS, Warning, TEXT("Held %s: char %s head %s anchor %s root %s actor %s hidden %d muzzle %s aim %.2f sprint %.2f equip %.2f state %d lower %.2f"), *W->GetName(),
			*Char->GetActorLocation().ToCompactString(), *Head.ToCompactString(), *Anchor.ToCompactString(),
			*ViewModelRoot->GetComponentLocation().ToCompactString(), *W->GetActorLocation().ToCompactString(), W->IsHidden() ? 1 : 0,
			*W->GetMuzzleWorldLocation().ToCompactString(), Aim, SprintAlpha, EquipAlpha, int32(State), LowerAlpha);
		UE_LOG(LogZS, Warning, TEXT("Held lefty %.2f: gun %.1f cm right of the body (anchor %.1f), mirror normal %s (actor right %s)"), Lefty,
			FVector::DotProduct(W->GetActorLocation() - Char->GetActorLocation(), Char->GetActorRightVector()),
			FVector::DotProduct(Anchor - Char->GetActorLocation(), Char->GetActorRightVector()), *MirrorN.ToCompactString(), *Char->GetActorRightVector().ToCompactString());
	}

	// ---- Hands on the gun (component space of the body) ----
	if (UZSPlayerBodyAnimInstance* BodyAnim = Char->GetBodyAnim())
	{
		const FTransform& BodyXf = Body->GetComponentTransform();
		FZSBodyHandIK IK;
		// Finger on the trigger once the gun comes up (aiming or firing); laid along the receiver at the low ready.
		TriggerAlpha = FMath::FInterpTo(TriggerAlpha, (Aim > 0.4f || bTriggerHeld) && State != EZSWeaponState::Reloading ? 1.f : 0.f, DeltaTime, 12.f);
		W->FillBodyHandIK(IK, WeaponToWorld, BodyXf, BodyAnim->GetHandLength(), TriggerAlpha);
		// (Sliding, the body leans back a little over the knees: a negative lean, which the body takes as a lean back.)
		IK.ForwardLean = HipLean - 9.f * SlideK;
		if (LeftHandToMag > 0.f)
		{
			// Reaching for the magazine: the support hand leaves the handguard and opens.
			const FVector MagW = WeaponToWorld.TransformPosition(FVector(0.f, -5.f, -2.f) + MagOffset + (W->IsAnimated() ? FVector(28.f, 0.f, -10.f) : FVector::ZeroVector));
			IK.Left = FMath::Lerp(IK.Left, BodyXf.InverseTransformPosition(MagW), LeftHandToMag);
			IK.LeftCurl *= 1.f - 0.6f * LeftHandToMag;
			IK.LeftWrap.Alpha *= 1.f - LeftHandToMag;
		}
		const bool bVisible = !W->IsHidden();
		IK.bHasGun = bVisible;
		IK.RightAlpha = bVisible ? 1.f : 0.f;
		IK.LeftAlpha = bVisible ? (1.f - Hidden) * (1.f - BodyAnim->GetLeftHandFree()) : 0.f;
		BodyAnim->SetHandIK(IK);
		BodyAnim->SetLefty(Lefty);
		// (Dev: where the shooting hand falls short of the grip - the owner, 20 Dec: the right hand on the handle, at the
		// trigger, in every stance and move.)
		static const IConsoleVariable* ReachLog = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Grip.ReachLog"));
		if (ReachLog && ReachLog->GetInt() != 0 && bVisible)
		{
			const float Gap = BodyAnim->GetRightGripGap();
			static double LastReachLog = 0.0;
			const double NowS = FPlatformTime::Seconds();
			if (Gap > 1.5f && NowS - LastReachLog > 0.5)
			{
				LastReachLog = NowS;
				const UCharacterMovementComponent* CM = Char->GetCharacterMovement();
				UE_LOG(LogZS, Log, TEXT("Grip reach: the shooting hand %.1f cm short of the grip (%s; aim %.2f sprint %.2f lower %.2f state %d; %s, %.0f cm/s)."), Gap, *W->ItemId.ToString(),
					Aim, SprintAlpha, LowerAlpha, int32(State), Char->bIsCrouched ? TEXT("crouched") : TEXT("standing"), CM ? CM->Velocity.Size2D() : 0.f);
			}
			// (Round 5: the support hand too - how far short of its hold, and how far it came back along the handguard to reach.
			// zs.Grip.ReachLog 3 logs it every half second whatever the gap, for a table of every state.)
			const float LGap = BodyAnim->GetLeftGripGap(), LSlid = BodyAnim->GetLeftGripSlide();
			static double LastLeftLog = 0.0;
			if (IK.LeftAlpha > 0.9f && (LGap > 1.5f || ReachLog->GetInt() >= 3) && NowS - LastLeftLog > 0.5)
			{
				LastLeftLog = NowS;
				const UCharacterMovementComponent* CM = Char->GetCharacterMovement();
				UE_LOG(LogZS, Log, TEXT("Grip reach, left: the support hand %.1f cm short of its hold, slid back %.1f cm; right %.1f cm short (%s; aim %.2f sprint %.2f lower %.2f state %d; %s, %.0f cm/s)."), LGap, LSlid, Gap, *W->ItemId.ToString(),
					Aim, SprintAlpha, LowerAlpha, int32(State), Char->bIsCrouched ? TEXT("crouched") : TEXT("standing"), CM ? CM->Velocity.Size2D() : 0.f);
			}
		}
#if ENABLE_DRAW_DEBUG
		static const IConsoleVariable* GripDebug = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Grip.Debug"));
		if (GripDebug && GripDebug->GetInt() != 0)
		{
			// The hands as posed (last frame): wrist -> middle finger in yellow, the thumb in cyan.
			for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
			{
				for (const TCHAR* Finger : { TEXT("middle"), TEXT("thumb") })
				{
					FVector Prev = Body->GetSocketLocation(FName(FString::Printf(TEXT("hand_%s"), Side)));
					for (int32 j = 1; j <= 3; ++j)
					{
						const FName Bone(FString::Printf(TEXT("%s_0%d_%s"), Finger, j, Side));
						if (!Body->DoesSocketExist(Bone)) { break; }
						const FVector P = Body->GetSocketLocation(Bone);
						DrawDebugLine(GetWorld(), Prev, P, Finger[0] == TEXT('t') ? FColor::Cyan : FColor::Yellow, false, -1.f, SDPG_Foreground, 0.f);
						Prev = P;
					}
				}
				// The palm as posed (magenta, 6 cm out of it): across the knuckles x along the hand, to the thumb's side.
				auto At = [Body, Side](const TCHAR* Base) { return Body->GetSocketLocation(FName(FString::Printf(TEXT("%s_%s"), Base, Side))); };
				const FVector H = At(TEXT("hand")), M = At(TEXT("middle_01"));
				FVector N = FVector::CrossProduct((At(TEXT("index_01")) - At(TEXT("pinky_01"))).GetSafeNormal(), (M - H).GetSafeNormal()).GetSafeNormal();
				if (FVector::DotProduct(At(TEXT("thumb_01")) - H, N) < 0.f) { N = -N; }
				const FVector C = (H + M) * 0.5f;
				DrawDebugLine(GetWorld(), C, C + N * 6.f, FColor::Magenta, false, -1.f, SDPG_Foreground, 0.f);
			}
		}
#endif
	}
	(void)PlayerLookDelta;
	(void)Move;
}

void UZSWeaponComponent::UpdateViewModelFP(float DeltaTime, const FRotator& PlayerLookDelta)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	if (!ViewModelRoot || !W)
	{
		return;
	}
	if (W->IsAnimated())
	{
		UpdateAnimatedViewModel(DeltaTime, PlayerLookDelta);
		return;
	}
	const FZSWeaponStats& S = W->Stats;
	const float AdsEase = EaseInOut(ADSAlpha);
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	const float Comfort = FMath::Clamp(Settings->CameraEffectsScale, 0.f, 1.f);

	// Hip vs ADS placement. At ADS the sight point sits on the camera axis, ADSEyeRelief ahead of the eye.
	const FVector HipLoc = S.HipOffset;
	const FVector AdsLoc = FVector(S.ADSEyeRelief, 0.f, 0.f) - S.SightPoint;
	FVector Loc = FMath::Lerp(HipLoc, AdsLoc, AdsEase);
	FRotator Rot = FMath::Lerp(S.HipRotation, FRotator::ZeroRotator, AdsEase);

	// Sway: the gun lags behind look motion.
	const float YawRate = PlayerLookDelta.Yaw / DeltaTime;
	const float PitchRate = PlayerLookDelta.Pitch / DeltaTime;
	const float SwayScale = S.SwayScale * FMath::Lerp(1.f, 0.2f, AdsEase) * Comfort;
	const FRotator SwayTarget(
		FMath::Clamp(-PitchRate * SwayPerDegPerSec, -SwayMax, SwayMax) * SwayScale,
		FMath::Clamp(-YawRate * SwayPerDegPerSec, -SwayMax, SwayMax) * SwayScale,
		FMath::Clamp(-YawRate * SwayPerDegPerSec * 0.8f, -SwayMax, SwayMax) * SwayScale);
	StepSway(SwayTarget, DeltaTime);
	Rot += SwayRotation;
	Loc.Y += SwayRotation.Yaw * 0.15f;
	Loc.Z += SwayRotation.Pitch * 0.12f;

	// Walk bob (figure eight), stronger when sprinting, almost none when aiming.
	const UZSMovementComponent* Move = Char->GetZSMovement();
	const bool bGrounded = Move && Move->IsMovingOnGround() && !Move->IsSliding();
	const float Speed = Move ? Move->Velocity.Size2D() : 0.f;
	const float SpeedAlpha = bGrounded ? FMath::Clamp(Speed / FMath::Max(Move->JogSpeed, 1.f), 0.f, 1.6f) : 0.f;
	BobPhase += DeltaTime * (6.f + 5.f * SpeedAlpha) * (SpeedAlpha > 0.05f ? 1.f : 0.3f);
	const float BobAmp = BobAmount * (0.15f + SpeedAlpha) * FMath::Lerp(1.f, 0.12f, AdsEase) * Comfort;
	Loc.Z += FMath::Sin(BobPhase * 2.f) * BobAmp;
	Loc.Y += FMath::Sin(BobPhase) * BobAmp * 1.2f;
	Rot.Roll += FMath::Sin(BobPhase) * BobAmp * 1.5f;

	// Sprint / mantle poses.
	Loc += SprintPoseOffset * SprintAlpha;
	Rot += SprintPoseRotation * SprintAlpha;
	Loc += FVector(-2.f, 3.f, 7.f) * TacAlpha;        // flat out: muzzle up, gun across the chest
	Rot += FRotator(26.f, 8.f, 10.f) * TacAlpha;
	Loc += FVector(16.f, -9.f, 2.f) * MeleeAlpha;
	Rot += FRotator(-28.f, 18.f, -35.f) * MeleeAlpha;
	Loc += FVector(-6.f, 0.f, -18.f) * LowerAlpha;
	Rot.Pitch -= 35.f * LowerAlpha;

	// Equip / unequip: rise from below.
	const float Hidden = 1.f - EaseInOut(EquipAlpha);
	Loc.Z -= 28.f * Hidden;
	Rot.Pitch -= 55.f * Hidden;

	// Procedural reload, in stages: the left hand takes the mag and pulls it out, lets it fall (a real one drops to the
	// floor), goes down to the vest for a fresh one, brings it up, lines it up and slaps it home; an empty gun is racked.
	FVector MagOffset = FVector::ZeroVector;
	FRotator MagRot = FRotator::ZeroRotator;
	float LeftHandToMag = 0.f;
	FVector HandMag = FVector::ZeroVector;   // weapon space: the magazine point the left hand holds
	bool bHideMag = false;
	if (State == EZSWeaponState::Reloading)
	{
		const float T = GetReloadProgress();
		const float Commit = S.ReloadCommitFraction;
		const float Tilt = Window(T, 0.05f, 0.95f, 0.15f);
		{
			// Up, in and turned so the magazine well faces you: the whole swap happens in view.
			// zs.ReloadPose is parsed only when it changes.
			static FString PoseText;
			static float Pose[6] = { -4.f, -6.f, 7.f, -32.f, 10.f, -8.f };
			const FString& NowText = CVarZSReloadPose.GetValueOnGameThread();
			if (NowText != PoseText)
			{
				PoseText = NowText;
				TArray<FString> P;
				PoseText.ParseIntoArrayWS(P);
				const float Def[6] = { -4.f, -6.f, 7.f, -32.f, 10.f, -8.f };
				for (int32 i = 0; i < 6; ++i) { Pose[i] = P.IsValidIndex(i) ? FCString::Atof(*P[i]) : Def[i]; }
			}
			Loc += FVector(Pose[0], Pose[1], Pose[2]) * Tilt;
			Rot.Roll += Pose[3] * Tilt;
			Rot.Pitch += Pose[4] * Tilt;
			Rot.Yaw += Pose[5] * Tilt;
		}

		const FVector Well = W->GetMagazineCenter();
		if (W->HasMagazineParts())
		{
			const float PullStart = 0.15f, Release = 0.29f;
			const float SeatStart = Commit - 0.07f;
			const float BringStart = FMath::Max(Release + 0.08f, Commit - 0.27f);
			const FVector Out = FVector(0.f, 0.f, -15.f);              // clear of the well
			const FVector Pouch = Well + FVector(-6.f, -14.f, -48.f);   // the vest, out of view below the gun
			const FVector Entry = Well + FVector(1.5f, 0.f, -10.f);     // lined up under the well
			if (T < Release)
			{
				// Reach for it, then pull it straight down out of the well.
				const float Pull = EaseInOut(FMath::Clamp((T - PullStart) / (Release - PullStart), 0.f, 1.f));
				MagOffset = Out * Pull;
				MagRot.Roll = -10.f * Pull;
				LeftHandToMag = EaseInOut(FMath::Clamp((T - 0.04f) / 0.1f, 0.f, 1.f));
				HandMag = Well + MagOffset;
				if (!bReloadMagOut && T >= PullStart)
				{
					bReloadMagOut = true;
					if (MagOutSound) { UGameplayStatics::PlaySoundAtLocation(this, MagOutSound, W->GetActorLocation(), 0.8f); }
				}
			}
			else if (T < BringStart)
			{
				// Let it go (the real one drops), and down to the vest.
				bHideMag = true;
				if (!bReloadMagDropped)
				{
					bReloadMagDropped = true;
					W->SetMagazineOffset(Out, FRotator(0.f, 0.f, -10.f));
					const AZSPlayerCharacter* Holder = GetCharacter();
					const FVector Fwd = Holder ? Holder->GetActorForwardVector() : FVector::ZeroVector;
					const FVector Right = Holder ? Holder->GetActorRightVector() : FVector::ZeroVector;
					W->DropMagazineCopy((Holder ? Holder->GetVelocity() : FVector::ZeroVector) + Fwd * 40.f - Right * 25.f + FVector(0.f, 0.f, -120.f));
				}
				const float Down = EaseInOut(FMath::Clamp((T - Release) / FMath::Max(0.05f, (BringStart - Release) * 0.7f), 0.f, 1.f));
				LeftHandToMag = 1.f;
				HandMag = FMath::Lerp(Well + Out, Pouch, Down);
			}
			else if (T < Commit)
			{
				// Up with the new one, line it up, then seat it hard.
				const float Up = EaseInOut(FMath::Clamp((T - BringStart) / FMath::Max(0.05f, SeatStart - BringStart), 0.f, 1.f));
				const float Seat = FMath::Square(FMath::Clamp((T - SeatStart) / FMath::Max(0.02f, Commit - SeatStart), 0.f, 1.f));   // speeds up into the latch
				const FVector MagPos = T < SeatStart ? FMath::Lerp(Pouch, Entry, Up) : FMath::Lerp(Entry, Well, Seat);
				MagOffset = MagPos - Well;
				MagRot = FRotator(-18.f * (1.f - Up), 0.f, -14.f * (1.f - Up));
				LeftHandToMag = 1.f;
				HandMag = MagPos;
			}
			else
			{
				// Seated: the slap kicks the gun, and the hand goes back to the handguard.
				const float Since = T - Commit;
				const float Slap = FMath::Clamp(1.f - Since / 0.07f, 0.f, 1.f);
				Loc.Z += 1.2f * Slap;
				Rot.Pitch += 3.f * Slap;
				LeftHandToMag = 1.f - EaseInOut(FMath::Clamp((Since - 0.02f) / 0.12f, 0.f, 1.f));
				HandMag = Well;
				if (!bReloadMagIn)
				{
					bReloadMagIn = true;
					if (MagInSound) { UGameplayStatics::PlaySoundAtLocation(this, MagInSound, W->GetActorLocation(), 0.9f); }
				}
			}
		}
		else
		{
			// No separate magazine on this gun: the old tilt-and-dip.
			const float OutT = FMath::Clamp((T - 0.12f) / 0.18f, 0.f, 1.f);
			const float InT = FMath::Clamp((T - (Commit - 0.22f)) / 0.2f, 0.f, 1.f);
			const float MagDown = T < Commit - 0.22f ? EaseInOut(OutT) : 1.f - EaseInOut(InT);
			MagOffset = FVector(0.f, 0.f, -30.f) * MagDown;
			LeftHandToMag = Window(T, 0.1f, Commit + 0.08f, 0.1f);
			HandMag = Well + MagOffset;
		}
		// An empty reload also racks the action at the end.
		if (bReloadWasEmpty)
		{
			// After the magazine is seated, whatever this gun's commit point.
			const float RackStart = FMath::Min(FMath::Max(0.78f, Commit + 0.1f), 0.9f);
			const float Rack = Window(T, RackStart, FMath::Min(RackStart + 0.15f, 0.99f), 0.05f);
			Loc.X -= 2.5f * Rack;
			Rot.Roll -= 6.f * Rack;
			if (!bReloadRacked && T >= RackStart + 0.02f)
			{
				bReloadRacked = true;
				if (BoltRackSound) { UGameplayStatics::PlaySoundAtLocation(this, BoltRackSound, W->GetActorLocation(), 0.85f); }
			}
		}
	}
	W->SetMagazineHidden(bHideMag);
	if (!bHideMag)
	{
		W->SetMagazineOffset(MagOffset, MagRot);
	}

	// Firing kick (springs).
	SpringStep(KickBack, KickBackVel, 380.f, 24.f, DeltaTime);
	SpringStep(KickPitch, KickPitchVel, 300.f, 20.f, DeltaTime);
	Loc.X -= KickBack;
	Rot.Pitch += KickPitch;

	// Behind a high-power scope's overlay the gun (and the arms on it) drop out of view.
	if (W->bScopeOverlay && W->IsScopedView())
	{
		Loc.Z -= 120.f;
	}

	// Lock to the camera's bob / roll so the gun moves with the view.
	const FTransform Feel = Char->GetFirstPersonCamera()->GetViewFeelLocalTransform();
	const FTransform ViewModel(Rot, Loc);
	ViewModelRoot->SetRelativeTransform(ViewModel * Feel);

	// ---- Arms: IK onto the grips ----
	if (Arms && Arms->HasArms())
	{
		const FTransform WeaponToWorld = W->GetWeaponSpaceToWorld();
		auto MakeTarget = [&WeaponToWorld](const FZSHandGrip& G)
		{
			FZSArmTarget T;
			T.Wrist = WeaponToWorld.TransformPosition(G.Location);
			T.FingerDirection = WeaponToWorld.TransformVectorNoScale(G.FingerDirection.GetSafeNormal());
			T.PalmNormal = WeaponToWorld.TransformVectorNoScale(G.PalmNormal.GetSafeNormal());
			T.ElbowHint = T.Wrist + WeaponToWorld.TransformVectorNoScale(G.ElbowHint);
			T.FingerCurl = G.FingerCurl;
			T.IndexCurl = G.IndexCurl;
			T.ThumbCurl = G.ThumbCurl;
			return T;
		};

		const FZSArmTarget Right = MakeTarget(S.RightHand);
		FZSArmTarget Left = MakeTarget(S.LeftHand);
		if (LeftHandToMag > 0.f)
		{
			// The hand on the magazine (or on the way to / from the vest with it).
			FZSHandGrip MagGrip = S.LeftHand;
			MagGrip.Location = HandMag + FVector(-1.f, -5.f, -4.f);
			MagGrip.FingerDirection = FVector(0.3f, 0.6f, -0.7f);
			MagGrip.PalmNormal = FVector(0.f, 1.f, 0.f);
			const FZSArmTarget MagTarget = MakeTarget(MagGrip);
			Left.Wrist = FMath::Lerp(Left.Wrist, MagTarget.Wrist, LeftHandToMag);
			Left.FingerDirection = FMath::Lerp(Left.FingerDirection, MagTarget.FingerDirection, LeftHandToMag).GetSafeNormal();
			Left.PalmNormal = FMath::Lerp(Left.PalmNormal, MagTarget.PalmNormal, LeftHandToMag).GetSafeNormal();
		}
		Arms->SetVisibility(!W->IsHidden());
		Arms->UpdateArms(Right, Left);
	}
}

void UZSWeaponComponent::Rumble(float Intensity, float Duration) const
{
	if (APlayerController* PC = GetPC())
	{
		PC->PlayDynamicForceFeedback(Intensity, Duration, true, true, true, true);
	}
}

// ---- Animated weapons -----------------------------------------------------------------------

void UZSWeaponComponent::SetupArmsFor(AZSWeaponBase* Weapon)
{
	const AZSPlayerCharacter* ArmsChar = GetCharacter();
	if (!ArmsChar || !ArmsChar->IsFirstPerson())
	{
		// Third person: the body's own arms hold the gun; the first-person arms rigs stay hidden.
		if (AnimatedArms) { AnimatedArms->SetLeaderPoseComponent(nullptr); AnimatedArms->SetVisibility(false); }
		if (Arms) { Arms->SetVisibility(false); }
		if (Weapon) { return; }
	}
	const bool bAnimated = Weapon && Weapon->IsAnimated();
	if (AnimatedArms)
	{
		if (bAnimated)
		{
			if (!AnimatedArms->GetSkinnedAsset() && Arms)
			{
				AnimatedArms->SetSkeletalMeshAsset(Arms->ArmsMesh.LoadSynchronous());
			}
#if !UE_BUILD_SHIPPING
			const FString ArmsOverride = CVarZSFPArmsMesh.GetValueOnGameThread();
			if (ArmsOverride == TEXT("driver"))
			{
				Weapon->GetDriverMesh()->SetHiddenInGame(false);
				Weapon->GetDriverMesh()->SetOnlyOwnerSee(true);
				AnimatedArms->SetLeaderPoseComponent(nullptr);
				AnimatedArms->SetVisibility(false);
				return;
			}
			if (!ArmsOverride.IsEmpty())
			{
				if (USkeletalMesh* Override = LoadObject<USkeletalMesh>(nullptr, *ArmsOverride))
				{
					AnimatedArms->SetSkeletalMeshAsset(Override);
				}
			}
#endif
			// Same component transform as the driver, bones copied by name every frame.
			AnimatedArms->AttachToComponent(Weapon->GetDriverMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			AnimatedArms->SetLeaderPoseComponent(Weapon->GetDriverMesh());
			AnimatedArms->SetVisibility(AnimatedArms->GetSkinnedAsset() != nullptr);
		}
		else
		{
			AnimatedArms->SetLeaderPoseComponent(nullptr);
			AnimatedArms->SetVisibility(false);
		}
	}
	if (Arms)
	{
		Arms->SetVisibility(!bAnimated && Arms->HasArms());
	}
}

void UZSWeaponComponent::UpdateAnimatedViewModel(float DeltaTime, const FRotator& PlayerLookDelta)
{
	AZSWeaponBase* W = GetCurrentWeapon();
	AZSPlayerCharacter* Char = GetCharacter();
	const FZSWeaponStats& S = W->Stats;
	const float AdsEase = EaseInOut(ADSAlpha);
	const float Comfort = FMath::Clamp(UZSGameUserSettings::Get()->CameraEffectsScale, 0.f, 1.f);

	// Drive the clips.
	const UZSMovementComponent* Move = Char->GetZSMovement();
	const bool bGrounded = Move && Move->IsMovingOnGround() && !Move->IsSliding();
	const float Speed01 = bGrounded ? Move->Velocity.Size2D() / FMath::Max(Move->JogSpeed, 1.f) : 0.f;
	if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim())
	{
		ArmsAnim->SetLocomotionState(Speed01, SprintAlpha, AdsEase);
	}

	// The clips handle hip / aim / sprint / reload poses; code only adds look sway, a little kick and the mantle dip.
	FVector Loc = FVector::ZeroVector;
	FRotator Rot = FRotator::ZeroRotator;

	const float YawRate = PlayerLookDelta.Yaw / DeltaTime;
	const float PitchRate = PlayerLookDelta.Pitch / DeltaTime;
	const float SwayScale = S.SwayScale * FMath::Lerp(1.f, 0.15f, AdsEase) * Comfort;
	const FRotator SwayTarget(
		FMath::Clamp(-PitchRate * SwayPerDegPerSec, -SwayMax, SwayMax) * SwayScale,
		FMath::Clamp(-YawRate * SwayPerDegPerSec, -SwayMax, SwayMax) * SwayScale,
		FMath::Clamp(-YawRate * SwayPerDegPerSec * 0.6f, -SwayMax, SwayMax) * SwayScale);
	StepSway(SwayTarget, DeltaTime);
	Rot += SwayRotation;

	// A borrowed rig's offset is how far this gun's sight sits from the rig gun's: applied at the hip too, so a compact SMG
	// is held where the rifle was (in view) instead of sinking below the screen with its grip in the rifle's hand.
	Loc += W->AnimSet.ADSViewOffset * (W->IsBorrowedRig() ? 1.f : AdsEase);
	// Hip placement: the rigs were authored for a closer, narrower camera; this sets the hands at a natural distance.
	FVector Hip = W->AnimSet.HipViewOffset;
#if !UE_BUILD_SHIPPING
	{
		FString Str = CVarZSVMOffset.GetValueOnGameThread().Replace(TEXT("_"), TEXT(","));
		TArray<FString> Parts;
		if (Str.ParseIntoArray(Parts, TEXT(",")) == 3)
		{
			Hip = FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
	}
#endif
	Loc += Hip * (1.f - AdsEase);
	if (SprintAlpha > 0.f)
	{
		TArray<FString> Parts;
		if (CVarFPSprintPose.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts) == 6)
		{
			const float Run = SprintAlpha * (1.f - AdsEase);
			Loc += FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])) * Run;
			Rot += FRotator(FCString::Atof(*Parts[3]), FCString::Atof(*Parts[4]), FCString::Atof(*Parts[5])) * Run;
		}
	}
	Loc += FVector(-1.5f, 2.f, 4.5f) * TacAlpha;      // flat out: the rig's sprint pose, lifted and tipped up a little more
	Rot += FRotator(12.f, 4.f, 6.f) * TacAlpha;
	Loc += FVector(16.f, -9.f, 2.f) * MeleeAlpha;
	Rot += FRotator(-28.f, 18.f, -35.f) * MeleeAlpha;
	Loc += FVector(-6.f, 0.f, -18.f) * LowerAlpha;
	Rot.Pitch -= 35.f * LowerAlpha;
	{
		// Sliding: the gun cants toward the floor and tucks in, then rolls back as you stand.
		const bool bSlidingNow = Move && Move->IsSliding();
		SlideAlpha = FMath::FInterpTo(SlideAlpha, bSlidingNow ? 1.f : 0.f, DeltaTime, bSlidingNow ? 9.f : 6.f);
		const float SlideE = EaseInOut(SlideAlpha) * (1.f - AdsEase) * FMath::Lerp(0.5f, 1.f, Comfort);
		Loc += FVector(-3.f, -2.5f, -3.5f) * SlideE;
		Rot += FRotator(3.f, -5.f, -16.f) * SlideE;
	}
	if (const float Carry = FMath::Clamp(CVarFPCarry.GetValueOnGameThread(), 0.f, 3.f) * FMath::Lerp(0.5f, 1.f, Comfort); Carry > 0.f && Move)
	{
		// The weight of it: it hangs back from where he goes, swings a little past when he stops, and drops as he lands.
		const FVector V = FRotator(0.f, Char->GetControlRotation().Yaw, 0.f).UnrotateVector(Move->Velocity);
		const FVector Want(FMath::Clamp(-V.X * 0.0026f, -1.6f, 1.6f), FMath::Clamp(-V.Y * 0.0024f, -1.3f, 1.3f), FMath::Clamp(-V.Z * 0.006f, -2.4f, 3.f));
		float Left = FMath::Min(DeltaTime, 0.1f);
		while (Left > 0.f)
		{
			const float Dt = FMath::Min(Left, 1.f / 120.f);
			Left -= Dt;
			CarryLagVel += ((Want - CarryLag) * 120.f - CarryLagVel * 13.f) * Dt;
			CarryLag += CarryLagVel * Dt;
		}
		const float Share = Carry * FMath::Lerp(1.f, 0.12f, AdsEase);
		Loc += CarryLag * Share;
		Rot += FRotator(CarryLag.Z * 0.9f, CarryLag.Y * 0.5f, -CarryLag.Y * 2.2f) * Share;
		// (His breath: a slow figure of eight, quieter the faster he moves.)
		const double T = GetWorld()->GetTimeSeconds();
		const float Still = Share * (1.f - FMath::Clamp(Speed01, 0.f, 1.f));
		Loc += FVector(0.f, 0.10f * FMath::Sin(T * 0.85), 0.20f * FMath::Sin(T * 1.7)) * Still;
		Rot += FRotator(0.30f * FMath::Sin(T * 1.7 - 0.6), 0.18f * FMath::Sin(T * 0.85 + 0.9), 0.25f * FMath::Sin(T * 0.85)) * Still;
	}
	{
		const bool bLoading = State == EZSWeaponState::Reloading && StateDuration > 0.f && StateTime < StateDuration * 0.82f;
		ReloadPoseAlpha = FMath::FInterpTo(ReloadPoseAlpha, bLoading ? 1.f : 0.f, DeltaTime, bLoading ? 7.f : 6.f);
		TArray<FString> Parts;
		if (ReloadPoseAlpha > 0.001f && CVarFPReloadPose.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts) == 6)
		{
			const float R = EaseInOut(ReloadPoseAlpha) * (1.f - AdsEase);
			Loc += FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])) * R;
			Rot += FRotator(FCString::Atof(*Parts[3]), FCString::Atof(*Parts[4]), FCString::Atof(*Parts[5])) * R;
		}
	}
	if (Move && Move->IsRollScripted())
	{
		// The mission's dodge: the gun comes in to the chest and dips as he lunges.
		const float Lunge = FMath::Sin(PI * Move->GetRollProgress()) * (1.f - AdsEase);
		Loc += FVector(-5.f, -3.f, -7.f) * Lunge;
		Rot += FRotator(10.f, -12.f, -18.f) * Lunge;
	}

	SpringStep(KickBack, KickBackVel, 380.f, 24.f, DeltaTime);
	SpringStep(KickPitch, KickPitchVel, 300.f, 20.f, DeltaTime);
	if (GShotPicIn > 0 && --GShotPicIn == 0)
	{
		if (APlayerController* PC = GetPC()) { PC->ConsoleCommand(TEXT("shot")); }
	}
	SpringStep(KickRoll, KickRollVel, 260.f, 17.f, DeltaTime);
	SpringStep(KickYaw, KickYawVel, 240.f, 18.f, DeltaTime);
	SpringStep(KickUp, KickUpVel, 340.f, 21.f, DeltaTime);
	// The 1947 guns' real sights (irons, the scope's eyepiece): the gun is laid so the eye sits on its own sight line,
	// whatever the clip's hands are doing - measured from the gun as it hangs this frame - and the kick goes on after.
	FTransform Root(Rot, Loc);
	if (AdsEase > 0.f && W->IsBorrowedRig() && UsesFPSights() && !S.SightViewEye.IsZero() && !S.bSightScope)
	{
		FTransform GunInRoot = W->GetWeaponSpaceToWorld().GetRelativeTransform(ViewModelRoot->GetComponentTransform());
		GunInRoot.SetScale3D(FVector::OneVector);
		const FQuat Lie = FRotator(S.SightZeroPitch, 0.f, 0.f).Quaternion();
		const FTransform OnSights = GunInRoot.Inverse() * FTransform(Lie, -Lie.RotateVector(S.SightViewEye) + FVector(S.bIronSights ? FMath::Clamp(CVarFPSightRelief.GetValueOnGameThread(), -5.f, 20.f) : 0.f, 0.f, 0.f)) * FTransform(SwayRotation, FVector::ZeroVector);
		FTransform Mix;
		Mix.Blend(Root, OnSights, AdsEase);
		Root = Mix;
	}
	{
		// (Round the shoulder it is braced on, at the hip; down the sights round the eye, so the post stays under it.)
		const FVector Shoulder = FVector(-6.f, 11.f, -15.f) * (1.f - AdsEase);
		Root = Root * FTransform(-Shoulder) * FTransform(FRotator(KickPitch, KickYaw, KickRoll), Shoulder + FVector(-KickBack, 0.f, KickUp));
	}

	// Behind a high-power scope's overlay the gun (and the arms on it) drop out of view.
	if (W->bScopeOverlay && W->IsScopedView())
	{
		Root.AddToTranslation(FVector(0.f, 0.f, -120.f));
	}

	const FTransform Feel = Char->GetFirstPersonCamera()->GetViewFeelLocalTransform();
	ViewModelRoot->SetRelativeTransform(Root * Feel);

	// Borrowed rig: the support hand goes onto this gun's own handguard (the clip's hand is placed for the AR's).
	if (W->IsBorrowedRig())
	{
		if (UZSFPAnimInstance* ArmsAnim = W->GetArmsAnim())
		{
			const bool bWant = GetReloadProgress() <= 0.f && MeleeAlpha < 0.05f && (SprintAlpha < 0.3f || CVarFPSprintGrip.GetValueOnGameThread() != 0) && EquipAlpha > 0.9f && !bInspecting && !IsThrowing();
			if (UsesFPSights() && CVarZSFPHolds.GetValueOnGameThread() != 0 && W->HasHoldBars())
			{
				// (The missions' guns: each gun's own holds, round 6's, on both hands. The right stays on through a reload.)
				TriggerAlpha = FMath::FInterpTo(TriggerAlpha, (ADSAlpha > 0.4f || bTriggerHeld) && State != EZSWeaponState::Reloading ? 1.f : 0.f, DeltaTime, 12.f);
				FZSBodyHandIK Grip;
				W->FillBodyHandIK(Grip, FTransform::Identity, FTransform::Identity, ArmsAnim->GetHandLength(), TriggerAlpha);
				ArmsAnim->SetGripIK(bWant, MeleeAlpha < 0.05f && EquipAlpha > 0.5f && !bInspecting, W->GetBorrowRoot()->GetRelativeTransform(), Grip, W->AnimSet.WeaponAttachBone);
			}
			else
			{
				ArmsAnim->SetLeftHandIK(bWant, W->GetBorrowRoot()->GetRelativeTransform(), S.LeftHand.Location, W->AnimSet.WeaponAttachBone);
			}
		}
	}

	W->UpdateDriverPlacement();
	if (AnimatedArms)
	{
		AnimatedArms->SetVisibility(!W->IsHidden() && AnimatedArms->GetSkinnedAsset() != nullptr);
	}
}
