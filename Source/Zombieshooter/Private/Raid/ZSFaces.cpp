#include "Raid/ZSFaces.h"

#include "Animation/MorphTarget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidSoldier.h"

static TAutoConsoleVariable<float> CVarFaces(TEXT("zs.Raid.Faces"), 1.f, TEXT("SEAL raid: how much faces move (0 = not at all)."));
static TAutoConsoleVariable<int32> CVarFacesTest(TEXT("zs.Raid.FacesTest"), 0, TEXT("SEAL raid, tests: 1 = everybody near talks without stopping, 2 = everybody winces, 3 = eyes shut."));

namespace
{
	const FName TalkShape(TEXT("Talk")), BlinkShape(TEXT("Blink")), BrowShape(TEXT("Brow"));
	constexpr float FaceReach = 2200.f;      // (further off, a mouth is less than a pixel)
}

TStatId UZSFaces::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UZSFaces, STATGROUP_Tickables);
}

UZSFaces::FFace& UZSFaces::Of(ACharacter* Who)
{
	if (FFace* F = Faces.Find(Who)) { return *F; }
	FFace& F = Faces.Add(Who);
	F.Who = Who;
	F.Seed = FMath::FRand() * 100.f;
	F.BlinkAt = Who->GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.5, 4.0);
	const USkeletalMesh* Body = Who->GetMesh() ? Who->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	F.bShapes = Body && Body->FindMorphTarget(TalkShape) != nullptr;
	return F;
}

void UZSFaces::Speak(const AActor* Who, float Seconds)
{
	ACharacter* C = Cast<ACharacter>(const_cast<AActor*>(Who));
	UZSFaces* Me = C && C->GetWorld() ? C->GetWorld()->GetSubsystem<UZSFaces>() : nullptr;
	if (Me) { FFace& F = Me->Of(C); F.SpeakTill = C->GetWorld()->GetTimeSeconds() + Seconds; }
}

void UZSFaces::Hurt(const AActor* Who)
{
	ACharacter* C = Cast<ACharacter>(const_cast<AActor*>(Who));
	UZSFaces* Me = C && C->GetWorld() ? C->GetWorld()->GetSubsystem<UZSFaces>() : nullptr;
	if (Me) { FFace& F = Me->Of(C); F.HurtTill = C->GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.7, 1.2); }
}

void UZSFaces::Tick(float DeltaTime)
{
	const float Amount = CVarFaces.GetValueOnGameThread();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Amount <= 0.f || !Cam) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Eye = Cam->GetCameraLocation();
	if (Now >= NextLook || Now < NextLook - 1.0)
	{
		NextLook = Now + 0.4;
		Near.Reset();
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			// (Seated men are fixed to the helicopter: the mesh says where they are, whatever they hang on.)
			const USkeletalMeshComponent* M = It->GetMesh();
			if (M && FVector::DistSquared(M->GetComponentLocation(), Eye) < FMath::Square(FaceReach) && Of(*It).bShapes) 
			{
				Near.Add(*It);
				// (The people of the village talk among themselves.)
				FFace& F = Of(*It);
				if (It->IsA<AZSRaidCivilian>() && Now > F.SpeakTill + 1.5 && FMath::FRand() < 0.10f) { F.SpeakTill = Now + FMath::FRandRange(1.0, 4.0); }
			}
		}
		for (auto It = Faces.CreateIterator(); It; ++It) { if (!It->Key.IsValid()) { It.RemoveCurrent(); } }
	}
	const int32 Test = CVarFacesTest.GetValueOnGameThread();
	for (const TWeakObjectPtr<ACharacter>& W : Near)
	{
		ACharacter* C = W.Get();
		USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
		if (!M || !M->WasRecentlyRendered(0.3f)) { continue; }
		FFace& F = Of(C);
		const AZSRaidSoldier* S = Cast<AZSRaidSoldier>(C);
		float Talk = 0.f, Blink = 0.f, Brow = 0.f, Quick = 14.f;
		if (S && !S->IsFit() && !S->IsDown())
		{
			Talk = 0.30f; Blink = 0.55f + 0.45f * FMath::Frac(F.Seed); Quick = 3.f;      // (slack; the lids not always shut)
		}
		else if (Now < F.HurtTill || Test == 2 || (S && !S->IsFit()))
		{
			Talk = 0.45f + 0.12f * FMath::Sin(float(Now) * 5.f + F.Seed); Blink = 0.6f; Brow = 1.f;
		}
		else
		{
			if (Now < F.SpeakTill || Test == 1)
			{
				// Syllables: four or five a second, no two alike, and the odd pause between words.
				const float T = float(Now) + F.Seed;
				Talk = FMath::Abs(FMath::Sin(T * 13.1f)) * (0.40f + 0.22f * FMath::Sin(T * 4.3f) + 0.12f * FMath::Sin(T * 7.9f)) * (FMath::Sin(T * 2.1f) > -0.8f ? 1.f : 0.15f);
				Brow = 0.2f + 0.2f * FMath::Sin(T * 1.7f);
				Quick = 24.f;
			}
			else if (C->GetVelocity().SizeSquared2D() > FMath::Square(320.f)) { Talk = 0.16f + 0.06f * FMath::Sin(float(Now) * 6.f + F.Seed); }      // (running: he breathes through his mouth)
			if (Now >= F.BlinkAt)
			{
				Blink = 1.f; Quick = 30.f;
				if (Now > F.BlinkAt + 0.11) { F.BlinkAt = Now + (FMath::FRand() < 0.15f ? 0.25 : FMath::FRandRange(2.0, 5.5)); }
			}
			if (Test == 3) { Blink = 1.f; }
		}
		F.Talk = FMath::FInterpTo(F.Talk, FMath::Clamp(Talk, 0.f, 0.7f) * Amount, DeltaTime, Quick);
		F.Blink = FMath::FInterpTo(F.Blink, Blink * Amount, DeltaTime, FMath::Max(Quick, 22.f));
		F.Brow = FMath::FInterpTo(F.Brow, FMath::Max(Brow, 0.f) * Amount, DeltaTime, 10.f);
		M->SetMorphTarget(TalkShape, F.Talk < 0.01f ? 0.f : F.Talk);
		M->SetMorphTarget(BlinkShape, F.Blink < 0.01f ? 0.f : F.Blink);
		M->SetMorphTarget(BrowShape, F.Brow < 0.01f ? 0.f : F.Brow);
	}
}
