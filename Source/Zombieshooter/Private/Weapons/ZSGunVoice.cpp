// Copyright Zombieshooter project.

#include "Weapons/ZSGunVoice.h"
#include "Weapons/ZSGunAcoustics.h"
#include "Zombieshooter.h"
#include "AudioDevice.h"
#include "ISubmixBufferListener.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundSubmix.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UObjectIterator.h"

static TAutoConsoleVariable<int32> CVarGunVoice(TEXT("zs.Gun.Voice"), 1,
	TEXT("1 = your gun's shot is built from layers (crack, body, thump, action, tail), each gun its own, with its own handling sounds; 0 = one recording as before."));
static TAutoConsoleVariable<float> CVarGunVoiceCrack(TEXT("zs.Gun.Voice.Crack"), 1.f, TEXT("Volume of the sharp crack at the front of your shot (1 = as tuned)."));
static TAutoConsoleVariable<float> CVarGunVoiceBody(TEXT("zs.Gun.Voice.Body"), 1.f, TEXT("Volume of the shot's body, the gun's own close recording (1 = as tuned)."));
static TAutoConsoleVariable<float> CVarGunVoiceThump(TEXT("zs.Gun.Voice.Thump"), 1.f, TEXT("Volume of the low thump under your shot (1 = as tuned). zs.Raid.ShotBoom 0 also silences it."));
static TAutoConsoleVariable<float> CVarGunVoiceMech(TEXT("zs.Gun.Voice.Mech"), 1.f, TEXT("Volume of the action working with each of your shots (1 = as tuned)."));
static TAutoConsoleVariable<float> CVarGunVoiceTail(TEXT("zs.Gun.Voice.Tail"), 1.f, TEXT("Volume of the tail that fits the place - open ground, street, room (1 = as tuned)."));
static TAutoConsoleVariable<float> CVarGunVoiceHandling(TEXT("zs.Gun.Voice.Handling"), 1.f, TEXT("Volume of magazines, bolts, draws, sights and the dry click (1 = as tuned)."));
static TAutoConsoleVariable<float> CVarGunVoicePing(TEXT("zs.Gun.Voice.Ping"), 1.f, TEXT("Volume of the Garand's clip ringing out (1 = as tuned)."));

namespace
{
	/** One take of a recording and where in it the sound starts. */
	struct FTake
	{
		const TCHAR* Name;
		float Start;
	};

	// (Takes from the Gun Sounds packs, measured: short, bright, little low end. Start = their leading silence.)
	const FTake CrackHeavy[] = { { TEXT("Gunshot_8-1"), 0.030f }, { TEXT("Gunshot_8-3"), 0.058f }, { TEXT("Gunshot_8-4"), 0.070f }, { TEXT("Gunshot_8-5"), 0.047f }, { TEXT("Gunshot_8-2"), 0.091f } };
	const FTake CrackSharp[] = { { TEXT("Gunshot_6-1"), 0.031f }, { TEXT("Gunshot_6-2"), 0.037f }, { TEXT("Gunshot_6-4"), 0.029f }, { TEXT("Gunshot_6-5"), 0.044f }, { TEXT("Gunshot_6-6"), 0.034f } };
	const FTake CrackLight[] = { { TEXT("Gunshot_3-1"), 0.042f }, { TEXT("Gunshot_3-2"), 0.030f }, { TEXT("Gunshot_3-4"), 0.027f }, { TEXT("Gunshot_3-5"), 0.030f } };
	const FTake CrackDull[] = { { TEXT("Gunshot_1-2"), 0.027f }, { TEXT("Gunshot_1-3"), 0.027f }, { TEXT("Gunshot_1-4"), 0.016f }, { TEXT("Gunshot_1-5"), 0.023f } };
	// (The action: the pack's clicks - quiet, all highs.)
	const FTake Actions[] = { { TEXT("Dry_Fire_2-1"), 0.015f }, { TEXT("Dry_Fire_2-2"), 0.005f }, { TEXT("Dry_Fire_3-1"), 0.059f }, { TEXT("Dry_Fire_3-2"), 0.093f }, { TEXT("Dry_Fire_1-2"), 0.060f } };

	struct FGun
	{
		const TCHAR* Id;
		const TCHAR* Kind;          // WeaponVerse folder
		const TCHAR* Fire;          // its close and far recordings
		const TCHAR* Foley;         // its magazine, bolt and draw recordings
		float DrawGain;             // (the pack's draws are anything from -1 to -11 dB)
		const FTake* Crack;
		int32 Cracks;
		float CrackVolume, CrackCut, CrackPitch;
		float BodyVolume, BodyPitch;
		float ThumpPitch, ThumpLevel;
		float MechVolume, MechPitch;
		float Later;                // the body of the later shots of a burst, against the first
		float FoleyPitch;
	};

	const FGun Guns[] = {
		// The SEAL raid. The carbine: short barrel, a hard flat crack and not much under it.
		{ TEXT("SF_CQB"),      TEXT("AR"),  TEXT("ARM4"),      TEXT("ARM4"),      1.4f, CrackSharp, 5, 1.00f, 0.07f, 1.12f, 1.04f, 1.05f, 1.15f, 0.90f, 1.0f, 1.12f, 0.92f, 1.05f },
		{ TEXT("SF_SCAR"),     TEXT("AR"),  TEXT("ARSCAR"),    TEXT("ARSCAR"),    1.4f, CrackHeavy, 5, 0.95f, 0.09f, 1.02f, 1.08f, 0.96f, 0.95f, 1.15f, 1.0f, 0.95f, 0.94f, 0.95f },
		{ TEXT("SF_DMR"),      TEXT("DMR"), TEXT("DMRMK12"),   TEXT("DMRMK12"),   1.6f, CrackSharp, 5, 0.70f, 0.08f, 0.98f, 1.02f, 0.98f, 0.95f, 1.00f, 1.0f, 1.00f, 0.95f, 1.00f },
		{ TEXT("SF_LMG"),      TEXT("MG"),  TEXT("MGM249"),    TEXT("MGM249"),    1.4f, CrackSharp, 5, 0.90f, 0.07f, 1.05f, 1.06f, 1.00f, 1.05f, 1.05f, 1.1f, 1.00f, 0.92f, 1.00f },
		{ TEXT("SF_SHOT"),     TEXT("SG"),  TEXT("SGM1014"),   TEXT("SGM1014"),   1.4f, CrackHeavy, 5, 0.90f, 0.12f, 0.85f, 1.10f, 0.95f, 0.80f, 1.30f, 0.9f, 0.90f, 0.95f, 0.95f },
		{ TEXT("SF_M4"),       TEXT("AR"),  TEXT("ARM4"),      TEXT("ARM4"),      1.4f, CrackSharp, 5, 0.95f, 0.08f, 1.05f, 1.02f, 1.00f, 1.05f, 1.00f, 1.0f, 1.05f, 0.94f, 1.00f },
		{ TEXT("SF_416"),      TEXT("AR"),  TEXT("ARM416"),    TEXT("ARM416"),    1.4f, CrackSharp, 5, 0.95f, 0.08f, 1.08f, 1.02f, 0.98f, 1.05f, 1.05f, 1.0f, 1.05f, 0.94f, 0.98f },
		{ TEXT("SF_MK48"),     TEXT("MG"),  TEXT("MGM60"),     TEXT("MGM60"),     1.6f, CrackHeavy, 5, 0.90f, 0.08f, 0.95f, 1.06f, 0.95f, 0.92f, 1.15f, 1.1f, 0.90f, 0.92f, 0.94f },
		{ TEXT("SF_BOLT"),     TEXT("DMR"), TEXT("DMRM82"),    TEXT("DMRM82"),    2.2f, CrackHeavy, 5, 1.00f, 0.13f, 0.95f, 1.06f, 1.00f, 0.90f, 1.20f, 0.9f, 0.90f, 0.95f, 1.00f },
		{ TEXT("SF_PDW"),      TEXT("SMG"), TEXT("SMGPP2000"), TEXT("SMGPP2000"), 1.0f, CrackLight, 4, 0.75f, 0.06f, 1.10f, 1.08f, 1.05f, 1.20f, 0.70f, 0.9f, 1.15f, 0.98f, 1.05f },
		// (31 Dec: the armoury's ten new long guns.)
		{ TEXT("SF_SMG"),        TEXT("SMG"),  TEXT("SMGMP7"),      TEXT("SMGMP7"),      1.f, CrackLight, 4, 0.7f, 0.06f, 1.f, 1.05f, 0.96f, 1.1f, 0.75f, 1.f, 1.05f, 0.97f, 1.f },
		{ TEXT("SF_BLK"),        TEXT("AR"),   TEXT("ARM416"),      TEXT("ARM416"),      1.4f, CrackDull, 5, 0.85f, 0.09f, 0.92f, 1.04f, 0.9f, 0.92f, 1.1f, 1.f, 0.96f, 0.94f, 0.96f },
		{ TEXT("SF_LONG"),       TEXT("AR"),   TEXT("ARM16"),       TEXT("ARM16"),       1.4f, CrackSharp, 5, 0.95f, 0.09f, 1.f, 1.03f, 0.98f, 1.f, 1.05f, 1.f, 1.f, 0.94f, 1.f },
		{ TEXT("SF_SPR"),        TEXT("DMR"),  TEXT("DMRMK12"),     TEXT("DMRMK12"),     1.6f, CrackSharp, 5, 0.95f, 0.08f, 1.06f, 1.03f, 1.04f, 1.02f, 0.95f, 1.f, 1.06f, 0.95f, 1.03f },
		{ TEXT("SF_EBR"),        TEXT("SR"),   TEXT("SRM39"),       TEXT("SRM39"),       1.6f, CrackHeavy, 5, 1.f, 0.11f, 1.02f, 1.05f, 1.02f, 0.95f, 1.12f, 0.9f, 1.f, 0.95f, 1.03f },
		{ TEXT("SF_AR10"),       TEXT("AR"),   TEXT("ARG3"),        TEXT("ARG3"),        1.4f, CrackHeavy, 5, 0.95f, 0.09f, 1.05f, 1.06f, 1.f, 0.96f, 1.12f, 1.f, 0.98f, 0.94f, 0.97f },
		{ TEXT("SF_AUTO"),       TEXT("SG"),   TEXT("SGM1014"),     TEXT("SGM1014"),     1.4f, CrackHeavy, 5, 0.9f, 0.11f, 0.92f, 1.08f, 1.03f, 0.86f, 1.25f, 1.1f, 1.05f, 0.94f, 1.02f },
		{ TEXT("SF_FIFTY"),      TEXT("DMR"),  TEXT("DMRM82"),      TEXT("DMRM82"),      2.2f, CrackHeavy, 5, 1.f, 0.15f, 0.82f, 1.12f, 0.86f, 0.72f, 1.5f, 0.9f, 0.8f, 0.95f, 0.88f },
		{ TEXT("SF_MG60"),       TEXT("MG"),   TEXT("MGM240"),      TEXT("MGM240"),      1.6f, CrackHeavy, 5, 0.9f, 0.09f, 0.9f, 1.06f, 0.93f, 0.9f, 1.2f, 1.1f, 0.86f, 0.92f, 0.92f },
		{ TEXT("SF_AKS"),        TEXT("AR"),   TEXT("ARAK74U"),     TEXT("ARAK74M"),     1.4f, CrackSharp, 5, 0.95f, 0.08f, 1.08f, 1.05f, 1.02f, 1.f, 1.f, 1.1f, 1.02f, 0.93f, 1.02f },
		{ TEXT("SF_AK"),       TEXT("AR"),  TEXT("ARAK47"),    TEXT("ARAK74M"),   1.4f, CrackHeavy, 5, 0.90f, 0.09f, 1.00f, 1.05f, 0.97f, 0.92f, 1.10f, 1.1f, 0.90f, 0.93f, 0.95f },
		{ TEXT("SF_PKM"),      TEXT("MG"),  TEXT("MGPKP"),     TEXT("MGPKP"),     1.4f, CrackHeavy, 5, 0.95f, 0.08f, 1.00f, 1.08f, 0.96f, 0.92f, 1.15f, 1.1f, 0.90f, 0.92f, 0.95f },
		{ TEXT("SF_SVD"),      TEXT("DMR"), TEXT("DMRSVD"),    TEXT("DMRSVD"),    1.2f, CrackSharp, 5, 1.00f, 0.10f, 1.00f, 1.05f, 0.98f, 0.95f, 1.10f, 1.0f, 0.95f, 0.95f, 1.00f },
	};

	const FGun* Find(FName ItemId)
	{
		for (const FGun& G : Guns)
		{
			if (ItemId == FName(G.Id)) { return &G; }
		}
		return nullptr;
	}

	/** Loads once and keeps it (rooted). */
	USoundBase* Load(const FString& Path)
	{
		static TMap<FString, TWeakObjectPtr<USoundBase>> Cache;
		static TSet<FString> Missing;
		if (const TWeakObjectPtr<USoundBase>* Found = Cache.Find(Path); Found && Found->IsValid())
		{
			return Found->Get();
		}
		if (Missing.Contains(Path))
		{
			return nullptr;
		}
		const FString Full = FString::Printf(TEXT("%s.%s"), *Path, *FPaths::GetBaseFilename(Path));
		USoundBase* S = LoadObject<USoundBase>(nullptr, *Full, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!S)
		{
			Missing.Add(Path);
			UE_LOG(LogZS, Warning, TEXT("Gun voice: missing %s"), *Path);
			return nullptr;
		}
		S->AddToRoot();
		Cache.Add(Path, S);
		return S;
	}

	USoundBase* Body(const FGun& G) { return Load(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/5M/%s/Audio/%s_Fire_5M"), G.Kind, G.Fire)); }
	USoundBase* Tail(const FGun& G, bool bRoom)
	{
		// (The pack keeps one of its far submachine guns in the shotguns' folder.)
		const TCHAR* Kind = !bRoom && FString(G.Fire) == TEXT("SMGMP7") ? TEXT("SG") : G.Kind;
		return Load(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires/Field/%s/%s/Audio/%s_Fire_%s"), bRoom ? TEXT("25M") : TEXT("100M"), Kind, G.Fire, bRoom ? TEXT("25M") : TEXT("100M")));
	}
	USoundBase* Silenced(const FGun& G)
	{
		// (The pack's names again; it has no suppressed M82, AK-47 or shotgun. Asked for by the wrong name, the suppressed
		// M4 and Mk 18 came back empty and fell to the plain one-layer shot.)
		FString Name = G.Fire;
		if (Name == TEXT("SMGUMP25")) { Name = TEXT("SMGUMP45"); }
		else if (Name == TEXT("DMRM82")) { Name = TEXT("DMRSKS"); }
		else if (Name == TEXT("ARM4")) { Name = TEXT("ARM4A1"); }
		else if (Name == TEXT("ARAK47") || Name == TEXT("ARAK74U")) { Name = TEXT("ARAK74M"); }
		else if (Name.StartsWith(TEXT("SG"))) { return nullptr; }
		return Load(FString::Printf(TEXT("/Game/WeaponVerse1/Source/Fires_Silencer/Dry/%s/Audio/%s_Fire_Sil"), G.Kind, *Name));
	}
	USoundBase* CrackWave(const TCHAR* Name) { return Load(FString::Printf(TEXT("/Game/GunSoundsPackVol1/Gunshot/wav/%s"), Name)); }
	USoundBase* FoleyWave(const TCHAR* Name) { return Load(FString::Printf(TEXT("/Game/GunSoundsPackVol1/Foley/wav/%s"), Name)); }
	/** Folder "Magazines/Magazine_In", suffix "Magazine_In" and so on. */
	USoundBase* HandWave(const FGun& G, const TCHAR* Folder, const TCHAR* Suffix)
	{
		// (The covers are not sorted by class.)
		if (FCString::Strncmp(Folder, TEXT("Covers"), 6) == 0)
		{
			return Load(FString::Printf(TEXT("/Game/WeaponVerse1/Source/%s/Dry/Audio/%s_%s"), Folder, G.Foley, Suffix));
		}
		// (The M1014 is fed by hand: nothing comes out of it.)
		if (FCString::Strcmp(G.Foley, TEXT("SGM1014")) == 0 && FCString::Strcmp(Folder, TEXT("Magazines/Magazine_Out")) == 0)
		{
			return nullptr;
		}
		return Load(FString::Printf(TEXT("/Game/WeaponVerse1/Source/%s/Dry/%s/Audio/%s_%s"), Folder, G.Kind, G.Foley, Suffix));
	}

	enum ELayer { LayerBody, LayerCrack, LayerMech, LayerTail, LayerHand, LayerCount };

	/** Each layer its own few voices, the oldest giving way: a long burst never piles up. */
	USoundConcurrency* Voices(ELayer Layer)
	{
		static TWeakObjectPtr<USoundConcurrency> Cached[LayerCount];
		static const int32 Max[LayerCount] = { 6, 3, 2, 2, 6 };
		if (!Cached[Layer].IsValid())
		{
			USoundConcurrency* C = NewObject<USoundConcurrency>(GetTransientPackage());
			C->Concurrency.MaxCount = Max[Layer];
			C->Concurrency.bLimitToOwner = false;
			C->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
			C->AddToRoot();
			Cached[Layer] = C;
		}
		return Cached[Layer].Get();
	}

	/** A take that is not the one played last. */
	int32 Another(int32 Count, int32& Last)
	{
		int32 Pick = FMath::RandRange(0, Count - 1);
		if (Pick == Last) { Pick = (Pick + 1) % Count; }
		Last = Pick;
		return Pick;
	}

	/** A pitch a step or more from the last one. */
	float Vary(int32& Last)
	{
		static const float Steps[] = { 0.970f, 0.985f, 1.f, 1.015f, 1.030f };
		return Steps[Another(UE_ARRAY_COUNT(Steps), Last)];
	}

	float V(const TAutoConsoleVariable<float>& C) { return FMath::Max(C.GetValueOnGameThread(), 0.f); }

	// The thump the mission's synth puts under this shot (ZSRaidAudio.cpp takes it).
	float GThumpPitch = 1.f, GThumpLevel = 1.f;
	double GThumpAt = -1.0;
	double GLastPing = -10.0;

	void Ping(const UObject* WorldContext, float Volume)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const double Now = World ? World->GetRealTimeSeconds() : 0.0;
		if (!World || (Now - GLastPing < 1.0 && Now >= GLastPing) || Volume <= 0.f)
		{
			return;
		}
		GLastPing = Now;
		// Our own, made here from nothing: a small sheet-steel clip struck once - a few partials that do not agree with each
		// other, a pair close enough to shimmer, the high ones gone first. Silent for the first 70 ms (the shot has that).
		const int32 Rate = 48000, Lead = Rate * 7 / 100, N = Lead + Rate * 8 / 10;
		static const float Hz[] = { 2870.f, 2912.f, 4236.f, 5630.f, 7945.f };
		static const float Amp[] = { 0.36f, 0.24f, 0.22f, 0.12f, 0.06f };
		static const float Decay[] = { 6.f, 7.f, 10.f, 15.f, 24.f };
		TArray<int16> Pcm;
		Pcm.SetNumZeroed(N);
		for (int32 i = Lead; i < N; ++i)
		{
			const float T = static_cast<float>(i - Lead) / Rate;
			float S = T < 0.003f ? FMath::FRandRange(-0.4f, 0.4f) * (1.f - T / 0.003f) : 0.f;
			for (int32 k = 0; k < UE_ARRAY_COUNT(Hz); ++k)
			{
				S += Amp[k] * FMath::Sin(UE_TWO_PI * Hz[k] * T) * FMath::Exp(-T * Decay[k]);
			}
			Pcm[i] = static_cast<int16>(FMath::Clamp(S * FMath::Min(1.f, T * 4000.f + (T < 0.003f ? 1.f : 0.f)), -1.f, 1.f) * 30000.f);
		}
		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
		Wave->SetSampleRate(Rate);
		Wave->NumChannels = 1;
		Wave->Duration = static_cast<float>(N) / Rate;
		Wave->bLooping = false;
		Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		if (UAudioComponent* A = UGameplayStatics::SpawnSound2D(WorldContext, Wave, Volume, FMath::FRandRange(0.99f, 1.01f), 0.f, Voices(LayerHand)))
		{
			A->StopDelayed(Wave->Duration + 0.05f);
		}
	}

	void Hand(const UObject* WorldContext, USoundBase* Sound, float Volume, float Pitch, float Start = 0.f)
	{
		if (Sound && Volume > 0.f)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume, Pitch * FMath::FRandRange(0.97f, 1.03f), Start, Voices(LayerHand));
		}
	}

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorldAndArgs CmdCue(TEXT("zs.Gun.Cue"), TEXT("Dev: zs.Gun.Cue <item id> <0 MagOut .. 8 ClipPing> - plays one handling sound."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (World && Args.Num() > 1) { ZSGunVoice::Cue(World, FName(*Args[0]), static_cast<ZSGunVoice::ECue>(FMath::Clamp(FCString::Atoi(*Args[1]), 0, 8)), 1.f); }
		}));

	/** Dev: the game's whole output, as it leaves the main submix, to a wav file and its numbers to the log. */
	struct FRecorder : public ISubmixBufferListener
	{
		FCriticalSection Lock;
		TArray<float> Samples;
		int32 Channels = 2, Rate = 48000;
		virtual void OnNewSubmixBuffer(const USoundSubmix*, float* Data, int32 Num, int32 NumChannels, const int32 SampleRate, double) override
		{
			FScopeLock Guard(&Lock);
			Channels = NumChannels;
			Rate = SampleRate;
			if (Samples.Num() < 48000 * 8 * 30) { Samples.Append(Data, Num); }
		}
		virtual bool IsRenderingAudio() const override { return true; }
	};
	TSharedPtr<FRecorder, ESPMode::ThreadSafe> GRecorder;

	FAutoConsoleCommandWithWorldAndArgs CmdRecord(TEXT("zs.Gun.Record"), TEXT("Dev: zs.Gun.Record start | zs.Gun.Record <file.wav> - records the game's output and logs its peak and loudness."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
			if (!Device || Args.Num() < 1) { UE_LOG(LogZS, Warning, TEXT("ZSGun record: no audio device")); return; }
			if (GRecorder.IsValid())
			{
				Device->UnregisterSubmixBufferListener(GRecorder.ToSharedRef(), Device->GetMainSubmixObject());
			}
			if (Args[0] == TEXT("start"))
			{
				FApp::SetUnfocusedVolumeMultiplier(1.f);   // (a test window is often not the one in front)
				// (Whatever else is sounding would be measured with the gun: the recordings and loops stop. The made ones stay.)
				for (TObjectIterator<UAudioComponent> It; It; ++It)
				{
					if (It->GetWorld() == World && It->IsPlaying() && !Cast<USoundWaveProcedural>(It->Sound)) { It->Stop(); }
				}
				GRecorder = MakeShared<FRecorder, ESPMode::ThreadSafe>();
				Device->RegisterSubmixBufferListener(GRecorder.ToSharedRef(), Device->GetMainSubmixObject());
				return;
			}
			if (!GRecorder.IsValid()) { return; }
			FScopeLock Guard(&GRecorder->Lock);
			const TArray<float>& S = GRecorder->Samples;
			const int32 Ch = FMath::Max(1, GRecorder->Channels), Rate = GRecorder->Rate, N = S.Num() / Ch;
			double Peak = 0.0, Loud50 = 0.0, Loud400 = 0.0, Total = 0.0;
			int32 Over = 0;
			TArray<int16> Pcm;
			Pcm.Reserve(N * 2);
			TArray<double> Sq;
			Sq.SetNumZeroed(N + 1);
			for (int32 i = 0; i < N; ++i)
			{
				double M = 0.0;
				for (int32 c = 0; c < 2; ++c)
				{
					const float X = S[i * Ch + FMath::Min(c, Ch - 1)];
					Peak = FMath::Max(Peak, FMath::Abs(static_cast<double>(X)));
					if (FMath::Abs(X) >= 1.f) { ++Over; }
					M += 0.5 * X * X;
					Pcm.Add(static_cast<int16>(FMath::Clamp(X, -1.f, 1.f) * 32767.f));
				}
				Sq[i + 1] = Sq[i] + M;
			}
			auto Loudest = [&](int32 W) { double Best = 0.0; for (int32 i = 0; i + W <= N; i += 256) { Best = FMath::Max(Best, (Sq[i + W] - Sq[i]) / W); } return FMath::Sqrt(Best); };
			Loud50 = Loudest(Rate / 20);
			Loud400 = Loudest(Rate * 2 / 5);
			Total = N > 0 ? Sq[N] / Rate : 0.0;   // (all the energy, as seconds at full scale)
			auto Db = [](double X) { return 20.0 * FMath::LogX(10.0, FMath::Max(X, 1e-6)); };
			TArray<uint8> Wav;
			auto Put = [&Wav](const void* P, int32 Len) { Wav.Append(static_cast<const uint8*>(P), Len); };
			auto U32 = [&Put](uint32 X) { Put(&X, 4); };
			auto U16 = [&Put](uint16 X) { Put(&X, 2); };
			const uint32 Bytes = Pcm.Num() * 2;
			Put("RIFF", 4); U32(36 + Bytes); Put("WAVEfmt ", 8); U32(16); U16(1); U16(2); U32(Rate); U32(Rate * 4); U16(4); U16(16); Put("data", 4); U32(Bytes); Put(Pcm.GetData(), Bytes);
			FFileHelper::SaveArrayToFile(Wav, *Args[0]);
			UE_LOG(LogZS, Log, TEXT("ZSGun record %s: %.1f s, peak %.1f dB, loudest 50 ms %.1f dB, 400 ms %.1f dB, energy %.1f dB, %d samples over full scale"),
				*FPaths::GetBaseFilename(Args[0]), static_cast<double>(N) / Rate, Db(Peak), Db(Loud50), Db(Loud400), 0.5 * Db(Total), Over);
			GRecorder.Reset();
		}));
#endif
}

/** For the mission's synth: the pitch and weight of the thump under the shot just fired (false = as always). */
bool ZSGunVoiceTakeThump(float& Pitch, float& Level)
{
	if (GThumpAt < 0.0 || FPlatformTime::Seconds() - GThumpAt > 0.05)
	{
		return false;
	}
	GThumpAt = -1.0;
	Pitch = GThumpPitch;
	Level = GThumpLevel;
	return true;
}

void ZSGunVoice::Cue(const UObject* WorldContext, FName ItemId, ECue Which, float Volume)
{
	const FGun* G = Find(ItemId);
	if (!G || !WorldContext || CVarGunVoice.GetValueOnGameThread() == 0)
	{
		return;
	}
	const float Vol = FMath::Max(Volume, 0.f) * V(CVarGunVoiceHandling);
	const float P = G->FoleyPitch;
	const bool bGarand = ItemId == TEXT("WW_GARAND"), bBelt = ItemId == TEXT("WW_MG42");
	switch (Which)
	{
	case ECue::MagOut:
		// (The MG 42's feed cover comes up first.)
		if (bBelt) { Hand(WorldContext, HandWave(*G, TEXT("Covers/Open"), TEXT("Cover_Open")), 0.40f * Vol, P); }
		Hand(WorldContext, HandWave(*G, TEXT("Magazines/Magazine_Out"), TEXT("Manazine_Out")), (bBelt ? 0.28f : 0.40f) * Vol, P, 0.02f);
		break;
	case ECue::MagIn:
		// (The Garand's seats late in its recording: start in it, so the clunk lands with the hand.)
		Hand(WorldContext, HandWave(*G, TEXT("Magazines/Magazine_In"), TEXT("Magazine_In")), 0.45f * Vol, P, bGarand ? 0.16f : 0.f);
		break;
	case ECue::BoltBack:
		Hand(WorldContext, HandWave(*G, TEXT("Bolts/BoltBack"), TEXT("BoltBack")), 0.45f * Vol, P);
		break;
	case ECue::BoltRelease:
		if (bBelt) { Hand(WorldContext, HandWave(*G, TEXT("Covers/Close"), TEXT("Cover_Close")), 0.40f * Vol, P); }
		// (The pack has no DMR release: the machine gun's bolt going home, higher.)
		if (FCString::Strcmp(G->Kind, TEXT("DMR")) == 0)
		{
			Hand(WorldContext, Load(TEXT("/Game/WeaponVerse1/Source/Bolts/BoltRelease/Dry/MG/Audio/MGM60_Bolt_Release")), 0.42f * Vol, P * 1.12f);
		}
		else
		{
			Hand(WorldContext, HandWave(*G, TEXT("Bolts/BoltRelease"), TEXT("Bolt_Release")), 0.45f * Vol, P);
		}
		break;
	case ECue::Draw:
		Hand(WorldContext, HandWave(*G, TEXT("Draws"), TEXT("Draw")), 0.40f * G->DrawGain * Vol, P);
		break;
	case ECue::AimIn:
		Hand(WorldContext, FoleyWave(TEXT("Safety_Off_1-1")), 0.22f * Vol, P * 0.95f, 0.012f);
		break;
	case ECue::AimOut:
		Hand(WorldContext, FoleyWave(TEXT("Safety_On_1-2")), 0.16f * Vol, P * 0.85f, 0.040f);
		break;
	case ECue::DryFire:
		Hand(WorldContext, FoleyWave(TEXT("Dry_Fire_2-2")), 0.70f * Vol, P, 0.005f);
		break;
	case ECue::ClipPing:
		Ping(WorldContext, 0.34f * FMath::Max(Volume, 0.f) * V(CVarGunVoicePing));
		break;
	}
}

void ZSGunVoice::Preload(const UObject* WorldContext)
{
	if (CVarGunVoice.GetValueOnGameThread() == 0)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	for (const FTake& T : CrackHeavy) { CrackWave(T.Name); }
	for (const FTake& T : CrackSharp) { CrackWave(T.Name); }
	for (const FTake& T : CrackLight) { CrackWave(T.Name); }
	for (const FTake& T : CrackDull) { CrackWave(T.Name); }
	for (const FTake& T : Actions) { FoleyWave(T.Name); }
	for (const TCHAR* N : { TEXT("Safety_Off_1-1"), TEXT("Safety_On_1-2") }) { FoleyWave(N); }
	for (const FGun& G : Guns)
	{
		Body(G);
		Tail(G, false);
		Tail(G, true);
		Silenced(G);
		HandWave(G, TEXT("Magazines/Magazine_Out"), TEXT("Manazine_Out"));
		HandWave(G, TEXT("Magazines/Magazine_In"), TEXT("Magazine_In"));
		HandWave(G, TEXT("Bolts/BoltBack"), TEXT("BoltBack"));
		if (FCString::Strcmp(G.Kind, TEXT("DMR")) != 0) { HandWave(G, TEXT("Bolts/BoltRelease"), TEXT("Bolt_Release")); }
		HandWave(G, TEXT("Draws"), TEXT("Draw"));
		if (FCString::Strcmp(G.Id, TEXT("WW_MG42")) == 0)
		{
			HandWave(G, TEXT("Covers/Open"), TEXT("Cover_Open"));
			HandWave(G, TEXT("Covers/Close"), TEXT("Cover_Close"));
		}
	}
	Load(TEXT("/Game/WeaponVerse1/Source/Bolts/BoltRelease/Dry/MG/Audio/MGM60_Bolt_Release"));
	UE_LOG(LogZS, Log, TEXT("Gun voice: loaded in %.2f s"), FPlatformTime::Seconds() - T0);
}

bool ZSGunVoice::OwnShot(const UObject* WorldContext, FName ItemId, int32 ShotInBurst, int32 RoundsLeft, bool bSuppressed, float Volume)
{
	const FGun* G = Find(ItemId);
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!G || !World || CVarGunVoice.GetValueOnGameThread() == 0)
	{
		return false;
	}
	USoundBase* Main = bSuppressed ? Silenced(*G) : Body(*G);
	if (!Main)
	{
		return false;
	}
	// (The mission hands in 1.35. Every level below is what the layer plays at then: together under full scale.)
	const float Level = FMath::Clamp(Volume / 1.35f, 0.f, 1.15f);
	const bool bFirst = ShotInBurst <= 0;

	static int32 LastBody = -1, LastCrack = -1, LastMech = -1, LastMechPitch = -1;
	const float BodyPitch = G->BodyPitch * Vary(LastBody);
	const float BodyVol = (bSuppressed ? 0.70f : 0.68f) * G->BodyVolume * (bFirst ? 1.f : G->Later) * Level * V(CVarGunVoiceBody);
	if (BodyVol > 0.f)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Main, BodyVol, BodyPitch, 0.f, Voices(LayerBody));
	}

	// The crack: the front of another recording, gone in under a tenth of a second.
	const FTake& C = G->Crack[Another(G->Cracks, LastCrack)];
	const float CrackVol = 0.30f * G->CrackVolume * (bFirst ? 1.f : 0.7f) * (bSuppressed ? 0.15f : 1.f) * Level * V(CVarGunVoiceCrack);
	if (USoundBase* Wave = CrackWave(C.Name); Wave && CrackVol > 0.f)
	{
		if (UAudioComponent* A = UGameplayStatics::SpawnSound2D(WorldContext, Wave, CrackVol, G->CrackPitch * FMath::FRandRange(0.96f, 1.04f), C.Start, Voices(LayerCrack)))
		{
			A->FadeOut(G->CrackCut, 0.f);
		}
	}

	// The action working.
	const FTake& M = Actions[Another(UE_ARRAY_COUNT(Actions), LastMech)];
	const float MechVol = 0.22f * G->MechVolume * (bFirst ? 1.f : 0.8f) * (bSuppressed ? 1.6f : 1.f) * Level * V(CVarGunVoiceMech);
	if (USoundBase* Wave = FoleyWave(M.Name); Wave && MechVol > 0.f)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Wave, MechVol, G->MechPitch * Vary(LastMechPitch), M.Start, Voices(LayerMech));
	}

	// The tail that fits the place: the same gun from far off (open ground, street), its short slap in a room. Not one a
	// round - a burst gets one every third of a second, or 1200 a minute turns to mud.
	static double LastTail = -10.0;
	const double Now = World->GetRealTimeSeconds();
	if (!bSuppressed && (bFirst || Now - LastTail > 0.33 || Now < LastTail))
	{
		LastTail = Now;
		const ZSGunAcoustics::ESpace Space = ZSGunAcoustics::LastSpace();
		const bool bRoom = Space == ZSGunAcoustics::ESpace::Room;
		// (The 100 m recordings peak near -17 dB, the 25 m near -9.)
		const float Place = bRoom ? 0.20f : (Space == ZSGunAcoustics::ESpace::Street ? 0.50f : 0.70f);
		const float TailVol = Place * (bFirst ? 1.f : 0.6f) * Level * V(CVarGunVoiceTail);
		if (USoundBase* Wave = Tail(*G, bRoom); Wave && TailVol > 0.f)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Wave, TailVol, BodyPitch * 0.98f, 0.f, Voices(LayerTail));
		}
	}

	// The thump under it is the mission synth's (called right after this).
	GThumpPitch = G->ThumpPitch;
	GThumpLevel = G->ThumpLevel * (bFirst ? 1.f : 0.65f) * V(CVarGunVoiceThump);
	GThumpAt = FPlatformTime::Seconds();

	if (RoundsLeft == 0 && FCString::Strcmp(G->Id, TEXT("WW_GARAND")) == 0)
	{
		Cue(WorldContext, ItemId, ECue::ClipPing);
	}
	return true;
}
