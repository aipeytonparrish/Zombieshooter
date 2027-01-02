#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSVoices.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundClass;
class USoundMix;
class USoundWave;

/**
 * The spoken lines. A line is found by its subtitle (Content/ZS/Seal/voices.json, made by Tools/Voice/bake.py): whole first, then sentence by
 * sentence. The team's net carries one voice at a time; the mission's own lines go before the team's chatter. A man close by is heard from his own
 * mouth, one further off on the radio. Everything else is a little quieter while the net is speaking. No recording: the subtitle alone, as before.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSVoices : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UZSVoices* Get(const UObject* WorldContext);
	/** The place's own sounds (wind, birds, the street) against OPTIONS. */
	static float Ambience();
	/** A world sound by name: the recorded one (/Game/ZS_Voice/FX) where there is one, else the one made in code in that folder. */
	static class USoundBase* Sound(const TCHAR* Name, const TCHAR* ElseIn);

	/** A line on the net. bMission: Anchor, the pilot, the plan (goes before chatter). Returns how long it takes to say, 0 when there is no recording. */
	float Say(const FString& Who, const FString& Line, AActor* Speaker, bool bMission);
	/** One of the other side, in his own tongue, from where he stands. */
	float Shout(AActor* Who, const FString& Line, const TCHAR* Tongue);
	/** A voice of its own (a civilian, a guard talking): by speaker, from where he stands. */
	float Speak(AActor* Who, const FString& Speaker, const FString& Line, float Pitch = 1.f);
	bool IsBusy() const { return Now.Clips.Num() > 0; }
	bool IsMissionLine() const { return IsBusy() && Now.bMission; }
	void Hush();
	static FString KeyOf(const FString& Line);

private:
	struct FClip { FString File; float Secs = 0.f; };
	struct FSaid { FString Who, Text; TArray<FClip> Clips; TWeakObjectPtr<AActor> Speaker; bool bMission = false; double At = 0.0; };
	void Open();
	bool Pick(const FString& Who, const FString& Line, TArray<FClip>& Out);
	void Next();
	void Play(const FClip& Clip);
	float ShoutAs(AActor* Who, const FString& Speaker, const FString& Line, float Pitch);
	USoundWave* Wave(const FString& File) const;

	TMap<FString, TArray<FClip>> Lines;      // "who|key" -> its takes
	TMap<FString, int32> Last;
	TArray<FSaid> Waiting;
	FSaid Now;
	double Until = 0.0;
	bool bOpen = false;
	float Duck = 1.f, Told = -1.f;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> OnNet;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> AtMouth;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Near;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Far;
	UPROPERTY(Transient) TObjectPtr<USoundMix> Mix;
	UPROPERTY(Transient) TObjectPtr<USoundClass> Everything;
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Held;
	TSharedPtr<struct FStreamableHandle> Loading;
};
