#include "Combat/ZSForgedRounds.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombies/ZSZombieBase.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "GameFramework/DamageType.h"
#include "Sound/SoundBase.h"

namespace
{
	int32 GForgedProcs = 0;

	UNiagaraSystem* LoadFX(const TCHAR* Path)
	{
		return LoadObject<UNiagaraSystem>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	bool IsLiving(AActor* A)
	{
		const UZSHealthComponent* H = A ? UZSHealthComponent::FindOn(A) : nullptr;
		return H && !H->IsDead();
	}

	void Hurt(AActor* Victim, float Amount, const FVector& From, AController* By, AActor* Causer)
	{
		if (!IsLiving(Victim))
		{
			return;
		}
		FHitResult Hit;
		Hit.ImpactPoint = Hit.Location = Victim->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		Hit.HitObjectHandle = FActorInstanceHandle(Victim);
		const FVector Dir = (Hit.ImpactPoint - From).GetSafeNormal();
		UGameplayStatics::ApplyPointDamage(Victim, Amount, Dir.IsNearlyZero() ? FVector::ForwardVector : Dir, Hit, By, Causer, UZSForgedDamageType::StaticClass());
	}

	float MaxHealthOf(AActor* A)
	{
		const UZSHealthComponent* H = UZSHealthComponent::FindOn(A);
		return H ? H->MaxHealth : 100.f;
	}

	void Cinder(AZSWeaponBase* W, AZSZombieBase* Z, const FVector& Point, AController* By)
	{
		UWorld* World = Z->GetWorld();
		if (UNiagaraSystem* Fire = LoadFX(TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1")))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Fire, Point, FRotator::ZeroRotator, FVector(0.35f));
		}
		// Four burn ticks over two seconds; each also licks zombies pressed against this one.
		const float Tick = FMath::Clamp(MaxHealthOf(Z) * 0.07f, 20.f, 300.f);
		Z->BurningUntil = World->GetTimeSeconds() + 2.2;
		TSharedRef<int32> Left = MakeShared<int32>(4);
		TWeakObjectPtr<AZSZombieBase> WeakZ = Z;
		TWeakObjectPtr<AController> WeakBy = By;
		TWeakObjectPtr<AZSWeaponBase> WeakW = W;
		FTimerHandle Handle;
		FTimerDelegate Burn = FTimerDelegate::CreateWeakLambda(Z, [WeakZ, WeakBy, WeakW, Tick, Left]()
		{
			AZSZombieBase* Victim = WeakZ.Get();
			if (!Victim || --(*Left) < 0 || !IsLiving(Victim))
			{
				return;
			}
			const FVector C = Victim->GetActorLocation();
			Hurt(Victim, Tick, C + FVector(0.f, 0.f, 200.f), WeakBy.Get(), WeakW.Get());
			for (TActorIterator<AZSZombieBase> It(Victim->GetWorld()); It; ++It)
			{
				if (*It != Victim && FVector::DistSquared(It->GetActorLocation(), C) < FMath::Square(220.f))
				{
					Hurt(*It, Tick * 0.5f, C, WeakBy.Get(), WeakW.Get());
				}
			}
			if (UNiagaraSystem* Fire = LoadFX(TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1")))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(Victim->GetWorld(), Fire, C + FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, FVector(0.22f));
			}
		});
		World->GetTimerManager().SetTimer(Handle, Burn, 0.5f, true, 0.35f);
		// The timer is self-limiting (Left); stop it after the last tick so it doesn't idle on a dead zombie.
		FTimerHandle Stop;
		World->GetTimerManager().SetTimer(Stop, FTimerDelegate::CreateWeakLambda(Z, [Handle, World]() mutable
		{
			World->GetTimerManager().ClearTimer(Handle);
		}), 2.6f, false);
	}

	void Arc(AZSWeaponBase* W, AZSZombieBase* Z, const FVector& Point, float Damage, AController* By)
	{
		UWorld* World = Z->GetWorld();
		const FVector From = Z->GetActorLocation() + FVector(0.f, 0.f, 50.f);
		TArray<TPair<float, AZSZombieBase*>> Near;
		for (TActorIterator<AZSZombieBase> It(World); It; ++It)
		{
			if (*It == Z || !IsLiving(*It))
			{
				continue;
			}
			const float D = FVector::DistSquared(It->GetActorLocation(), Z->GetActorLocation());
			if (D < FMath::Square(750.f))
			{
				Near.Emplace(D, *It);
			}
		}
		Near.Sort([](const TPair<float, AZSZombieBase*>& A, const TPair<float, AZSZombieBase*>& B) { return A.Key < B.Key; });
		UZSTracerSubsystem* Tracers = World->GetSubsystem<UZSTracerSubsystem>();
		UNiagaraSystem* Spark = LoadFX(TEXT("/Game/RealisticFireFX/FX/Spark/Burst/NS_Spark_01.NS_Spark_01"));
		if (Spark)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Spark, Point);
		}
		FVector Prev = From;
		const float Jump = FMath::Max(Damage * 0.7f, 60.f);
		for (int32 i = 0; i < FMath::Min(3, Near.Num()); ++i)
		{
			AZSZombieBase* T = Near[i].Value;
			const FVector To = T->GetActorLocation() + FVector(0.f, 0.f, 50.f);
			if (Tracers)
			{
				// A bolt is a full-length streak at once, with a kink through a jittered midpoint.
				const FVector Mid = (Prev + To) * 0.5f + FMath::VRand() * 35.f;
				Tracers->Fire(Prev, Mid, true, 90000.f, FVector::Dist(Prev, Mid));
				Tracers->Fire(Mid, To, true, 90000.f, FVector::Dist(Mid, To));
			}
			if (Spark)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Spark, To);
			}
			Hurt(T, Jump, Prev, By, W);
			Prev = To;
		}
	}
}

FText ZSForgedRounds::Name(EZSForgedRound Round)
{
	switch (Round)
	{
	case EZSForgedRound::Cinder: return NSLOCTEXT("ZS", "RoundCinder", "CINDER ROUNDS");
	case EZSForgedRound::Arc:    return NSLOCTEXT("ZS", "RoundArc", "ARC ROUNDS");
	default:                     return FText::GetEmpty();
	}
}

void ZSForgedRounds::OnIncendiaryHit(AZSWeaponBase* W, AActor* Victim, const FVector& Point, AController* By)
{
	AZSZombieBase* Z = Cast<AZSZombieBase>(Victim);
	if (!W || !Z || Z->IsDead())
	{
		return;
	}
	const double Now = Z->GetWorld()->GetTimeSeconds();
	if (Now < W->NextForgedProcTime || Now < Z->BurningUntil)
	{
		return;   // already alight
	}
	if (FMath::FRand() >= 0.15f * (W->Stats.PelletCount > 1 ? 0.35f : 1.f))   // 15 % a hit (a third of that per pellet)
	{
		return;
	}
	W->NextForgedProcTime = Now + 0.5;
	Cinder(W, Z, Point, By);
}

void ZSForgedRounds::OnHit(AZSWeaponBase* W, AActor* Victim, const FVector& Point, float Damage, AController* By)
{
	AZSZombieBase* Z = Cast<AZSZombieBase>(Victim);
	if (!W || !Z || W->GetForgedRound() == EZSForgedRound::None || Z->IsDead())
	{
		return;   // a bullet that killed spends no proc
	}
	UWorld* World = Z->GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now < W->NextForgedProcTime || (W->GetForgedRound() == EZSForgedRound::Cinder && Now < Z->BurningUntil))
	{
		return;   // already alight: burns don't stack
	}
	// Shotguns land many pellets a shot, so they roll less often per pellet.
	const float Chance = (W->GetForgedRound() == EZSForgedRound::Cinder ? 0.14f : 0.11f) * (W->Stats.PelletCount > 1 ? 0.35f : 1.f);
	if (FMath::FRand() >= Chance)
	{
		return;
	}
	W->NextForgedProcTime = Now + 0.35;
	UE_LOG(LogTemp, Verbose, TEXT("Forged round proc: %s on %s"), W->GetForgedRound() == EZSForgedRound::Cinder ? TEXT("Cinder") : TEXT("Arc"), *Z->GetName());
	++GForgedProcs;
	if ((GForgedProcs % 10) == 1)
	{
		UE_LOG(LogTemp, Log, TEXT("Forged round procs so far: %d (latest %s)"), GForgedProcs, W->GetForgedRound() == EZSForgedRound::Cinder ? TEXT("Cinder") : TEXT("Arc"));
	}
	if (W->GetForgedRound() == EZSForgedRound::Cinder)
	{
		Cinder(W, Z, Point, By);
	}
	else
	{
		Arc(W, Z, Point, Damage, By);
	}
}
