#include "Combat/ZSBlast.h"
#include "War/ZSWarTank.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Engine/DamageEvents.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitterHandle.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarBlastFX(TEXT("zs.Blast.FX"), 1.f,
	TEXT("Explosions: the size of the fireball, smoke and dust (1 = as tuned, 0 = none: only the flash and the push)."));
static TAutoConsoleVariable<float> CVarBlastChunks(TEXT("zs.Blast.Chunks"), 1.f,
	TEXT("Explosions: how many stones each one throws (1 = as tuned: grenade 8, shell 11, heavy 18; 0 = none)."));
static TAutoConsoleVariable<float> CVarBlastAfter(TEXT("zs.Blast.Aftermath"), 1.f,
	TEXT("Blasts: what is left after (small fires burning on the ground, a haze of dust hanging): 1 = as made, 0 = none."));
static TAutoConsoleVariable<int32> CVarBlastPick(TEXT("zs.Blast.Pick"), -1,
	TEXT("Blasts: -1 = a random fireball; N = always the Nth grenade fireball (0-7, to compare them)."));
static TAutoConsoleVariable<float> CVarBlastFlash(TEXT("zs.Blast.Flash"), 1.f,
	TEXT("Explosions: the brightness of the flash that lights the street (1 = as tuned, 0 = none)."));
static TAutoConsoleVariable<float> CVarBlastScorch(TEXT("zs.Blast.Scorch"), 1.f,
	TEXT("Explosions: the scorch left on the ground (size; 0 = none). It fades after about a minute."));
static TAutoConsoleVariable<float> CVarBlastBreach(TEXT("zs.Blast.Breach"), 1.f,
	TEXT("Shells into house fronts: how much of the wall breaks (the breach, the slabs dropping, the dust down the front, the heap left at its foot): 1 = as made, 0 = none."));
static TAutoConsoleVariable<int32> CVarRubbleMat(TEXT("zs.War.RubbleMat"), 1,
	TEXT("1947: what the Post-Apocalyptic pack's loose stone and heaps wear. 1 = our world-projected brick and concrete (M_ZS_RubbleWorld); 2 = the WWII kit's brick materials; 0 = their own. Read as they are made."));
static TAutoConsoleVariable<float> CVarBlastShake(TEXT("zs.Blast.Shake"), 1.f,
	TEXT("Explosions: how hard a near one rocks your view (1 = as tuned, 0 = not at all)."));
static TAutoConsoleVariable<float> CVarTankBlastSize(TEXT("zs.Tank.BlastSize"), 3.f,
	TEXT("1947: a tank shell's burst, how big it looks against how it was before 20 Dec (3 = three times: the fireball, the dirt thrown up, the dust and smoke, the scorch and crater, the stones, the flash; 1 = as it was). Grenades keep their size. What it hurts: zs.Tank.ShellReach."));
static TAutoConsoleVariable<float> CVarTankDeathBlast(TEXT("zs.Tank.DeathBlast"), 1.4f,
	TEXT("1947: the same for the blast of a tank being destroyed and its last cook-off (1 = as it was)."));
static TAutoConsoleVariable<int32> CVarTankBlastBall(TEXT("zs.Tank.BlastBall"), 1,
	TEXT("1947: a tank shell's fireball - 1 = the big explosion grown to its size (sharper at that size), 0 = the medium one blown up, as before."));
static TAutoConsoleVariable<float> CVarTankBlastGlow(TEXT("zs.Tank.BlastGlow"), 0.35f,
	TEXT("1947: the big tank burst's fireball glow against the pack's own (its User.Emissive): grown three times at full glow its first frames added up to a white disc with a streak; at 0.35 it peaks a hot orange. 1 = the pack's."));
static TAutoConsoleVariable<float> CVarTankBlastLight(TEXT("zs.Tank.BlastLight"), 0.5f,
	TEXT("1947: the big tank burst's flash light, against the old shell's (its reach still grows with the size; 1 = as bright as the old one, 3 = three times)."));
static TAutoConsoleVariable<int32> CVarTankScorchCap(TEXT("zs.Tank.ScorchCap"), 48,
	TEXT("1947: the most big tank-burst scorch and crater decals left on the ground at once (the oldest fades out over 2 s when a new one goes down; a long battle left some 200)."));
static TAutoConsoleVariable<FString> CVarTankBlastCut(TEXT("zs.Tank.BlastCut"), TEXT("impact"),
	TEXT("1947: the big tank burst's emitters left out, by name, comma-separated (\"impact\": its first frames' white disc and green-white lens streak, grown three times, hid the fireball; its User.Emissive is a curve, which zs.Tank.BlastGlow cannot reach). Empty = none left out."));

namespace
{
	UNiagaraSystem* FX(const TCHAR* Path)
	{
		return LoadObject<UNiagaraSystem>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	const TCHAR* GGrenadeFX[] = {
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Grenade_Ex_01.NS_Grenade_Ex_01"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Grenade_Ex_02.NS_Grenade_Ex_02"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_S_Ex_01.NS_General_S_Ex_01"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_S_Ex_02.NS_General_S_Ex_02"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_S_Ex_03.NS_General_S_Ex_03"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_M_Ex_01.NS_General_M_Ex_01"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_M_Ex_02.NS_General_M_Ex_02"),
		TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_M_Ex_03.NS_General_M_Ex_03"),
	};
	/** Which grenade fireballs are used (the rest are for looking at with zs.Blast.Pick). */
	const int32 GGrenadeUsed = 2;

	/** Ground a scorch or a fire can be left on: not a man, not a crate or a stone that will be thrown, not a tank
	 *  that will drive away, nothing simulating. */
	bool StaysPut(const FHitResult& Hit)
	{
		const AActor* A = Hit.GetActor();
		const UPrimitiveComponent* C = Hit.GetComponent();
		if (Cast<APawn>(A) || Cast<AZSLooseProp>(A) || Cast<AZSDebrisChunk>(A) || (C && C->IsSimulatingPhysics()))
		{
			return false;
		}
		return !(A && A->GetClass()->GetName().Contains(TEXT("ZSWarTank")));
	}
	const TCHAR* GShellFX[] = {
		TEXT("/Game/AllExplosions/Niagara/Medium/NS_Explosion_Medium_1.NS_Explosion_Medium_1"),
		TEXT("/Game/AllExplosions/Niagara/Medium/NS_Explosion_Medium_2.NS_Explosion_Medium_2"),
		TEXT("/Game/AllExplosions/Niagara/Medium/NS_Explosion_Medium_3.NS_Explosion_Medium_3"),
		TEXT("/Game/AllExplosions/Niagara/Medium/NS_Explosion_Medium_4.NS_Explosion_Medium_4"),
	};
	const TCHAR* GHeavyFX[] = {
		TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_1.NS_Explosion_Big_1"),
		TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_2.NS_Explosion_Big_2"),
		TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_3.NS_Explosion_Big_3"),
	};
	const TCHAR* GDirtFX = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_High.NS_Impact_Dirt_High");
	const TCHAR* GDebrisFX = TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Debris_FX.NS_Debris_FX");
	const TCHAR* GScorch = TEXT("/Game/ZS/Materials/M_ZS_Scorch.M_ZS_Scorch");
	// The heaps a breach leaves at the wall's foot, and the small fires a blast leaves burning.
	const TCHAR* GPiles[] = {
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_rubble2.SM_rubble2"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_rubble4.SM_rubble4"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_rubble5.SM_rubble5"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_concrete-rock4.SM_concrete-rock4"),
	};
	const TCHAR* GFloorFires[] = {
		TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_01.NS_FireFloor_01"),
		TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_03.NS_FireFloor_03"),
		TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_05.NS_FireFloor_05"),
	};
	const TCHAR* GPlankFX = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Plank/NS_Impact_Plank_High.NS_Impact_Plank_High");

	// Lumps of the town itself: brick, broken concrete and block (the Post-Apocalyptic pack's rubble, shrunk).
	const TCHAR* GStones[] = {
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_brick1.SM_brick1"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_concrete-rock1.SM_concrete-rock1"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_concrete-rock2.SM_concrete-rock2"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_concrete-rock3.SM_concrete-rock3"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_concrete-rock5.SM_concrete-rock5"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_broken-block1.SM_broken-block1"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_broken-block3.SM_broken-block3"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_brick1.SM_brick1"),
	};
	const TCHAR* GSplinters[] = {
		TEXT("/Game/GunFX/Meshes/Plank_Shards/SM_PlankShard_01.SM_PlankShard_01"),
		TEXT("/Game/GunFX/Meshes/Plank_Shards/SM_PlankShard_02.SM_PlankShard_02"),
		TEXT("/Game/GunFX/Meshes/Plank_Shards/SM_PlankShard_03.SM_PlankShard_03"),
		TEXT("/Game/GunFX/Meshes/Plank_Shards/SM_PlankShard_04.SM_PlankShard_04"),
		TEXT("/Game/GunFX/Meshes/Plank_Shards/SM_PlankShard_05.SM_PlankShard_05"),
	};

	/** The chunks in the air or on the ground, oldest first: past a cap the oldest go. */
	TArray<TWeakObjectPtr<AZSDebrisChunk>> GChunks;
	// The big tank bursts' scorches and crater cores, oldest first (zs.Tank.ScorchCap).
	TArray<TWeakObjectPtr<UDecalComponent>> GBigScorches;
	void KeepScorch(UDecalComponent* D)
	{
		GBigScorches.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& W) { return !W.IsValid(); });
		GBigScorches.Add(D);
		const int32 Cap = FMath::Max(2, CVarTankScorchCap.GetValueOnGameThread());
		while (GBigScorches.Num() > Cap)
		{
			if (UDecalComponent* Old = GBigScorches[0].Get())
			{
				Old->SetFadeOut(0.f, 2.f, false);
			}
			GBigScorches.RemoveAt(0);
		}
	}
	constexpr int32 GMaxChunks = 140;
	// The oldest go first past the cap (and the dead handles with them).
	void TrimChunks()
	{
		GChunks.RemoveAll([](const TWeakObjectPtr<AZSDebrisChunk>& W) { return !W.IsValid(); });
		while (GChunks.Num() > GMaxChunks)
		{
			if (AZSDebrisChunk* Old = GChunks[0].Get())
			{
				Old->Destroy();
			}
			GChunks.RemoveAt(0);
		}
	}
}

void ZSBlast::Explode(UObject* WorldContext, const FVector& At, EKind Kind, const FVector& Normal)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || IsRunningDedicatedServer())
	{
		return;
	}
	const float Size = Kind == EKind::Grenade ? 1.f : (Kind == EKind::Shell ? 1.55f : 2.5f);
	const FVector N = Normal.GetSafeNormal().IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
	const FRotator Facing = FRotationMatrix::MakeFromZ(N).Rotator();
	const float FXScale = FMath::Clamp(CVarBlastFX.GetValueOnGameThread(), 0.f, 3.f);
	// A tank's own blast (the tank the context): its shell's burst made big to look at (zs.Tank.BlastSize, the owner's
	// "three times bigger"), its death's a little (zs.Tank.DeathBlast). Look grows what is seen; Grow (its root) what should
	// grow less - the flash's reach, the stones' speed, the puffs' size. What it hurts is the tank's own (zs.Tank.ShellReach).
	const bool bTankShell = Kind == EKind::Shell && WorldContext && WorldContext->IsA<AZSWarTank>();
	const float Look = Kind == EKind::Grenade || !WorldContext || !WorldContext->IsA<AZSWarTank>() ? 1.f
		: FMath::Clamp((bTankShell ? CVarTankBlastSize : CVarTankDeathBlast).GetValueOnGameThread(), 0.25f, 6.f);
	const float Grow = FMath::Sqrt(Look);
	// How far it is from the camera, 0 (on it) to 1 (six metres and more for a grenade, further for a shell): right
	// beside you a full fireball and its light filled the whole screen white.
	float CamNear = 1.f;
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0))
	{
		CamNear = FMath::Clamp(FVector::Dist(Cam->GetCameraLocation(), At) / (650.f * Size * Grow), 0.f, 1.f);
	}

	// ---- The fireball and its smoke, dirt thrown up, burning bits ----
	if (FXScale > 0.f)
	{
		const int32 Pick = CVarBlastPick.GetValueOnGameThread();
		// (A tank's shell made big: the big explosion grown to the size, zs.Tank.BlastBall 1 - the medium one blown up three
		// times shows its few big sprites; the big one at Look / 2 is as wide - it is about twice the medium one.)
		const bool bBigBall = bTankShell && Look > 1.2f && CVarTankBlastBall.GetValueOnGameThread() != 0;
		const TCHAR* Path = Kind == EKind::Grenade ? GGrenadeFX[Pick >= 0 ? FMath::Min(Pick, int32(UE_ARRAY_COUNT(GGrenadeFX)) - 1) : FMath::RandRange(0, GGrenadeUsed - 1)]
			: (Kind == EKind::Shell && !bBigBall ? GShellFX[FMath::RandRange(0, UE_ARRAY_COUNT(GShellFX) - 1)] : GHeavyFX[FMath::RandRange(0, UE_ARRAY_COUNT(GHeavyFX) - 1)]);
		const float BallScale = (Kind == EKind::Grenade ? 1.f : (Kind == EKind::Shell ? (bBigBall ? 0.375f : 0.75f) : 1.f)) * Look * FXScale * FMath::Lerp(0.55f, 1.f, CamNear);
		if (UNiagaraSystem* Ball = FX(Path))
		{
			// (Not from the pool when its glow is turned down: the pool keeps a component's user parameters, and a tank's death
			// or the ammunition dump would have burst as dim.)
			UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Ball, At, Facing, FVector(BallScale), true, true, bTankShell && Look > 1.2f ? ENCPoolMethod::None : ENCPoolMethod::AutoRelease);
			// The big burst's glow turned down from the pack's own: grown three times its first frames were a flat white
			// disc and a lens streak, not fire (the main session's review, 20 Dec); at a third it peaks hot orange-yellow.
			if (C && bTankShell && Look > 1.2f)
			{
				// (Its flash disc and streak left out - zs.Tank.BlastCut - on this one component, outside the pool.)
				TArray<FString> Cut;
				CVarTankBlastCut.GetValueOnGameThread().ParseIntoArray(Cut, TEXT(","), true);
				for (FString& E : Cut)
				{
					C->SetEmitterEnable(FName(*E.TrimStartAndEnd()), false);
				}
				// (Its user parameter "Emissive", whatever its type: a float, a colour or a vector, scaled.)
				const float Glow = FMath::Max(0.f, CVarTankBlastGlow.GetValueOnGameThread()) * FMath::Lerp(0.5f, 1.f, CamNear);   // (less still close to the camera)
				const FNiagaraUserRedirectionParameterStore& Store = Ball->GetExposedParameters();
				static bool bSaid = false;
				FString Seen;
				for (const FNiagaraVariableWithOffset& V : Store.ReadParameterVariables())
				{
					const FString Name = V.GetName().ToString();
					Seen += Name + TEXT(" ");
					const FNiagaraTypeDefinition& Ty = V.GetType();
					const bool bPlain = Ty == FNiagaraTypeDefinition::GetFloatDef() || Ty == FNiagaraTypeDefinition::GetColorDef() || Ty == FNiagaraTypeDefinition::GetVec3Def();
					const uint8* Data = bPlain ? Store.GetParameterData(V) : nullptr;   // (a data interface or an object has no value here)
					if (!Data || !Name.EndsWith(TEXT("Emissive")))
					{
						continue;
					}
					FString Was;
					if (V.GetType() == FNiagaraTypeDefinition::GetFloatDef())
					{
						float Own;
						FMemory::Memcpy(&Own, Data, sizeof(float));
						C->SetVariableFloat(V.GetName(), Own * Glow);
						Was = FString::SanitizeFloat(Own);
					}
					else if (V.GetType() == FNiagaraTypeDefinition::GetColorDef())
					{
						FLinearColor Own;
						FMemory::Memcpy(&Own, Data, sizeof(FLinearColor));
						C->SetVariableLinearColor(V.GetName(), FLinearColor(Own.R * Glow, Own.G * Glow, Own.B * Glow, Own.A));
						Was = Own.ToString();
					}
					else if (V.GetType() == FNiagaraTypeDefinition::GetVec3Def())
					{
						FVector3f Own;
						FMemory::Memcpy(&Own, Data, sizeof(FVector3f));
						C->SetVariableVec3(V.GetName(), FVector(Own) * Glow);
						Was = Own.ToString();
					}
					if (!bSaid)
					{
						UE_LOG(LogZS, Log, TEXT("Blast: a tank burst's %s (%s) %s x %.2f in %s."), *Name, *V.GetType().GetName(), *Was, Glow, *Ball->GetName());
					}
				}
				if (!bSaid)
				{
					bSaid = true;
					UE_LOG(LogZS, Log, TEXT("Blast: %s's user parameters: %s"), *Ball->GetName(), *Seen);
					FString Emitters;
					for (const FNiagaraEmitterHandle& E : Ball->GetEmitterHandles())
					{
						Emitters += E.GetName().ToString() + TEXT(" ");
					}
					UE_LOG(LogZS, Log, TEXT("Blast: the big tank burst leaves out its emitters \"%s\" (zs.Tank.BlastCut) of: %s"), *CVarTankBlastCut.GetValueOnGameThread(), *Emitters);
				}
			}
		}
		if (UNiagaraSystem* Dirt = FX(GDirtFX))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Dirt, At, Facing, FVector(2.2f * Size * Look * FXScale * FMath::Lerp(0.5f, 1.f, CamNear)), true, true,
				ENCPoolMethod::AutoRelease);
		}
		// (Burning bits only for the big ones: up close their long spark streaks filled the screen.)
		if (UNiagaraSystem* Bits = Kind == EKind::Heavy || (bTankShell && Look > 1.2f) ? FX(GDebrisFX) : nullptr)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Bits, At, Facing, FVector(0.3f * Grow * FXScale), true, true, ENCPoolMethod::AutoRelease);
		}
	}

	// ---- The flash ----
	if (const float Flash = CVarBlastFlash.GetValueOnGameThread(); Flash > 0.f)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZSBlastLight* L = World->SpawnActor<AZSBlastLight>(AZSBlastLight::StaticClass(), At + N * 120.f, FRotator::ZeroRotator, P))
		{
			// (Against a rifle's flash of 24 cd and a burning house's 100-300: bright, but not the 18,000 it was, which lit
			// the whole street and the smoke white from twenty metres. A big tank burst: brighter, further, longer.)
			// (The big tank burst: its light no brighter than before - three times it, with the glow, was the white disc -
			// but reaching further and redder; zs.Tank.BlastLight.)
			const bool bBigTank = bTankShell && Look > 1.2f;
			const float Bright = bBigTank ? FMath::Max(0.f, CVarTankBlastLight.GetValueOnGameThread()) : Look;
			L->Flash(1400.f * Size * Size * Bright * Flash * ZSMapLightScale(World) * FMath::Lerp(0.25f, 1.f, CamNear * CamNear), (700.f + 900.f * Size) * Grow,
				(0.2f + 0.1f * Size) * Grow, bBigTank ? FLinearColor(1.f, 0.42f, 0.14f) : FLinearColor(1.f, 0.56f, 0.26f));
		}
	}

	// ---- The scorch, if it went off on (or near) the ground ----
	if (const float Scorch = CVarBlastScorch.GetValueOnGameThread(); Scorch > 0.f)
	{
		FHitResult Ground;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSBlastScorch), false);
		if (World->LineTraceSingleByChannel(Ground, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 160.f), ECC_Visibility, Q) && StaysPut(Ground))
		{
			if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, GScorch, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				// (A big tank burst: a scorch nearly twice as wide, kept longer, and a crater's black core in it.)
				const float Wide = 1.f + (Look - 1.f) * 0.45f;
				const float R = (150.f + 110.f * Size) * Scorch * Wide * FMath::FRandRange(0.85f, 1.15f);
				const FRotator Down = FRotationMatrix::MakeFromX(-Ground.ImpactNormal).Rotator() + FRotator(0.f, 0.f, FMath::FRandRange(0.f, 360.f));
				if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(World, Mat, FVector(80.f * Wide, R, R), Ground.ImpactPoint, Down, 0.f))
				{
					D->SetFadeOut((55.f + 10.f * Size) * Wide, 15.f, true);
					D->SetFadeScreenSize(0.002f);
					D->SortOrder = 2;
					if (Look > 1.2f)
					{
						KeepScorch(D);
					}
				}
				if (Look > 1.2f)
				{
					const float RC = R * FMath::FRandRange(0.38f, 0.48f);
					const FRotator Core = FRotationMatrix::MakeFromX(-Ground.ImpactNormal).Rotator() + FRotator(0.f, 0.f, FMath::FRandRange(0.f, 360.f));
					if (UDecalComponent* C = UGameplayStatics::SpawnDecalAtLocation(World, Mat, FVector(110.f, RC, RC * FMath::FRandRange(0.8f, 1.f)), Ground.ImpactPoint, Core, 0.f))
					{
						if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance())
						{
							MID->SetScalarParameterValue(TEXT("Darkness"), 1.f);
							MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
						}
						// (The black core goes in about a minute, the scorch round it stays: about 200 decals were left by a long battle.)
						C->SetFadeOut(45.f, 15.f, true);
						C->SetFadeScreenSize(0.002f);
						C->SortOrder = 3;
						KeepScorch(C);
					}
				}
			}
		}
	}

	// ---- The aftermath (the reference footage: small fires left burning where it went off, a brown haze that hangs
	// for several seconds) ----
	if (const float After = CVarBlastAfter.GetValueOnGameThread(); After > 0.f)
	{
		// Fires: on open ground, not every grenade; a shell leaves one or two, a heavy blast two or three.
		const int32 Fires = Kind == EKind::Grenade ? (FMath::FRand() < 0.35f * After ? 1 : 0)
			: FMath::RoundToInt32((Kind == EKind::Shell ? FMath::FRandRange(0.8f, 2.4f) : FMath::FRandRange(2.f, 3.6f)) * FMath::Min(After, 1.5f) * (1.f + (Look - 1.f) * 0.35f));
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSBlastFire), false);
		for (int32 i = 0; i < Fires && AZSBlastFire::Alive < 24; ++i)
		{
			const FVector2D Off = FVector2D(FMath::VRand()).GetSafeNormal() * FMath::FRandRange(40.f, 160.f * Size * Grow);
			const FVector Try = At + FVector(Off.X, Off.Y, 0.f);
			FHitResult G;
			if (World->LineTraceSingleByChannel(G, Try + FVector(0.f, 0.f, 120.f), Try - FVector(0.f, 0.f, 220.f), ECC_Visibility, Q) && G.ImpactNormal.Z > 0.7f
				&& StaysPut(G))
			{
				FActorSpawnParameters P;
				P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AZSBlastFire* F = World->SpawnActor<AZSBlastFire>(AZSBlastFire::StaticClass(), G.ImpactPoint, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), P))
				{
					F->Light(FMath::FRandRange(0.6f, 1.f) * (Kind == EKind::Heavy ? 1.3f : 1.f), FMath::FRandRange(20.f, 42.f) * (Kind == EKind::Grenade ? 0.6f : 1.f));
				}
			}
		}
		// The dust: a few big slow puffs, brown-grey, low over the ground, drifting off and thinning out.
		if (UZSBloodSubsystem* Dust = World->GetSubsystem<UZSBloodSubsystem>())
		{
			const int32 Puffs = FMath::RoundToInt32((Kind == EKind::Grenade ? 3 : (Kind == EKind::Shell ? 5 : 8)) * Grow);
			const FVector Drift = FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 0.f);
			for (int32 i = 0; i < Puffs; ++i)
			{
				const FVector2D O = FVector2D(FMath::VRand()) * FMath::FRandRange(0.f, 220.f * Size * Grow);
				const float Grey = FMath::FRandRange(0.11f, 0.17f);
				Dust->SpawnSmoke(At + FVector(O.X, O.Y, FMath::FRandRange(60.f, 160.f) * Size * Grow), Drift + FVector(0.f, 0.f, FMath::FRandRange(15.f, 45.f)),
					FMath::FRandRange(120.f, 200.f) * Size * Grow, FMath::FRandRange(380.f, 560.f) * Size * Grow, FMath::FRandRange(5.f, 8.f) * FMath::Min(Grow, 1.4f),
					FLinearColor(Grey * 1.15f, Grey, Grey * 0.85f), FMath::FRandRange(0.22f, 0.34f) * FMath::Min(After, 1.f));
			}
			// A big tank burst: a column of dark smoke climbing out of it, leaning off with the wind, that hangs for a while.
			if (Look > 1.2f)
			{
				const int32 Column = FMath::RoundToInt32(2.f * Look);
				for (int32 i = 0; i < Column; ++i)
				{
					const float U = float(i) / FMath::Max(1, Column - 1);
					const float Dark = FMath::FRandRange(0.05f, 0.09f);
					const FVector2D O = FVector2D(FMath::VRand()) * FMath::FRandRange(0.f, 120.f * Grow);
					Dust->SpawnSmoke(At + FVector(O.X, O.Y, FMath::Lerp(120.f, 520.f, U) * Grow), Drift * 1.5f + FVector(0.f, 0.f, FMath::FRandRange(90.f, 160.f) * FMath::Lerp(1.f, 0.6f, U)),
						FMath::FRandRange(160.f, 240.f) * Grow, FMath::FRandRange(620.f, 900.f) * Grow, FMath::FRandRange(6.f, 9.f),
						FLinearColor(Dark * 1.05f, Dark, Dark * 0.95f), FMath::FRandRange(0.32f, 0.46f) * FMath::Min(After, 1.f));
				}
			}
		}
	}

	// ---- Stones thrown out ----
	if (const float ChunkScale = CVarBlastChunks.GetValueOnGameThread(); ChunkScale > 0.f)
	{
		const int32 Count = FMath::RoundToInt32((Kind == EKind::Grenade ? 8.f : (Kind == EKind::Shell ? 11.f : 18.f)) * ChunkScale * Grow);
		Chunks(World, At + N * 25.f, N, Count, 750.f * FMath::Sqrt(Size * Grow), 5.f * Size * Grow, 13.f * Size * Grow);
	}

	// ---- What it knocks about: loose props, and anything else lying loose (thrown stones, dropped things) ----
	const float Reach = 650.f * Size * Grow;
	TArray<FOverlapResult> Near;
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_PhysicsBody);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Near, At, FQuat::Identity, Types, FCollisionShape::MakeSphere(Reach));
	TSet<AActor*> Pushed;
	for (const FOverlapResult& O : Near)
	{
		AActor* A = O.GetActor();
		if (!A || Pushed.Contains(A) || Cast<APawn>(A))
		{
			continue;
		}
		if (AZSLooseProp* Prop = Cast<AZSLooseProp>(A))
		{
			Pushed.Add(A);
			Prop->Blast(At, Reach, Size);
			continue;
		}
		UPrimitiveComponent* C = O.GetComponent();
		if (C && C->IsSimulatingPhysics() && !Cast<USkeletalMeshComponent>(C))   // (not the dead: nobody thrown into the air)
		{
			Pushed.Add(A);
			C->AddRadialImpulse(At, Reach, 520.f * Size, ERadialImpulseFalloff::RIF_Linear, true);
		}
	}

	// ---- Whoever is near feels it ----
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
	{
		const float D = FVector::Dist(Me->GetActorLocation(), At);
		// (A big tank burst is felt further off, not harder: the owner wants little camera motion.)
		const float Feel = Size * FMath::Square(FMath::Clamp(1.f - D / (2600.f * Size * Grow), 0.f, 1.f)) * CVarBlastShake.GetValueOnGameThread();
		if (Feel > 0.02f)
		{
			Me->AddSuppression(FMath::Min(0.85f, 0.55f * Feel));
		}
	}
	UE_LOG(LogZS, Verbose, TEXT("Blast: %s at %s."), Kind == EKind::Grenade ? TEXT("grenade") : (Kind == EKind::Shell ? TEXT("shell") : TEXT("heavy")), *At.ToCompactString());
}

void ZSBlast::Chunks(UWorld* World, const FVector& At, const FVector& Normal, int32 Count, float Speed, float MinSize, float MaxSize, bool bWood)
{
	if (!World || Count <= 0)
	{
		return;
	}
	const FVector N = Normal.GetSafeNormal().IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, bWood ? GSplinters[FMath::RandRange(0, UE_ARRAY_COUNT(GSplinters) - 1)] : GStones[FMath::RandRange(0, UE_ARRAY_COUNT(GStones) - 1)],
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M)
		{
			continue;
		}
		// Out along the normal, spread wide, and up: most low and fast, a few lobbed high.
		const FVector Spread = FMath::VRand();
		FVector Dir = (N * 0.9f + Spread * 0.75f + FVector(0.f, 0.f, FMath::FRandRange(0.15f, 0.9f))).GetSafeNormal();
		if (FVector::DotProduct(Dir, N) < 0.05f)
		{
			Dir = (Dir + N * 0.6f).GetSafeNormal();
		}
		const FVector V = Dir * Speed * FMath::FRandRange(0.45f, 1.15f);
		const FVector Spin = FMath::VRand() * FMath::FRandRange(200.f, 900.f);
		if (AZSDebrisChunk* C = World->SpawnActor<AZSDebrisChunk>(AZSDebrisChunk::StaticClass(), At + Spread * 15.f, FMath::VRand().Rotation(), P))
		{
			C->Setup(M, FMath::FRandRange(MinSize, MaxSize), V, Spin);
			GChunks.Add(C);
		}
	}
	TrimChunks();
}

void ZSBlast::Preload(TArray<TObjectPtr<UObject>>& Out)
{
	TArray<const TCHAR*> Paths;
	for (int32 i = 0; i < GGrenadeUsed; ++i) { Paths.Add(GGrenadeFX[i]); }
	Paths.Append(GShellFX, UE_ARRAY_COUNT(GShellFX));
	Paths.Append(GHeavyFX, UE_ARRAY_COUNT(GHeavyFX));
	Paths.Append(GStones, UE_ARRAY_COUNT(GStones));
	Paths.Append(GSplinters, UE_ARRAY_COUNT(GSplinters));
	Paths.Append(GPiles, UE_ARRAY_COUNT(GPiles));
	Paths.Append(GFloorFires, UE_ARRAY_COUNT(GFloorFires));
	Paths.Add(GDirtFX);
	Paths.Add(GDebrisFX);
	Paths.Add(GScorch);
	Paths.Add(GPlankFX);
	Paths.Add(TEXT("/Game/ZS/Materials/M_ZS_RubbleWorld.M_ZS_RubbleWorld"));
	for (const TCHAR* P : Paths)
	{
		if (UObject* O = LoadObject<UObject>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Out.AddUnique(O);
		}
	}
}

void ZSBlast::KitRubble(UMeshComponent* Mesh)
{
	const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Mesh);
	const UStaticMesh* SM = SMC ? SMC->GetStaticMesh() : nullptr;
	if (!SM || CVarRubbleMat.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FString Path = SM->GetPathName();
	if (!Path.Contains(TEXT("/PostApocalypticPack/Models/Rubble/")))
	{
		return;
	}
	// 1: our world-projected brick and concrete (M_ZS_RubbleWorld, Tools/Import/create_rubble_material.py): it ignores the
	// pieces' UVs, which the kit's materials (2) were not laid out for - stretched, or one flat pale colour.
	static TWeakObjectPtr<UMaterialInterface> GRubbleWorld;
	if (CVarRubbleMat.GetValueOnGameThread() == 1)
	{
		if (!GRubbleWorld.IsValid())
		{
			GRubbleWorld = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_RubbleWorld.M_ZS_RubbleWorld"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (UMaterialInterface* M = GRubbleWorld.Get())
		{
			for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			{
				Mesh->SetMaterial(i, M);
			}
			return;
		}
	}
	// (2, or without ours: brick and plaster rubble for the lumps and heaps; the damaged brick wall for the broken wall
	// pieces and pillars.)
	const bool bWall = Path.Contains(TEXT("broken-wall")) || Path.Contains(TEXT("pillar")) || Path.Contains(TEXT("pilar"));
	static TWeakObjectPtr<UMaterialInterface> GRubble, GWall;
	TWeakObjectPtr<UMaterialInterface>& Slot = bWall ? GWall : GRubble;
	if (!Slot.IsValid())
	{
		Slot = LoadObject<UMaterialInterface>(nullptr, bWall ? TEXT("/Game/worldwartwo/Materials/KB3D_WWT_BrickwallDamaged.KB3D_WWT_BrickwallDamaged")
			: TEXT("/Game/worldwartwo/Materials/KB3D_WWT_RubblesA.KB3D_WWT_RubblesA"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (UMaterialInterface* M = Slot.Get())
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
		{
			Mesh->SetMaterial(i, M);
		}
	}
}

void ZSBlast::BreakWall(UWorld* World, const FVector& At, const FVector& Normal, float Power)
{
	const float Amount = FMath::Clamp(CVarBlastBreach.GetValueOnGameThread(), 0.f, 3.f) * FMath::Clamp(Power, 0.2f, 3.f);
	if (!World || Amount <= 0.f || IsRunningDedicatedServer())
	{
		return;
	}
	// The wall's face, flat (a shell into a sill or a cornice still breaks the front, not the sky).
	FVector N = FVector(Normal.X, Normal.Y, 0.f).GetSafeNormal();
	if (N.IsNearlyZero())
	{
		return;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSBreakWall), false);

	// ---- The breach: blackened, ragged, round where it struck (a decal into the wall; it stays a few minutes) ----
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, GScorch, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const float R = 150.f * FMath::Sqrt(Amount) * FMath::FRandRange(0.85f, 1.2f);
		const FRotator Into = FRotationMatrix::MakeFromX(-N).Rotator() + FRotator(0.f, 0.f, FMath::FRandRange(0.f, 360.f));
		if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(World, Mat, FVector(90.f, R, R), At, Into, 0.f))
		{
			D->SetFadeOut(240.f, 30.f, true);
			D->SetFadeScreenSize(0.001f);
			D->SortOrder = 3;
		}
	}

	// ---- Slabs of it: big pieces pushed out a little and dropping to the street, smaller ones after them ----
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Along = FVector::CrossProduct(N, FVector::UpVector);
		const int32 Slabs = FMath::RoundToInt32(FMath::FRandRange(5.f, 8.f) * Amount);
		for (int32 i = 0; i < Slabs; ++i)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, GStones[FMath::RandRange(1, 6)], nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M)
			{
				continue;
			}
			const FVector From = At + N * 45.f + Along * FMath::FRandRange(-110.f, 110.f) + FVector(0.f, 0.f, FMath::FRandRange(-90.f, 110.f));
			const FVector V = N * FMath::FRandRange(120.f, 520.f) + Along * FMath::FRandRange(-160.f, 160.f) + FVector(0.f, 0.f, FMath::FRandRange(-80.f, 240.f));
			if (AZSDebrisChunk* C = World->SpawnActor<AZSDebrisChunk>(AZSDebrisChunk::StaticClass(), From, FMath::VRand().Rotation(), P))
			{
				const bool bBig = i < Slabs / 2;
				C->Setup(M, bBig ? FMath::FRandRange(34.f, 62.f) : FMath::FRandRange(14.f, 28.f), V, FMath::VRand() * FMath::FRandRange(60.f, 320.f));
				GChunks.Add(C);
			}
		}
		TrimChunks();
	}

	// ---- The dust: a cloud blown out of the breach, then a curtain of it sliding down the front to the street ----
	FHitResult Foot;
	const bool bFoot = World->LineTraceSingleByChannel(Foot, At + N * 160.f, At + N * 160.f - FVector(0.f, 0.f, 2600.f), ECC_Visibility, Q);
	const float Drop = bFoot ? FMath::Max(0.f, At.Z - Foot.ImpactPoint.Z) : 600.f;
	if (UZSBloodSubsystem* Dust = World->GetSubsystem<UZSBloodSubsystem>())
	{
		const int32 Puffs = FMath::RoundToInt32(7.f * FMath::Min(Amount, 2.f));
		for (int32 i = 0; i < Puffs; ++i)
		{
			const float T = float(i) / FMath::Max(1, Puffs - 1);
			const FVector Where = At + N * FMath::FRandRange(50.f, 140.f) - FVector(0.f, 0.f, Drop * T * 0.9f) + FMath::VRand() * 50.f;
			const float Grey = FMath::FRandRange(0.16f, 0.24f);
			Dust->SpawnSmoke(Where, N * FMath::FRandRange(20.f, 60.f) + FVector(0.f, 0.f, -FMath::FRandRange(25.f, 70.f) * (1.f - T)),
				FMath::FRandRange(140.f, 220.f), FMath::FRandRange(420.f, 640.f), FMath::FRandRange(6.f, 10.f),
				FLinearColor(Grey * 1.12f, Grey, Grey * 0.86f), FMath::FRandRange(0.26f, 0.38f));
		}
	}

	// ---- What is left: a heap of the wall at its foot, in the street (it stays; past a cap the oldest go) ----
	if (bFoot && Foot.ImpactNormal.Z > 0.6f && Drop < 1800.f && StaysPut(Foot))
	{
		static TArray<TWeakObjectPtr<AActor>> GHeaps;
		const int32 Lumps = Amount >= 1.f ? 2 : 1;
		for (int32 i = 0; i < Lumps; ++i)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, GPiles[FMath::RandRange(0, UE_ARRAY_COUNT(GPiles) - 1)], nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M)
			{
				continue;
			}
			// (Sized by the mesh's own bounds: about a metre and a half across for a shell, a man's knee high.)
			const float Want = FMath::FRandRange(130.f, 190.f) * FMath::Sqrt(Amount) * (i == 0 ? 1.f : 0.6f);
			const float S = Want / FMath::Max(1.f, M->GetBoundingBox().GetSize().GetMax());
			const FVector Along = FVector::CrossProduct(N, FVector::UpVector) * FMath::FRandRange(-90.f, 90.f);
			const FVector Where = Foot.ImpactPoint - N * 60.f + Along - FVector(0.f, 0.f, M->GetBoundingBox().Min.Z * S * 0.6f);
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* H = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Where, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), P))
			{
				H->SetMobility(EComponentMobility::Movable);
				UStaticMeshComponent* C = H->GetStaticMeshComponent();
				C->SetStaticMesh(M);
				KitRubble(C);
				C->SetWorldScale3D(FVector(S, S, S * FMath::FRandRange(0.5f, 0.75f)));
				// (To look at only: a heap that blocked men and the tanks would strand the squad's paths mid-fight.)
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetCanEverAffectNavigation(false);
				C->SetCastShadow(true);
				GHeaps.Add(H);
			}
		}
		GHeaps.RemoveAll([](const TWeakObjectPtr<AActor>& W) { return !W.IsValid(); });
		while (GHeaps.Num() > 48)
		{
			if (AActor* Old = GHeaps[0].Get())
			{
				Old->Destroy();
			}
			GHeaps.RemoveAt(0);
		}
	}
	UE_LOG(LogZS, Verbose, TEXT("Blast: the wall breaks at %s (drop %.0f)."), *At.ToCompactString(), Drop);
}

// ---- The flash -------------------------------------------------------------------------------------------------

AZSBlastLight::AZSBlastLight()
{
	PrimaryActorTick.bCanEverTick = true;
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	RootComponent = Light;
	Light->SetCastShadows(false);   // (local lights stay shadowless: the 4090's hangs)
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetVolumetricScatteringIntensity(0.35f);   // (the smoke and haze glow, not blaze)
	Light->bAffectsWorld = true;
	SetCanBeDamaged(false);
}

void AZSBlastLight::Flash(float Intensity, float Radius, float Duration, const FLinearColor& Colour)
{
	Peak = Intensity;
	Life = FMath::Max(0.05f, Duration);
	Age = 0.f;
	Light->SetAttenuationRadius(Radius);
	Light->SetLightColor(Colour);
	Light->SetIntensity(Intensity);
	SetLifeSpan(Life + 0.2f);
}

void AZSBlastLight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// (Up at once, then away fast: a flash, not a lamp.)
	const float T = FMath::Clamp(Age / Life, 0.f, 1.f);
	Light->SetIntensity(Peak * FMath::Square(1.f - T));
	Light->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.62f, 0.3f), FLinearColor(1.f, 0.48f, 0.2f), T));
}

// ---- A fire left burning ---------------------------------------------------------------------------------------

int32 AZSBlastFire::Alive = 0;

AZSBlastFire::AZSBlastFire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetCastShadows(false);   // (local lights stay shadowless)
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.f);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetLightColor(FLinearColor(1.f, 0.46f, 0.15f));
	Glow->SetVolumetricScatteringIntensity(0.5f);
	SetCanBeDamaged(false);
}

void AZSBlastFire::Light(float Size, float Burn)
{
	++Alive;
	Life = Burn;
	Seed = FMath::FRandRange(0.f, 100.f);
	// (Like the town's own ground fires, which burn at 90 cd a size: a little brighter at first.)
	Peak = 85.f * Size * ZSMapLightScale(GetWorld());
	Glow->SetAttenuationRadius(500.f + 500.f * Size);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 50.f * Size));
	if (UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, GFloorFires[FMath::RandRange(0, UE_ARRAY_COUNT(GFloorFires) - 1)], nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		// (The town's own ground fires burn at 0.6-2.2: these are the small ones.)
		Flame = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			FVector(0.55f * Size), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None);
	}
	SetLifeSpan(Life + 6.f);
}

void AZSBlastFire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Catches over a second, burns, dies down over its last third, then the flames are let go (they finish on their own).
	const float Up = FMath::Clamp(Age / 1.f, 0.f, 1.f);
	const float Down = FMath::Clamp((Life - Age) / (Life * 0.35f), 0.f, 1.f);
	const float T = Age + Seed;
	const float Flicker = 0.78f + 0.22f * FMath::Sin(T * 11.3f) * FMath::Sin(T * 6.7f + 1.3f);
	// (Right over it the ground was a white sheet: the eye that near to a small fire sees the fire, not a floodlight.)
	float Near = 1.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Near = FMath::Lerp(0.08f, 1.f, FMath::SmoothStep(120.f, 550.f, float(FVector::Dist(Cam->GetCameraLocation(), Glow->GetComponentLocation()))));
	}
	Glow->SetIntensity(Peak * Up * Down * Flicker * Near);
	if (!bOut && Age > Life)
	{
		bOut = true;
		if (Flame) { Flame->Deactivate(); }
	}
}

void AZSBlastFire::EndPlay(const EEndPlayReason::Type Reason)
{
	Alive = FMath::Max(0, Alive - 1);
	Super::EndPlay(Reason);
}

// ---- A thrown stone --------------------------------------------------------------------------------------------

AZSDebrisChunk::AZSDebrisChunk()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);   // (not into the dead, nor the crates)
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);   // (a stone in the street does not stop rounds)
	Body->SetGenerateOverlapEvents(false);
	// Never part of the navmesh: every stone thrown in and out of it rebuilt the street's nav tiles (half the game
	// thread in a tank fight).
	Body->SetCanEverAffectNavigation(false);
	Body->BodyInstance.bUseCCD = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetGenerateOverlapEvents(false);
	SetCanBeDamaged(false);
}

void AZSDebrisChunk::Setup(UStaticMesh* InMesh, float Size, const FVector& Velocity, const FVector& Spin)
{
	Mesh->SetStaticMesh(InMesh);
	ZSBlast::KitRubble(Mesh);
	const FBox B = InMesh->GetBoundingBox();
	const float Big = FMath::Max(1.f, B.GetSize().GetMax());
	const float S = Size / Big;
	BaseScale = FVector(S) * FVector(FMath::FRandRange(0.8f, 1.2f), FMath::FRandRange(0.8f, 1.2f), FMath::FRandRange(0.55f, 1.f));
	Mesh->SetRelativeScale3D(BaseScale);
	Mesh->SetRelativeLocation(-B.GetCenter() * BaseScale);
	Body->SetSphereRadius(FMath::Max(2.5f, Size * 0.32f));
	Body->SetSimulatePhysics(true);
	Body->SetMassOverrideInKg(NAME_None, FMath::Clamp(Size * 0.12f, 0.2f, 6.f));
	Body->SetLinearDamping(0.25f);
	Body->SetAngularDamping(1.2f);
	Body->SetPhysicsLinearVelocity(Velocity);
	Body->SetPhysicsAngularVelocityInDegrees(Spin);
	SetLifeSpan(FMath::FRandRange(24.f, 34.f));
}

void AZSDebrisChunk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The last second and a half: settles into the ground (shrinks away), not a pop.
	const float Left = GetLifeSpan();
	if (Left > 0.f && Left < 1.5f)
	{
		Mesh->SetRelativeScale3D(BaseScale * FMath::Max(0.02f, Left / 1.5f));
	}
	// Fallen through the world: gone.
	if (GetActorLocation().Z < -20000.f)
	{
		Destroy();
	}
}

// ---- A loose crate, box or barrel ------------------------------------------------------------------------------

AZSLooseProp::AZSLooseProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetCollisionProfileName(TEXT("PhysicsActor"));
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->BodyInstance.bGenerateWakeEvents = true;
	Box->OnComponentWake.AddDynamic(this, &AZSLooseProp::OnBoxWake);
	Box->OnComponentSleep.AddDynamic(this, &AZSLooseProp::OnBoxSleep);
	Box->SetMobility(EComponentMobility::Movable);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
	SetCanBeDamaged(true);
}

void AZSLooseProp::Setup(UStaticMesh* InMesh, float Scale, bool bInWood)
{
	bWood = bInWood;
	Mesh->SetStaticMesh(InMesh);
	const FBox B = InMesh->GetBoundingBox();
	const FVector Ext = B.GetExtent() * Scale;
	Box->SetBoxExtent(FVector(FMath::Max(Ext.X, 4.f), FMath::Max(Ext.Y, 4.f), FMath::Max(Ext.Z, 4.f)));
	Mesh->SetRelativeScale3D(FVector(Scale));
	Mesh->SetRelativeLocation(-B.GetCenter() * Scale);
	const float Volume = 8.f * Ext.X * Ext.Y * Ext.Z / 1.0e6f;   // (m^3)
	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, FMath::Clamp(Volume * (bWood ? 260.f : 420.f), 6.f, 160.f));
	Box->SetLinearDamping(0.1f);
	Box->SetAngularDamping(0.4f);
	Box->PutRigidBodyToSleep();
	Health = bWood ? 90.f : 1.e6f;
}

void AZSLooseProp::Blast(const FVector& From, float Reach, float Power)
{
	if (bBroken)
	{
		return;
	}
	const float D = FVector::Dist(GetActorLocation(), From);
	const float Near = FMath::Clamp(1.f - D / FMath::Max(Reach, 1.f), 0.f, 1.f);
	if (bWood && Near > 0.62f - 0.08f * Power)
	{
		Break(From);
		return;
	}
	// Shoved along the ground and a little up, tumbling.
	const FVector Away = ((GetActorLocation() - From).GetSafeNormal2D() + FVector(0.f, 0.f, 0.35f)).GetSafeNormal();
	Box->AddImpulse(Away * 900.f * Near * Power, NAME_None, true);
	Box->AddAngularImpulseInDegrees(FMath::VRand() * 400.f * Near * Power, NAME_None, true);
}

float AZSLooseProp::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bBroken || Damage <= 0.f)
	{
		return 0.f;
	}
	FVector Dir = FVector::ZeroVector, Point = GetActorLocation();
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		Dir = P.ShotDirection;
		Point = P.HitInfo.ImpactPoint.IsNearlyZero() ? Point : FVector(P.HitInfo.ImpactPoint);
	}
	// A round knocks it a little; enough of them break a wooden one.
	if (!Dir.IsNearlyZero())
	{
		Box->AddImpulseAtLocation(Dir.GetSafeNormal() * FMath::Min(Damage, 60.f) * 22.f, Point);
	}
	Health -= Damage;
	if (bWood && Health <= 0.f)
	{
		Break(Point - Dir.GetSafeNormal() * 50.f);
	}
	return Damage;
}

void AZSLooseProp::OnBoxWake(UPrimitiveComponent* WakingComponent, FName BoneName)
{
	Box->SetCanEverAffectNavigation(false);
}

void AZSLooseProp::OnBoxSleep(UPrimitiveComponent* SleepingComponent, FName BoneName)
{
	if (!bBroken)
	{
		Box->SetCanEverAffectNavigation(true);
	}
}

void AZSLooseProp::Break(const FVector& From)
{
	bBroken = true;
	const FVector C = GetActorLocation();
	const float Size = Box->GetScaledBoxExtent().GetMax();
	const FVector Out = ((C - From).GetSafeNormal() + FVector(0.f, 0.f, 0.6f)).GetSafeNormal();
	ZSBlast::Chunks(GetWorld(), C, Out, FMath::Clamp(FMath::RoundToInt32(Size / 6.f), 6, 14), 520.f, 14.f, 38.f, true);
	if (UNiagaraSystem* Dust = FX(GPlankFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, C, Out.Rotation(), FVector(1.6f), true, true, ENCPoolMethod::AutoRelease);
	}
	Destroy();
}
