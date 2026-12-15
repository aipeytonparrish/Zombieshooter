// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSCityLife.generated.h"

class UInstancedStaticMeshComponent;
class USoundBase;
class USoundAttenuation;

/**
 * The open world beyond the fight, so the dead city doesn't feel empty between waves:
 *  - far-off happenings heard from a real direction 60-160 m away every 14-32 s: a siren winding, a car alarm giving
 *    up, someone else's gunfire, a building settling, a window going, a distant blast, crows, an infected screaming
 *    (our own synthesized sounds, Tools/Audio/gen_distant_events.py);
 *  - crows circling over the ruins (by day), a few flocks kept within sight of the player;
 *  - litter (paper, card) lying in the streets round the player that the wind's gusts pick up and tumble along.
 * Spawned by UZSAtmosphereSubsystem for the open-world maps; zs.CityLife 0 turns it off.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSCityLife : public AActor
{
	GENERATED_BODY()

public:
	AZSCityLife();

	/** bNight: the crows roost (no flocks); the rest carries on. */
	void Setup(bool bNight);

	virtual void Tick(float DeltaSeconds) override;

	/** Dev: where the nearest crow is (false with none). */
	bool GetNearestCrow(const FVector& From, FVector& Out) const;

protected:
	virtual void BeginPlay() override;

private:
	// ---- far-off happenings
	struct FEvent { TObjectPtr<USoundBase> Sound; FName Kind; float Volume = 1.f; float Weight = 1.f; float MinDist = 6000.f; float MaxDist = 16000.f; bool bDay = false; };
	TArray<FEvent> Events;
	float NextEventAt = 0.f;
	int32 LastEvent = -1;
	void PlayEvent();

	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> FarAttenuation;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> KeepSounds;

	// ---- crows
	struct FBird { FVector Center; float Radius = 1500.f; float Angle = 0.f; float Speed = 0.4f; float Height = 0.f; float Bob = 0.f; float Flap = 0.f; float FlapRate = 9.f; float Glide = 0.f; };
	struct FFlock { FVector Center; TArray<FBird> Birds; float RetryAt = 0.f; };
	TArray<FFlock> Flocks;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> BirdMesh;
	bool PlaceFlock(FFlock& Flock, const FVector& Around, bool bBehind);
	void TickBirds(float DeltaSeconds, const FVector& Viewer, const FVector& ViewDir);

	// ---- litter
	struct FScrap { FVector Pos; FRotator Rot; FVector Vel = FVector::ZeroVector; FRotator Spin = FRotator::ZeroRotator; float Ground = 0.f; bool bAir = false; float Scale = 1.f; bool bParked = true; float RetryAt = 0.f; };
	TArray<FScrap> Scraps;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ScrapMesh;
	FVector WindDir = FVector(1.f, 0.f, 0.f);
	float GustPhase = 0.f;
	bool PlaceScrap(FScrap& S, const FVector& Around, float MinR, float MaxR, bool bUpwind);
	void TickLitter(float DeltaSeconds, const FVector& Viewer);

	float NextReportAt = 0.f;
	bool bNightMode = false;
	bool bReady = false;
};
