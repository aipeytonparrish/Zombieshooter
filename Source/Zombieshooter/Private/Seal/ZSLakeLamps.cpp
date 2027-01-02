#include "Seal/ZSLakeLamps.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Seal/ZSSealMap.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<FString> CVarLakeLamps(TEXT("zs.Lake.Lamps"), TEXT("420:26:9000:60"), TEXT("STILL WATER: how bright the lamps are, candelas: on the poles, in the rooms, the searchlights, the fires (read when the level starts)."));
static TAutoConsoleVariable<int32> CVarLakeShadows(TEXT("zs.Lake.LampShadows"), 4, TEXT("STILL WATER: how many lamps throw shadows at once, the nearest."));

namespace
{
	constexpr float PoleReach = 1150.f, BulbReach = 640.f, FireReach = 620.f, SearchCone = 8.5f;
}

AZSLakeLamps::AZSLakeLamps()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Tags.Add(TEXT("ZSShootable"));
}

void AZSLakeLamps::Begin()
{
	const TSharedPtr<FJsonObject> J = AZSSealMap::Layout().Json;
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!J || !J->TryGetArrayField(TEXT("lamps"), List)) { return; }
	TArray<FString> Cd;
	CVarLakeLamps.GetValueOnGameThread().ParseIntoArray(Cd, TEXT(":"));
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_LampGlow.M_ZS_LampGlow"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const TSharedPtr<FJsonValue>& V : *List)
	{
		const TArray<TSharedPtr<FJsonValue>>& N = V->AsArray();
		if (N.Num() < 5) { continue; }
		FLamp L;
		L.At = FVector(N[0]->AsNumber(), N[1]->AsNumber(), N[2]->AsNumber());
		L.Face = L.Yaw = float(N[3]->AsNumber());
		L.Kind = FMath::Clamp(int32(N[4]->AsNumber()), 0, 3);
		L.Full = Cd.IsValidIndex(L.Kind) ? FCString::Atof(*Cd[L.Kind]) : 50.f;
		L.Pitch = L.Kind == Search ? -14.f : L.Kind == Pole ? -48.f : -90.f;      // (on a post it leans out along its arm: straight down, the post burned white)
		Lamps.Add(L);
		ULocalLightComponent* C = nullptr;
		if (L.Kind == Fire) { C = NewObject<UPointLightComponent>(this); }
		else
		{
			USpotLightComponent* S = NewObject<USpotLightComponent>(this);
			S->SetOuterConeAngle(L.Kind == Search ? SearchCone : L.Kind == Bulb ? 79.f : 58.f);
			S->SetInnerConeAngle(L.Kind == Search ? 4.f : L.Kind == Pole ? 14.f : 30.f);
			C = S;
		}
		CastChecked<UPointLightComponent>(C)->IntensityUnits = ELightUnits::Candelas;
		CastChecked<UPointLightComponent>(C)->SetSourceRadius(L.Kind == Search ? 18.f : 7.f);
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(GetRootComponent());
		C->SetRelativeLocationAndRotation(L.At, FRotator(L.Pitch, L.Yaw, 0.f));
		C->SetAttenuationRadius(L.Kind == Search ? 9000.f : L.Kind == Pole ? 1900.f : 900.f);
		C->SetLightColor(L.Kind == Search ? FLinearColor(0.86f, 0.94f, 1.f) : L.Kind == Fire ? FLinearColor(1.f, 0.42f, 0.12f) : L.Kind == Bulb ? FLinearColor(1.f, 0.78f, 0.52f) : FLinearColor(1.f, 0.66f, 0.34f));
		C->SetIntensity(0.f);
		C->SetCastShadows(false);
		C->SetVisibility(false);
		C->RegisterComponent();
		Lights.Add(C);
		// The glass itself: what shines, and what a round finds.
		UStaticMeshComponent* G = nullptr;
		if (L.Kind != Fire && Ball)
		{
			G = NewObject<UStaticMeshComponent>(this);
			G->SetStaticMesh(Ball);
			if (Glow) { G->SetMaterial(0, Glow); }
			G->SetMobility(EComponentMobility::Movable);
			G->SetupAttachment(GetRootComponent());
			G->SetRelativeLocation(L.At);
			G->SetRelativeScale3D(FVector(L.Kind == Search ? 0.34f : L.Kind == Pole ? 0.17f : 0.08f));
			G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			G->SetCastShadow(false);
			G->RegisterComponent();
		}
		Glows.Add(G);
		USphereComponent* Hit = nullptr;
		if (L.Kind != Fire)
		{
			Hit = NewObject<USphereComponent>(this);
			Hit->SetSphereRadius(L.Kind == Search ? 34.f : L.Kind == Pole ? 24.f : 12.f);
			Hit->SetMobility(EComponentMobility::Movable);
			Hit->SetupAttachment(GetRootComponent());
			Hit->SetRelativeLocation(L.At);
			Hit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Hit->SetCollisionObjectType(ECC_WorldDynamic);
			Hit->SetCollisionResponseToAllChannels(ECR_Ignore);
			Hit->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
			Hit->SetCanEverAffectNavigation(false);
			Hit->RegisterComponent();
		}
		Glass.Add(Hit);
	}
	UE_LOG(LogZS, Log, TEXT("STILL WATER: %d lamps."), Lamps.Num());
}

float AZSLakeLamps::LightAt(const FVector& P, const AActor* Not) const
{
	float Best = 0.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSLakeLight), false, Not);
	Q.AddIgnoredActor(this);
	for (const FLamp& L : Lamps)
	{
		if (!IsLit(L)) { continue; }
		const FVector D = P - L.At;
		float S = 0.f;
		if (L.Kind == Pole) { if (D.Z < 0.0) { S = 1.15f * (1.f - float(D.Size2D()) / PoleReach); } }
		else if (L.Kind == Bulb) { if (FMath::Abs(D.Z) < 300.0) { S = 1.1f * (1.f - float(D.Size2D()) / BulbReach); } }
		else if (L.Kind == Fire) { if (FMath::Abs(D.Z) < 300.0) { S = 0.85f * (1.f - float(D.Size2D()) / FireReach); } }
		else if (D.SizeSquared() < FMath::Square(8500.0) && (D.GetSafeNormal() | FRotator(L.Pitch, L.Yaw, 0.f).Vector()) > FMath::Cos(FMath::DegreesToRadians(SearchCone * 0.9f))) { S = 1.f; }
		S = FMath::Clamp(S, 0.f, 1.f);
		if (S <= Best) { continue; }
		if (!GetWorld()->LineTraceTestByChannel(L.At + D.GetSafeNormal() * 30.0, P, ECC_Visibility, Q)) { Best = S; }
	}
	return Best;
}

float AZSLakeLamps::TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer)
{
	if (Event.IsOfType(FPointDamageEvent::ClassID))
	{
		const UPrimitiveComponent* Struck = static_cast<const FPointDamageEvent&>(Event).HitInfo.GetComponent();
		const int32 i = Glass.IndexOfByPredicate([Struck](const TObjectPtr<USphereComponent>& G) { return G && G.Get() == Struck; });
		if (i != INDEX_NONE) { Break(i); return Damage; }
	}
	return 0.f;
}

void AZSLakeLamps::Break(int32 i)
{
	if (Lamps[i].bBroken) { return; }
	Lamps[i].bBroken = true;
	++Broken;
	if (Glass[i]) { Glass[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	UE_LOG(LogZS, Log, TEXT("STILL WATER: a lamp is out (%d of %d)."), Broken, Lamps.Num());
	if (OnBroken) { OnBroken(Lamps[i].At); }
}

void AZSLakeLamps::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam || Lamps.Num() == 0) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	SortIn -= DeltaSeconds;
	if (SortIn <= 0.f)
	{
		SortIn = 0.25f;
		const FVector Eye = Cam->GetCameraLocation();
		TArray<TPair<float, int32>> Near;
		for (int32 i = 0; i < Lamps.Num(); ++i)
		{
			FLamp& L = Lamps[i];
			const float D = float(FVector::Dist(L.At, Eye)) + (L.Kind == Bulb ? 2.f * FMath::Max(0.f, FMath::Abs(float(L.At.Z - Eye.Z)) - 200.f) : 0.f);
			L.bNear = D < (L.Kind == Search ? 1.e6f : L.Kind == Bulb ? 2600.f : 15000.f);
			if (L.bNear && IsLit(L) && L.Kind != Fire) { Near.Emplace(L.Kind == Search ? D * 2.f : D, i); }
		}
		Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		const int32 Most = FMath::Clamp(CVarLakeShadows.GetValueOnGameThread(), 0, 12);
		TSet<int32> With;
		for (int32 k = 0; k < Near.Num() && k < Most; ++k) { if (Near[k].Key < 3500.f) { With.Add(Near[k].Value); } }
		for (int32 i = 0; i < Lamps.Num(); ++i) { if (Lights[i] && bool(Lights[i]->CastShadows) != With.Contains(i)) { Lights[i]->SetCastShadows(With.Contains(i)); } }
	}
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		FLamp& L = Lamps[i];
		const bool bLit = IsLit(L);
		if (L.Kind == Search && bLit)
		{
			float WantYaw = L.Face + 46.f * float(FMath::Sin(Now * 0.23 + i * 1.7)), WantPitch = -15.f + 5.f * float(FMath::Sin(Now * 0.31 + i * 2.3)), Speed = 14.f;
			if (Chase.IsValid())
			{
				const FRotator To = (Chase->GetActorLocation() - L.At).Rotation();
				WantYaw = To.Yaw; WantPitch = To.Pitch; Speed = 24.f;
			}
			else if (Now < SpareUntil)
			{
				// (He has only just put his feet on the shore: not in his eyes yet.)
				// (It keeps to its own side of him: pushed off to whichever side was nearer it swept straight across.)
				const float Him = float((Spare - L.At).Rotation().Yaw), Side = FMath::FindDeltaAngleDegrees(Him, L.Face) < 0.f ? -1.f : 1.f;
				if (FMath::FindDeltaAngleDegrees(Him, WantYaw) * Side < 20.f) { WantYaw = Him + 20.f * Side; }
			}
			L.Yaw = FMath::FixedTurn(L.Yaw, WantYaw, Speed * DeltaSeconds);
			L.Pitch = FMath::FInterpConstantTo(L.Pitch, FMath::Clamp(WantPitch, -75.f, 0.f), DeltaSeconds, Speed);
			Lights[i]->SetRelativeRotation(FRotator(L.Pitch, L.Yaw, 0.f));
		}
		if (Glows[i]) { Glows[i]->SetVisibility(bLit); }
		const float Flick = L.Kind == Fire ? 0.82f + 0.12f * float(FMath::Sin(Now * 11.0 + i)) + 0.08f * float(FMath::Sin(Now * 23.7 + i * 3)) : 1.f;
		const float Want = bLit && L.bNear ? 1.f : 0.f;
		if (L.Now == Want && L.Kind != Fire) { continue; }
		L.Now = L.bBroken ? 0.f : FMath::FInterpConstantTo(L.Now, Want, DeltaSeconds, 4.f);
		Lights[i]->SetIntensity(L.Full * L.Now * Flick);
		Lights[i]->SetVisibility(L.Now > 0.f);
	}
}
