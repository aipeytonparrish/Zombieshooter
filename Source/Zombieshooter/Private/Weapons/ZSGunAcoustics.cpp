// Copyright Zombieshooter project.

#include "Weapons/ZSGunAcoustics.h"
#include "Zombieshooter.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "GameFramework/Pawn.h"
#include "Combat/ZSBloodSubsystem.h"

static TAutoConsoleVariable<float> CVarZSGunEcho(TEXT("zs.GunEcho"), 1.f,
	TEXT("Volume of the environment echo under each shot (open ground / street / room). 0 = off."));

namespace
{
	struct FEchoSet
	{
		TArray<USoundBase*> Sets[3];   // by ESpace; rooted
		USoundConcurrency* Limit = nullptr;   // three tails at once, the oldest gives way; rooted
		bool bLoaded = false;
		void Load()
		{
			bLoaded = true;
			Limit = NewObject<USoundConcurrency>(GetTransientPackage(), TEXT("ZSGunEchoLimit"));
			Limit->AddToRoot();
			Limit->Concurrency.MaxCount = 3;
			Limit->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
			static const TCHAR* Names[3] = { TEXT("echo_open"), TEXT("echo_street"), TEXT("echo_room") };
			for (int32 s = 0; s < 3; ++s)
			{
				for (int32 i = 1; i <= 3; ++i)
				{
					const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/GunEcho/%s_%d.%s_%d"), Names[s], i, Names[s], i);
					if (USoundBase* A = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { A->AddToRoot(); Sets[s].Add(A); }
				}
			}
			UE_LOG(LogZS, Log, TEXT("Gun acoustics: %d open, %d street, %d room echoes loaded"), Sets[0].Num(), Sets[1].Num(), Sets[2].Num());
		}
	};
	FEchoSet& Echoes()
	{
		static FEchoSet Set;
		if (!Set.bLoaded)
		{
			Set.Load();
		}
		return Set;
	}

	// One shooter (the player): the last read of the space and the last echo are plain statics, keyed by world.
	TWeakObjectPtr<const UWorld> GCacheWorld;
	double GCacheTime = -100.0;
	FVector GCacheAt = FVector::ZeroVector;
	ZSGunAcoustics::ESpace GCacheSpace = ZSGunAcoustics::ESpace::Open;
	double GLastEcho = -100.0;
	int32 GLastPick = -1;
	int32 GBurst = 0;   // echoes played in this burst (reset after 0.6 s of quiet): each one a little under the last
	// The ceiling over the shooter, if there is one within 6.5 m (found by Classify).
	bool GCacheCeiling = false;
	FVector GCacheCeilingAt = FVector::ZeroVector;
	double GLastCeilingDust = -100.0;
	double GLastGroundDust = -100.0;
	TWeakObjectPtr<const UWorld> GLastLogged;
}

ZSGunAcoustics::ESpace ZSGunAcoustics::LastSpace()
{
	return GCacheSpace;
}

void ZSGunAcoustics::Preload()
{
	Echoes();
}

ZSGunAcoustics::ESpace ZSGunAcoustics::Classify(const UWorld* World, const FVector& At, const AActor* Ignore)
{
	if (!World)
	{
		return ESpace::Open;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSGunAcoustics), false, Ignore);
	FHitResult Hit;
	const FVector Eye = At + FVector(0.f, 0.f, 30.f);
	// A roof close overhead?
	// (Bodies are not walls: a ray that stops on a pawn counts as open.)
	const bool bCeiling = World->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0.f, 0.f, 650.f), ECC_Visibility, Q) && !Cast<APawn>(Hit.GetActor());
	GCacheCeiling = bCeiling;
	GCacheCeilingAt = bCeiling ? Hit.ImpactPoint : FVector::ZeroVector;
	int32 Near = 0, Mid = 0;
	for (int32 i = 0; i < 8; ++i)
	{
		const float A = 2.f * PI * (i + 0.5f) / 8.f;
		const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.12f);   // a little up: over kerbs, barriers and car bonnets
		if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 2600.f, ECC_Visibility, Q) && !Cast<APawn>(Hit.GetActor()))
		{
			if (Hit.Distance < 1100.f) { ++Near; }
			++Mid;
		}
	}
	if (bCeiling && Near >= 5)
	{
		return ESpace::Room;
	}
	// Walls on several sides within 26 m, sky above: a street. (Under a roof with open sides - a car park, a canopy -
	// also reads as a street: the slap comes off the slab.)
	if (Mid >= 3 || bCeiling)
	{
		return ESpace::Street;
	}
	return ESpace::Open;
}

void ZSGunAcoustics::PlayShotEcho(UWorld* World, const FVector& Muzzle, const AActor* Shooter, float Weight, bool bSuppressed)
{
	const float Master = FMath::Clamp(CVarZSGunEcho.GetValueOnGameThread(), 0.f, 2.f);
	if (!World || Master <= 0.f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (GCacheWorld.Get() != World || Now - GCacheTime > 0.5 || Now < GCacheTime || FVector::DistSquared(GCacheAt, Muzzle) > FMath::Square(300.f))
	{
		GCacheWorld = World;
		GCacheTime = Now;
		GCacheAt = Muzzle;
		const ESpace Was = GCacheSpace;
		GCacheSpace = Classify(World, Muzzle, Shooter);
		if (Now < GLastEcho) { GLastEcho = -100.0; }   // a new world: its clock started over
		if (GCacheSpace != Was || GLastLogged != World)
		{
			GLastLogged = World;
			static const TCHAR* Names[3] = { TEXT("open ground"), TEXT("street"), TEXT("room") };
			UE_LOG(LogZS, Log, TEXT("Gun acoustics: firing in a %s (%s) at %s"), Names[static_cast<int32>(GCacheSpace)],
				GCacheCeiling ? TEXT("ceiling overhead") : TEXT("open sky"), *Muzzle.ToCompactString());
		}
	}
	// A burst gets one return every few rounds: the long outdoor tails further apart than the tight indoor thump.
	const double Gap = GCacheSpace == ESpace::Room ? 0.11 : (GCacheSpace == ESpace::Street ? 0.2 : 0.26);
	if (Now - GLastEcho < Gap)
	{
		return;
	}
	const TArray<USoundBase*>& Set = Echoes().Sets[static_cast<int32>(GCacheSpace)];
	if (Set.Num() == 0)
	{
		return;
	}
	GBurst = Now - GLastEcho > 0.6 ? 0 : GBurst + 1;
	GLastEcho = Now;
	int32 Pick = FMath::RandRange(0, Set.Num() - 1);
	if (Pick == GLastPick && Set.Num() > 1) { Pick = (Pick + 1) % Set.Num(); }
	GLastPick = Pick;
	const float W = FMath::Clamp(Weight, 0.4f, 1.8f);
	const float Volume = (GCacheSpace == ESpace::Room ? 0.5f : 0.42f) * FMath::Lerp(0.7f, 1.25f, (W - 0.4f) / 1.4f) * (bSuppressed ? 0.3f : 1.f) * Master
		* FMath::Max(0.45f, 1.f / (1.f + 0.35f * GBurst));   // a mag dump rolls on under itself: it does not pile up
	// (With your gun built of layers, its own tail carries part of this.)
	static IConsoleVariable* Voice = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Gun.Voice"));
	const float Under = Voice && Voice->GetInt() != 0 && Shooter == UGameplayStatics::GetPlayerPawn(World, 0) ? 0.7f : 1.f;
	// Heavier guns ring lower.
	const float Pitch = FMath::Lerp(1.12f, 0.9f, (W - 0.4f) / 1.4f) * FMath::FRandRange(0.96f, 1.04f);
	UGameplayStatics::PlaySound2D(World, Set[Pick], Volume * Under, Pitch, 0.f, Echoes().Limit);
}

void ZSGunAcoustics::ShotConcussion(UWorld* World, const FVector& Muzzle, const FVector& Forward, const AActor* Shooter, float Weight)
{
	UZSBloodSubsystem* FX = World ? World->GetSubsystem<UZSBloodSubsystem>() : nullptr;
	if (!FX || CVarZSGunEcho.GetValueOnGameThread() <= 0.f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now < GLastCeilingDust) { GLastCeilingDust = -100.0; }
	if (Now < GLastGroundDust) { GLastGroundDust = -100.0; }
	const float W = FMath::Clamp(Weight, 0.4f, 1.8f);
	// Under a low ceiling (the cache is the one PlayShotEcho just refreshed): grit sifts down around you, more from a
	// bigger gun, two or three puffs every third to half of a second.
	if (GCacheWorld.Get() == World && Now - GCacheTime <= 0.5 && GCacheCeiling && GCacheCeilingAt.Z > Muzzle.Z && GCacheCeilingAt.Z - Muzzle.Z < 420.f && Now - GLastCeilingDust > FMath::Lerp(0.6f, 0.3f, (W - 0.4f) / 1.4f))
	{
		GLastCeilingDust = Now;
		const int32 Puffs = W > 1.2f ? 3 : 2;
		for (int32 i = 0; i < Puffs; ++i)
		{
			const FVector At = FVector(Muzzle.X, Muzzle.Y, GCacheCeilingAt.Z - 6.f) + Forward.GetSafeNormal2D() * FMath::FRandRange(20.f, 140.f)
				+ FVector(FMath::FRandRange(-110.f, 110.f), FMath::FRandRange(-110.f, 110.f), 0.f);
			FX->SpawnDust(At, FVector(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-120.f, -70.f)), 0.5f + 0.3f * W);
		}
	}
	// A heavy gun fired close to the ground blows the dust off it in a fan ahead of the muzzle.
	if (W >= 1.15f && Now - GLastGroundDust > 0.18)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSGunConcussion), false, Shooter);
		const FVector Ahead = Muzzle + Forward.GetSafeNormal2D() * 70.f;
		if (World->LineTraceSingleByChannel(Hit, Ahead, Ahead - FVector(0.f, 0.f, 150.f), ECC_Visibility, Q))
		{
			GLastGroundDust = Now;
			const FVector Fwd = Forward.GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Fwd);
			for (int32 i = -1; i <= 1; ++i)
			{
				const FVector Dir = (Fwd + Side * (0.55f * i)).GetSafeNormal();
				FX->SpawnDust(Hit.ImpactPoint + FVector(0.f, 0.f, 4.f) + Dir * 25.f, Dir * FMath::FRandRange(90.f, 150.f) + FVector(0.f, 0.f, FMath::FRandRange(18.f, 40.f)),
					(0.6f + 0.25f * W) * (1.f - Hit.Distance / 150.f * 0.5f));
			}
		}
	}
}
