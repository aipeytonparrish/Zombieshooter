#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSGoreSubsystem.h"
#include "Core/ZSGameUserSettings.h"
#include "Raid/ZSRaidGunFX.h"
#include "Raid/ZSRaidTerrain.h"
#include "Kismet/GameplayStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"
#include "Combat/ZSHealthComponent.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCivilian.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/OverlapResult.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "HAL/IConsoleManager.h"

// Round 4 (20 Dec): "add blood... real blood effects... a lot more blood." The mission's hits, bodies and wounded.
static TAutoConsoleVariable<int32> CVarBloodRich(TEXT("zs.Blood.Rich"), 1,
	TEXT("The mission's blood (round 4): 1 = the RealisticBlood pack's spray out of the wound (bigger on heavy hits and head shots), exit splatter on the wall and floor behind (the owner's blood decals, run long where they strike at a slant), drops under the man, wounds on his body and clothes, a trail while he bleeds and a pool spreading under him once he is down; converted Reich soldiers bleed oil and spark. 0 = the blood as before (A/B)."));
static TAutoConsoleVariable<float> CVarBloodAmount(TEXT("zs.Blood.Amount"), 1.f,
	TEXT("Round 4 blood: how much (0.3-3): spray size, splatter count and size, drops."));
static TAutoConsoleVariable<int32> CVarBloodPools(TEXT("zs.Blood.Pools"), 1,
	TEXT("Round 4 blood: 1 = a pool spreads under a dead or downed man over about 12 s (zs.Blood.PoolTime)."));
static TAutoConsoleVariable<float> CVarBloodPoolTime(TEXT("zs.Blood.PoolTime"), 12.f,
	TEXT("Round 4 blood: seconds a pool takes to spread out under a body."));
static TAutoConsoleVariable<int32> CVarBloodTrails(TEXT("zs.Blood.Trails"), 1,
	TEXT("Round 4 blood: 1 = a wounded man leaves drops on the ground as he moves (more the harder he bleeds; it ebbs in about 30 s)."));
static TAutoConsoleVariable<int32> CVarBloodWounds(TEXT("zs.Blood.Wounds"), 1,
	TEXT("Round 4 blood: 1 = each hit stains the man's body and clothes where the round went in (M_ZS_BloodOverlay, up to 8 wounds a man)."));
static TAutoConsoleVariable<float> CVarBloodMore(TEXT("zs.Blood.More"), 1.f,
	TEXT("Round 6: \"a little bit more blood\" on top of round 4's - 1 = about a third more mist and drops out of a hit, one more and slightly bigger splat on the wall and the ground behind, the killing wound spurting two or three more times as he falls, a pool a fifth bigger with a second one spreading from the wound; 0 = round 4's amounts exactly; 2 = twice the extra."));
static TAutoConsoleVariable<int32> CVarBloodMaxDecals(TEXT("zs.Blood.MaxDecals"), 360,
	TEXT("Round 4 blood: the most blood decals on the ground and walls at once (the oldest is reused; 40-600)."));
static TAutoConsoleVariable<int32> CVarBloodSprayRate(TEXT("zs.Blood.SprayRate"), 16,
	TEXT("Round 4 blood: the most pack sprays started in any one second (performance under heavy fire)."));
static TAutoConsoleVariable<float> CVarBloodSprayScale(TEXT("zs.Blood.SprayScale"), 1.f,
	TEXT("Round 4 blood: size of the pack's spray out of a wound."));
static TAutoConsoleVariable<int32> CVarBloodSprayAxis(TEXT("zs.Blood.SprayAxis"), 0,
	TEXT("Dev: which axis of the RealisticBlood pack's sprays points along the round's travel (0 = X, 1 = Z)."));
static TAutoConsoleVariable<float> CVarGunImpactExtras(TEXT("zs.Gun.ImpactExtras"), 1.f,
	TEXT("Round 4: on top of the gun pack's strike - grit and a lingering haze off brick and earth, long sparks off metal, splinters off wood (0 = the pack's strike alone, 2 = twice as much)."));
static TAutoConsoleVariable<int32> CVarBloodLog(TEXT("zs.Blood.Log"), 0,
	TEXT("Tests: 1 = log each rich blood hit (who, bone, power, splats placed) and each pool."));
static TAutoConsoleVariable<FString> CVarBloodPoolLook(TEXT("zs.Blood.PoolLook"), TEXT("0.5_1.5_1"),
	TEXT("Round 4: the pack's blood pools - times their own shine (SpecularValue), darkness (Darkness) and refraction (DistortIntensity). Live. Spaces or underscores between."));
static TAutoConsoleVariable<float> CVarBloodDust(TEXT("zs.Blood.Dust"), 0.5f,
	TEXT("SEAL raid: the colour of blood on dry ground (1 = as it is in the 1947 missions, 0.15 = near black). Read when the level starts."));
static TAutoConsoleVariable<int32> CVarBloodGallery(TEXT("zs.Blood.Gallery"), 0,
	TEXT("Tests: 1 lays every blood decal (the owner's 20, the pack's splatters and puddles) in rows on the ground ahead, left to right; 2 sprays the pack's hit sprays sideways, X-axis on the left, Z-axis on the right, for 4 s. Resets to 0."));

namespace
{
	const TCHAR* MatPath = TEXT("/Game/ZS/Materials/");
	const TCHAR* CuePath = TEXT("/Game/RealWeaponSoundFX/Bullet_Sound_FX/Combained_Cues/");

	// Linear colours (the sprite material is lit).
	const FLinearColor MistColor(0.07f, 0.0025f, 0.002f);
	const FLinearColor DropColor(0.12f, 0.003f, 0.002f);
	const FLinearColor DustColor(0.42f, 0.39f, 0.35f);
	const FLinearColor DirtColor(0.2f, 0.15f, 0.1f);
	const FLinearColor ChipColor(0.08f, 0.075f, 0.07f);
	const FLinearColor WoodColor(0.3f, 0.2f, 0.11f);
	const FLinearColor SparkColor(1.f, 0.55f, 0.18f);

	UMaterialInterface* LoadMat(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s%s.%s"), MatPath, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** BLOOD OFF in the settings. (The switch was there, and nothing ever asked it. Round 10.) */
	bool NoBlood() { return UZSGameUserSettings::Get()->GoreLevel <= 0; }

	USoundBase* LoadCue(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s%s.%s"), CuePath, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

bool UZSBloodSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

TStatId UZSBloodSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UZSBloodSubsystem, STATGROUP_Tickables);
}

UInstancedStaticMeshComponent* UZSBloodSubsystem::MakeISM(const TCHAR* Name, UMaterialInterface* Material)
{
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(Host, Name);
	ISM->SetupAttachment(Host->GetRootComponent());
	ISM->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCastShadow(false);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->NumCustomDataFloats = 4;   // opacity, r, g, b
	ISM->bUseAsOccluder = false;
	ISM->SetTranslucentSortPriority(10);
	if (Material)
	{
		ISM->SetMaterial(0, Material);
	}
	ISM->RegisterComponent();
	return ISM;
}

void UZSBloodSubsystem::EnsureResources()
{
	if (bTriedResources)
	{
		return;
	}
	bTriedResources = true;
	UWorld* World = GetWorld();

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Host = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Host)
	{
		return;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Host, TEXT("Root"));
	Host->SetRootComponent(Root);
	Root->RegisterComponent();

	PuffISM = MakeISM(TEXT("FXPuffs"), LoadMat(TEXT("MI_ZS_FXPuff")));
	DropISM = MakeISM(TEXT("FXDrops"), LoadMat(TEXT("MI_ZS_FXDrop")));
	SparkISM = MakeISM(TEXT("FXSparks"), LoadMat(TEXT("M_ZS_FXSpark")));
	SplatMaterial = LoadMat(TEXT("MI_ZS_BloodSplat"));
	PoolMaterial = LoadMat(TEXT("MI_ZS_BloodPool"));
	HoleMaterial = LoadMat(TEXT("MI_ZS_BulletHole"));
	if (!SplatMaterial || !HoleMaterial)
	{
		UE_LOG(LogZS, Warning, TEXT("Gore FX materials missing - run Tools/Import/create_gore_fx.py."));
	}

	ImpactSounds.Add(uint8(EZSSurface::Concrete), LoadCue(TEXT("Cue_Bullet_on_stone")));
	ImpactSounds.Add(uint8(EZSSurface::Metal), LoadCue(TEXT("Cue_Bullet_on_metal")));
	ImpactSounds.Add(uint8(EZSSurface::Wood), LoadCue(TEXT("Cue_Bullet_on_wood")));
	ImpactSounds.Add(uint8(EZSSurface::Glass), LoadCue(TEXT("Cue_Bullet_on_glass_small")));
	ImpactSounds.Add(uint8(EZSSurface::Dirt), LoadCue(TEXT("Cue_Bullet_on_ground")));
	FleshSound = LoadCue(TEXT("Cue_Bullet_on_body"));
}

UZSBloodSubsystem::FParticle* UZSBloodSubsystem::AddParticle(EKind Kind)
{
	if (Particles.Num() >= MaxParticles)
	{
		// Recycle the oldest-looking one rather than dropping new (new effects are what you're looking at).
		Particles.RemoveAtSwap(0, EAllowShrinking::No);
	}
	FParticle& P = Particles.AddDefaulted_GetRef();
	P.Kind = Kind;
	return &P;
}

// ---- Flesh -----------------------------------------------------------------------------------

void UZSBloodSubsystem::SpawnHitBlood(const FVector& Location, const FVector& Direction, float Intensity)
{
	if (NoBlood()) { SpawnDust(Location, Direction * 60.f, 0.5f); return; }      // (BLOOD OFF in the settings: a puff of dust out of the cloth)
	if (!UZSGoreSubsystem::BloodEnabled())
	{
		return;
	}
	EnsureResources();
	UWorld* World = GetWorld();
	const FVector Dir = Direction.GetSafeNormal();
	const float Gore = UZSGoreSubsystem::DismemberEnabled() ? 1.f : 0.6f;
	// Round 4: the mission's rich blood (its own spray, splatter, wounds, trails and pools) - the strike's sound below.
	const bool bRich = CVarBloodRich.GetValueOnGameThread() != 0 && ZSRaidGunFX::InRaid(this);
	if (bRich)
	{
		SpawnRichHit(Location, Dir, Intensity);
	}
	// The mission: the pack's spray out of the wound as well, and the round's dull strike.
	else if (ZSRaidGunFX::FXOn(this))
	{
		ZSRaidGunFX::FleshHit(this, Location, Dir, FMath::Clamp(Intensity, 0.5f, 1.6f));
	}
	if (ZSRaidGunFX::SoundsOn(this))
	{
		static double LastFlesh = 0.0;
		const double NowS = World->GetTimeSeconds();
		if (NowS - LastFlesh > 0.05 || NowS < LastFlesh)   // (the clock starts again on a restart)
		{
			if (USoundBase* Thud = ZSRaidGunFX::HitSound(FHitResult(), true))
			{
				LastFlesh = NowS;
				static IConsoleVariable* HitVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.HitVolume"));
				UGameplayStatics::PlaySoundAtLocation(this, Thud, Location, 0.85f * (HitVar ? HitVar->GetFloat() : 1.f), FMath::FRandRange(0.94f, 1.06f));
			}
		}
	}
	if (bRich)
	{
		return;   // (the rich hit's mist, drops and splatter are its own)
	}

	// Exit mist: a red puff blown out the back, a smaller one toward the shooter. Capped so sustained fire doesn't
	// build a pink cloud.
	int32 LiveMist = 0;
	for (const FParticle& Pt : Particles) { LiveMist += (Pt.Kind == EKind::Puff && Pt.Color.G < 0.02f && Pt.Color.R > Pt.Color.G * 5.f); }
	const int32 Mists = LiveMist > 18 ? 0 : FMath::RoundToInt((2.f + 1.f * Intensity) * Gore);
	for (int32 i = 0; i < Mists; ++i)
	{
		FParticle* P = AddParticle(EKind::Puff);
		const bool bBack = i == 0;
		P->Location = Location + FMath::VRand() * 3.f;
		P->Velocity = FMath::VRandCone(bBack ? -Dir : Dir, FMath::DegreesToRadians(bBack ? 40.f : 28.f)) * FMath::FRandRange(80.f, 320.f) * (bBack ? 0.5f : 1.f);
		P->Size = FMath::FRandRange(4.f, 8.f);
		P->EndSize = P->Size * FMath::FRandRange(2.5f, 4.f) * FMath::Sqrt(Intensity) * (bBack ? 0.6f : 1.f);
		P->MaxLife = FMath::FRandRange(0.25f, 0.5f);
		P->Drag = 6.f;
		P->Gravity = 0.25f;
		P->Opacity = FMath::FRandRange(0.35f, 0.55f);
		P->Color = MistColor * FMath::FRandRange(0.6f, 1.f);
	}
	// Droplets: fast, mostly out of the exit side, falling under gravity.
	const int32 Drops = FMath::RoundToInt((10.f + 12.f * Intensity) * Gore);
	for (int32 i = 0; i < Drops; ++i)
	{
		FParticle* P = AddParticle(EKind::Drop);
		const bool bBack = i % 5 == 0;
		P->Location = Location;
		P->Velocity = FMath::VRandCone(bBack ? -Dir : Dir, FMath::DegreesToRadians(bBack ? 35.f : 22.f)) * FMath::FRandRange(250.f, 750.f)
			+ FVector(0.f, 0.f, FMath::FRandRange(20.f, 140.f));
		P->Size = FMath::FRandRange(0.8f, 2.4f);
		P->EndSize = P->Size * 0.6f;
		P->MaxLife = FMath::FRandRange(0.4f, 0.9f);
		P->Gravity = 1.f;
		P->Drag = 0.6f;
		P->Stretch = 0.012f;
		P->Opacity = 1.f;
		P->Color = DropColor * FMath::FRandRange(0.8f, 1.3f);
	}

	// Splat on whatever is behind the target (wall, floor) within 3.5 m, and drips on the floor below.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSBlood), false);
	FHitResult Hit;
	const FVector Start = Location + Dir * 30.f;
	const FVector End = Start + (Dir + FVector(0.f, 0.f, -0.3f)).GetSafeNormal() * 350.f;
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
	{
		const float Near = 1.f - Hit.Time * 0.5f;
		SpawnSplat(Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(50.f, 95.f) * Near * FMath::Sqrt(Intensity));
	}
	if (FMath::FRand() < 0.5f * Intensity && World->LineTraceSingleByChannel(Hit, Location, Location - FVector(0.f, 0.f, 250.f), ECC_Visibility, Params)
		&& !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
	{
		SpawnSplat(Hit.ImpactPoint + FVector(Dir.X, Dir.Y, 0.f) * FMath::FRandRange(10.f, 60.f), Hit.ImpactNormal, FMath::FRandRange(18.f, 35.f));
	}

	const double Now = World->GetTimeSeconds();
	if (FleshSound && Now - LastFleshSoundTime > 0.035)
	{
		LastFleshSoundTime = Now;
		UGameplayStatics::PlaySoundAtLocation(this, FleshSound, Location, FMath::Clamp(0.6f + 0.25f * Intensity, 0.6f, 1.2f), FMath::FRandRange(0.85f, 1.05f));
	}
}

void UZSBloodSubsystem::SpawnDrip(const FVector& Location, const FVector& Velocity, int32 Count)
{
	if (NoBlood()) { return; }
	if (!UZSGoreSubsystem::BloodEnabled())
	{
		return;
	}
	EnsureResources();
	for (int32 i = 0; i < Count; ++i)
	{
		FParticle* P = AddParticle(EKind::Drop);
		P->Location = Location;
		P->Velocity = Velocity + FMath::VRand() * 60.f;
		P->Size = FMath::FRandRange(0.9f, 2.f);
		P->EndSize = P->Size;
		P->MaxLife = FMath::FRandRange(0.5f, 0.9f);
		P->Gravity = 1.f;
		P->Drag = 0.3f;
		P->Stretch = 0.012f;
		P->Color = DropColor;
	}
	// A little mist with it.
	FParticle* M = AddParticle(EKind::Puff);
	M->Location = Location;
	M->Velocity = Velocity * 0.3f;
	M->Size = 4.f;
	M->EndSize = 18.f;
	M->MaxLife = 0.4f;
	M->Drag = 4.f;
	M->Opacity = 0.5f;
	M->Color = MistColor;
}

void UZSBloodSubsystem::SpawnSmoke(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Opacity)
{
	EnsureResources();
	FParticle* P = AddParticle(EKind::Puff);
	P->Location = Location;
	P->Velocity = Velocity;
	P->Size = StartSize;
	P->EndSize = EndSize;
	P->MaxLife = Life;
	P->Drag = 0.08f;
	P->Gravity = -0.01f;
	P->Opacity = Opacity;
	P->Color = Color;
}

void UZSBloodSubsystem::SpawnEmber(const FVector& Location, const FVector& Velocity)
{
	EnsureResources();
	FParticle* P = AddParticle(EKind::Spark);
	P->Location = Location;
	P->Velocity = Velocity;
	P->Size = FMath::FRandRange(1.2f, 2.6f);
	P->EndSize = P->Size * 0.3f;
	P->MaxLife = FMath::FRandRange(2.f, 4.f);
	P->Gravity = -0.04f;
	P->Drag = 0.5f;
	P->Stretch = 0.004f;
	P->Opacity = 0.9f;
	P->Color = FLinearColor(1.f, 0.42f, 0.1f);
}

void UZSBloodSubsystem::SpawnMuzzleFlash(const FVector& Location, const FVector& Forward, float Scale, float Brightness)
{
	EnsureResources();
	const FVector F = Forward.GetSafeNormal();
	// Forward tongue of flame.
	for (int32 i = 0; i < 4; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location + F * 2.f;
		P->Velocity = FMath::VRandCone(F, FMath::DegreesToRadians(9.f)) * FMath::FRandRange(500.f, 900.f) * Scale;
		P->Size = FMath::FRandRange(1.6f, 2.6f) * Scale;
		P->EndSize = P->Size * 0.5f;
		P->MaxLife = FMath::FRandRange(0.03f, 0.05f);
		P->Drag = 18.f;
		P->Stretch = 0.012f;
		P->Opacity = 1.f;
		P->Color = FLinearColor(1.f, 0.78f, 0.45f) * 1.3f * Brightness;
	}
	// Star points out the sides of the muzzle.
	const FVector Side = FVector::CrossProduct(F, FVector::UpVector).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Side, F);
	const float Spin = FMath::FRandRange(0.f, 2.f * PI);
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = Spin + i * PI * 0.5f;
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location;
		P->Velocity = (Side * FMath::Cos(A) + Up * FMath::Sin(A) + F * 0.4f).GetSafeNormal() * FMath::FRandRange(220.f, 380.f) * Scale;
		P->Size = FMath::FRandRange(0.9f, 1.4f) * Scale;
		P->EndSize = P->Size * 0.4f;
		P->MaxLife = 0.035f;
		P->Drag = 25.f;
		P->Stretch = 0.02f;
		P->Opacity = 1.f;
		P->Color = FLinearColor(1.f, 0.85f, 0.6f) * 1.05f * Brightness;
	}
}

void UZSBloodSubsystem::SpawnBoltFlash(const FVector& Location, const FVector& Forward, const FLinearColor& Colour, float Scale)
{
	EnsureResources();
	const FVector F = Forward.GetSafeNormal();
	const FLinearColor C(Colour.R, Colour.G, Colour.B, 1.f);
	// (White at the heart of it, the gun's colour round the edges: a pure blue or red blob read as a light, not a flash.)
	const FLinearColor Hot = FLinearColor::LerpUsingHSV(C, FLinearColor::White, 0.42f) * 1.6f;
	// The core: two soft blobs on the muzzle, gone in a frame or three.
	for (int32 i = 0; i < 2; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location + F * (3.f + 6.f * i) * Scale;
		P->Velocity = F * 160.f * Scale;
		P->Size = FMath::FRandRange(12.f, 17.f) * Scale * (i == 0 ? 1.f : 0.75f);
		P->EndSize = P->Size * 1.25f;
		P->MaxLife = FMath::FRandRange(0.04f, 0.055f);
		P->Drag = 10.f;
		P->Opacity = 0.95f;
		P->Color = i == 0 ? Hot : C * 1.5f;
	}
	// The tongue of flame forward.
	for (int32 i = 0; i < 5; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location + F * 4.f * Scale;
		P->Velocity = FMath::VRandCone(F, FMath::DegreesToRadians(7.f)) * FMath::FRandRange(700.f, 1100.f) * Scale;
		P->Size = FMath::FRandRange(3.5f, 5.5f) * Scale;
		P->EndSize = P->Size * 0.45f;
		P->MaxLife = FMath::FRandRange(0.035f, 0.06f);
		P->Drag = 16.f;
		P->Stretch = 0.009f;
		P->Opacity = 1.f;
		P->Color = (i == 0 ? Hot : C * 1.35f);
	}
	// Star points out the sides of the muzzle brake.
	const FVector Side = FVector::CrossProduct(F, FVector::UpVector).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Side, F);
	const float Spin = FMath::FRandRange(0.f, 2.f * PI);
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = Spin + i * PI * 0.5f;
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location + F * 2.f * Scale;
		P->Velocity = (Side * FMath::Cos(A) + Up * FMath::Sin(A) + F * 0.35f).GetSafeNormal() * FMath::FRandRange(380.f, 560.f) * Scale;
		P->Size = FMath::FRandRange(2.2f, 3.2f) * Scale;
		P->EndSize = P->Size * 0.4f;
		P->MaxLife = 0.04f;
		P->Drag = 22.f;
		P->Stretch = 0.014f;
		P->Opacity = 1.f;
		P->Color = C * 1.25f;
	}
	// A few charged embers that fly on and fall.
	for (int32 i = 0; i < 3; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Location + F * 6.f * Scale;
		P->Velocity = FMath::VRandCone(F, FMath::DegreesToRadians(28.f)) * FMath::FRandRange(500.f, 900.f);
		P->Size = FMath::FRandRange(0.6f, 1.1f) * FMath::Max(Scale, 0.6f);
		P->EndSize = P->Size * 0.4f;
		P->MaxLife = FMath::FRandRange(0.18f, 0.32f);
		P->Gravity = 0.6f;
		P->Drag = 2.5f;
		P->Stretch = 0.02f;
		P->Opacity = 1.f;
		P->Color = C * 1.6f;
	}
	// A wisp of smoke that hangs a moment.
	SpawnSmoke(Location + F * 12.f * Scale, F * 70.f + FVector(0.f, 0.f, 25.f), 5.f * Scale, 32.f * Scale, FMath::FRandRange(0.5f, 0.8f),
		FLinearColor(0.32f, 0.32f, 0.33f), 0.16f);
	// Round 4: the muzzle's gas - a soft grey ring thrown out sideways and forward that thins at once (near the camera
	// only: a battle's worth of distant guns does not need it).
	const APlayerController* ViewPC = GetWorld()->GetFirstPlayerController();
	if (CVarGunImpactExtras.GetValueOnGameThread() > 0.f && ViewPC && ViewPC->PlayerCameraManager
		&& FVector::DistSquared(ViewPC->PlayerCameraManager->GetCameraLocation(), Location) < FMath::Square(2500.f))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = Spin + i * (2.f * PI / 3.f) + 0.5f;
			SpawnSmoke(Location + F * 5.f * Scale, ((Side * FMath::Cos(A) + Up * FMath::Sin(A)) * 130.f + F * 110.f) * Scale, 3.f * Scale, 20.f * Scale,
				FMath::FRandRange(0.3f, 0.45f), FLinearColor(0.36f, 0.36f, 0.37f), 0.1f);
		}
	}
}

void UZSBloodSubsystem::SpawnBodySparks(const FVector& Where, const FVector& Direction, const FLinearColor& Colour, float Scale)
{
	EnsureResources();
	const FVector D = Direction.GetSafeNormal();
	const FVector Back = -D;
	const FLinearColor C(Colour.R, Colour.G, Colour.B, 1.f);
	const FLinearColor Hot = FLinearColor::LerpUsingHSV(C, FLinearColor(1.f, 0.85f, 0.6f), 0.55f) * 1.4f;
	// The flash of the strike itself.
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Where + Back * 3.f;
		P->Velocity = FVector::ZeroVector;
		P->Size = FMath::FRandRange(9.f, 13.f) * Scale;
		P->EndSize = P->Size * 1.3f;
		P->MaxLife = 0.05f;
		P->Opacity = 0.9f;
		P->Color = Hot;
	}
	// Sparks thrown back off the plate, falling.
	const int32 N = FMath::RoundToInt32(FMath::FRandRange(9.f, 14.f) * FMath::Clamp(Scale, 0.5f, 2.f));
	for (int32 i = 0; i < N; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Where + Back * 2.f;
		P->Velocity = FMath::VRandCone((Back + FVector(0.f, 0.f, 0.35f)).GetSafeNormal(), FMath::DegreesToRadians(62.f)) * FMath::FRandRange(380.f, 1300.f);
		P->Size = FMath::FRandRange(0.5f, 1.0f);
		P->EndSize = P->Size * 0.5f;
		P->MaxLife = FMath::FRandRange(0.15f, 0.42f);
		P->Gravity = 0.9f;
		P->Drag = 1.4f;
		P->Stretch = 0.022f;
		P->Opacity = 1.f;
		P->Color = (i % 3 == 0) ? C * 1.6f : Hot;
	}
	// Ricochets: two or three that skip on past him, nearly along the round's own line, fast and long.
	const int32 R = FMath::RandRange(1, 3);
	for (int32 i = 0; i < R; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Where;
		P->Velocity = FMath::VRandCone((D + FVector(0.f, 0.f, 0.25f)).GetSafeNormal(), FMath::DegreesToRadians(35.f)) * FMath::FRandRange(2200.f, 3400.f);
		P->Size = FMath::FRandRange(0.9f, 1.4f);
		P->EndSize = P->Size * 0.6f;
		P->MaxLife = FMath::FRandRange(0.12f, 0.2f);
		P->Gravity = 0.3f;
		P->Drag = 0.6f;
		P->Stretch = 0.012f;
		P->Opacity = 1.f;
		P->Color = C * 1.8f;
	}
}

void UZSBloodSubsystem::SpawnDust(const FVector& Location, const FVector& Velocity, float Scale)
{
	EnsureResources();
	FParticle* P = AddParticle(EKind::Puff);
	P->Location = Location + FMath::VRand() * 8.f;
	P->Velocity = Velocity + FMath::VRand() * 40.f + FVector(0.f, 0.f, 30.f);
	P->Size = 10.f * Scale;
	P->EndSize = FMath::FRandRange(45.f, 70.f) * Scale;
	P->MaxLife = FMath::FRandRange(0.6f, 1.0f);
	P->Drag = 3.f;
	P->Gravity = -0.02f;
	P->Opacity = 0.3f;
	P->Color = DustColor * 0.8f;
}

UMaterialInterface* UZSBloodSubsystem::PackBlood(bool bPool)
{
	static IConsoleVariable* PackVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.PackBlood"));
	if (!ZSRaidGunFX::FXOn(this) || (PackVar && PackVar->GetInt() == 0))
	{
		return nullptr;
	}
	if (!bPackTried)
	{
		bPackTried = true;
		for (int32 i = 1; i <= 4; ++i)
		{
			const FString N = FString::Printf(TEXT("MI_BloodPuddle_%02d"), i);
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/RealisticBlood/_Commons/Materials/Decals/Puddles/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				// (Round 4: a dynamic instance of each, so the pools' shine can be set - zs.Blood.PoolLook. Nothing is saved.)
				float S = -1.f, K = -1.f, X = -1.f;
				if (!M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("SpecularValue")), S)) { S = -1.f; }
				if (!M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Darkness")), K)) { K = -1.f; }
				if (!M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("DistortIntensity")), X)) { X = -1.f; }
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, this);
				PoolBase.Add(FVector3f(S, K, X));
				PackPools.Add(D ? static_cast<UMaterialInterface*>(D) : M);
				UE_LOG(LogZS, Log, TEXT("Blood pool look: %s SpecularValue %.3f, Darkness %.3f, DistortIntensity %.3f"), *N, S, K, X);
			}
		}
		for (int32 i = 1; i <= 6; ++i)
		{
			const FString N = FString::Printf(TEXT("MI_BloodSplatterDecal_%02d"), i);
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/RealisticBlood/_Commons/Materials/Decals/Splatter/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				PackSplats.Add(M);
			}
		}
	}
	if (bPool)
	{
		ApplyPoolLook();
	}
	const TArray<TObjectPtr<UMaterialInterface>>& From = bPool ? PackPools : PackSplats;
	return From.Num() ? From[FMath::RandRange(0, From.Num() - 1)].Get() : nullptr;
}

void UZSBloodSubsystem::ApplyPoolLook()
{
	const FString Look = CVarBloodPoolLook.GetValueOnGameThread();
	if (Look == PoolLookApplied)
	{
		return;
	}
	PoolLookApplied = Look;
	TArray<FString> P;
	Look.Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(P);
	auto Scale = [&P](int32 i) { return P.IsValidIndex(i) ? FMath::Clamp(FCString::Atof(*P[i]), 0.f, 4.f) : 1.f; };
	for (int32 i = 0; i < PackPools.Num() && i < PoolBase.Num(); ++i)
	{
		if (UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(PackPools[i].Get()))
		{
			if (PoolBase[i].X >= 0.f) { D->SetScalarParameterValue(TEXT("SpecularValue"), PoolBase[i].X * Scale(0)); }
			if (PoolBase[i].Y >= 0.f) { D->SetScalarParameterValue(TEXT("Darkness"), PoolBase[i].Y * Scale(1)); }
			if (PoolBase[i].Z >= 0.f) { D->SetScalarParameterValue(TEXT("DistortIntensity"), PoolBase[i].Z * Scale(2)); }
		}
	}
}

void UZSBloodSubsystem::SpawnPool(const FVector& Location)
{
	if (NoBlood()) { return; }
	if (!UZSGoreSubsystem::BloodEnabled())
	{
		return;
	}
	EnsureResources();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSBloodPool), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 50.f), Location - FVector(0.f, 0.f, 200.f), ECC_Visibility, Params))
	{
		UMaterialInterface* Wet = DustPool ? DustPool.Get() : PackBlood(true);
		if (FDecalSlot* Slot = NextSlot(BloodDecals, NextBlood, MaxBloodDecals, Wet ? Wet : (PoolMaterial ? PoolMaterial.Get() : SplatMaterial.Get())))
		{
			FRotator Rot = (-Hit.ImpactNormal).Rotation();
			Rot.Roll = FMath::FRandRange(0.f, 360.f);
			Slot->Decal->SetWorldLocationAndRotation(Hit.ImpactPoint, Rot);
			if (Slot->MID) { Slot->MID->SetScalarParameterValue(TEXT("Frame"), 0.f); }
			// A body bleeds out: a wide dark pool that keeps creeping outward for a few seconds.
			Slot->TargetSize = FMath::FRandRange(85.f, 135.f);
			Slot->Grow = 0.f;
			Slot->GrowRate = 0.22f;
			Slot->Decal->DecalSize = FVector(10.f, 1.f, 1.f);
			Slot->Decal->MarkRenderStateDirty();
		}
	}
}

UZSBloodSubsystem::FDecalSlot* UZSBloodSubsystem::NextSlot(TArray<FDecalSlot>& Pool, int32& Next, int32 Max, UMaterialInterface* Material)
{
	if (!Material || !Host)
	{
		return nullptr;
	}
	FDecalSlot* Slot = nullptr;
	if (Pool.Num() < Max)
	{
		Slot = &Pool.AddDefaulted_GetRef();
		Slot->Decal = NewObject<UDecalComponent>(Host);
		Slot->Decal->SetupAttachment(Host->GetRootComponent());
		Slot->Decal->SetFadeScreenSize(0.0004f);
		Slot->Decal->RegisterComponent();
	}
	else
	{
		Slot = &Pool[Next];
		Next = (Next + 1) % Pool.Num();
	}
	// The pack's blood is drawn as saved (nothing of it is set per splat): put it straight on, so a firefight does not
	// make a new material instance every hit. (Round 4: the owner's blood decals and the oil, the same.)
	const bool bPack = PackPools.Contains(Material) || PackSplats.Contains(Material) || OwnerSplats.Contains(Material) || OilSplats.Contains(Material)
		|| (OilPool && Material == OilPool.Get()) || DustSplats.Contains(Material) || (DustPool && Material == DustPool.Get());   // (an instance of an instance is refused: the ground showed squares of the engine's default)
	Slot->Aspect = 1.f;
	if (bPack)
	{
		if (Slot->Decal->GetDecalMaterial() != Material)
		{
			Slot->Decal->SetDecalMaterial(Material);
		}
		Slot->MID = nullptr;
	}
	else if (!Slot->MID || Slot->MID->Parent != Material)
	{
		Slot->MID = UMaterialInstanceDynamic::Create(Material, Slot->Decal);
		Slot->Decal->SetDecalMaterial(Slot->MID);
	}
	Slot->Grow = 1.f;
	return Slot;
}

void UZSBloodSubsystem::SpawnSplat(const FVector& Location, const FVector& Normal, float Size)
{
	if (NoBlood()) { return; }
	EnsureResources();
	UMaterialInterface* Wet = PackBlood(false);
	FDecalSlot* Slot = NextSlot(BloodDecals, NextBlood, MaxBloodDecals, Wet ? Wet : SplatMaterial.Get());
	if (!Slot)
	{
		return;
	}
	// Decals project along X: point it into the surface, random spin around the normal.
	FRotator Rot = (-Normal).Rotation();
	Rot.Roll = FMath::FRandRange(0.f, 360.f);
	Slot->Decal->SetWorldLocationAndRotation(Location, Rot);
	Slot->Decal->SortOrder = NextBlood;
	if (Slot->MID) { Slot->MID->SetScalarParameterValue(TEXT("Frame"), float(FMath::RandRange(0, 3))); }
	Slot->TargetSize = Size;
	Slot->Grow = 0.6f;   // splats hit the wall almost at once, then run out a little
	Slot->GrowRate = 2.5f;
	Slot->Decal->DecalSize = FVector(12.f, Size * 0.6f, Size * 0.6f);
	Slot->Decal->MarkRenderStateDirty();
}

// ---- World impacts ----------------------------------------------------------------------------

EZSSurface UZSBloodSubsystem::SurfaceOf(const FHitResult& Hit)
{
	const UPrimitiveComponent* Comp = Hit.GetComponent();
	if (!Comp)
	{
		return EZSSurface::Concrete;
	}
	FString Name;
	if (const UMaterialInterface* M = Comp->GetMaterial(0))
	{
		Name = M->GetName();
	}
	if (const AActor* A = Hit.GetActor())
	{
		Name += TEXT(" ") + A->GetName();
	}
	Name += TEXT(" ") + Comp->GetName();
	Name.ToLowerInline();
	auto Has = [&Name](std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* W : Words) { if (Name.Contains(W)) { return true; } }
		return false;
	};
	if (Has({ TEXT("glass"), TEXT("window") })) { return EZSSurface::Glass; }
	if (Has({ TEXT("metal"), TEXT("rust"), TEXT("steel"), TEXT("iron"), TEXT("car"), TEXT("pipe"), TEXT("tank"), TEXT("container"),
		TEXT("corrugated"), TEXT("vent"), TEXT("grate"), TEXT("locker"), TEXT("door"), TEXT("lamp"), TEXT("crate") })) { return EZSSurface::Metal; }
	if (Has({ TEXT("wood"), TEXT("plank"), TEXT("board"), TEXT("pallet"), TEXT("tree"), TEXT("bark") })) { return EZSSurface::Wood; }
	if (Has({ TEXT("dirt"), TEXT("ground"), TEXT("grass"), TEXT("soil"), TEXT("mud"), TEXT("debris"), TEXT("sand"), TEXT("landscape") })) { return EZSSurface::Dirt; }
	return EZSSurface::Concrete;
}

void UZSBloodSubsystem::SpawnImpact(const FHitResult& Hit, const FVector& Direction, bool bPlaySound)
{
	EnsureResources();
	EZSSurface Surface = SurfaceOf(Hit);
	const FVector N = Hit.ImpactNormal;
	const FVector P0 = Hit.ImpactPoint + N * 1.5f;
	const FVector Reflect = FMath::GetReflectionVector(Direction.GetSafeNormal(), N);
	// The mission: the Realistic Gun VFX strike for the surface (sand, mud brick, metal, wood...) and the Gun Sounds
	// pack's bullet strike; the compound's mud-brick walls take a hole (the name says mud, but they are walls).
	const bool bPackFX = ZSRaidGunFX::FXOn(this) && ZSRaidGunFX::Impact(this, Hit, Direction);
	if (bPackFX && Surface == EZSSurface::Dirt)
	{
		const UPrimitiveComponent* C = Hit.GetComponent();
		const UMaterialInterface* M = C ? C->GetMaterial(int32(Hit.ElementIndex)) : nullptr;
		const UMaterial* Base = M ? M->GetMaterial() : nullptr;   // (the walls wear dynamic instances: their base names it)
		if (M && (M->GetName().Contains(TEXT("RaidMud")) || (Base && Base->GetName().Contains(TEXT("RaidMud")))))
		{
			Surface = EZSSurface::Concrete;
		}
	}
	if (bPlaySound && ZSRaidGunFX::SoundsOn(this))
	{
		static double LastHit = 0.0;
		const double NowS = GetWorld()->GetTimeSeconds();
		if (NowS - LastHit > 0.035 || NowS < LastHit)
		{
			if (USoundBase* Strike = ZSRaidGunFX::HitSound(Hit, false))
			{
				LastHit = NowS;
				static IConsoleVariable* HitVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.HitVolume"));
				UGameplayStatics::PlaySoundAtLocation(this, Strike, Hit.ImpactPoint, 0.8f * (HitVar ? HitVar->GetFloat() : 1.f), FMath::FRandRange(0.95f, 1.05f));
				bPlaySound = false;
			}
		}
	}

	// Bullet hole (not on glass: it'd float on the transparent pane).
	if (Surface != EZSSurface::Glass && Surface != EZSSurface::Dirt)
	{
		if (FDecalSlot* Slot = NextSlot(HoleDecals, NextHole, MaxHoleDecals, HoleMaterial))
		{
			FRotator Rot = (-N).Rotation();
			Rot.Roll = FMath::FRandRange(0.f, 360.f);
			Slot->Decal->SetWorldLocationAndRotation(Hit.ImpactPoint, Rot);
			const float S = Surface == EZSSurface::Metal ? FMath::FRandRange(3.f, 4.5f) : FMath::FRandRange(5.f, 8.f);
			Slot->Decal->DecalSize = FVector(4.f, S, S);
			Slot->TargetSize = S;
			Slot->Grow = 1.f;
			if (Slot->MID)
			{
				Slot->MID->SetScalarParameterValue(TEXT("Frame"), float(FMath::RandRange(0, 3)));
				Slot->MID->SetScalarParameterValue(TEXT("Metal"), Surface == EZSSurface::Metal ? 0.8f : 0.f);
			}
			Slot->Decal->MarkRenderStateDirty();
		}
	}

	if (bPackFX)
	{
		// (The pack's strike has its own dust, chips and sparks.) Round 4 (zs.Gun.ImpactExtras): what it lacks on top - brick
		// and mud-brick shed grit that falls and a haze that hangs a moment, metal throws long sparks off at the bounce,
		// earth kicks clods up and back down, wood splinters. Not within 3 m of the lens (it hid the reticle there).
		const float Extras = CVarGunImpactExtras.GetValueOnGameThread();
		const APlayerController* ViewPC = GetWorld()->GetFirstPlayerController();
		const float LensDist = ViewPC && ViewPC->PlayerCameraManager ? FVector::Dist(ViewPC->PlayerCameraManager->GetCameraLocation(), Hit.ImpactPoint) : 1.e6f;
		if (Extras > 0.f && LensDist > 300.f && Surface != EZSSurface::Glass && Surface != EZSSurface::Flesh)
		{
			const bool bMetal = Surface == EZSSurface::Metal, bDirt = Surface == EZSSurface::Dirt, bWood = Surface == EZSSurface::Wood;
			const int32 Bits = FMath::RoundToInt((bMetal ? FMath::RandRange(5, 9) : FMath::RandRange(4, 7)) * FMath::Min(Extras, 2.f));
			for (int32 i = 0; i < Bits; ++i)
			{
				FParticle* P = AddParticle(bMetal ? EKind::Spark : EKind::Drop);
				P->Location = P0;
				if (bMetal)
				{
					P->Velocity = FMath::VRandCone((Reflect + N * 0.35f).GetSafeNormal(), FMath::DegreesToRadians(28.f)) * FMath::FRandRange(700.f, 1700.f);
					P->Size = FMath::FRandRange(0.3f, 0.6f);
					P->EndSize = P->Size * 0.4f;
					P->MaxLife = FMath::FRandRange(0.15f, 0.45f);
					P->Gravity = 0.9f;
					P->Drag = 1.2f;
					P->Stretch = 0.025f;
					P->Color = SparkColor;
				}
				else
				{
					P->Velocity = FMath::VRandCone((N * 1.4f + Reflect * 0.5f + FVector(0.f, 0.f, 0.4f)).GetSafeNormal(), FMath::DegreesToRadians(bDirt ? 30.f : 45.f)) * FMath::FRandRange(bDirt ? 220.f : 160.f, bDirt ? 520.f : 460.f);
					P->Size = bDirt ? FMath::FRandRange(0.9f, 2.f) : FMath::FRandRange(0.5f, 1.4f);
					P->EndSize = P->Size;
					P->MaxLife = FMath::FRandRange(0.5f, 1.1f);
					P->Gravity = 1.f;
					P->Stretch = bWood ? 0.008f : 0.003f;
					P->Color = (bDirt ? DirtColor * 0.55f : (bWood ? WoodColor : ChipColor)) * FMath::FRandRange(0.8f, 1.2f);
				}
			}
			if (!bMetal)
			{
				// The haze: a slow grey-brown cloud that rises a little and thins over two seconds.
				const FLinearColor Haze = bDirt ? DirtColor : (bWood ? WoodColor : DustColor);
				for (int32 i = 0; i < 2; ++i)
				{
					FParticle* P = AddParticle(EKind::Puff);
					P->Location = P0 + N * FMath::FRandRange(4.f, 12.f);
					P->Velocity = (N * FMath::FRandRange(20.f, 50.f) + FMath::VRand() * 12.f + FVector(0.f, 0.f, 14.f));
					P->Size = FMath::FRandRange(10.f, 16.f);
					P->EndSize = P->Size * FMath::FRandRange(3.5f, 5.f);
					P->MaxLife = FMath::FRandRange(1.6f, 2.6f);
					P->Drag = 1.6f;
					P->Gravity = -0.01f;
					P->Opacity = FMath::FRandRange(0.12f, 0.2f) * FMath::Min(Extras, 1.5f);
					P->Color = Haze * FMath::FRandRange(0.9f, 1.1f);
				}
			}
		}
		if (bPlaySound)
		{
			PlayImpactSound(Surface, Hit.ImpactPoint);
		}
		return;
	}
	// Dust / dirt plume off the surface.
	const bool bDusty = Surface == EZSSurface::Concrete || Surface == EZSSurface::Dirt || Surface == EZSSurface::Wood;
	const FLinearColor Puff = Surface == EZSSurface::Dirt ? DirtColor : (Surface == EZSSurface::Wood ? WoodColor : DustColor);
	const int32 Puffs = bDusty ? 4 : 2;
	for (int32 i = 0; i < Puffs; ++i)
	{
		FParticle* P = AddParticle(EKind::Puff);
		P->Location = P0;
		P->Velocity = FMath::VRandCone((N * 2.f + Reflect).GetSafeNormal(), FMath::DegreesToRadians(30.f)) * FMath::FRandRange(60.f, 260.f);
		P->Size = FMath::FRandRange(4.f, 8.f);
		P->EndSize = P->Size * FMath::FRandRange(4.f, 7.f);
		P->MaxLife = FMath::FRandRange(0.6f, 1.3f);
		P->Drag = 3.5f;
		P->Gravity = -0.03f;
		P->Opacity = bDusty ? FMath::FRandRange(0.35f, 0.6f) : 0.18f;
		P->Color = Puff * FMath::FRandRange(0.85f, 1.15f);
	}
	// Chips / splinters / glass shards: little dark specks that fall.
	const int32 Chips = Surface == EZSSurface::Metal ? 0 : 6;
	for (int32 i = 0; i < Chips; ++i)
	{
		FParticle* P = AddParticle(EKind::Drop);
		P->Location = P0;
		P->Velocity = FMath::VRandCone((N + Reflect * 0.6f).GetSafeNormal(), FMath::DegreesToRadians(40.f)) * FMath::FRandRange(200.f, 550.f);
		P->Size = FMath::FRandRange(0.5f, 1.3f);
		P->EndSize = P->Size;
		P->MaxLife = FMath::FRandRange(0.4f, 0.8f);
		P->Gravity = 1.f;
		P->Stretch = 0.004f;
		P->Color = Surface == EZSSurface::Glass ? FLinearColor(0.6f, 0.65f, 0.7f) : (Surface == EZSSurface::Wood ? WoodColor : ChipColor);
	}
	// Sparks off metal (and the odd one off concrete).
	const int32 Sparks = Surface == EZSSurface::Metal ? FMath::RandRange(6, 11) : (Surface == EZSSurface::Concrete && FMath::FRand() < 0.3f ? 2 : 0);
	for (int32 i = 0; i < Sparks; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = P0;
		P->Velocity = FMath::VRandCone((Reflect + N * 0.5f).GetSafeNormal(), FMath::DegreesToRadians(35.f)) * FMath::FRandRange(500.f, 1400.f);
		P->Size = FMath::FRandRange(0.35f, 0.7f);
		P->EndSize = P->Size * 0.5f;
		P->MaxLife = FMath::FRandRange(0.12f, 0.35f);
		P->Gravity = 0.8f;
		P->Drag = 1.5f;
		P->Stretch = 0.02f;
		P->Color = SparkColor;
	}
	if (bPlaySound)
	{
		PlayImpactSound(Surface, Hit.ImpactPoint);
	}
}

void UZSBloodSubsystem::SpawnArmorHit(const FVector& Where, const FVector& Direction, bool bBreak)
{
	EnsureResources();
	const FVector Back = -Direction.GetSafeNormal();
	const int32 Sparks = bBreak ? 26 : FMath::RandRange(7, 12);
	for (int32 i = 0; i < Sparks; ++i)
	{
		FParticle* P = AddParticle(EKind::Spark);
		P->Location = Where + Back * 2.f;
		P->Velocity = FMath::VRandCone(Back, FMath::DegreesToRadians(bBreak ? 70.f : 45.f)) * FMath::FRandRange(450.f, bBreak ? 1600.f : 1200.f);
		P->Size = FMath::FRandRange(0.4f, 0.8f);
		P->EndSize = P->Size * 0.5f;
		P->MaxLife = FMath::FRandRange(0.12f, 0.35f);
		P->Gravity = 0.8f;
		P->Drag = 1.5f;
		P->Stretch = 0.02f;
		P->Color = SparkColor;
	}
	for (int32 i = 0; bBreak && i < 8; ++i)
	{
		// Bits of plate falling away.
		FParticle* P = AddParticle(EKind::Drop);
		P->Location = Where;
		P->Velocity = FMath::VRandCone(Back + FVector(0.f, 0.f, 0.6f), FMath::DegreesToRadians(55.f)) * FMath::FRandRange(180.f, 420.f);
		P->Size = FMath::FRandRange(1.4f, 2.6f);
		P->EndSize = P->Size;
		P->MaxLife = FMath::FRandRange(0.6f, 1.0f);
		P->Gravity = 1.f;
		P->Color = FLinearColor(0.16f, 0.17f, 0.18f);
	}
	PlayImpactSound(EZSSurface::Metal, Where);
	if (bBreak)
	{
		PlayImpactSound(EZSSurface::Metal, Where + FVector(0.f, 0.f, 10.f));
	}
}

void UZSBloodSubsystem::PlayImpactSound(EZSSurface Surface, const FVector& Location)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastImpactSoundTime < 0.045)
	{
		return;
	}
	LastImpactSoundTime = Now;
	if (const TObjectPtr<USoundBase>* S = ImpactSounds.Find(uint8(Surface)); S && *S)
	{
		// Quieter with distance from the listener (the cues are 2D one-shots).
		float Volume = 0.55f;
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Volume *= FMath::GetMappedRangeValueClamped(FVector2D(300.f, 3500.f), FVector2D(1.f, 0.15f), FVector::Dist(Cam->GetCameraLocation(), Location));
		}
		UGameplayStatics::PlaySoundAtLocation(this, *S, Location, Volume, FMath::FRandRange(0.9f, 1.1f));
	}
}

// ---- Tick ------------------------------------------------------------------------------------

void UZSBloodSubsystem::UpdateISM(UInstancedStaticMeshComponent* ISM, EKind Kind, const FVector& CamLoc)
{
	if (!ISM)
	{
		return;
	}
	TArray<FTransform> Transforms;
	TArray<float> Custom;
	// (In the valley's hard light the drops showed for what they were: dark splinters a foot long, a comic's burst. Fine specks there.)
	const bool bFine = Kind == EKind::Drop && AZSRaidTerrain::IsSealTheatre();
	for (const FParticle& P : Particles)
	{
		if (P.Kind != Kind)
		{
			continue;
		}
		const float A = P.Life / P.MaxLife;
		const float Size = FMath::Lerp(P.Size, P.EndSize, 1.f - FMath::Square(1.f - A)) * (bFine ? 0.4f : 1.f);
		FVector ToCam = (CamLoc - P.Location).GetSafeNormal();
		if (ToCam.IsNearlyZero()) { ToCam = FVector::UpVector; }
		FVector Along = P.Velocity;
		float Length = Size;
		if (P.Stretch > 0.f && !Along.IsNearlyZero())
		{
			Length = Size + P.Velocity.Size() * P.Stretch * Size * (bFine ? 0.45f : 1.f);
		}
		else
		{
			Along = FVector::CrossProduct(ToCam, FVector::UpVector);   // any axis in the plane; spin by life for puffs
			Along = Along.RotateAngleAxis(P.Life * 40.f + (P.MaxLife * 997.f), ToCam);
			if (Along.IsNearlyZero()) { Along = FVector::ForwardVector; }
		}
		const FMatrix M = FRotationMatrix::MakeFromZX(ToCam, Along);
		// Plane mesh is 100 x 100 cm.
		Transforms.Emplace(M.Rotator(), P.Location, FVector(Length / 100.f, Size / 100.f, 1.f));
		float Fade = Kind == EKind::Puff ? (1.f - A) * FMath::Min(1.f, A * 12.f) : (1.f - A * A);
		Custom.Add(P.Opacity * Fade);
		Custom.Add(P.Color.R);
		Custom.Add(P.Color.G);
		Custom.Add(P.Color.B);
	}

	if (ISM->GetInstanceCount() != Transforms.Num())
	{
		ISM->ClearInstances();
		if (Transforms.Num() > 0)
		{
			ISM->AddInstances(Transforms, false, true, false);
		}
	}
	else if (Transforms.Num() > 0)
	{
		ISM->BatchUpdateInstancesTransforms(0, Transforms, true, false, true);
	}
	for (int32 i = 0; i < Transforms.Num(); ++i)
	{
		ISM->SetCustomData(i, TArrayView<const float>(&Custom[i * 4], 4), false);
	}
	if (Transforms.Num() > 0)
	{
		ISM->MarkRenderStateDirty();
	}
}

void UZSBloodSubsystem::Tick(float DeltaTime)
{
	if (!Host)
	{
		return;
	}
	if (PackPools.Num())
	{
		ApplyPoolLook();	// (live, for tests: a no-op unless zs.Blood.PoolLook changed)
	}
	const float G = -980.f;
	for (int32 i = Particles.Num() - 1; i >= 0; --i)
	{
		FParticle& P = Particles[i];
		if (P.bFresh) { P.bFresh = false; } else { P.Life += DeltaTime; }
		if (P.Life >= P.MaxLife)
		{
			Particles.RemoveAtSwap(i, EAllowShrinking::No);
			continue;
		}
		P.Velocity.Z += G * P.Gravity * DeltaTime;
		P.Velocity *= FMath::Max(0.f, 1.f - P.Drag * DeltaTime);
		P.Location += P.Velocity * DeltaTime;
	}

	// Growing decals.
	auto GrowPool = [DeltaTime](TArray<FDecalSlot>& Pool)
	{
		for (FDecalSlot& S : Pool)
		{
			if (S.Grow < 1.f && S.Decal)
			{
				S.Grow = FMath::Min(1.f, S.Grow + DeltaTime * S.GrowRate);
				const float E = 1.f - FMath::Square(1.f - S.Grow);
				S.Decal->DecalSize = FVector(S.Decal->DecalSize.X, S.TargetSize * E * S.Aspect, S.TargetSize * E);
				S.Decal->MarkRenderStateDirty();
			}
		}
	};
	GrowPool(BloodDecals);
	TickVictims(DeltaTime);

	FVector CamLoc = FVector::ZeroVector;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}
	UpdateISM(PuffISM, EKind::Puff, CamLoc);
	UpdateISM(DropISM, EKind::Drop, CamLoc);
	UpdateISM(SparkISM, EKind::Spark, CamLoc);
}

// ---- Round 4: the mission's rich blood ----------------------------------------------------------

void UZSBloodSubsystem::EnsureRich()
{
	MaxBloodDecals = FMath::Clamp(CVarBloodMaxDecals.GetValueOnGameThread(), 40, 600);
	if (bRichTried)
	{
		return;
	}
	bRichTried = true;
	// The owner's blood decals (Blooddecals.zip: twenty wet, normal-mapped splatters).
	for (int32 i = 1; i <= 20; ++i)
	{
		if (i == 8 || (i >= 15 && i <= 17)) { continue; }   // (boot prints and a hand)
		const FString N = (i == 15 || i == 16) ? FString::Printf(TEXT("M_Blood_%d"), i) : FString::Printf(TEXT("M_blood_%d"), i);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/blooddecals/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			OwnerSplats.Add(M);
		}
	}
	// The valley: blood in dust. Our own splat and pool, dark, and soaked in rather than lying wet (the packs' read as red paint in the sun).
	if (AZSRaidTerrain::IsSealTheatre())
	{
		const FLinearColor Dry(CVarBloodDust.GetValueOnGameThread(), CVarBloodDust.GetValueOnGameThread() * 0.62f, CVarBloodDust.GetValueOnGameThread() * 0.55f, 1.f);
		if (UMaterialInterface* Splat = LoadMat(TEXT("MI_ZS_BloodSplat")))
		{
			for (int32 f = 0; f < 4; ++f)
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Splat, this);
				M->SetScalarParameterValue(TEXT("Frame"), float(f));
				M->SetVectorParameterValue(TEXT("Tint"), Dry);
				M->SetScalarParameterValue(TEXT("RoughThin"), 0.9f);
				M->SetScalarParameterValue(TEXT("RoughThick"), 0.55f);
				DustSplats.Add(M);
			}
		}
		if (UMaterialInterface* Pool = LoadMat(TEXT("MI_ZS_BloodPool")))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Pool, this);
			M->SetVectorParameterValue(TEXT("Tint"), Dry);
			M->SetScalarParameterValue(TEXT("RoughThin"), 0.85f);
			M->SetScalarParameterValue(TEXT("RoughThick"), 0.4f);
			DustPool = M;
		}
	}
	// Oil for the converted men: our splat and pool, near black and glossy.
	if (UMaterialInterface* Splat = LoadMat(TEXT("MI_ZS_BloodSplat")))
	{
		for (int32 f = 0; f < 3; ++f)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Splat, this);
			M->SetScalarParameterValue(TEXT("Frame"), float(f));
			M->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.16f, 0.13f, 0.11f, 1.f));
			M->SetScalarParameterValue(TEXT("RoughThin"), 0.18f);
			M->SetScalarParameterValue(TEXT("RoughThick"), 0.02f);
			OilSplats.Add(M);
		}
	}
	if (UMaterialInterface* Pool = LoadMat(TEXT("MI_ZS_BloodPool")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Pool, this);
		M->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.14f, 0.12f, 0.1f, 1.f));
		M->SetScalarParameterValue(TEXT("RoughThin"), 0.12f);
		M->SetScalarParameterValue(TEXT("RoughThick"), 0.02f);
		OilPool = M;
	}
	WoundBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_BloodOverlay.M_ZS_BloodOverlay"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PackBlood(true);   // (the pack's puddles and splatters loaded now)
	for (const TCHAR* N : { TEXT("NS_BulletHit_Low"), TEXT("NS_BulletHit_Med"), TEXT("NS_BulletHit_High") }) { PackSpray(TEXT("Hit"), N); }
	for (const TCHAR* N : { TEXT("NS_BloodBurst_Low"), TEXT("NS_BloodBurst_Med") }) { PackSpray(TEXT("Burst"), N); }
	UE_LOG(LogZS, Log, TEXT("Blood (round 4): %d of the owner's decals, %d pack splatters, %d pack pools, oil %s, wounds %s, sprays %d"), OwnerSplats.Num(), PackSplats.Num(),
		PackPools.Num(), OilPool ? TEXT("yes") : TEXT("no"), WoundBase ? TEXT("yes") : TEXT("no"), Sprays.Num());
}

UNiagaraSystem* UZSBloodSubsystem::PackSpray(const TCHAR* Folder, const TCHAR* Name)
{
	const FString Key = FString(Folder) / Name;
	if (const TObjectPtr<UNiagaraSystem>* Found = Sprays.Find(Key))
	{
		return Found->Get();
	}
	UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Game/RealisticBlood/%s/Niagara/%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	Sprays.Add(Key, Sys);   // (a missing one is looked for once)
	return Sys;
}

bool UZSBloodSubsystem::SprayBudget()
{
	const double Now = GetWorld()->GetTimeSeconds();
	SprayTimes.RemoveAll([Now](double T) { return Now - T > 1.0 || T > Now; });
	if (SprayTimes.Num() >= FMath::Max(1, CVarBloodSprayRate.GetValueOnGameThread()))
	{
		return false;
	}
	SprayTimes.Add(Now);
	return true;
}

void UZSBloodSubsystem::NoteRound(AActor* Victim, FName Bone, const FVector& Where, const FVector& Dir, float Damage, bool bHead)
{
	Note.Victim = Victim;
	Note.Bone = Bone;
	Note.Where = Where;
	Note.Damage = Damage;
	Note.bHead = bHead;
	Note.Frame = GFrameCounter;
}

UMaterialInterface* UZSBloodSubsystem::SplatterDecal(bool bOil)
{
	if (bOil && OilSplats.Num() > 0)
	{
		return OilSplats[FMath::RandRange(0, OilSplats.Num() - 1)].Get();
	}
	if (DustSplats.Num() > 0) { return DustSplats[FMath::RandRange(0, DustSplats.Num() - 1)].Get(); }
	// Mostly the owner's wet splatters, now and then the pack's.
	if (OwnerSplats.Num() > 0 && (FMath::FRand() < 0.75f || PackSplats.Num() == 0))
	{
		return OwnerSplats[FMath::RandRange(0, OwnerSplats.Num() - 1)].Get();
	}
	if (UMaterialInterface* Pack = PackBlood(false))
	{
		return Pack;
	}
	return SplatMaterial.Get();
}

void UZSBloodSubsystem::PlaceSplat(const FVector& Location, const FVector& Normal, float Size, const FVector& Along, float Aspect, UMaterialInterface* Material, float Grow0, float GrowRate)
{
	if (NoBlood()) { return; }
	FDecalSlot* Slot = NextSlot(BloodDecals, NextBlood, MaxBloodDecals, Material);
	if (!Slot)
	{
		return;
	}
	const FVector N = Normal.GetSafeNormal();
	FVector Y = Along - N * FVector::DotProduct(Along, N);
	if (Y.SizeSquared() < 0.01f)
	{
		Y = FVector::CrossProduct(N, FMath::Abs(N.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector).RotateAngleAxis(FMath::FRandRange(0.f, 360.f), N);
	}
	else
	{
		Y = Y.GetSafeNormal().RotateAngleAxis(FMath::FRandRange(-12.f, 12.f), N);
	}
	// (Decals project along X: into the surface.)
	Slot->Decal->SetWorldLocationAndRotation(Location, FRotationMatrix::MakeFromXY(-N, Y).Rotator());
	Slot->Decal->SortOrder = NextBlood;
	if (Slot->MID) { Slot->MID->SetScalarParameterValue(TEXT("Frame"), float(FMath::RandRange(0, 3))); }
	Slot->TargetSize = Size * 0.5f;
	Slot->Aspect = FMath::Clamp(Aspect, 0.5f, 3.f);
	Slot->Grow = FMath::Clamp(Grow0, 0.f, 1.f);
	Slot->GrowRate = GrowRate;
	const float E = 1.f - FMath::Square(1.f - Slot->Grow);
	Slot->Decal->DecalSize = FVector(12.f, FMath::Max(1.f, Slot->TargetSize * E * Slot->Aspect), FMath::Max(1.f, Slot->TargetSize * E));
	Slot->Decal->MarkRenderStateDirty();
}

void UZSBloodSubsystem::PlacePool(const FVector& Ground, const FVector& Normal, float Size, bool bOil, float GrowRate)
{
	if (NoBlood()) { return; }
	UMaterialInterface* Wet = bOil ? OilPool.Get() : DustPool ? DustPool.Get() : PackBlood(true);
	if (DustPool) { Size *= 0.72f; }
	if (!Wet)
	{
		Wet = PoolMaterial ? PoolMaterial.Get() : SplatMaterial.Get();
	}
	PlaceSplat(Ground, Normal, Size, FVector::ZeroVector, FMath::FRandRange(0.85f, 1.2f), Wet, 0.04f, GrowRate);
}

UZSBloodSubsystem::FVictim* UZSBloodSubsystem::VictimFor(APawn* Who, bool bAdd)
{
	for (FVictim& V : Victims)
	{
		if (V.Who.Get() == Who)
		{
			return &V;
		}
	}
	if (!bAdd || !Who)
	{
		return nullptr;
	}
	if (Victims.Num() >= 64)
	{
		// (The oldest finished one gives way; if none has finished, the oldest of all.)
		int32 Drop = 0;
		for (int32 i = 0; i < Victims.Num(); ++i)
		{
			if (Victims[i].bPooled) { Drop = i; break; }
		}
		Victims.RemoveAt(Drop);
	}
	FVictim& V = Victims.AddDefaulted_GetRef();
	V.Who = Who;
	V.LastTrail = Who->GetActorLocation();
	if (const AZSRaidSoldier* S = Cast<AZSRaidSoldier>(Who))
	{
		// (The Reich's fire is red: a converted soldier - his blood runs with oil, the machine in him sparks.)
		V.bCyborg = S->BoltColor.A > 0.f && S->BoltColor.R > S->BoltColor.B * 1.5f;
		V.bBig = S->BodyScale > 1.15f;
	}
	return &V;
}

void UZSBloodSubsystem::AddWoundMark(FVictim& V, const FVector& Where, FName Bone, const FVector& Dir, float Radius)
{
	if (NoBlood()) { return; }
	const ACharacter* Ch = Cast<ACharacter>(V.Who.Get());
	USkeletalMeshComponent* M = Ch ? Ch->GetMesh() : nullptr;
	const USkeletalMesh* Asset = M ? M->GetSkeletalMeshAsset() : nullptr;
	const int32 BoneIndex = M && Bone != NAME_None ? M->GetBoneIndex(Bone) : INDEX_NONE;
	if (!WoundBase || !Asset || BoneIndex == INDEX_NONE)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = V.WoundMID.Get();
	if (!MID)
	{
		// Only on a body that wears no overlay of its own (a glow, a highlight): the wound overlay would take its place.
		if (M->GetOverlayMaterial())
		{
			return;
		}
		MID = UMaterialInstanceDynamic::Create(WoundBase, M);
		MID->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 100.f));
		V.WoundMID = MID;
		// The body and what he wears on the same skeleton (the stain lives in the shared bind pose: it shows on his
		// clothes and kit where the round went in).
		TInlineComponentArray<USkeletalMeshComponent*> Parts(Ch);
		for (USkeletalMeshComponent* P : Parts)
		{
			const USkeletalMesh* PA = P ? P->GetSkeletalMeshAsset() : nullptr;
			if (P && PA && (P == M || PA->GetSkeleton() == Asset->GetSkeleton()) && (!P->GetOverlayMaterial() || P == M))
			{
				P->SetOverlayMaterial(MID);
			}
		}
	}
	// World point -> the bone now -> the same spot in the bind pose (the material's pre-skinned space): the round's path
	// through the part, a little inside, long enough to show where it went in and where it came out.
	const FString B = Bone.ToString().ToLower();
	const bool bTorso = B.Contains(TEXT("spine")) || B.Contains(TEXT("pelvis")) || B.Contains(TEXT("clavicle"));
	const bool bHeadPart = B.Contains(TEXT("head")) || B.Contains(TEXT("neck"));
	const float Depth = bTorso ? 11.f : (bHeadPart ? 7.f : 4.f);
	float HalfLen = bTorso ? 21.f : (bHeadPart ? 13.f : 9.f);
	// (The SEAL raid: a man hit in his plates and still on his feet has a small dark mark where it went in - not a red
	// patch through to his back that he runs about with for the rest of the raid.)
	const UZSHealthComponent* Alive = V.Who->FindComponentByClass<UZSHealthComponent>();
	const bool bUp = AZSRaidTerrain::IsSealTheatre() && Alive && !Alive->IsDead();
	EZSRaidTeam Side = EZSRaidTeam::Hostile;
	const bool bOurs = bUp && AZSRaidSoldier::GetTeamOf(V.Who.Get(), Side) && Side == EZSRaidTeam::Seal;
	const float Widest = bOurs ? 4.2f : bUp ? 8.f : 13.f;
	if (bOurs) { Radius *= 0.42f; HalfLen = FMath::Min(HalfLen, 9.f); }
	else if (bUp) { Radius *= 0.75f; }
	const FVector D = Dir.GetSafeNormal();
	const FTransform BoneNow = M->GetBoneTransform(BoneIndex);
	const float S = FMath::Max(M->GetComponentScale().X, KINDA_SMALL_NUMBER);
	const FVector InBone = BoneNow.InverseTransformPosition(Where + D * Depth * S);
	const FVector DirInBone = BoneNow.InverseTransformVectorNoScale(D);
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	FTransform RefCS = FTransform::Identity;
	for (int32 i = BoneIndex; i != INDEX_NONE; i = Ref.GetParentIndex(i))
	{
		RefCS = RefCS * Ref.GetRefBonePose()[i];
	}
	const FVector P = RefCS.TransformPosition(InBone);
	const FVector Axis = D.IsNearlyZero() ? FVector::ZeroVector : RefCS.TransformVectorNoScale(DirInBone) * HalfLen;
	for (int32 i = 0; i < V.Wounds.Num(); ++i)
	{
		FVector4& W = V.Wounds[i];
		if (FVector::Dist(FVector(W.X, W.Y, W.Z), P) < W.W * 0.6f)
		{
			W.W = FMath::Max(W.W, FMath::Min(W.W + Radius * 0.2f, Widest));   // (a hit beside a wound opens it up)
			MID->SetScalarParameterValue(*FString::Printf(TEXT("R%d"), i), W.W);
			return;
		}
	}
	int32 Slot = V.Wounds.Num();
	if (Slot >= 8)
	{
		Slot = V.NextWound;
		V.NextWound = (V.NextWound + 1) % 8;
	}
	else
	{
		V.Wounds.AddDefaulted();
	}
	V.Wounds[Slot] = FVector4(P.X, P.Y, P.Z, Radius);
	MID->SetVectorParameterValue(*FString::Printf(TEXT("W%d"), Slot), FLinearColor(P.X, P.Y, P.Z, 0.f));
	MID->SetVectorParameterValue(*FString::Printf(TEXT("D%d"), Slot), FLinearColor(Axis.X, Axis.Y, Axis.Z, 0.f));
	MID->SetScalarParameterValue(*FString::Printf(TEXT("R%d"), Slot), Radius);
}

void UZSBloodSubsystem::SpawnRichHit(const FVector& Location, const FVector& Dir, float Intensity)
{
	if (NoBlood()) { return; }
	UWorld* World = GetWorld();
	EnsureRich();
	const float Amount = FMath::Clamp(CVarBloodAmount.GetValueOnGameThread(), 0.3f, 3.f);
	const float Gore = UZSGoreSubsystem::DismemberEnabled() ? 1.f : 0.7f;
	const float More = FMath::Clamp(CVarBloodMore.GetValueOnGameThread(), 0.f, 2.f);   // (round 6: a little more of everything)

	// Who, where and how hard: the player's round says (NoteRound, this frame); else the nearest man to the wound.
	APawn* Victim = nullptr;
	FName Bone = NAME_None;
	bool bHead = false;
	float Damage = 0.f;
	if (Note.Frame == GFrameCounter && Note.Victim.IsValid() && FVector::DistSquared(Note.Where, Location) < FMath::Square(80.f))
	{
		Victim = Cast<APawn>(Note.Victim.Get());
		Bone = Note.Bone;
		bHead = Note.bHead;
		Damage = Note.Damage;
	}
	if (!Victim)
	{
		TArray<FOverlapResult> Over;
		if (World->OverlapMultiByObjectType(Over, Location, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(50.f)))
		{
			float Best = FLT_MAX;
			for (const FOverlapResult& O : Over)
			{
				APawn* P = Cast<APawn>(O.GetActor());
				if (!P || P->IsPlayerControlled())
				{
					continue;
				}
				const float D2 = FVector::DistSquared(P->GetActorLocation(), Location);
				if (D2 < Best) { Best = D2; Victim = P; }
			}
		}
	}
	const ACharacter* Ch = Cast<ACharacter>(Victim);
	USkeletalMeshComponent* Mesh = Ch ? Ch->GetMesh() : nullptr;
	if (Mesh && Bone == NAME_None)
	{
		Bone = Mesh->FindClosestBone(Location);
	}
	if (!bHead && Bone != NAME_None)
	{
		const FString B = Bone.ToString();
		bHead = B.Contains(TEXT("head"), ESearchCase::IgnoreCase) || B.Contains(TEXT("neck"), ESearchCase::IgnoreCase);
	}
	const UZSHealthComponent* HC = Victim ? Victim->FindComponentByClass<UZSHealthComponent>() : nullptr;
	const bool bKill = HC && HC->IsDead();
	const bool bTracked = Victim && (Victim->IsA<AZSRaidSoldier>() || Victim->IsA<AZSRaidCivilian>());
	FVictim* V = bTracked ? VictimFor(Victim, true) : nullptr;
	const bool bCyborg = V && V->bCyborg;
	float Power = Damage > 0.f ? FMath::Clamp(Damage / 34.f, 0.6f, 2.4f) : FMath::Clamp(Intensity * 1.1f, 0.5f, 2.4f);
	Power *= (bHead ? 1.35f : 1.f) * (bKill ? 1.15f : 1.f);
	const double Now = World->GetTimeSeconds();

	FVector CamLoc = Location + Dir * -1000.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}
	const float CamDist = FVector::Dist(CamLoc, Location);
	// (Out the far side, near level: a round from above or below still throws it along the ground, never into the sky.)
	const FVector Flat = Dir.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Dir.GetSafeNormal2D();
	const float Len2D = FVector(Dir.X, Dir.Y, 0.f).Size();
	const float Slope = Len2D > KINDA_SMALL_NUMBER ? FMath::Clamp(Dir.Z / Len2D, -0.55f, 0.2f) : -0.55f;
	const FVector Out = FVector(Flat.X, Flat.Y, Slope).GetSafeNormal();

	// 1) The pack's spray out of the wound: its bullet hit (Low / Med / High by the round), a burst on a head shot.
	if (CamDist < 7000.f && SprayBudget())
	{
		const float NearLens = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 450.f), FVector2D(0.4f, 1.f), CamDist);
		const TCHAR* Size = NearLens < 0.99f ? TEXT("NS_BulletHit_Low") : (Power >= 1.45f ? TEXT("NS_BulletHit_High") : (Power >= 0.85f ? TEXT("NS_BulletHit_Med") : TEXT("NS_BulletHit_Low")));
		const FRotator Rot = CVarBloodSprayAxis.GetValueOnGameThread() == 1 ? FRotationMatrix::MakeFromZ(Out).Rotator() : Out.Rotation();
		const float SprayScale = FMath::Clamp(CVarBloodSprayScale.GetValueOnGameThread(), 0.f, 3.f) * FMath::Sqrt(Amount) * NearLens * (V && V->bBig ? 1.25f : 1.f);
		if (UNiagaraSystem* Sys = PackSpray(TEXT("Hit"), Size); Sys && SprayScale > 0.f)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sys, Location, Rot, FVector(SprayScale), true, true, ENCPoolMethod::AutoRelease);
		}
		else
		{
			ZSRaidGunFX::FleshHit(this, Location, Dir, FMath::Clamp(Power, 0.5f, 1.6f));
		}
		if (bHead && NearLens >= 0.99f && SprayScale > 0.f)
		{
			if (UNiagaraSystem* Burst = PackSpray(TEXT("Burst"), Power > 1.6f ? TEXT("NS_BloodBurst_Med") : TEXT("NS_BloodBurst_Low")))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Burst, Location + Out * 6.f, Rot, FVector(SprayScale * 0.8f), true, true, ENCPoolMethod::AutoRelease);
			}
		}
	}

	// 2) Our own: a mist out of the exit and a little back toward the shooter, and droplets that fall (oil among them in
	// a converted man), sparks off the machine in him.
	{
		int32 LiveMist = 0;
		for (const FParticle& Pt : Particles) { LiveMist += (Pt.Kind == EKind::Puff && Pt.Color.G < 0.02f && Pt.Color.R > Pt.Color.G * 5.f); }
		const int32 Mists = LiveMist > 30 ? 0 : FMath::RoundToInt((2.f + 1.5f * Power) * (1.f + 0.4f * More) * Gore * FMath::Sqrt(Amount));
		for (int32 i = 0; i < Mists; ++i)
		{
			FParticle* P = AddParticle(EKind::Puff);
			const bool bBack = i == 0;
			P->Location = Location + FMath::VRand() * 3.f;
			P->Velocity = FMath::VRandCone(bBack ? -Out : Out, FMath::DegreesToRadians(bBack ? 40.f : 24.f)) * FMath::FRandRange(90.f, 360.f) * (bBack ? 0.5f : 1.f);
			P->Size = FMath::FRandRange(4.f, 9.f);
			P->EndSize = P->Size * FMath::FRandRange(3.f, 4.5f) * FMath::Sqrt(Power) * (bBack ? 0.6f : 1.f) * (1.f + 0.15f * More);
			P->MaxLife = FMath::FRandRange(0.3f, 0.6f);
			P->Drag = 6.f;
			P->Gravity = 0.25f;
			P->Opacity = FMath::FRandRange(0.4f, 0.6f);
			P->Color = (bCyborg && i % 3 == 2) ? FLinearColor(0.012f, 0.011f, 0.01f) : MistColor * FMath::FRandRange(0.6f, 1.f);
		}
		const int32 Drops = FMath::RoundToInt((14.f + 16.f * Power) * (1.f + 0.35f * More) * Gore * Amount);
		for (int32 i = 0; i < Drops; ++i)
		{
			FParticle* P = AddParticle(EKind::Drop);
			const bool bBack = i % 5 == 0;
			P->Location = Location;
			P->Velocity = FMath::VRandCone(bBack ? -Out : Out, FMath::DegreesToRadians(bBack ? 35.f : 20.f)) * FMath::FRandRange(250.f, 820.f)
				+ FVector(0.f, 0.f, FMath::FRandRange(20.f, 160.f));
			P->Size = FMath::FRandRange(0.8f, 2.6f);
			P->EndSize = P->Size * 0.6f;
			P->MaxLife = FMath::FRandRange(0.45f, 1.0f);
			P->Gravity = 1.f;
			P->Drag = 0.6f;
			P->Stretch = 0.012f;
			P->Opacity = 1.f;
			P->Color = (bCyborg && i % 4 == 1) ? FLinearColor(0.014f, 0.013f, 0.012f) : DropColor * FMath::FRandRange(0.8f, 1.3f);
		}
		if (bCyborg)
		{
			const int32 Sparks = FMath::RandRange(5, 9);
			for (int32 i = 0; i < Sparks; ++i)
			{
				FParticle* P = AddParticle(EKind::Spark);
				P->Location = Location - Out * 2.f;
				P->Velocity = FMath::VRandCone((-Out + FVector(0.f, 0.f, 0.4f)).GetSafeNormal(), FMath::DegreesToRadians(55.f)) * FMath::FRandRange(300.f, 900.f);
				P->Size = FMath::FRandRange(0.4f, 0.8f);
				P->EndSize = P->Size * 0.5f;
				P->MaxLife = FMath::FRandRange(0.12f, 0.3f);
				P->Gravity = 0.9f;
				P->Drag = 1.5f;
				P->Stretch = 0.02f;
				P->Color = FLinearColor(1.f, 0.75f, 0.4f) * 1.3f;
			}
		}
	}

	// 3) Exit splatter on whatever is behind him within four metres (the wall, the floor): the owner's wet decals, run
	// long where they strike at a slant, bigger the closer the surface; more on a heavy round, a head shot or a kill.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSBloodExit), false);
	if (Victim)
	{
		Params.AddIgnoredActor(Victim);
	}
	const int32 Splats = FMath::Clamp(FMath::RoundToInt((1.f + (Power > 1.2f ? 1.f : 0.f) + (bHead ? 1.f : 0.f) + (bKill ? 0.6f : 0.f) + 0.7f * More) * Amount), 1, More > 0.f ? 5 : 4);
	int32 PlacedWall = 0, PlacedFloor = 0;
	FHitResult Hit;
	for (int32 i = 0; i < Splats; ++i)
	{
		const FVector Cone = FMath::VRandCone((Out + FVector(0.f, 0.f, -0.12f * i)).GetSafeNormal(), FMath::DegreesToRadians(7.f + 8.f * i));
		const FVector Start = Location + Out * 15.f;
		const float Reach = 430.f * (1.f + 0.2f * More) * FMath::Sqrt(FMath::Min(Power, 2.f));
		// (Nothing behind him within reach - open ground: the spatter falls on the ground a step or two behind him.)
		bool bStruck = World->LineTraceSingleByChannel(Hit, Start, Start + Cone * Reach, ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>());
		if (!bStruck)
		{
			const FVector Fall = (Cone + FVector(0.f, 0.f, -0.75f - 0.2f * FMath::FRand())).GetSafeNormal();
			bStruck = World->LineTraceSingleByChannel(Hit, Start, Start + Fall * Reach, ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>());
		}
		if (bStruck)
		{
			const float Near = 1.f - Hit.Time * 0.55f;
			const float Size = FMath::FRandRange(60.f, 115.f) * (1.f + 0.15f * More) * Near * FMath::Sqrt(Power) * FMath::Sqrt(Amount);
			const float Cos = FMath::Abs(FVector::DotProduct(Cone, Hit.ImpactNormal));
			const float Aspect = FMath::Clamp(1.f / FMath::Max(Cos, 0.4f), 1.f, 2.3f);
			const FVector Along = Cone - Hit.ImpactNormal * FVector::DotProduct(Cone, Hit.ImpactNormal);
			PlaceSplat(Hit.ImpactPoint, Hit.ImpactNormal, Size, Along, Aspect, SplatterDecal(bCyborg && FMath::FRand() < 0.25f), 0.45f, 3.f);
			++PlacedWall;
		}
	}
	// Drops on the ground under him and a step behind (a head shot, a kill: more).
	const int32 Floor = FMath::Clamp(FMath::RoundToInt((1.f + (bHead ? 1.f : 0.f) + (bKill ? 1.f : 0.f) + (Power > 1.3f ? 1.f : 0.f) + 0.7f * More) * Amount), 1, More > 0.f ? 5 : 4);
	for (int32 i = 0; i < Floor; ++i)
	{
		const FVector From = Location + Flat * FMath::FRandRange(10.f, 120.f) + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), 0.f);
		if (World->LineTraceSingleByChannel(Hit, From, From - FVector(0.f, 0.f, 320.f), ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
		{
			PlaceSplat(Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(18.f, 42.f) * (1.f + 0.2f * More) * FMath::Sqrt(Amount), Flat, FMath::FRandRange(1.f, 1.6f), SplatterDecal(bCyborg && i == 1), 0.5f, 2.5f);
			++PlacedFloor;
		}
	}

	// 4) The man himself: the wound on his body and clothes, and his bleeding (the trail; the pool once he is down).
	if (V)
	{
		++V->Hits;
		V->LastHit = Now;
		V->Bleed = FMath::Min(1.f, V->Bleed + 0.3f * Power);
		V->bHeadHit |= bHead;
		V->LastBone = Bone;
		V->LastOut = Out;
		if (bKill && More > 0.f && V->Spurts == 0 && V->DeadSince <= 0.0)
		{
			// (Round 6: the wound that killed him spurts on as he falls - TickVictims.)
			V->Spurts = bHead ? 2 : 3;
			V->NextSpurt = Now + 0.16;
		}
		if (CVarBloodWounds.GetValueOnGameThread() != 0 && Mesh && Bone != NAME_None)
		{
			AddWoundMark(*V, Location, Bone, Dir, (bHead ? 5.f : 6.5f) * FMath::Clamp(FMath::Sqrt(Power), 0.8f, 1.4f));
		}
	}
	if (CVarBloodLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogZS, Log, TEXT("Blood hit: %s bone %s power %.2f%s%s%s, %d on the wall, %d on the floor, %.0f m from the lens"), *GetNameSafe(Victim), *Bone.ToString(), Power,
			bHead ? TEXT(" head") : TEXT(""), bKill ? TEXT(" kill") : TEXT(""), bCyborg ? TEXT(" oil") : TEXT(""), PlacedWall, PlacedFloor, CamDist / 100.f);
	}
}

void UZSBloodSubsystem::TickVictims(float DeltaTime)
{
	const bool bGallery = CVarBloodGallery.GetValueOnGameThread() != 0;
	if (Victims.Num() == 0 && !bGallery)
	{
		return;
	}
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const float Amount = FMath::Clamp(CVarBloodAmount.GetValueOnGameThread(), 0.3f, 3.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSBloodVictim), false);
	FHitResult Hit;

	// Tests: every decal in rows on the ground ahead (1), or the pack's sprays sideways on each axis (2).
	static double SprayTestUntil = 0.0;
	static double NextTestSpray = 0.0;
	if (bGallery)
	{
		const int32 Mode = CVarBloodGallery.GetValueOnGameThread();
		CVarBloodGallery.AsVariable()->Set(0, ECVF_SetByConsole);
		EnsureRich();
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
		if (Cam && Mode == 1)
		{
			const FVector Fwd = FRotator(0.f, Cam->GetCameraRotation().Yaw, 0.f).Vector();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
			TArray<UMaterialInterface*> All;
			for (const auto& M : OwnerSplats) { All.Add(M.Get()); }
			for (const auto& M : PackSplats) { All.Add(M.Get()); }
			for (const auto& M : PackPools) { All.Add(M.Get()); }
			for (const auto& M : OilSplats) { All.Add(M.Get()); }
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const int32 Row = i / 10, Col = i % 10;
				const FVector At = Cam->GetCameraLocation() + Fwd * (350.f + Row * 160.f) + Right * ((Col - 4.5f) * 105.f);
				if (World->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 200.f), At - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params))
				{
					PlaceSplat(Hit.ImpactPoint, Hit.ImpactNormal, 90.f, Fwd, 1.f, All[i], 1.f, 1.f);
					UE_LOG(LogZS, Log, TEXT("Blood gallery %d (row %d col %d): %s"), i, Row, Col, *GetNameSafe(All[i]));
				}
			}
		}
		else if (Mode == 2)
		{
			SprayTestUntil = Now + 4.0;
		}
	}
	if (Now < SprayTestUntil && Now >= NextTestSpray)
	{
		NextTestSpray = Now + 0.45;
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			const FVector Fwd = FRotator(0.f, Cam->GetCameraRotation().Yaw, 0.f).Vector();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
			const FVector Mid = Cam->GetCameraLocation() + Fwd * 450.f;
			int32 k = 0;
			for (const TCHAR* N : { TEXT("NS_BulletHit_Med"), TEXT("NS_BulletHit_High") })
			{
				if (UNiagaraSystem* Sys = PackSpray(TEXT("Hit"), N))
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sys, Mid - Right * 160.f + FVector(0.f, 0.f, -40.f * k), Right.Rotation(), FVector(1.f), true, true, ENCPoolMethod::AutoRelease);
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sys, Mid + Right * 100.f + FVector(0.f, 0.f, -40.f * k), FRotationMatrix::MakeFromZ(Right).Rotator(), FVector(1.f), true, true, ENCPoolMethod::AutoRelease);
				}
				++k;
			}
		}
	}

	const float PoolTime = FMath::Clamp(CVarBloodPoolTime.GetValueOnGameThread(), 1.f, 60.f);
	const float More = FMath::Clamp(CVarBloodMore.GetValueOnGameThread(), 0.f, 2.f);
	for (int32 i = Victims.Num() - 1; i >= 0; --i)
	{
		FVictim& V = Victims[i];
		APawn* P = V.Who.Get();
		if (!P)
		{
			Victims.RemoveAtSwap(i);
			continue;
		}
		Params.ClearIgnoredSourceObjects();
		Params.AddIgnoredActor(P);
		const AZSRaidSoldier* Soldier = Cast<AZSRaidSoldier>(P);
		const UZSHealthComponent* HC = Soldier ? Soldier->GetHealth() : P->FindComponentByClass<UZSHealthComponent>();
		const bool bDown = (HC && HC->IsDead()) || (Soldier && !Soldier->IsFit());
		const ACharacter* Ch = Cast<ACharacter>(P);
		USkeletalMeshComponent* Mesh = Ch ? Ch->GetMesh() : nullptr;
		if (bDown)
		{
			if (V.DeadSince <= 0.0)
			{
				V.DeadSince = Now;
			}
			// Round 6: the killing wound spurts on for a second as he falls - weaker each time - and leaves its drops on
			// the ground under it.
			if (V.Spurts > 0 && Now >= V.NextSpurt && Mesh && More > 0.f && UZSGoreSubsystem::BloodEnabled())
			{
				--V.Spurts;
				V.NextSpurt = Now + FMath::FRandRange(0.22f, 0.36f);
				const FVector Wound = V.LastBone != NAME_None && Mesh->GetBoneIndex(V.LastBone) != INDEX_NONE ? Mesh->GetBoneLocation(V.LastBone) : Mesh->Bounds.Origin;
				const FVector Way = (V.LastOut * 0.5f + FVector(0.f, 0.f, 0.6f)).GetSafeNormal();
				const int32 Drops = FMath::RoundToInt((6.f + 3.f * V.Spurts) * Amount * More);
				for (int32 d = 0; d < Drops; ++d)
				{
					FParticle* Pt = AddParticle(EKind::Drop);
					Pt->Location = Wound + FMath::VRand() * 2.f;
					Pt->Velocity = FMath::VRandCone(Way, FMath::DegreesToRadians(32.f)) * FMath::FRandRange(80.f, 240.f);
					Pt->Size = FMath::FRandRange(0.8f, 2.2f);
					Pt->EndSize = Pt->Size * 0.6f;
					Pt->MaxLife = FMath::FRandRange(0.4f, 0.8f);
					Pt->Gravity = 1.f;
					Pt->Drag = 0.6f;
					Pt->Stretch = 0.012f;
					Pt->Opacity = 1.f;
					Pt->Color = (V.bCyborg && d % 4 == 1) ? FLinearColor(0.014f, 0.013f, 0.012f) : DropColor * FMath::FRandRange(0.8f, 1.3f);
				}
				if (World->LineTraceSingleByChannel(Hit, Wound, Wound - FVector(0.f, 0.f, 260.f), ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
				{
					PlaceSplat(Hit.ImpactPoint + FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-14.f, 14.f), 0.f), Hit.ImpactNormal, FMath::FRandRange(18.f, 34.f) * FMath::Sqrt(Amount), FVector::ZeroVector, FMath::FRandRange(1.f, 1.4f),
						SplatterDecal(V.bCyborg && V.Spurts == 1), 0.5f, 2.5f);
				}
				if (CVarBloodLog.GetValueOnGameThread() != 0)
				{
					UE_LOG(LogZS, Log, TEXT("Blood spurt: %s from %s, %d drops, %d to come"), *GetNameSafe(P), *V.LastBone.ToString(), Drops, V.Spurts);
				}
			}
			// Round 6: and once the first pool is out, a second spreads from the wound itself (the pool reads as running out of him, not a disc).
			if (V.bPooled && !V.bLobe && More > 0.f && Now - V.DeadSince > 4.5 && Mesh && CVarBloodPools.GetValueOnGameThread() != 0 && UZSGoreSubsystem::BloodEnabled())
			{
				V.bLobe = true;
				const FVector Wound = V.LastBone != NAME_None && Mesh->GetBoneIndex(V.LastBone) != INDEX_NONE ? Mesh->GetBoneLocation(V.LastBone) : Mesh->Bounds.Origin;
				const FVector Side = Wound + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0.f);
				if (World->LineTraceSingleByChannel(Hit, Side + FVector(0.f, 0.f, 40.f), Side - FVector(0.f, 0.f, 220.f), ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
				{
					PlacePool(Hit.ImpactPoint, Hit.ImpactNormal, FMath::Lerp(70.f, 110.f, FMath::Clamp((V.Hits - 1) / 4.f, 0.f, 1.f)) * FMath::Sqrt(More) * FMath::Sqrt(Amount), V.bCyborg && FMath::RandBool(), 0.8f / PoolTime);
					if (CVarBloodLog.GetValueOnGameThread() != 0)
					{
						UE_LOG(LogZS, Log, TEXT("Blood pool: %s, the second pool from %s"), *GetNameSafe(P), *V.LastBone.ToString());
					}
				}
			}
			// The pool, once he has come to rest: under his middle, spreading out over PoolTime; a converted man's runs
			// with oil; a head wound pools again by the head.
			if (!V.bPooled && Now - V.DeadSince > (More > 0.f ? 1.3 : 1.6) && CVarBloodPools.GetValueOnGameThread() != 0 && UZSGoreSubsystem::BloodEnabled())
			{
				V.bPooled = true;
				FVector Centre = P->GetActorLocation();
				if (Mesh)
				{
					const int32 Pelvis = Mesh->GetBoneIndex(TEXT("pelvis"));
					const int32 Spine = Mesh->GetBoneIndex(TEXT("spine_02"));
					Centre = Pelvis != INDEX_NONE && Spine != INDEX_NONE ? (Mesh->GetBoneLocation(TEXT("pelvis")) + Mesh->GetBoneLocation(TEXT("spine_02"))) * 0.5f
						: Mesh->Bounds.Origin;
				}
				const bool bDead = HC && HC->IsDead();
				const float Size = FMath::Lerp(120.f, 210.f, FMath::Clamp((V.Hits - 1) / 4.f, 0.f, 1.f)) * (V.bBig ? 1.3f : 1.f) * (bDead ? 1.f : 0.6f) * (1.f + 0.2f * More) * FMath::Sqrt(Amount);
				const bool bGround = World->LineTraceSingleByChannel(Hit, Centre + FVector(0.f, 0.f, 40.f), Centre - FVector(0.f, 0.f, 220.f), ECC_Visibility, Params);
				if (CVarBloodLog.GetValueOnGameThread() != 0)
				{
					UE_LOG(LogZS, Log, TEXT("Blood pool: %s, %d hits, %.0f cm%s, ground %s"), *GetNameSafe(P), V.Hits, Size, V.bCyborg ? TEXT(" + oil") : TEXT(""), bGround ? *GetNameSafe(Hit.GetActor()) : TEXT("none"));
				}
				if (bGround)
				{
					PlacePool(Hit.ImpactPoint, Hit.ImpactNormal, Size, false, 1.f / PoolTime);
					if (V.bCyborg)
					{
						const FVector Off = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * Size * 0.2f;
						if (World->LineTraceSingleByChannel(Hit, Centre + Off + FVector(0.f, 0.f, 40.f), Centre + Off - FVector(0.f, 0.f, 220.f), ECC_Visibility, Params))
						{
							PlacePool(Hit.ImpactPoint, Hit.ImpactNormal, Size * 0.55f, true, 1.3f / PoolTime);
						}
					}
				}
				if (V.bHeadHit && Mesh && Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE)
				{
					const FVector Head = Mesh->GetBoneLocation(TEXT("head"));
					if (World->LineTraceSingleByChannel(Hit, Head + FVector(0.f, 0.f, 40.f), Head - FVector(0.f, 0.f, 220.f), ECC_Visibility, Params))
					{
						PlacePool(Hit.ImpactPoint, Hit.ImpactNormal, Size * 0.5f, false, 1.4f / PoolTime);
					}
				}
			}
			if (V.bPooled && Now - V.DeadSince > 40.0)
			{
				Victims.RemoveAtSwap(i);   // (his wounds stay drawn on him; the list lets him go)
			}
			continue;
		}
		// Still on his feet and bleeding: drops where he goes, more and bigger the harder he bleeds; it ebbs away.
		V.Bleed = FMath::Max(0.f, V.Bleed - DeltaTime / 30.f);
		if (V.Bleed > 0.04f && CVarBloodTrails.GetValueOnGameThread() != 0)
		{
			V.DripClock += DeltaTime;
			const FVector Feet = P->GetActorLocation();
			const float Step = FMath::Lerp(190.f, 70.f, V.Bleed);
			if (FVector::DistSquared2D(Feet, V.LastTrail) > Step * Step || V.DripClock > FMath::Lerp(4.f, 1.3f, V.Bleed))
			{
				const FVector Vel = P->GetVelocity();
				V.LastTrail = Feet;
				V.DripClock = 0.f;
				const FVector Drop = Feet + FVector(FMath::FRandRange(-18.f, 18.f), FMath::FRandRange(-18.f, 18.f), 0.f);
				if (World->LineTraceSingleByChannel(Hit, Drop, Drop - FVector(0.f, 0.f, 260.f), ECC_Visibility, Params) && !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
				{
					PlaceSplat(Hit.ImpactPoint, Hit.ImpactNormal, (FMath::FRandRange(12.f, 20.f) + 22.f * V.Bleed) * FMath::Sqrt(Amount), Vel.GetSafeNormal2D(),
						Vel.Size2D() > 120.f ? FMath::FRandRange(1.4f, 2.f) : 1.f, SplatterDecal(V.bCyborg && FMath::FRand() < 0.25f), 0.6f, 2.f);
					if (CVarBloodLog.GetValueOnGameThread() != 0)
					{
						UE_LOG(LogZS, Log, TEXT("Blood trail: %s bleeding %.2f, moving %.0f cm/s"), *GetNameSafe(P), V.Bleed, Vel.Size2D());
					}
				}
				SpawnDrip(Feet + FVector(0.f, 0.f, 35.f), Vel * 0.4f, 2);
			}
		}
		else if (Now - V.LastHit > 90.0)
		{
			Victims.RemoveAtSwap(i);
		}
	}
}
