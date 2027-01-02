#include "Raid/ZSVoices.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Core/ZSGameUserSettings.h"
#include "Dom/JsonObject.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Raid/ZSFaces.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundWave.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarVoice(TEXT("zs.Voice.Volume"), 1.f, TEXT("Spoken lines: loudness on top of the OPTIONS slider (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarVoiceDuck(TEXT("zs.Voice.Duck"), 0.68f, TEXT("Spoken lines: how loud everything else is while the net is speaking (1 = no change)."));
static TAutoConsoleVariable<float> CVarVoiceNet(TEXT("zs.Voice.Net"), 0.8f, TEXT("Spoken lines: loudness of the radio."));
static TAutoConsoleVariable<float> CVarVoiceShout(TEXT("zs.Voice.Shout"), 1.15f, TEXT("Spoken lines: loudness of a voice heard from where the man stands."));
static TAutoConsoleVariable<int32> CVarRecorded(TEXT("zs.Voice.RecordedWorld"), 1, TEXT("World sounds: 1 = the recorded ones where there are any, 0 = the ones made in code."));

namespace
{
	const UZSGameUserSettings* Chosen() { return GEngine ? Cast<UZSGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr; }
	float Speech() { const UZSGameUserSettings* S = Chosen(); return (S ? S->VoiceVolume : 1.f) * CVarVoice.GetValueOnGameThread(); }
	FString PathOf(const FString& File) { return FString::Printf(TEXT("/Game/ZS_Voice/%s.%s"), *File, *File); }

	USoundAttenuation* Falloff(UObject* Outer, float Inner, float Reach)
	{
		USoundAttenuation* A = NewObject<USoundAttenuation>(Outer);
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.dBAttenuationAtMax = -38.f;
		S.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
		S.FalloffDistance = Reach;
		// (Behind a wall: duller and quieter, not gone.)
		S.bEnableOcclusion = true;
		S.OcclusionTraceChannel = ECC_Visibility;
		S.OcclusionLowPassFilterFrequency = 2200.f;
		S.OcclusionVolumeAttenuation = 0.55f;
		S.OcclusionInterpolationTime = 0.25f;
		return A;
	}
}

bool UZSVoices::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

TStatId UZSVoices::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UZSVoices, STATGROUP_Tickables); }
UZSVoices* UZSVoices::Get(const UObject* C) { const UWorld* W = C ? C->GetWorld() : nullptr; return W ? W->GetSubsystem<UZSVoices>() : nullptr; }
float UZSVoices::Ambience() { const UZSGameUserSettings* S = Chosen(); return S ? S->AmbienceVolume : 1.f; }

USoundBase* UZSVoices::Sound(const TCHAR* Name, const TCHAR* ElseIn)
{
	USoundBase* S = CVarRecorded.GetValueOnGameThread() != 0 ? LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/ZS_Voice/FX/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	return S ? S : LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), ElseIn, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void UZSVoices::Deinitialize()
{
	if (Mix) { UGameplayStatics::PopSoundMixModifier(this, Mix); }
	if (Loading.IsValid()) { Loading->CancelHandle(); Loading.Reset(); }
	Super::Deinitialize();
}

void UZSVoices::Open()
{
	bOpen = true;
	Near = Falloff(this, 250.f, 3200.f);
	Far = Falloff(this, 450.f, 7000.f);
	Everything = LoadObject<USoundClass>(nullptr, TEXT("/Engine/EngineSounds/Master.Master"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	Mix = NewObject<USoundMix>(this);
	Mix->bApplyEQ = false;
	Mix->Duration = -1.f;
	UGameplayStatics::PushSoundMixModifier(this, Mix);
	FString Text;
	TArray<TSharedPtr<FJsonValue>> All;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("ZS/Seal/voices.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All))
	{
		UE_LOG(LogZS, Warning, TEXT("Voice: no list of recordings; subtitles alone."));
		return;
	}
	TArray<FSoftObjectPath> Want;
	for (const TSharedPtr<FJsonValue>& V : All)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FClip C;
		C.File = O->GetStringField(TEXT("file"));
		C.Secs = float(O->GetNumberField(TEXT("secs")));
		Lines.FindOrAdd(O->GetStringField(TEXT("who")) + TEXT("|") + O->GetStringField(TEXT("key"))).Add(C);
		Want.Add(FSoftObjectPath(PathOf(C.File)));
		if (O->HasField(TEXT("radio"))) { Want.Add(FSoftObjectPath(PathOf(C.File + TEXT("_R")))); }
	}
	TWeakObjectPtr<UZSVoices> Self(this);
	Loading = UAssetManager::GetStreamableManager().RequestAsyncLoad(Want, FStreamableDelegate::CreateLambda([Self, Want]()
	{
		UZSVoices* Me = Self.Get();
		if (!Me) { return; }
		for (const FSoftObjectPath& P : Want) { if (UObject* O = P.ResolveObject()) { Me->Held.Add(O); } }
		UE_LOG(LogZS, Log, TEXT("Voice: %d of %d recordings ready, %d lines."), Me->Held.Num(), Want.Num(), Me->Lines.Num());
		Me->Loading.Reset();
	}));
}

FString UZSVoices::KeyOf(const FString& Line)
{
	// (Tools/Voice/lines.py does the same: small letters, no numbers with their unit, no points.)
	const FString Low = Line.ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT("\x2019"), TEXT(""));
	FString Out;
	for (int32 i = 0; i < Low.Len();)
	{
		if (FChar::IsDigit(Low[i]))
		{
			while (i < Low.Len() && FChar::IsDigit(Low[i])) { ++i; }
			const int32 Gap = i < Low.Len() && Low[i] == TEXT(' ') ? 1 : 0;
			for (const TCHAR* Unit : { TEXT("metres"), TEXT("meters"), TEXT("seconds"), TEXT("degrees") })
			{
				if (Low.Mid(i + Gap, FCString::Strlen(Unit)) == Unit) { i += Gap + FCString::Strlen(Unit); break; }
			}
			Out += TEXT(' ');
			continue;
		}
		Out += Low[i] >= TEXT('a') && Low[i] <= TEXT('z') ? Low[i] : TEXT(' ');
		++i;
	}
	TArray<FString> Words;
	Out.ParseIntoArrayWS(Words);
	return FString::Join(Words, TEXT(" "));
}

bool UZSVoices::Pick(const FString& Who, const FString& Line, TArray<FClip>& Out)
{
	const FString Base = Who.ToLower().Replace(TEXT(" "), TEXT("")).Replace(TEXT("kestrelone"), TEXT("one")).Replace(TEXT("thedoctor"), TEXT("doctor"));
	auto Take = [&](const FString& Words) -> bool
	{
		FString Key = Base + TEXT("|") + KeyOf(Words);
		const TArray<FClip>* Takes = Lines.Find(Key);
		// (The words on the screen are spelt one way now, American; the recordings are listed as they were first written.)
		if (!Takes) { Key = Key.Replace(TEXT("gray"), TEXT("grey")).Replace(TEXT("curb"), TEXT("kerb")).Replace(TEXT("meters"), TEXT("metres")); Takes = Lines.Find(Key); }
		if (!Takes || Takes->Num() == 0) { return false; }
		int32& Was = Last.FindOrAdd(Key, INDEX_NONE);
		int32 i = FMath::RandRange(0, Takes->Num() - 1);
		if (i == Was) { i = (i + 1) % Takes->Num(); }
		Was = i;
		Out.Add((*Takes)[i]);
		return true;
	};
	if (Take(Line)) { return true; }
	bool bAll = true;
	TArray<FString> Parts;
	for (int32 From = 0; From < Line.Len();)
	{
		int32 To = From;
		while (To < Line.Len() && !((Line[To] == TEXT('.') || Line[To] == TEXT('!') || Line[To] == TEXT('?')) && (To + 1 >= Line.Len() || FChar::IsWhitespace(Line[To + 1])))) { ++To; }
		FString Part = Line.Mid(From, To + 1 - From).TrimStartAndEnd();
		From = To + 1;
		if (!KeyOf(Part).IsEmpty()) { Parts.Add(Part); }
	}
	for (int32 i = 0; i < Parts.Num();)
	{
		// (Sentences said in one breath are one recording: the longest run of them that there is, first.)
		int32 Run = Parts.Num() - i;
		for (; Run > 1; --Run) { if (Take(FString::Join(MakeArrayView(Parts).Slice(i, Run), TEXT(" ")))) { break; } }
		if (Run > 1) { i += Run; continue; }
		FString Part = Parts[i++];
		// ("Contact front, 40 metres, up high.": without its last words, when those were never recorded.)
		bool bHad = Take(Part);
		for (int32 Comma; !bHad && Part.FindLastChar(TEXT(','), Comma);) { Part.LeftInline(Comma); bHad = Take(Part); }
		bAll &= bHad;
	}
	return bAll;
}

USoundWave* UZSVoices::Wave(const FString& File) const { return LoadObject<USoundWave>(nullptr, *PathOf(File), nullptr, LOAD_NoWarn | LOAD_Quiet); }

float UZSVoices::Say(const FString& Who, const FString& Line, AActor* Speaker, bool bMission)
{
	if (!bOpen) { Open(); }
	if (Speech() <= 0.f || Lines.Num() == 0) { return 0.f; }
	FSaid S;
	S.Who = Who;
	S.Text = Line;
	S.Speaker = Speaker;
	S.bMission = bMission;
	S.At = GetWorld()->GetTimeSeconds();
	const bool bWhole = Pick(Who, Line, S.Clips);
	float Secs = 0.f;
	for (const FClip& C : S.Clips) { Secs += C.Secs; }
	if (!bWhole) { UE_LOG(LogZS, Warning, TEXT("Voice: %s for %s: \"%s\""), S.Clips.Num() ? TEXT("only PART of a recording") : TEXT("NO recording"), *Who, *Line); }
	if (S.Clips.Num() == 0) { return 0.f; }
	if (IsBusy() && Now.bMission && bMission && Waiting.Num() < 3) { Waiting.Add(S); return Secs; }
	if (IsBusy() && OnNet) { OnNet->FadeOut(0.05f, 0.f); }
	if (IsBusy() && AtMouth) { AtMouth->FadeOut(0.05f, 0.f); }
	Now = S;
	Until = 0.0;
	Next();
	return Secs;
}

void UZSVoices::Next()
{
	while (Now.Clips.Num() == 0 && Waiting.Num() > 0)
	{
		Now = Waiting[0];
		Waiting.RemoveAt(0);
		// (Seven seconds late is no longer news.)
		if (GetWorld()->GetTimeSeconds() - Now.At > 7.0) { Now.Clips.Reset(); }
	}
	if (Now.Clips.Num() == 0) { Now = FSaid(); return; }
	const FClip C = Now.Clips[0];
	Until = GetWorld()->GetTimeSeconds() + C.Secs + (Now.Clips.Num() > 1 ? 0.06 : 0.12);
	Play(C);
}

void UZSVoices::Play(const FClip& C)
{
	AActor* Man = Now.Speaker.Get();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const float Away = Man && Cam ? FVector::Dist(Cam->GetCameraLocation(), Man->GetActorLocation()) : 1.e6f;
	const bool bYou = Now.Who.Equals(TEXT("KESTREL ONE"), ESearchCase::IgnoreCase), bHere = Now.Who.Equals(TEXT("THE DOCTOR"), ESearchCase::IgnoreCase);
	const float Net = bYou || bHere ? 0.f : CVarVoiceNet.GetValueOnGameThread() * FMath::GetMappedRangeValueClamped(FVector2f(500.f, 2200.f), FVector2f(0.3f, 1.f), Away);
	OnNet = nullptr;
	AtMouth = nullptr;
	const float Loud = Speech();
	bool bPlayed = false;
	if (USoundWave* W = Net > 0.f ? Wave(C.File + TEXT("_R")) : nullptr) { OnNet = UGameplayStatics::SpawnSound2D(this, W, Net * Loud); bPlayed = true; }
	if (USoundWave* W = bYou || bHere || Away < 2500.f ? Wave(C.File) : nullptr)
	{
		if (Man && !bYou) { AtMouth = UGameplayStatics::SpawnSoundAttached(W, Man->GetRootComponent(), NAME_None, FVector(0.f, 0.f, 70.f), EAttachLocation::KeepRelativeOffset, false, CVarVoiceShout.GetValueOnGameThread() * Loud, 1.f, 0.f, Near); }
		else { AtMouth = UGameplayStatics::SpawnSound2D(this, W, 0.6f * Loud); }
		bPlayed = true;
	}
	if (Man) { UZSFaces::Speak(Man, C.Secs); }
	UE_LOG(LogZS, Log, TEXT("Voice: %s \"%s\" -> %s, %.2f s, radio %.2f%s%s"), *Now.Who, *Now.Text, *C.File, C.Secs, Net, AtMouth && Man ? *FString::Printf(TEXT(", from his mouth %.0f m off"), Away / 100.f) : TEXT(""),
		bPlayed ? TEXT("") : TEXT(" - THE SOUND IS MISSING"));
}

float UZSVoices::ShoutAs(AActor* Who, const FString& Speaker, const FString& Line, float Pitch)
{
	if (!bOpen) { Open(); }
	TArray<FClip> Found;
	if (!Who || Speech() <= 0.f || Lines.Num() == 0) { return 0.f; }
	Pick(Speaker, Line, Found);
	USoundWave* W = Found.Num() ? Wave(Found[0].File) : nullptr;
	if (!W) { UE_LOG(LogZS, Warning, TEXT("Voice: NO recording for %s: \"%s\""), *Speaker, *Line); return 0.f; }
	UGameplayStatics::SpawnSoundAttached(W, Who->GetRootComponent(), NAME_None, FVector(0.f, 0.f, 70.f), EAttachLocation::KeepRelativeOffset, false, CVarVoiceShout.GetValueOnGameThread() * Speech(), Pitch, 0.f, Far);
	UE_LOG(LogZS, Log, TEXT("Voice: %s shouts \"%s\" -> %s, %.2f s"), *Speaker, *Line, *Found[0].File, Found[0].Secs / Pitch);
	return Found[0].Secs / Pitch;
}

float UZSVoices::Shout(AActor* Who, const FString& Line, const TCHAR* Tongue)
{
	// (Two voices to a tongue, each man a little higher or lower: a yard of men does not sound like one.)
	const uint32 H = Who ? GetTypeHash(Who->GetFName()) : 0;
	return ShoutAs(Who, FString(Tongue) + (H % 2 ? TEXT("_a") : TEXT("_b")), Line, 0.92f + 0.03f * ((H >> 3) % 5));
}

float UZSVoices::Speak(AActor* Who, const FString& Speaker, const FString& Line, float Pitch) { return ShoutAs(Who, Speaker, Line, Pitch); }

void UZSVoices::Hush()
{
	Waiting.Reset();
	Now = FSaid();
	if (OnNet) { OnNet->FadeOut(0.2f, 0.f); }
	if (AtMouth) { AtMouth->FadeOut(0.2f, 0.f); }
}

void UZSVoices::Tick(float Dt)
{
	if (!bOpen)
	{
		// (From the first moment of a level, so that nothing is read from the disk in a fight.)
		if (GetWorld()->HasBegunPlay()) { Open(); }
		return;
	}
	if (IsBusy() && GetWorld()->GetTimeSeconds() >= Until) { Now.Clips.RemoveAt(0); Next(); }
	// The mix: effects as chosen in OPTIONS, and a little less of them while somebody speaks on the net.
	const UZSGameUserSettings* S = Chosen();
	const float Want = IsBusy() ? CVarVoiceDuck.GetValueOnGameThread() : 1.f;
	Duck = FMath::FInterpTo(Duck, Want, Dt, Want < Duck ? 12.f : 3.f);
	const float Level = FMath::Max((S ? S->EffectsVolume : 1.f) * Duck, 0.0001f);
	if (Mix && Everything && FMath::Abs(Level - Told) > 0.012f)
	{
		Told = Level;
		UGameplayStatics::SetSoundMixClassOverride(this, Mix, Everything, Level, 1.f, 0.06f, false);
	}
}
