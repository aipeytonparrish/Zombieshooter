// The raid's own sounds, made in code because the project has no files for them: the desert wind, the click and hiss
// of the radio under each line, the truck's engine, and the crack of a round going past your head. One stereo voice,
// filled on the audio thread from a handful of numbers the game thread sets. (Part of AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidLayout.h"
#include "Player/ZSPlayerCharacter.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"
#include <atomic>

static TAutoConsoleVariable<int32> CVarRaidSound(TEXT("zs.Raid.Sound"), 1, TEXT("Raid: 1 = the mission's own made sounds (wind, radio, engine, near misses); 0 = none of them."));
static TAutoConsoleVariable<float> CVarRaidWindVolume(TEXT("zs.Raid.WindVolume"), 1.f, TEXT("Raid: loudness of the desert wind (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarRaidRadioVolume(TEXT("zs.Raid.RadioVolume"), 1.f, TEXT("Raid: loudness of the radio's click and hiss under each line (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarRaidEngineVolume(TEXT("zs.Raid.EngineVolume"), 1.f, TEXT("Raid: loudness of the truck's engine (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarRaidCrackVolume(TEXT("zs.Raid.CrackVolume"), 1.f, TEXT("Raid: loudness of rounds cracking past you (1 = as tuned, 0 = off)."));

/** What the audio thread reads (set by the game thread) and what it keeps to itself. */
struct FZSRaidSynth
{
	static constexpr int32 Rate = 24000;

	// ---- Set by the game thread ----
	std::atomic<float> Wind{ 0.f };        // loudness 0..1.5
	std::atomic<float> WindDull{ 0.f };    // 0 in the open, 1 under a roof
	std::atomic<float> EngineL{ 0.f };
	std::atomic<float> EngineR{ 0.f };
	std::atomic<float> EngineHz{ 30.f };
	std::atomic<float> Radio{ 0.f };       // loudness of the radio's noises
	std::atomic<int32> RadioSerial{ 0 };
	std::atomic<float> RadioSeconds{ 1.5f };
	std::atomic<int32> CrackSerial{ 0 };
	std::atomic<float> CrackL{ 0.f };
	std::atomic<float> CrackR{ 0.f };
	std::atomic<int32> Beat{ 0 };          // counts the game's frames: when it stops, the game is paused
	// ---- Read by the game thread (for the log) ----
	std::atomic<int64> Frames{ 0 };
	std::atomic<float> Peak{ 0.f };

	// ---- The audio thread's own ----
	TArray<int16> Buffer;
	uint32 Seed = 0x2545F491u;
	float WindLp[2][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
	float WindHp[2] = { 0.f, 0.f };
	float Gust = 0.5f, GustAim = 0.5f;
	int32 GustLeft = 0;
	float WindNow = 0.f, DullNow = 0.f;
	float EngL = 0.f, EngR = 0.f, EngHz = 30.f, EngPhase = 0.f, EngLp = 0.f;
	int32 RadioSeen = 0;
	int32 RadioAt = -1, RadioEnd = 0;
	float RadioBp[2] = { 0.f, 0.f };
	int32 CrackSeen = 0;
	int32 CrackAt = -1;
	float CrkL = 0.f, CrkR = 0.f, CrackHp = 0.f;
	float EngPhaseHalf = 0.f;
	int32 BeatSeen = 0, SinceBeat = 0;
	float Duck = 1.f;

	FORCEINLINE float Noise()
	{
		Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
		return static_cast<float>(static_cast<int32>(Seed)) * (1.f / 2147483648.f);
	}

	void Fill(int32 NumFrames)
	{
		Buffer.SetNumUninitialized(NumFrames * 2, EAllowShrinking::No);
		const float WindAim = Wind.load(std::memory_order_relaxed);
		const float DullAim = WindDull.load(std::memory_order_relaxed);
		const float EngLAim = EngineL.load(std::memory_order_relaxed), EngRAim = EngineR.load(std::memory_order_relaxed);
		const float HzAim = EngineHz.load(std::memory_order_relaxed);
		const float RadioVol = Radio.load(std::memory_order_relaxed);
		if (const int32 Serial = RadioSerial.load(std::memory_order_relaxed); Serial != RadioSeen)
		{
			RadioSeen = Serial;
			RadioAt = 0;
			RadioEnd = FMath::Clamp(FMath::RoundToInt32(RadioSeconds.load(std::memory_order_relaxed) * Rate), Rate / 2, Rate * 6);
		}
		if (const int32 Serial = CrackSerial.load(std::memory_order_relaxed); Serial != CrackSeen)
		{
			CrackSeen = Serial;
			CrackAt = 0;
			CrkL = CrackL.load(std::memory_order_relaxed);
			CrkR = CrackR.load(std::memory_order_relaxed);
		}
		// (No word from the game for a fifth of a second: it is paused. Everything comes down to a quarter.)
		if (const int32 Now = Beat.load(std::memory_order_relaxed); Now != BeatSeen)
		{
			BeatSeen = Now;
			SinceBeat = 0;
		}
		else
		{
			SinceBeat = FMath::Min(SinceBeat + NumFrames, Rate * 60);
		}
		const float DuckAim = SinceBeat > Rate / 5 ? 0.25f : 1.f;
		float Loudest = 0.f;
		for (int32 i = 0; i < NumFrames; ++i)
		{
			Duck += (DuckAim - Duck) * 0.0006f;
			// (Everything eases to where the game wants it: no clicks when a number jumps.)
			WindNow += (WindAim - WindNow) * 0.0004f;
			DullNow += (DullAim - DullNow) * 0.00008f;
			if (WindAim <= 0.f && WindNow < 1.e-5f) { WindNow = 0.f; }   // (not left creeping towards nothing for ever)
			if (EngLAim <= 0.f && EngL < 1.e-5f) { EngL = 0.f; }
			if (EngRAim <= 0.f && EngR < 1.e-5f) { EngR = 0.f; }
			EngL += (EngLAim - EngL) * 0.0008f;
			EngR += (EngRAim - EngR) * 0.0008f;
			EngHz += (HzAim - EngHz) * 0.0005f;

			// ---- Wind: noise through a soft low-pass whose corner wanders with the gusts ----
			if (--GustLeft <= 0)
			{
				GustLeft = Rate / 2 + static_cast<int32>((Noise() * 0.5f + 0.5f) * Rate * 2.5f);
				GustAim = 0.25f + 0.75f * (Noise() * 0.5f + 0.5f);
			}
			Gust += (GustAim - Gust) * 0.00004f;
			const float Corner = FMath::Lerp(0.035f + 0.11f * Gust, 0.022f, DullNow);   // (roughly 140-560 Hz; duller indoors)
			float Out[2];
			for (int32 c = 0; c < 2; ++c)
			{
				const float N = Noise();
				WindLp[c][0] += (N - WindLp[c][0]) * Corner;
				WindLp[c][1] += (WindLp[c][0] - WindLp[c][1]) * Corner;
				WindHp[c] += (WindLp[c][1] - WindHp[c]) * 0.012f;   // (and the rumble under 45 Hz taken out)
				Out[c] = (WindLp[c][1] - WindHp[c]) * WindNow * (0.35f + 0.65f * Gust) * 1.9f;
			}

			// ---- Engine: a four-cylinder's firing, its harmonics, and a little rattle ----
			if (EngL > 0.0005f || EngR > 0.0005f)
			{
				EngPhase += EngHz / Rate;
				EngPhase -= FMath::FloorToFloat(EngPhase);
				const float P = EngPhase * 2.f * PI;
				// (The half-order lope has its own phase: half of a wrapped phase is a rectified sine, with a steady offset.)
				EngPhaseHalf += EngHz * 0.5f / Rate;
				EngPhaseHalf -= FMath::FloorToFloat(EngPhaseHalf);
				float E = FMath::Sin(P) * 0.55f + FMath::Sin(P * 2.f + 0.6f) * 0.3f + FMath::Sin(P * 3.f + 1.1f) * 0.16f + FMath::Sin(EngPhaseHalf * 2.f * PI) * 0.28f;
				EngLp += (Noise() - EngLp) * 0.06f;
				E += EngLp * 0.5f * (0.6f + 0.4f * FMath::Sin(P));
				Out[0] += E * EngL * 0.42f;
				Out[1] += E * EngR * 0.42f;
			}

			// ---- Radio: a click as the channel opens, hiss while the line is up, a longer burst as it closes ----
			if (RadioAt >= 0)
			{
				const int32 Tail = Rate / 9;
				float Level = 0.045f;   // the hiss
				if (RadioAt < Rate / 40)
				{
					Level = 0.5f * (1.f - static_cast<float>(RadioAt) / (Rate / 40));   // the click
				}
				else if (RadioAt > RadioEnd)
				{
					Level = 0.34f * (1.f - static_cast<float>(RadioAt - RadioEnd) / Tail);
				}
				// (Band-passed round 1.8 kHz: a small speaker.)
				const float N = Noise();
				RadioBp[0] += (N - RadioBp[0]) * 0.5f;
				RadioBp[1] += (RadioBp[0] - RadioBp[1]) * 0.12f;
				float R = (RadioBp[0] - RadioBp[1]) * Level * RadioVol;
				if (RadioAt < Rate / 16)
				{
					R += FMath::Sin(RadioAt * (2.f * PI * 1320.f / Rate)) * 0.055f * RadioVol;   // the channel tone
				}
				Out[0] += R;
				Out[1] += R;
				if (++RadioAt > RadioEnd + Tail)
				{
					RadioAt = -1;
				}
			}

			// ---- A round going past: a hard snap and a short tearing tail ----
			if (CrackAt >= 0)
			{
				const float T = static_cast<float>(CrackAt) / Rate;
				const float N = Noise();
				CrackHp += (N - CrackHp) * 0.35f;
				const float Snap = (N - CrackHp) * FMath::Exp(-T * 420.f) * 1.5f + CrackHp * FMath::Exp(-T * 38.f) * 0.3f;
				Out[0] += Snap * CrkL;
				Out[1] += Snap * CrkR;
				if (++CrackAt > Rate / 6)
				{
					CrackAt = -1;
				}
			}

			for (int32 c = 0; c < 2; ++c)
			{
				// (A soft ceiling, so a crack over a gust over the engine never wraps round.)
				const float Ducked = Out[c] * Duck;
				const float S = Ducked / (1.f + FMath::Abs(Ducked) * 0.6f);
				Loudest = FMath::Max(Loudest, FMath::Abs(S));
				Buffer[i * 2 + c] = static_cast<int16>(FMath::Clamp(S, -1.f, 1.f) * 32000.f);
			}
		}
		Frames.fetch_add(NumFrames, std::memory_order_relaxed);
		Peak.store(FMath::Max(Peak.load(std::memory_order_relaxed), Loudest), std::memory_order_relaxed);
	}
};

void AZSGameMode_Raid::StartAudio()
{
	if (RaidBed || CVarRaidSound.GetValueOnGameThread() == 0 || IsRunningDedicatedServer())
	{
		return;
	}
	Synth = MakeShared<FZSRaidSynth, ESPMode::ThreadSafe>();
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(FZSRaidSynth::Rate);
	Wave->NumChannels = 2;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	// (The audio thread asks for more whenever it runs short; the synth is kept alive by the delegate itself.)
	Wave->OnSoundWaveProceduralUnderflow = FOnSoundWaveProceduralUnderflow::CreateLambda([S = Synth.ToSharedRef()](USoundWaveProcedural* W, int32 SamplesNeeded)
	{
		const int32 NumFrames = FMath::Clamp(SamplesNeeded / 2, 256, 8192);
		S->Fill(NumFrames);
		W->QueueAudio(reinterpret_cast<const uint8*>(S->Buffer.GetData()), NumFrames * 2 * sizeof(int16));
	});
	RaidWave = Wave;
	RaidBed = UGameplayStatics::CreateSound2D(this, Wave, 1.f, 1.f, 0.f, nullptr, false, false);
	if (RaidBed)
	{
		RaidBed->bIsUISound = true;   // (keeps running under the pause menu: its loudness is brought down there instead)
		RaidBed->Play();
	}
	UE_LOG(LogZS, Log, TEXT("Raid sound: the made sounds are %s (wind, radio, engine, near misses; %d Hz stereo)."), RaidBed ? TEXT("running") : TEXT("NOT running: no audio device"), FZSRaidSynth::Rate);
}

void AZSGameMode_Raid::TickAudio(float DeltaSeconds)
{
	if (!Synth.IsValid())
	{
		if (GetWorld()->GetTimeSeconds() > 0.2f)
		{
			StartAudio();
		}
		if (!Synth.IsValid())
		{
			return;
		}
	}
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !PC || !PC->PlayerCameraManager || !RaidBed)
	{
		return;
	}
	Synth->Beat.fetch_add(1, std::memory_order_relaxed);
	const FVector Ear = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Facing = PC->PlayerCameraManager->GetCameraRotation();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bOn = CVarRaidSound.GetValueOnGameThread() != 0;
	// (Quiet behind the briefing and the menus; nothing at all on the black screen before it.)
	const bool bMenu = UGameplayStatics::IsGamePaused(this);
	const float Scene = !bOn || GS->bIntroPending ? 0.f : (bMenu ? 0.25f : (GS->Phase == EZSRaidPhase::Briefing ? 0.35f : 1.f));

	// ---- Wind: less under a roof, more in the back of a moving truck ----
	if (bOn && Now >= NextRoofCheck)
	{
		// (Not the truck he is riding in, nor himself; and twice running before it counts: a lintel is not a room.)
		NextRoofCheck = Now + 0.3;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidRoof), false, PC->GetViewTarget());
		Q.AddIgnoredActor(Truck);
		Q.AddIgnoredActor(PC->GetPawn());
		const bool bRoof = GetWorld()->LineTraceSingleByChannel(Hit, Ear, Ear + FVector(0.f, 0.f, 900.f), ECC_Visibility, Q);
		if (bRoof == bRoofLast)
		{
			bUnderRoof = bRoof;
		}
		bRoofLast = bRoof;
	}
	float Wind = 0.55f;
	float EngL = 0.f, EngR = 0.f, Hz = 30.f;
	if (Truck && !Truck->IsHidden())
	{
		const FVector To = Truck->GetActorLocation() - Ear;
		const float D = To.Size();
		const float Speed = Truck->GetSpeed();
		// (Idle 27 Hz; a tired pickup at 58 km/h about 80.)
		Hz = 27.f + Speed * 0.034f;
		const float Near = FMath::Clamp(1.f - (D - 250.f) / 9000.f, 0.f, 1.f);
		const float Gain = Near * Near * (0.5f + 0.5f * FMath::Clamp(Speed / 900.f, 0.f, 1.f)) * CVarRaidEngineVolume.GetValueOnGameThread();
		const float Side = D > 150.f ? FVector::DotProduct(To / D, FRotationMatrix(Facing).GetScaledAxis(EAxis::Y)) : 0.f;
		EngL = Gain * FMath::Sqrt(0.5f * (1.f - 0.7f * Side));
		EngR = Gain * FMath::Sqrt(0.5f * (1.f + 0.7f * Side));
		if (D < 700.f)
		{
			Wind += 0.6f * FMath::Clamp(Speed / 1600.f, 0.f, 1.f);   // riding in it
		}
	}
	Synth->Wind.store(Wind * Scene * CVarRaidWindVolume.GetValueOnGameThread() * (bUnderRoof ? 0.5f : 1.f), std::memory_order_relaxed);
	Synth->WindDull.store(bUnderRoof ? 1.f : 0.f, std::memory_order_relaxed);
	Synth->EngineL.store(EngL * Scene, std::memory_order_relaxed);
	Synth->EngineR.store(EngR * Scene, std::memory_order_relaxed);
	Synth->EngineHz.store(Hz, std::memory_order_relaxed);
	Synth->Radio.store((bOn ? 1.f : 0.f) * (bMenu ? 0.f : 1.f) * CVarRaidRadioVolume.GetValueOnGameThread(), std::memory_order_relaxed);
}

void AZSGameMode_Raid::AudioRadio(const FString& Line)
{
	if (Synth.IsValid())
	{
		// (About as long as the line takes to say.)
		Synth->RadioSeconds.store(FMath::Clamp(0.5f + Line.Len() * 0.045f, 0.9f, 5.f), std::memory_order_relaxed);
		Synth->RadioSerial.fetch_add(1, std::memory_order_relaxed);
		++RadioClicks;
	}
}

void AZSGameMode_Raid::NotifyNearMiss(const FVector& From, const FVector& To)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Synth.IsValid() || !PC || !PC->PlayerCameraManager || CVarRaidSound.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FVector Ear = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Closest = FMath::ClosestPointOnSegment(Ear, From, To);
	const float D = FVector::Dist(Ear, Closest);
	// (Only a round that actually goes by: not one that stops short, and not from a muzzle at arm's length.)
	if (D > 520.f || FVector::DistSquared(Closest, From) < FMath::Square(600.f) || FVector::DistSquared(Closest, To) < FMath::Square(40.f))
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastCrack < 0.045)
	{
		return;
	}
	LastCrack = Now;
	const float Loud = FMath::Lerp(1.f, 0.3f, D / 520.f) * CVarRaidCrackVolume.GetValueOnGameThread();
	const float Side = D > 5.f ? FVector::DotProduct((Closest - Ear) / D, FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetScaledAxis(EAxis::Y)) : 0.f;
	Synth->CrackL.store(Loud * FMath::Sqrt(0.5f * (1.f - 0.85f * Side)), std::memory_order_relaxed);
	Synth->CrackR.store(Loud * FMath::Sqrt(0.5f * (1.f + 0.85f * Side)), std::memory_order_relaxed);
	Synth->CrackSerial.fetch_add(1, std::memory_order_relaxed);
	++NearMisses;
}

void AZSGameMode_Raid::LogAudio() const
{
	if (!Synth.IsValid())
	{
		UE_LOG(LogZS, Log, TEXT("Raid sound: not started (zs.Raid.Sound %d)."), CVarRaidSound.GetValueOnGameThread());
		return;
	}
	UE_LOG(LogZS, Log, TEXT("Raid sound: %.1f s made (%s), loudest sample %.2f of 1; wind %.2f%s, engine %.2f|%.2f at %.0f Hz, %d radio lines, %d rounds past your head."),
		static_cast<double>(Synth->Frames.load()) / FZSRaidSynth::Rate, RaidBed && RaidBed->IsPlaying() ? TEXT("playing") : TEXT("NOT playing"), Synth->Peak.load(),
		Synth->Wind.load(), bUnderRoof ? TEXT(" under a roof") : TEXT(""), Synth->EngineL.load(), Synth->EngineR.load(), Synth->EngineHz.load(), RadioClicks, NearMisses);
}
