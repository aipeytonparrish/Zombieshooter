// The raid's own sounds, made in code because the project has no files for them: the desert wind, the click and hiss
// of the radio under each line, the truck's engine, and the crack of a round going past your head. One stereo voice,
// filled on the audio thread from a handful of numbers the game thread sets. (Part of AZSGameMode_Raid.)

#include "Seal/ZSSealMap.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidTerrain.h"
#include "War/ZSWarTank.h"
#include "EngineUtils.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSVoices.h"
#include "Player/ZSPlayerCharacter.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundWaveProcedural.h"
#include "Weapons/ZSGunAcoustics.h"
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
static TAutoConsoleVariable<float> CVarRaidShotBoom(TEXT("zs.Raid.ShotBoom"), 1.f, TEXT("Raid: loudness of the made layer under every shot - the low thump and the desert's rolling echo, delayed and panned by how far off the shooter is (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarSealLifeVolume(TEXT("zs.Seal.LifeVolume"), 1.f, TEXT("SEAL raid: loudness of the valley's own sounds, the birds and the compound's generator (1 = as tuned, 0 = off)."));
static float LifeVolume() { return CVarSealLifeVolume.GetValueOnGameThread() * UZSVoices::Ambience(); }
static TAutoConsoleVariable<float> CVarRaidSirenVolume(TEXT("zs.Raid.SirenVolume"), 1.f, TEXT("Raid: loudness of the compound's alarm siren (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarRaidRoom(TEXT("zs.Raid.RoomSound"), 0.6f, TEXT("SEAL raid: how much a room rings with the shots, voices and boots of others in it (0 = not at all, 1 = most)."));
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
	// Shots: a ring the game thread writes and the audio thread reads behind it.
	struct FShot { std::atomic<float> Delay{ 0.f }, GainL{ 0.f }, GainR{ 0.f }, Near{ 1.f }, Size{ 1.f }, ThumpPitch{ 1.f }, ThumpGain{ 1.f }; };
	static constexpr int32 ShotRing = 32;
	FShot Shots[ShotRing];
	std::atomic<int32> ShotWrite{ 0 };
	std::atomic<bool> NoPauseDuck{ false };   // (the front end's wind: no game beat to listen for)
	std::atomic<float> SirenL{ 0.f };      // the compound's alarm siren, per ear
	std::atomic<float> SirenR{ 0.f };
	std::atomic<float> Drone{ 0.f };          // the front end's low pad and far pulse (0 = none)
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
	float SirL = 0.f, SirR = 0.f, SirT = 0.f, SirPh = 0.f, SirLp = 0.f;
	int32 BeatSeen = 0, SinceBeat = 0;
	int32 ShotRead = 0;
	struct FVoice { int32 At = -1, DelayS = 0; float GL = 0.f, GR = 0.f, Near = 1.f, Size = 1.f, Phase = 0.f, Lp1 = 0.f, Lp2 = 0.f, Lp3 = 0.f, ThumpPitch = 1.f, ThumpGain = 1.f; };
	FVoice Voices[24];
	float Duck = 1.f;
	float DroneNow = 0.f, DroneLfo = 0.f, DronePh[2][4] = {}, DroneLp[2][2] = {};
	int32 PulseAt = 0;
	float PulsePh = 0.f;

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
		const float DroneAim = Drone.load(std::memory_order_relaxed);
		const float SirLAim = SirenL.load(std::memory_order_relaxed), SirRAim = SirenR.load(std::memory_order_relaxed);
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
		const float DuckAim = (SinceBeat > Rate / 5 && !NoPauseDuck.load(std::memory_order_relaxed)) ? 0.25f : 1.f;
		// New shots: each takes a free voice (or the oldest).
		for (const int32 Written = ShotWrite.load(std::memory_order_acquire); ShotRead < Written; ++ShotRead)
		{
			if (Written - ShotRead > ShotRing) { ShotRead = Written - ShotRing; }
			const FShot& S = Shots[ShotRead % ShotRing];
			FVoice* Use = &Voices[0];
			for (FVoice& V : Voices)
			{
				if (V.At < 0) { Use = &V; break; }
				if (V.At - V.DelayS > Use->At - Use->DelayS) { Use = &V; }
			}
			Use->At = 0;
			Use->DelayS = FMath::RoundToInt32(S.Delay.load(std::memory_order_relaxed) * Rate);
			Use->GL = S.GainL.load(std::memory_order_relaxed);
			Use->GR = S.GainR.load(std::memory_order_relaxed);
			Use->Near = S.Near.load(std::memory_order_relaxed);
			Use->Size = S.Size.load(std::memory_order_relaxed);
			Use->ThumpPitch = S.ThumpPitch.load(std::memory_order_relaxed);
			Use->ThumpGain = S.ThumpGain.load(std::memory_order_relaxed);
			Use->Phase = 0.f;
		}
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

			// ---- The alarm: a siren winding up and down over four seconds, horn-like (odd harmonics) ----
			SirL += (SirLAim - SirL) * 0.0004f;
			SirR += (SirRAim - SirR) * 0.0004f;
			if (SirL + SirR > 0.0003f)
			{
				SirT += 1.f / Rate;
				if (SirT >= 4.f) { SirT -= 4.f; }
				const float Rise = 0.5f - 0.5f * FMath::Cos(SirT * (2.f * PI / 4.f));
				SirPh += (380.f + 420.f * Rise) / Rate;
				SirPh -= FMath::FloorToFloat(SirPh);
				const float A = SirPh * 2.f * PI;
				const float S = FMath::Sin(A) + 0.34f * FMath::Sin(3.f * A) + 0.18f * FMath::Sin(5.f * A);
				SirLp += (S - SirLp) * 0.3f;
				Out[0] += SirLp * SirL * 0.14f;
				Out[1] += SirLp * SirR * 0.14f;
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

			// ---- Gunfire's weight: a thump that drops in pitch, a short body, and the desert answering ----
			// (The guns' own recorded shots carry the crack; this is what a recording at arm's length leaves out: the
			// low punch in the chest, and the long roll of the report off the dunes and the compound's walls.)
			for (FVoice& V : Voices)
			{
				if (V.At < 0)
				{
					continue;
				}
				const int32 S = V.At++ - V.DelayS;
				if (S < 0)
				{
					continue;
				}
				const float T = static_cast<float>(S) / Rate;
				if (T > 1.6f + 0.6f * V.Size)
				{
					V.At = -1;
					continue;
				}
				const float N = Noise();
				const float Near = V.Near, Far = 1.f - V.Near, Big = FMath::Sqrt(V.Size);
				V.Phase += (40.f + 80.f * FMath::Exp(-T * 26.f)) * V.ThumpPitch / Rate / FMath::Max(1.f, Big * 0.8f);
				V.Phase -= FMath::FloorToFloat(V.Phase);
				const float Thump = FMath::Sin(V.Phase * 2.f * PI) * FMath::Exp(-T * (15.f + 11.f * Near) / Big) * (0.6f * Near + 0.32f * Far) * Big * V.ThumpGain;
				V.Lp1 += (N - V.Lp1) * (0.05f + 0.25f * Near);
				const float Body = V.Lp1 * FMath::Exp(-T * (12.f + 34.f * Near) / Big) * (0.14f * Near + 0.3f * Far) * Big;
				V.Lp2 += (N - V.Lp2) * 0.075f;
				V.Lp3 += (V.Lp2 - V.Lp3) * 0.075f;
				float Roll = 0.f;
				const float TE = 0.055f + 0.09f * Far;
				if (T > TE)
				{
					const float U = T - TE;
					Roll = V.Lp3 * 3.2f * (1.f - FMath::Exp(-U * 26.f)) * FMath::Exp(-U * (2.5f - 0.9f * Far) / Big) * (0.24f + 0.2f * Far) * Big;
				}
				if (T > 0.36f)
				{
					Roll += V.Lp2 * FMath::Exp(-(T - 0.36f) * 11.f) * 0.2f * Big;   // the slap off the nearest dune face
				}
				const float Shot = Thump + Body + Roll;
				Out[0] += Shot * V.GL;
				Out[1] += Shot * V.GR;
			}

			// ---- The front end's drone: a low, dark pad (A and E, an octave of A a touch sharp so it beats slowly, a faint
			// minor third) swelling over seventeen seconds through a soft low-pass, each side a hair apart in pitch for
			// width; under it a far-off low thump every 2.6 seconds. Tension, not a tune. ----
			if (DroneAim > 0.f || DroneNow > 1.e-5f)
			{
				DroneNow += (DroneAim - DroneNow) * 0.00005f;
				if (DroneAim <= 0.f && DroneNow < 1.e-5f) { DroneNow = 0.f; }
				DroneLfo += 1.f / (Rate * 17.f);
				if (DroneLfo >= 1.f) { DroneLfo -= 1.f; }
				const float Swell = 0.55f + 0.45f * FMath::Sin(DroneLfo * UE_TWO_PI);
				static constexpr float Hz[4] = { 55.f, 82.41f, 110.35f, 130.81f };
				static constexpr float Amp[4] = { 1.f, 0.55f, 0.35f, 0.16f };
				const float DroneCorner = 0.018f + 0.03f * Swell;   // (roughly 70-190 Hz: dark)
				if (++PulseAt >= Rate * 26 / 10) { PulseAt = 0; PulsePh = 0.f; }
				const float PT = static_cast<float>(PulseAt) / Rate;
				PulsePh += (38.f + 30.f * FMath::Exp(-PT * 30.f)) / Rate;
				const float Pulse = FMath::Sin(PulsePh * UE_TWO_PI) * (1.f - FMath::Exp(-PT * 120.f)) * FMath::Exp(-PT * 7.f);
				for (int32 c = 0; c < 2; ++c)
				{
					float Pad = 0.f;
					for (int32 k = 0; k < 4; ++k)
					{
						DronePh[c][k] += Hz[k] * (c ? 1.0035f : 1.f) / Rate;
						if (DronePh[c][k] >= 1.f) { DronePh[c][k] -= 1.f; }
						const float P = DronePh[c][k] * UE_TWO_PI;
						Pad += Amp[k] * (FMath::Sin(P) + 0.35f * FMath::Sin(2.f * P) + 0.12f * FMath::Sin(3.f * P));
					}
					DroneLp[c][0] += (Pad - DroneLp[c][0]) * DroneCorner;
					DroneLp[c][1] += (DroneLp[c][0] - DroneLp[c][1]) * DroneCorner;
					Out[c] += (DroneLp[c][1] * 0.075f * (0.6f + 0.4f * Swell) + Pulse * 0.11f) * DroneNow;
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
		const int64 Before = Frames.fetch_add(NumFrames, std::memory_order_relaxed);
		Peak.store(FMath::Max(Peak.load(std::memory_order_relaxed), Loudest), std::memory_order_relaxed);
		if (NoPauseDuck.load(std::memory_order_relaxed) && Before < Rate * 12 && Before + NumFrames >= Rate * 12)
		{
			// (The front end, twelve seconds in: one line to show it plays and how loud it gets.)
			UE_LOG(LogZS, Log, TEXT("Front end sound: wind %.2f, drone %.2f; peak so far %.2f of full scale."), WindNow, DroneNow, Peak.load(std::memory_order_relaxed));
		}
	}
};

static TAutoConsoleVariable<float> CVarFrontEndDrone(TEXT("zs.FrontEnd.Drone"), 1.f,
	TEXT("SEAL front end: loudness of the low drone and far pulse under the menu's wind (made in code; 0 = none, 1 = as tuned). Read when the front end opens."));

UAudioComponent* ZSRaidAudio::StartWindBed(UObject* Owner, float Loudness, float DroneShare)
{
	if (!Owner || CVarRaidSound.GetValueOnGameThread() == 0 || IsRunningDedicatedServer())
	{
		return nullptr;
	}
	// The mission's wind on its own: the desert front end's only sound.
	TSharedRef<FZSRaidSynth, ESPMode::ThreadSafe> S = MakeShared<FZSRaidSynth, ESPMode::ThreadSafe>();
	S->Wind.store(Loudness * CVarRaidWindVolume.GetValueOnGameThread(), std::memory_order_relaxed);
	S->NoPauseDuck.store(true, std::memory_order_relaxed);
	S->Drone.store(FMath::Clamp(CVarFrontEndDrone.GetValueOnGameThread() * DroneShare, 0.f, 3.f), std::memory_order_relaxed);
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(Owner);
	Wave->SetSampleRate(FZSRaidSynth::Rate);
	Wave->NumChannels = 2;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->OnSoundWaveProceduralUnderflow = FOnSoundWaveProceduralUnderflow::CreateLambda([S](USoundWaveProcedural* W, int32 SamplesNeeded)
	{
		const int32 NumFrames = FMath::Clamp(SamplesNeeded / 2, 256, 8192);
		S->Fill(NumFrames);
		W->QueueAudio(reinterpret_cast<const uint8*>(S->Buffer.GetData()), NumFrames * 2 * sizeof(int16));
	});
	UAudioComponent* Bed = UGameplayStatics::CreateSound2D(Owner, Wave, 1.f, 1.f, 0.f, nullptr, false, false);
	if (Bed)
	{
		Bed->bIsUISound = true;
		Bed->Play();
	}
	return Bed;
}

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
			// ---- The room: his own shots had their echo already (ZSGunAcoustics); everybody else's, their voices and their boots sounded in a
			// corridor as they do in a field. A roof and walls on most sides turn it on. ----
			const bool bRoom = bRoof && AZSRaidTerrain::IsSealTheatre() && CVarRaidRoom.GetValueOnGameThread() > 0.f && ZSGunAcoustics::Classify(GetWorld(), Ear - FVector(0.f, 0.f, 30.f), PC->GetPawn()) == ZSGunAcoustics::ESpace::Room;
			if (bRoom != bRoomSound)
			{
				bRoomSound = bRoom;
				if (!RoomSound)
				{
					RoomSound = NewObject<UReverbEffect>(this);
					RoomSound->DecayTime = AZSSealMap::GetPlaceNow() == 0 ? 0.55f : 1.05f;      // (mud walls and carpets; concrete and tiles)
					RoomSound->DecayHFRatio = 0.6f;
					RoomSound->Density = 0.85f;
					RoomSound->Diffusion = 0.9f;
					RoomSound->Gain = 0.32f;
					RoomSound->GainHF = 0.7f;
					RoomSound->ReflectionsGain = 0.25f;
					RoomSound->ReflectionsDelay = 0.008f;
					RoomSound->LateGain = 1.1f;
					RoomSound->LateDelay = 0.012f;
				}
				if (bRoom) { UGameplayStatics::ActivateReverbEffect(this, RoomSound, TEXT("ZSRoom"), 10.f, FMath::Min(CVarRaidRoom.GetValueOnGameThread(), 1.f), 0.5f); }
				else { UGameplayStatics::DeactivateReverbEffect(this, TEXT("ZSRoom")); }
				UE_LOG(LogZS, Log, TEXT("Raid sound: %s."), bRoom ? TEXT("in a room") : TEXT("in the open"));
			}
		}
		bRoofLast = bRoof;
	}
	const bool bValley = AZSRaidTerrain::IsSealTheatre();
	// (The valley's was 0.68. Measured off the speakers it sat only 8 dB under a firefight: no quiet for a shot to break.)
	float Wind = bValley ? (AZSRaidTerrain::IsSealNight() ? 0.14f : AZSRaidTerrain::IsSealDust() ? 0.24f + 0.24f * AZSRaidTerrain::SealGust() : 0.19f) : 0.55f;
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
	// ---- A tank's engine, if one is nearer and louder than the truck: a big slow engine, deep ----
	for (TActorIterator<AZSWarTank> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlive())
		{
			continue;
		}
		const FVector To = It->GetActorLocation() - Ear;
		const float D = To.Size();
		const float Near = FMath::Clamp(1.f - (D - 300.f) / 11000.f, 0.f, 1.f);
		const float Gain = 1.25f * Near * Near * (0.55f + 0.45f * FMath::Clamp(It->GetSpeed() / 250.f, 0.f, 1.f)) * CVarRaidEngineVolume.GetValueOnGameThread();
		if (Gain > 0.01f && Gain > 0.7f * (EngL + EngR))
		{
			const float Side = D > 150.f ? FVector::DotProduct(To / D, FRotationMatrix(Facing).GetScaledAxis(EAxis::Y)) : 0.f;
			EngL = Gain * FMath::Sqrt(0.5f * (1.f - 0.7f * Side));
			EngR = Gain * FMath::Sqrt(0.5f * (1.f + 0.7f * Side));
			Hz = 16.f + It->GetSpeed() * 0.02f;
		}
	}
	// ---- The valley: the generator in the compound's yard, and a bird now and then until the shooting starts ----
	if (bValley && bOn && LifeVolume() > 0.f && AZSSealMap::GetPlaceNow() == 0)
	{
		const FVector To = FVector(11300.f, 1500.f, 1150.f) - Ear;
		const float D = To.Size(), Close = FMath::Clamp(1.f - (D - 200.f) / 4200.f, 0.f, 1.f);
		if (const float Gain = 0.42f * Close * Close * (bUnderRoof ? 0.5f : 1.f) * LifeVolume(); Gain > 0.004f && Gain > EngL + EngR)
		{
			const float Side = D > 150.f ? FVector::DotProduct(To / D, FRotationMatrix(Facing).GetScaledAxis(EAxis::Y)) : 0.f;
			EngL = Gain * FMath::Sqrt(0.5f * (1.f - 0.7f * Side));
			EngR = Gain * FMath::Sqrt(0.5f * (1.f + 0.7f * Side));
			Hz = 47.f;
		}
		if (AZSRaidTerrain::IsSealNight())
		{
			// (Before dawn the fields are full of insects. They stop for a while when somebody shoots.)
			static TWeakObjectPtr<UAudioComponent> GInsects;
			static float GInsectsAt = 0.f;
			const float Hush = Now - LastLoudShot > 14.0 ? 1.f : 0.12f;
			const float Want = bMenu || GS->Phase == EZSRaidPhase::Briefing || GS->Phase == EZSRaidPhase::Insertion ? 0.f : 0.14f * Hush * (bUnderRoof ? 0.3f : 1.f) * LifeVolume();
			if (Want > 0.f && (!GInsects.IsValid() || GInsects->GetWorld() != GetWorld() || !GInsects->IsPlaying()))
			{
				static const TCHAR* Path = TEXT("/Game/UltraDynamicSky/Sound/Environment/Forest_Example/Waves/Insects/NightInsects.NightInsects");
				if (USoundBase* Loop = LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { GInsects = UGameplayStatics::SpawnSound2D(this, Loop, 1.f); GInsectsAt = 0.f; }
			}
			if (GInsects.IsValid())
			{
				GInsectsAt = FMath::FInterpTo(GInsectsAt, Want, GetWorld()->GetDeltaSeconds(), Want > GInsectsAt ? 0.35f : 3.f);
				GInsects->SetVolumeMultiplier(FMath::Max(0.001f, GInsectsAt));
			}
		}
		if (NextBirdAt < 0.0) { NextBirdAt = Now + 6.0; }
		if (Now > NextBirdAt)
		{
			NextBirdAt = Now + FMath::FRandRange(7.f, 19.f);
			if (!bMenu && GS->Phase != EZSRaidPhase::Briefing && Now - LastLoudShot > 25.0 && !AZSRaidTerrain::IsSealNight() && !AZSRaidTerrain::IsSealDust())
			{
				const FString Bird = FString::Printf(TEXT("Bird_%02d"), FMath::RandRange(1, 27));
				if (USoundBase* Call = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/UltraDynamicSky/Sound/Environment/Forest_Example/Waves/Birds/%s.%s"), *Bird, *Bird), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					const FVector From = Ear + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * 900.f + FVector(0.f, 0.f, 250.f);
					UGameplayStatics::PlaySoundAtLocation(this, Call, From, (bUnderRoof ? 0.05f : 0.13f) * LifeVolume(), FMath::FRandRange(0.85f, 1.05f));
				}
			}
		}
	}
	// ---- The siren on the compound's roof, from a few seconds after the alarm for about a minute ----
	float SirenL = 0.f, SirenR = 0.f;
	if (GS->bAlarm && GS->AlarmTime > 0.f && AZSSealMap::GetPlaceNow() == 0)
	{
		const float Since = static_cast<float>(Now) - GS->AlarmTime;
		const float Life = FMath::Clamp((Since - 0.5f) / 2.f, 0.f, 1.f) * FMath::Clamp(((bValley ? 32.f : 70.f) - Since) / 12.f, 0.f, 1.f);
		const FVector To = (bValley ? FVector(12900.f, -1200.f, 1700.f) : FVector(400.f, 0.f, 700.f)) - Ear;
		const float D = To.Size();
		const float Gain = Life * FMath::Clamp(1.f / (1.f + D / 2200.f), 0.f, 1.f) * CVarRaidSirenVolume.GetValueOnGameThread();
		const float Side = D > 150.f ? FVector::DotProduct(To / D, FRotationMatrix(Facing).GetScaledAxis(EAxis::Y)) : 0.f;
		SirenL = Gain * FMath::Sqrt(0.5f * (1.f - 0.6f * Side)) * (bUnderRoof ? 0.6f : 1.f);
		SirenR = Gain * FMath::Sqrt(0.5f * (1.f + 0.6f * Side)) * (bUnderRoof ? 0.6f : 1.f);
	}
	// (The end page is not the place for it: it winds down with the fight.)
	SirenOver = FMath::FInterpConstantTo(SirenOver, GS->Phase == EZSRaidPhase::Success || GS->Phase == EZSRaidPhase::Failed ? 0.f : 1.f, GetWorld()->GetDeltaSeconds(), 0.7f);
	SirenL *= SirenOver;
	SirenR *= SirenOver;
	if (const bool bHowls = (SirenL + SirenR) * Scene > 0.01f; bHowls != bSirenHeard)
	{
		bSirenHeard = bHowls;
		UE_LOG(LogZS, Log, TEXT("Raid sound: the siren %s."), bHowls ? TEXT("starts") : TEXT("is silent"));
	}
	Synth->SirenL.store(SirenL * Scene, std::memory_order_relaxed);
	Synth->SirenR.store(SirenR * Scene, std::memory_order_relaxed);
	Synth->Wind.store(Wind * Scene * UZSVoices::Ambience() * CVarRaidWindVolume.GetValueOnGameThread() * (bUnderRoof ? 0.5f : 1.f), std::memory_order_relaxed);
	Synth->WindDull.store(bUnderRoof ? 1.f : 0.f, std::memory_order_relaxed);
	Synth->EngineL.store(EngL * Scene, std::memory_order_relaxed);
	Synth->EngineR.store(EngR * Scene, std::memory_order_relaxed);
	Synth->EngineHz.store(Hz, std::memory_order_relaxed);
	Synth->Radio.store((bOn ? 1.f : 0.f) * (bMenu ? 0.f : 1.f) * CVarRaidRadioVolume.GetValueOnGameThread(), std::memory_order_relaxed);
}

void AZSGameMode_Raid::AudioRadio(const FString& Line, float Seconds)
{
	if (Synth.IsValid())
	{
		// (About as long as the line takes to say.)
		Synth->RadioSeconds.store(Seconds > 0.f ? FMath::Clamp(Seconds, 0.5f, 14.f) : FMath::Clamp(0.5f + Line.Len() * 0.045f, 0.9f, 5.f), std::memory_order_relaxed);
		Synth->RadioSerial.fetch_add(1, std::memory_order_relaxed);
		++RadioClicks;
	}
}

// (ZSGunVoice.cpp: the pitch and weight of the thump under the player's shot just fired.)
bool ZSGunVoiceTakeThump(float& Pitch, float& Level);

void AZSGameMode_Raid::AudioGunshot(const FVector& At, bool bYours, bool bSuppressed, float Size)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float Master = CVarRaidShotBoom.GetValueOnGameThread();
	if (!Synth.IsValid() || !PC || !PC->PlayerCameraManager || CVarRaidSound.GetValueOnGameThread() == 0 || Master <= 0.f)
	{
		return;
	}
	float Level = Master * (bSuppressed ? 0.28f : 1.f), Side = 0.f, Delay = 0.f, Near = 1.f;
	if (!bYours)
	{
		// Further off: quieter, later (sound takes three seconds to cross a kilometre), darker, and from its side.
		const FVector Ear = PC->PlayerCameraManager->GetCameraLocation();
		const FVector To = At - Ear;
		const float D = To.Size();
		Level *= 0.85f / (1.f + D / 2200.f);
		Delay = D / 34300.f;
		Near = FMath::Clamp(1.f - D / 5000.f, 0.f, 1.f);
		Side = D > 5.f ? FVector::DotProduct(To / D, FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetScaledAxis(EAxis::Y)) : 0.f;
	}
	// (Seventy men's low thumps ran together into one rumble with little crack on top: three quarters of it was under 250 Hz.)
	if (!bYours && AZSRaidTerrain::IsSealTheatre()) { Level *= 0.62f; }
	if (Level < 0.015f)
	{
		return;
	}
	auto Put = [this](float DelayS, float GL, float GR, float NearBy, float Big, float Pitch, float Thump)
	{
		FZSRaidSynth::FShot& S = Synth->Shots[Synth->ShotWrite.load(std::memory_order_relaxed) % FZSRaidSynth::ShotRing];
		S.Delay.store(DelayS, std::memory_order_relaxed);
		S.GainL.store(GL, std::memory_order_relaxed);
		S.GainR.store(GR, std::memory_order_relaxed);
		S.Near.store(NearBy, std::memory_order_relaxed);
		S.Size.store(FMath::Clamp(Big, 0.5f, 4.f), std::memory_order_relaxed);
		S.ThumpPitch.store(Pitch, std::memory_order_relaxed);
		S.ThumpGain.store(FMath::Clamp(Thump, 0.f, 1.5f), std::memory_order_relaxed);
		Synth->ShotWrite.fetch_add(1, std::memory_order_release);
	};
	// (Your own gun's voice says how deep and how hard its thump is; anyone else's shot, and zs.Gun.Voice 0, as always.)
	float ThumpPitch = 1.f, ThumpGain = 1.f;
	if (bYours) { ZSGunVoiceTakeThump(ThumpPitch, ThumpGain); }
	const bool bValley = AZSRaidTerrain::IsSealTheatre();
	if (bValley && bUnderRoof && !bYours && Near < 0.8f)
	{
		// (Heard from inside a mud house: the walls take the edge off it.)
		Level *= 0.6f;
		Near *= 0.4f;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Put(Delay, Level * FMath::Sqrt(1.f - 0.8f * Side), Level * FMath::Sqrt(1.f + 0.8f * Side), Near, Size, ThumpPitch, ThumpGain);
	if (bValley)
	{
		if (!bSuppressed) { LastLoudShot = Now; }
		if (Now - LastEchoAt > 0.2)
		{
			if (bUnderRoof && bYours)
			{
				// Your own shot in a small room: two slaps off the walls.
				LastEchoAt = Now;
				Put(0.031f, Level * 0.42f, Level * 0.3f, 0.75f, Size * 0.7f, 1.25f, 0.3f);
				Put(0.074f, Level * 0.16f, Level * 0.26f, 0.45f, Size * 0.7f, 1.2f, 0.f);
			}
			else if (!bUnderRoof && !bSuppressed)
			{
				// Out of doors it comes back off the mountains, late and dull, from the other side.
				LastEchoAt = Now;
				const float Far = FMath::FRandRange(0.75f, 1.35f), Turn = FMath::Clamp(-Side + FMath::FRandRange(-0.6f, 0.6f), -1.f, 1.f), Back = FMath::Min(Level, 0.8f) * 0.24f;
				Put(Delay + Far, Back * FMath::Sqrt(1.f - 0.7f * Turn), Back * FMath::Sqrt(1.f + 0.7f * Turn), 0.f, Size, 0.8f, 0.5f);
			}
		}
	}
	++ShotsVoiced;
}

void AZSGameMode_Raid::NotifyNearMiss(const FVector& From, const FVector& To)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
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
	// It presses on you: the closer it went by, the harder.
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(PC->GetPawn()))
	{
		Me->AddSuppression(FMath::Lerp(0.3f, 0.08f, D / 520.f));
	}
	if (!Synth.IsValid() || CVarRaidSound.GetValueOnGameThread() == 0)
	{
		return;
	}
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
	UE_LOG(LogZS, Log, TEXT("Raid sound: %.1f s made (%s), loudest sample %.2f of 1; wind %.2f%s, engine %.2f|%.2f at %.0f Hz, %d radio lines, %d rounds past your head, %d shots given weight."),
		static_cast<double>(Synth->Frames.load()) / FZSRaidSynth::Rate, RaidBed && RaidBed->IsPlaying() ? TEXT("playing") : TEXT("NOT playing"), Synth->Peak.load(),
		Synth->Wind.load(), bUnderRoof ? TEXT(" under a roof") : TEXT(""), Synth->EngineL.load(), Synth->EngineR.load(), Synth->EngineHz.load(), RadioClicks, NearMisses, ShotsVoiced);
}
