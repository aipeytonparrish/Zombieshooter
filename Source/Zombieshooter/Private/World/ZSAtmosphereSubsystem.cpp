// Copyright Zombieshooter project.

#include "World/ZSAtmosphereSubsystem.h"
#include "Core/ZSGameUserSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "TimerManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectIterator.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "World/ZSCityLife.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarZSMood(TEXT("zs.Mood"), 1,
	TEXT("1 = per-map volumetric fog, lamp beams and colour grade at level start; 0 = the maps as built."));
static TAutoConsoleVariable<float> CVarZSMoodFog(TEXT("zs.MoodFog"), 1.f,
	TEXT("Scales the mood's fog density (0.5 = half as hazy)."));
static TAutoConsoleVariable<float> CVarZSAmbience(TEXT("zs.Ambience"), 1.f,
	TEXT("Volume of the map's looping ambience bed (0 = off). Read when a map starts."));
static TAutoConsoleVariable<int32> CVarZSDeadCity(TEXT("zs.DeadCity"), 2,
	TEXT("Hub skyline weathering at level start: 0 = the kitbash towers as shipped, 1 = dead unpowered windows and grimy ")
	TEXT("trim, 2 = also sooty stone and tile facades."));
static TAutoConsoleVariable<float> CVarZSNightMoon(TEXT("zs.NightMoon"), 0.3f, TEXT("Night city: moonlight intensity (lux). Read when the map starts."));
static TAutoConsoleVariable<float> CVarZSNightSky(TEXT("zs.NightSky"), 1.5f, TEXT("Night city: sky light intensity. Read when the map starts."));
static TAutoConsoleVariable<float> CVarZSNightEVMin(TEXT("zs.NightEVMin"), 0.4f, TEXT("Night city: darkest the eye adapts to (EV100)."));
static TAutoConsoleVariable<float> CVarZSNightEVMax(TEXT("zs.NightEVMax"), 0.4f, TEXT("Night city: brightest the eye adapts to (EV100): keeps the night dark."));
static TAutoConsoleVariable<int32> CVarZSCityLife(TEXT("zs.CityLife"), 1,
	TEXT("Open-world maps: far-off sounds, circling crows and wind-blown litter (1 = on). Read when a map starts."));
static TAutoConsoleVariable<float> CVarZSMusic(TEXT("zs.Music"), 1.f,
	TEXT("Volume of the hub's music bed (0 = off). Read when a map starts."));

bool UZSAtmosphereSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

UZSAtmosphereSubsystem::EMood UZSAtmosphereSubsystem::MoodFor(const UWorld& World) const
{
	const FString Map = World.GetMapName();
	if (Map.Contains(TEXT("ColdWar")) || Map.Contains(TEXT("L_Bunker"))) { return EMood::Bunker; }
	if (Map.Contains(TEXT("L_Expedition"))) { return EMood::DeadCity; }
	if (Map.Contains(TEXT("L_Harbor"))) { return EMood::NightCity; }
	if (Map.Contains(TEXT("L_NYC"))) { return EMood::Streets; }
	if (Map.Contains(TEXT("L_Rooftop"))) { return EMood::Hub; }
	return EMood::None;
}

void UZSAtmosphereSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const EMood Mood = MoodFor(InWorld);
	if (Mood == EMood::None || CVarZSMood.GetValueOnGameThread() == 0)
	{
		return;
	}
	ApplyFog(InWorld, Mood);
	ApplyLights(InWorld, Mood);
	ApplyGrade(InWorld, Mood);
	ApplyAmbience(InWorld, Mood);
	WeatherSkyline(InWorld, Mood);
	if ((Mood == EMood::DeadCity || Mood == EMood::NightCity) && CVarZSCityLife.GetValueOnGameThread() > 0)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZSCityLife* Life = InWorld.SpawnActor<AZSCityLife>(AZSCityLife::StaticClass(), FTransform::Identity, SP))
		{
			Life->Setup(Mood == EMood::NightCity);
		}
	}
	// Lights that actors add in their own BeginPlay (bunker layout, machines, fires) come after this: catch them next tick.
	InWorld.GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Mood]()
	{
		if (UWorld* W = GetWorld()) { ApplyLights(*W, Mood); }
	}));
}

static TAutoConsoleVariable<float> CVarZSBlackoutSun(TEXT("zs.BlackoutSun"), 0.05f, TEXT("Sun intensity scale in the blackout."));
static TAutoConsoleVariable<float> CVarZSBlackoutSky(TEXT("zs.BlackoutSky"), 0.12f, TEXT("Sky light intensity scale in the blackout."));
static TAutoConsoleVariable<float> CVarZSBlackoutBias(TEXT("zs.BlackoutBias"), -1.2f, TEXT("Exposure bias in the blackout."));

void UZSAtmosphereSubsystem::SetBlackout(float Target, bool bFlicker)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (BlackoutSuns.Num() == 0 && BlackoutSkies.Num() == 0)
	{
		// Remember the lights as the map set them up (the first call is always from full daylight).
		for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		{
			if (*It && It->GetWorld() == World && It->Mobility != EComponentMobility::Static) { BlackoutSuns.Add({ *It, It->Intensity }); }
		}
		for (TObjectIterator<USkyLightComponent> It; It; ++It)
		{
			if (*It && It->GetWorld() == World && It->Mobility != EComponentMobility::Static) { BlackoutSkies.Add({ *It, It->Intensity }); }
		}
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			BlackoutFog = It->GetComponent();
			if (BlackoutFog.IsValid())
			{
				FogBase = BlackoutFog->FogInscatteringLuminance;
				FogDirBase = BlackoutFog->DirectionalInscatteringLuminance;
			}
			break;
		}
		if (MoodFor(*World) == EMood::NightCity)
		{
			for (TObjectIterator<ULocalLightComponent> It; It; ++It)
			{
				// Only the city's own lamps (its streamed art level): not the survivor's torch, a gun's light, a stash
				// house bulb or a fire.
				const AActor* O = *It ? It->GetOwner() : nullptr;
				if (O && It->GetWorld() == World && It->Mobility != EComponentMobility::Static && It->Intensity > 0.f
					&& (O->GetLevel() != World->PersistentLevel || O->ActorHasTag(TEXT("ZSCityLamp"))) && !O->IsA<APawn>() && !(O->GetAttachParentActor() && O->GetAttachParentActor()->IsA<APawn>()))
				{
					BlackoutLocals.Add({ *It, It->Intensity });
				}
			}
		}
		UE_LOG(LogZS, Log, TEXT("Blackout: %d sun(s), %d sky light(s), %d lamp(s), fog %s"), BlackoutSuns.Num(), BlackoutSkies.Num(), BlackoutLocals.Num(), BlackoutFog.IsValid() ? TEXT("yes") : TEXT("no"));
	}
	if (!BlackoutPPV)
	{
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		BlackoutPPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (BlackoutPPV)
		{
			BlackoutPPV->bUnbound = true;
			BlackoutPPV->Priority = 60.f;   // over the mood grade, faded in by its weight
			BlackoutPPV->BlendWeight = 0.f;
			FPostProcessSettings& S = BlackoutPPV->Settings;
			S.bOverride_AutoExposureBias = true; S.AutoExposureBias = CVarZSBlackoutBias.GetValueOnGameThread();
			S.bOverride_AutoExposureSpeedUp = true; S.AutoExposureSpeedUp = 0.12f;   // eyes adjust, slowly
			S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(0.62, 0.66, 0.78, 1.0);
			S.bOverride_ColorGain = true; S.ColorGain = FVector4(0.82, 0.9, 1.12, 1.0);
			S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.2, 1.2, 1.2, 1.0);
			S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.95f;
			S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.22f;
		}
	}
	BlackoutTarget = FMath::Clamp(Target, 0.f, 1.f);
	bBlackoutFlicker = bFlicker;
	if (!World->GetTimerManager().IsTimerActive(BlackoutTimer))
	{
		World->GetTimerManager().SetTimer(BlackoutTimer, FTimerDelegate::CreateUObject(this, &UZSAtmosphereSubsystem::TickBlackout), 0.05f, true);
	}
}

void UZSAtmosphereSubsystem::PulseFog(float Mult, float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || Seconds <= 0.5f)
	{
		return;
	}
	if (!PulseFogComp.IsValid())
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			PulseFogComp = It->GetComponent();
			break;
		}
		if (!PulseFogComp.IsValid())
		{
			return;
		}
		FogBaseDensity = PulseFogComp->FogDensity;   // after ApplyFog: the mood's value
	}
	// A pulse on top of a live one carries on from where the air already is (no pop back to clear).
	const bool bLive = World->GetTimerManager().IsTimerActive(FogPulseTimer);
	// A thicker pulse already in the air with time left is not cut down to a thinner one (a surge under a gather).
	if (bLive && FogPulseMult > FMath::Clamp(Mult, 1.f, 3.f) && FogPulseLen - (World->GetTimeSeconds() - FogPulseStart) > FogPulseLen / 3.f)
	{
		return;
	}
	FogPulseStart = World->GetTimeSeconds() - (bLive ? FMath::Min(World->GetTimeSeconds() - FogPulseStart, 3.f) : 0.f);
	FogPulseLen = Seconds;
	FogPulseMult = FMath::Clamp(Mult, 1.f, 3.f);
	if (!World->GetTimerManager().IsTimerActive(FogPulseTimer))
	{
		World->GetTimerManager().SetTimer(FogPulseTimer, this, &UZSAtmosphereSubsystem::TickFogPulse, 0.1f, true);
	}
}

void UZSAtmosphereSubsystem::TickFogPulse()
{
	UWorld* World = GetWorld();
	if (!World || !PulseFogComp.IsValid() || FogBaseDensity < 0.f)
	{
		if (World) { World->GetTimerManager().ClearTimer(FogPulseTimer); }
		return;
	}
	const float T = World->GetTimeSeconds() - FogPulseStart;
	// Up over 3 s, hold, down over the last third.
	const float Up = FMath::Clamp(T / 3.f, 0.f, 1.f);
	const float Down = FMath::Clamp((FogPulseLen - T) / (FogPulseLen / 3.f), 0.f, 1.f);
	const float Env = FMath::SmoothStep(0.f, 1.f, FMath::Min(Up, Down));
	PulseFogComp->SetFogDensity(FogBaseDensity * (1.f + (FogPulseMult - 1.f) * Env));
	if (T >= FogPulseLen)
	{
		PulseFogComp->SetFogDensity(FogBaseDensity);
		World->GetTimerManager().ClearTimer(FogPulseTimer);
	}
}

void UZSAtmosphereSubsystem::TickBlackout()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	// Eases to the target over ~2.5 s; while the power fails it stutters - dips that come and go.
	BlackoutAlpha = FMath::FInterpConstantTo(BlackoutAlpha, BlackoutTarget, 0.05f, 0.4f);
	float Shown = BlackoutAlpha;
	if (bBlackoutFlicker)
	{
		const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
		if (Settings && Settings->bReduceFlashes)
		{
			// No flicker: the light just sags a little while the power fails.
			FlickerLevel = FMath::FInterpConstantTo(FlickerLevel, 0.35f, 0.05f, 0.15f);
			Shown = FlickerLevel;
		}
		else
		{
			// The power stutters: soft dips, at most two or three a second (never a strobe), each eased in and out.
			if (Now >= FlickerUntil + 0.25f && FMath::FRand() < 0.15f)
			{
				FlickerStart = Now;
				FlickerUntil = Now + FMath::FRandRange(0.18f, 0.32f);
				FlickerDepth = FMath::FRandRange(0.3f, 0.55f);
			}
			const float Span = FMath::Max(0.01f, FlickerUntil - FlickerStart);
			const float T = (Now - FlickerStart) / Span;
			Shown = Now < FlickerUntil ? FlickerDepth * FMath::Sin(PI * FMath::Clamp(T, 0.f, 1.f)) : 0.f;
		}
	}
	else
	{
		FlickerLevel = 0.f;
	}
	const float SunScale = FMath::Lerp(1.f, CVarZSBlackoutSun.GetValueOnGameThread(), Shown);
	const float SkyScale = FMath::Lerp(1.f, CVarZSBlackoutSky.GetValueOnGameThread(), Shown);
	for (const FSunBase& S : BlackoutSuns)
	{
		if (S.Light.IsValid()) { S.Light->SetIntensity(S.Intensity * SunScale); }
	}
	for (const FSkyBase& S : BlackoutSkies)
	{
		if (S.Light.IsValid()) { S.Light->SetIntensity(S.Intensity * SkyScale); }
	}
	// Hundreds of lamps: they don't follow the flicker. They go out together halfway into lights-out and come back
	// halfway through the restore - two changes a blackout (many lights changing at once is heavy on the GPU).
	const float LampScale = BlackoutAlpha >= 0.5f ? 0.04f : 1.f;
	if (BlackoutLocals.Num() > 0 && !FMath::IsNearlyEqual(LampScale, LampApplied))
	{
		LampApplied = LampScale;
		for (const FLocalBase& L : BlackoutLocals)
		{
			if (L.Light.IsValid()) { L.Light->SetIntensity(L.Intensity * LampScale); }
		}
	}
	if (BlackoutFog.IsValid())
	{
		BlackoutFog->SetFogInscatteringColor(FogBase * FMath::Lerp(1.f, 0.1f, Shown));
		BlackoutFog->SetDirectionalInscatteringColor(FogDirBase * FMath::Lerp(1.f, 0.05f, Shown));
	}
	if (BlackoutPPV)
	{
		BlackoutPPV->Settings.AutoExposureBias = CVarZSBlackoutBias.GetValueOnGameThread();
		BlackoutPPV->BlendWeight = Shown;
	}
	if (!bBlackoutFlicker && FMath::IsNearlyEqual(BlackoutAlpha, BlackoutTarget))
	{
		World->GetTimerManager().ClearTimer(BlackoutTimer);   // settled: nothing to ease
	}
}

void UZSAtmosphereSubsystem::ApplyFog(UWorld& World, EMood Mood)
{
	UExponentialHeightFogComponent* Fog = nullptr;
	for (TActorIterator<AExponentialHeightFog> It(&World); It; ++It)
	{
		Fog = It->GetComponent();
		break;
	}
	if (!Fog && Mood == EMood::Bunker)
	{
		// The bunker was built without fog: add one level with the floor (its falloff is near flat, so height barely matters).
		FVector At = FVector::ZeroVector;
		for (TActorIterator<APlayerStart> It(&World); It; ++It) { At = It->GetActorLocation() - FVector(0.f, 0.f, 200.f); break; }
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		if (AExponentialHeightFog* New = World.SpawnActor<AExponentialHeightFog>(At, FRotator::ZeroRotator, P))
		{
			Fog = New->GetComponent();
		}
	}
	if (!Fog)
	{
		return;
	}
	const float Scale = FMath::Clamp(CVarZSMoodFog.GetValueOnGameThread(), 0.f, 4.f);
	Fog->SetVolumetricFog(true);
	switch (Mood)
	{
	case EMood::Bunker:
		// Dusty, dark air: the plain fog only darkens the far end of a room; the volumetric part is lit by the lamps,
		// so every ceiling light hangs a visible cone of dust under it.
		Fog->SetFogDensity(0.054f * Scale);   // dense enough for the lamp panels to hang visible cones
		Fog->SetFogHeightFalloff(0.02f);
		Fog->SetFogInscatteringColor(FLinearColor(0.010f, 0.012f, 0.016f));
		Fog->SetStartDistance(150.f);
		Fog->SetFogMaxOpacity(0.5f);   // long sightlines fade, not black out
		Fog->SetVolumetricFogScatteringDistribution(0.45f);
		Fog->SetVolumetricFogAlbedo(FColor(235, 228, 215));
		Fog->SetVolumetricFogExtinctionScale(1.2f);
		Fog->SetVolumetricFogDistance(3500.f);
		break;
	case EMood::Streets:
		// Low street haze the sky and street lights scatter through; the far blocks fall off into grey.
		Fog->SetFogDensity(0.04f * Scale);
		Fog->SetVolumetricFogScatteringDistribution(0.55f);
		Fog->SetVolumetricFogExtinctionScale(1.4f);
		Fog->SetVolumetricFogDistance(6000.f);
		break;
	case EMood::Hub:
		Fog->SetVolumetricFogScatteringDistribution(0.7f);   // strong forward scatter: shafts toward the low sun
		Fog->SetVolumetricFogExtinctionScale(1.2f * Scale);
		Fog->SetVolumetricFogDistance(9000.f);
		break;
	case EMood::DeadCity:
		// Dust and smoke hanging in the valley: thicker low down (the streets), thinner over the roofs; the sun cuts
		// shafts through it between the towers. Warm, ash-coloured, and it eats the far blocks into silhouettes.
		Fog->SetFogDensity(0.03f * Scale);
		Fog->SetFogHeightFalloff(0.12f);
		Fog->SetStartDistance(400.f);
		Fog->SetFogMaxOpacity(0.9f);
		Fog->SetFogInscatteringColor(FLinearColor(0.22f, 0.19f, 0.15f));
		Fog->SetVolumetricFogScatteringDistribution(0.78f);
		Fog->SetVolumetricFogAlbedo(FColor(236, 222, 196));
		Fog->SetVolumetricFogExtinctionScale(1.5f * Scale);
		Fog->SetVolumetricFogDistance(12000.f);
		break;
	case EMood::NightCity:
		// A wet night haze: cold and blue in the distance, thick enough that every street lamp and neon sign hangs a
		// glow in the air, and the far towers fade to silhouettes against the sky.
		Fog->SetFogDensity(0.016f * Scale);
		Fog->SetFogHeightFalloff(0.06f);
		Fog->SetStartDistance(300.f);
		Fog->SetFogMaxOpacity(0.92f);
		Fog->SetFogInscatteringColor(FLinearColor(0.010f, 0.014f, 0.028f));
		Fog->SetDirectionalInscatteringColor(FLinearColor(0.02f, 0.03f, 0.06f));
		Fog->SetVolumetricFogScatteringDistribution(0.6f);
		Fog->SetVolumetricFogAlbedo(FColor(200, 214, 240));
		Fog->SetVolumetricFogExtinctionScale(1.3f * Scale);
		Fog->SetVolumetricFogDistance(9000.f);
		break;
	default:
		break;
	}
}

void UZSAtmosphereSubsystem::ApplyLights(UWorld& World, EMood Mood)
{
	int32 Locals = 0;
	for (TObjectIterator<ULocalLightComponent> It; It; ++It)
	{
		ULocalLightComponent* L = *It;
		if (!L || L->GetWorld() != &World || !L->IsVisible())
		{
			continue;
		}
		// Spots and rect lights (the bunker's ceiling panels, aimed down) throw the beams; points only glow (their
		// light isn't shadowed, so a strong point glow would bleed through walls into the next room's air).
		const bool bBeam = L->IsA<USpotLightComponent>() || L->IsA<URectLightComponent>();
		float Scatter = 1.f;
		switch (Mood)
		{
		case EMood::Bunker: Scatter = bBeam ? 3.5f : 1.f; break;
		case EMood::Streets: Scatter = bBeam ? 3.f : 1.2f; break;
		case EMood::Hub: Scatter = bBeam ? 2.f : 1.f; break;
		case EMood::DeadCity: Scatter = bBeam ? 3.f : 1.2f; break;   // fires glow in the smoke (unshadowed, so kept soft)
		case EMood::NightCity: Scatter = bBeam ? 2.5f : 0.8f; break;  // street lamps cut cones through the haze
		default: break;
		}
		if (L->Mobility == EComponentMobility::Static)
		{
			continue;   // the setter ignores static lights
		}
		if (!FMath::IsNearlyEqual(L->VolumetricScatteringIntensity, Scatter))
		{
			L->SetVolumetricScatteringIntensity(Scatter);
			++Locals;
		}
	}
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
	{
		UDirectionalLightComponent* Sun = *It;
		if (!Sun || Sun->GetWorld() != &World)
		{
			continue;
		}
		if (Mood == EMood::Hub)
		{
			Sun->SetVolumetricScatteringIntensity(1.8f);
			Sun->SetEnableLightShaftBloom(true);
			Sun->SetBloomScale(0.12f);
			Sun->SetBloomThreshold(4.f);
			Sun->SetOcclusionMaskDarkness(0.4f);
		}
		else if (Mood == EMood::Streets)
		{
			Sun->SetVolumetricScatteringIntensity(1.5f);
		}
		else if (Mood == EMood::NightCity)
		{
			// The sun becomes a cold moon; the sky light drops with it, so the sky itself goes dark. The pack's lights may
			// be static (the setters ignore those): make them movable first (Lumen lights the city either way).
			UE_LOG(LogZS, Log, TEXT("Night: sun %s mobility %d intensity %.2f"), *Sun->GetOwner()->GetName(), int32(Sun->Mobility.GetValue()), Sun->Intensity);
			if (Sun->Mobility != EComponentMobility::Movable) { Sun->SetMobility(EComponentMobility::Movable); }
			Sun->SetIntensity(CVarZSNightMoon.GetValueOnGameThread());
			Sun->SetLightColor(FLinearColor(0.55f, 0.66f, 1.f));
			Sun->SetVolumetricScatteringIntensity(1.4f);
			Sun->SetDynamicShadowDistanceMovableLight(20000.f);
			Sun->SetDynamicShadowDistanceStationaryLight(20000.f);
			Sun->SetDynamicShadowCascades(4);
			Sun->MarkRenderStateDirty();
		}
		else if (Mood == EMood::DeadCity)
		{
			// God rays through the haze, and sharper, longer sun shadows (out to ~310 m with r.Shadow.DistanceScale;
			// 4 cascades, the project's cap; VSM stays off). Both distances: the map's sun may be stationary.
			Sun->SetVolumetricScatteringIntensity(2.6f);
			Sun->SetEnableLightShaftBloom(true);
			Sun->SetBloomScale(0.1f);
			Sun->SetBloomThreshold(3.f);
			Sun->SetOcclusionMaskDarkness(0.3f);
			Sun->SetDynamicShadowDistanceMovableLight(25000.f);
			Sun->SetDynamicShadowDistanceStationaryLight(25000.f);
			Sun->SetDynamicShadowCascades(4);
			Sun->SetCascadeDistributionExponent(2.6f);
			Sun->ContactShadowLength = 0.03f;
			Sun->MarkRenderStateDirty();
		}
	}
	if (Mood == EMood::NightCity)
	{
		for (TObjectIterator<USkyLightComponent> It; It; ++It)
		{
			if (*It && It->GetWorld() == &World)
			{
				UE_LOG(LogZS, Log, TEXT("Night: sky light %s mobility %d intensity %.2f realtime %d"), *It->GetOwner()->GetName(), int32(It->Mobility.GetValue()), It->Intensity, It->bRealTimeCapture ? 1 : 0);
				if (It->Mobility != EComponentMobility::Movable) { It->SetMobility(EComponentMobility::Movable); }
				It->SetIntensity(CVarZSNightSky.GetValueOnGameThread());
				It->SetLightColor(FLinearColor(0.6f, 0.7f, 1.f));
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("Atmosphere: mood %d on %s (%d local lights set to scatter)"), int32(Mood), *World.GetMapName(), Locals);
}

void UZSAtmosphereSubsystem::ApplyGrade(UWorld& World, EMood Mood)
{
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	APostProcessVolume* PPV = World.SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (!PPV)
	{
		return;
	}
	PPV->bUnbound = true;
	PPV->Priority = 50.f;   // above the maps' own volumes; only the fields set here override them
	PPV->BlendWeight = 1.f;
	FPostProcessSettings& S = PPV->Settings;
#define ZS_SET4(Name, V) S.bOverride_##Name = true; S.Name = V
	switch (Mood)
	{
	case EMood::Bunker:
		// Warm lamp pools against cold shadow, deeper blacks, a little grain: tense but readable.
		ZS_SET4(ColorContrast, FVector4(1.06, 1.06, 1.06, 1.0));
		ZS_SET4(ColorSaturation, FVector4(0.92, 0.92, 0.92, 1.0));
		ZS_SET4(ColorGainShadows, FVector4(0.96, 0.98, 1.05, 1.0));
		ZS_SET4(ColorGainHighlights, FVector4(1.06, 1.0, 0.9, 1.0));
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.45f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.75f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.12f;
		break;
	case EMood::Streets:
		ZS_SET4(ColorContrast, FVector4(1.1, 1.1, 1.1, 1.0));
		ZS_SET4(ColorSaturation, FVector4(0.85, 0.87, 0.92, 1.0));
		ZS_SET4(ColorGainShadows, FVector4(0.93, 0.98, 1.05, 1.0));
		ZS_SET4(ColorGainHighlights, FVector4(1.03, 1.0, 0.95, 1.0));
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.55f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.1f;
		break;
	case EMood::DeadCity:
		// Dramatic and dirty: a stop darker, harder contrast, warm dusty highlights over cold blue-grey shadows, colour
		// drained a little, a heavy vignette and fine grain.
		ZS_SET4(ColorContrast, FVector4(1.16, 1.16, 1.16, 1.0));
		ZS_SET4(ColorSaturation, FVector4(0.86, 0.84, 0.82, 1.0));
		ZS_SET4(ColorGainShadows, FVector4(0.9, 0.96, 1.08, 1.0));
		ZS_SET4(ColorGainHighlights, FVector4(1.08, 1.0, 0.88, 1.0));
		ZS_SET4(ColorGammaShadows, FVector4(0.94, 0.95, 1.0, 1.0));
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -0.6f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.6f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.85f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.08f;
		break;
	case EMood::NightCity:
		// Night: the eye can't adapt the dark away (a clamped range), deep blue shadows, the neon and lamps bloom.
		S.bOverride_AutoExposureMinBrightness = true; S.AutoExposureMinBrightness = CVarZSNightEVMin.GetValueOnGameThread();
		S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMaxBrightness = CVarZSNightEVMax.GetValueOnGameThread();
		ZS_SET4(ColorContrast, FVector4(1.14, 1.14, 1.14, 1.0));
		ZS_SET4(ColorSaturation, FVector4(0.95, 0.97, 1.05, 1.0));
		ZS_SET4(ColorGainShadows, FVector4(0.86, 0.95, 1.12, 1.0));
		ZS_SET4(ColorGainHighlights, FVector4(1.06, 1.0, 0.94, 1.0));
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.6f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 1.2f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.1f;
		break;
	case EMood::Hub:
		ZS_SET4(ColorContrast, FVector4(1.08, 1.08, 1.08, 1.0));
		ZS_SET4(ColorGainHighlights, FVector4(1.06, 1.01, 0.92, 1.0));
		ZS_SET4(ColorGainShadows, FVector4(0.95, 0.98, 1.05, 1.0));
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.45f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.8f;
		break;
	default:
		break;
	}
}
#undef ZS_SET4

void UZSAtmosphereSubsystem::ApplyAmbience(UWorld& World, EMood Mood)
{
	// Our own synthesized loops (Tools/Audio/gen_ambience.py). Quiet beds: the fight, the zombies and the round stings
	// sit on top. The hub also gets the music bed, the way a zombies lobby always has its tune.
	const TCHAR* AmbPath = nullptr;
	float AmbVolume = 0.f;
	switch (Mood)
	{
	case EMood::Bunker:  AmbPath = TEXT("/Game/ZS/Audio/Ambience/ZS_Amb_Bunker.ZS_Amb_Bunker");   AmbVolume = 0.35f; break;
	case EMood::Streets: AmbPath = TEXT("/Game/ZS/Audio/Ambience/ZS_Amb_Streets.ZS_Amb_Streets"); AmbVolume = 0.32f; break;
	case EMood::DeadCity: AmbPath = TEXT("/Game/ZS/Audio/Ambience/ZS_Amb_Streets.ZS_Amb_Streets"); AmbVolume = 0.36f; break;
	case EMood::NightCity: AmbPath = TEXT("/Game/ZS/Audio/Ambience/ZS_Amb_Streets.ZS_Amb_Streets"); AmbVolume = 0.34f; break;
	case EMood::Hub:     AmbPath = TEXT("/Game/ZS/Audio/Ambience/ZS_Amb_Hub.ZS_Amb_Hub");         AmbVolume = 0.28f; break;
	default: return;
	}
	// In the hub the menus pause the game: its beds are flagged UI sounds so they keep playing under the menus (set
	// before playing; the flag is copied into the active sound when it starts). In a match they pause with the game.
	const bool bUI = Mood == EMood::Hub;
	auto Start = [&World, bUI](const TCHAR* Path, float Volume) -> UAudioComponent*
	{
		USoundBase* Sound = Volume > 0.01f ? LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (!Sound)
		{
			return nullptr;
		}
		UAudioComponent* C = UGameplayStatics::CreateSound2D(&World, Sound, Volume, 1.f, 0.f, nullptr, false, false);
		if (C)
		{
			C->bIsUISound = bUI;
			C->FadeIn(3.f, 1.f);   // CreateSound2D already set the volume multiplier
		}
		return C;
	};
	AmbienceComp = Start(AmbPath, AmbVolume * FMath::Max(0.f, CVarZSAmbience.GetValueOnGameThread()));
	if (Mood == EMood::Hub)
	{
		MusicComp = Start(TEXT("/Game/ZS/Audio/Ambience/ZS_Music_Hub.ZS_Music_Hub"), 0.3f * FMath::Max(0.f, CVarZSMusic.GetValueOnGameThread()));
	}
	UE_LOG(LogZS, Log, TEXT("Atmosphere: ambience %s, music %s"), AmbienceComp ? TEXT("on") : TEXT("off"), MusicComp ? TEXT("on") : TEXT("off"));
}

void UZSAtmosphereSubsystem::WeatherSkyline(UWorld& World, EMood Mood)
{
	// The kitbash towers around the hub came out of the pack showroom-clean: white metal, lit blue glass. In a dead
	// city the power is out and the facades are filthy, so their bright materials are swapped for the pack's own dark
	// ones (black glass, grey metal, weathered concrete). Plain materials with no parameters, so it's a swap, per slot.
	if (Mood != EMood::Hub || CVarZSDeadCity.GetValueOnGameThread() == 0)
	{
		return;
	}
	static const TCHAR* Dir = TEXT("/Game/MS_NewYorkCityKitbash_Assets/Materials/");
	auto Load = [](const TCHAR* Name) -> UMaterialInterface*
	{
		const FString Path = FString::Printf(TEXT("%s%s.%s"), Dir, Name, Name);
		return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UMaterialInterface* DeadGlass = Load(TEXT("M_GlassBlack"));
	UMaterialInterface* DirtyMetal = Load(TEXT("M_GrayMetal"));
	UMaterialInterface* DarkMetal = Load(TEXT("M_BlackMetal"));
	UMaterialInterface* Grime = Load(TEXT("M_ConcreteWall"));
	UMaterialInterface* Soot = Load(TEXT("M_BrownConcere"));
	TMap<FName, UMaterialInterface*> Swap;
	if (DeadGlass) { Swap.Add(TEXT("M_GlassBlue"), DeadGlass); Swap.Add(TEXT("M_GlassWin"), DeadGlass); }
	if (DirtyMetal) { Swap.Add(TEXT("M_WhiteMetal"), DirtyMetal); Swap.Add(TEXT("M_Aluminium"), DirtyMetal); }
	if (DarkMetal) { Swap.Add(TEXT("M_WhitePlastic"), DarkMetal); }
	if (Grime) { Swap.Add(TEXT("M_WhiteConcrete"), Grime); Swap.Add(TEXT("M_Concrete01"), Grime); }
	// zs.DeadCity 2 also weathers the pale stone and tile facades (the striped towers).
	if (CVarZSDeadCity.GetValueOnGameThread() >= 2)
	{
		for (const TCHAR* Pale : { TEXT("M_WallStone03"), TEXT("M_WallStone04"), TEXT("M_WallStone05"), TEXT("M_Concrete") })
		{
			if (Grime) { Swap.Add(Pale, Grime); }
		}
		for (const TCHAR* Pale : { TEXT("M_WallTile03"), TEXT("M_WallTile07"), TEXT("M_WallTile10") })
		{
			if (Soot) { Swap.Add(Pale, Soot); }
		}
	}
	if (!Swap.Num())
	{
		return;
	}
	int32 Slots = 0, Buildings = 0;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		UStaticMeshComponent* C = *It;
		if (!C || C->GetWorld() != &World || !C->GetStaticMesh())
		{
			continue;
		}
		// Only the skyline: kitbash building shells, not the camp's own props or the podium the camp stands on.
		const FString MeshPath = C->GetStaticMesh()->GetPathName();
		if (!MeshPath.StartsWith(TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Buildings/SM_Building")) || MeshPath.Contains(TEXT("-Base"))
			|| C->GetComponentLocation().Size2D() < 9000.f)
		{
			continue;
		}
		bool bAny = false;
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = C->GetMaterial(i);
			if (UMaterialInterface* const* To = M ? Swap.Find(M->GetFName()) : nullptr)
			{
				C->SetMaterial(i, *To);
				++Slots;
				bAny = true;
			}
		}
		Buildings += bAny ? 1 : 0;
	}
	UE_LOG(LogZS, Log, TEXT("Atmosphere: dead city - %d slots on %d skyline buildings"), Slots, Buildings);
}
