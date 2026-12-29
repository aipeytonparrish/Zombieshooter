#include "War/ZSWarPreload.h"
#include "Zombieshooter.h"
#include "War/ZSWarMarket.h"
#include "Core/ZSCharacterCatalog.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "NiagaraSystem.h"
#include "Algo/Sort.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Animation/AnimSequence.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectHash.h"

static TAutoConsoleVariable<int32> CVarZSWarPreload(TEXT("zs.War.Preload"), 1,
	TEXT("1947 (QA round 5): load the mission's loot, blood and bodies in the background as the level opens (1), instead of each on the frame it is first wanted (0: the old way - a 0.5 s freeze at the first blood and at the Commander's rifle case)."));

namespace ZSWarPreload
{
	TSharedPtr<FStreamableHandle> Start(bool bLeader)
	{
		if (CVarZSWarPreload.GetValueOnGameThread() == 0)
		{
			UE_LOG(LogZS, Log, TEXT("War preload: off (zs.War.Preload 0)."));
			return nullptr;
		}
		TArray<FSoftObjectPath> Paths;
		int32 Missing = 0;
		auto Add = [&Paths, &Missing](const FString& Path)
		{
			// (Only what is on this PC: a pack that is not installed is skipped quietly, as the loads it stands in for do.)
			const FSoftObjectPath P(Path);
			if (P.IsNull() || !FPackageName::DoesPackageExist(P.GetLongPackageName()))
			{
				++Missing;
				return;
			}
			Paths.AddUnique(P);
		};

		// The loot on the ground (AZSWarLoot::BeginPlay).
		int32 Loot = 0;
		for (const ZSWarMarket::FLoot& E : ZSWarMarket::LootTable())
		{
			if (E.Mesh)
			{
				Add(E.Mesh);
				++Loot;
			}
		}
		Add(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		Add(TEXT("/Engine/BasicShapes/Cube.Cube"));
		Add(TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"));

		// The mission's blood (UZSBloodSubsystem::EnsureRich and PackBlood, at the first blood).
		const int32 BloodFrom = Paths.Num();
		for (int32 i = 1; i <= 20; ++i)
		{
			const FString N = (i == 15 || i == 16) ? FString::Printf(TEXT("M_Blood_%d"), i) : FString::Printf(TEXT("M_blood_%d"), i);
			Add(FString::Printf(TEXT("/Game/blooddecals/%s.%s"), *N, *N));
		}
		for (const TCHAR* N : { TEXT("MI_ZS_BloodSplat"), TEXT("MI_ZS_BloodPool"), TEXT("M_ZS_BloodOverlay") })
		{
			Add(FString::Printf(TEXT("/Game/ZS/Materials/%s.%s"), N, N));
		}
		for (int32 i = 1; i <= 4; ++i)
		{
			const FString N = FString::Printf(TEXT("MI_BloodPuddle_%02d"), i);
			Add(FString::Printf(TEXT("/Game/RealisticBlood/_Commons/Materials/Decals/Puddles/%s.%s"), *N, *N));
		}
		for (int32 i = 1; i <= 6; ++i)
		{
			const FString N = FString::Printf(TEXT("MI_BloodSplatterDecal_%02d"), i);
			Add(FString::Printf(TEXT("/Game/RealisticBlood/_Commons/Materials/Decals/Splatter/%s.%s"), *N, *N));
		}
		for (const TCHAR* N : { TEXT("NS_BulletHit_Low"), TEXT("NS_BulletHit_Med"), TEXT("NS_BulletHit_High") })
		{
			Add(FString::Printf(TEXT("/Game/RealisticBlood/Hit/Niagara/%s.%s"), N, N));
		}
		for (const TCHAR* N : { TEXT("NS_BloodBurst_Low"), TEXT("NS_BloodBurst_Med") })
		{
			Add(FString::Printf(TEXT("/Game/RealisticBlood/Burst/Niagara/%s.%s"), N, N));
		}
		const int32 Blood = Paths.Num() - BloodFrom;

		// The 1947 soldiers' bodies (ours and theirs, by tier), and the Dread Commander's in Berlin.
		const int32 BodiesFrom = Paths.Num();
		const TArray<ZSCharacterCatalog::FBody>& Bodies = ZSCharacterCatalog::Bodies();
		for (int32 i = 0; i < Bodies.Num(); ++i)
		{
			const FString Mesh = Bodies[i].Mesh ? Bodies[i].Mesh : TEXT("");
			const bool bLeaderBody = i == ZSCharacterCatalog::WarLeaderBody;
			if ((Mesh.Contains(TEXT("/SK_ZS_US_")) || Mesh.Contains(TEXT("/SK_ZS_DE_"))) && (!bLeaderBody || bLeader))
			{
				Add(Mesh);
			}
		}
		if (bLeader)
		{
			// (His moves, as UZSLeaderAnimInstance::LoadClips loads them when he comes onto the square.)
			for (const TCHAR* N : { TEXT("Idle4"), TEXT("Idle"), TEXT("WalkFwdLoop"), TEXT("RunFwdLoop"), TEXT("Fists_Punch_R"), TEXT("Fists_Punch_Move_R"),
				TEXT("Idle_Hit_Strong_Left"), TEXT("Idle_Hit_Strong_Right") })
			{
				Add(FString::Printf(TEXT("/Game/MovementAnimsetPro/Animations/InPlace/%s.%s"), N, N));
			}
		}
		for (const TCHAR* N : { TEXT("HeadBack"), TEXT("HeadFwd"), TEXT("ChestBack"), TEXT("GutFold"), TEXT("LegL"), TEXT("LegR"), TEXT("ShoulderL"), TEXT("ShoulderR"), TEXT("BackArch"), TEXT("RunTumble"), TEXT("KneelSlump"), TEXT("SideL"), TEXT("SideR") })
		{
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Animations/Deaths_r6/A_ZS_D6_%s.A_ZS_D6_%s"), N, N));   // (deaths-r6: the hit-and-fold death clips)
		}
		const int32 BodyCount = Paths.Num() - BodiesFrom;

		// The 1947 guns in the men's hands, their scopes and their hand poses: in Paris no Reich soldier stands at the start,
		// so the first drop (12 s in) loaded the G41, MP40, MG42 and rocket and their finger poses on its frame (185 ms).
		const int32 GunsFrom = Paths.Num();
		for (const TCHAR* G : { TEXT("G41"), TEXT("G41B"), TEXT("MP40"), TEXT("MG42"), TEXT("DERocket"), TEXT("Garand"), TEXT("Thompson"), TEXT("BAR"), TEXT("USRocket") })
		{
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_Body.SM_%s_Body"), G, G, G));
			// (The body without its moulded sight, for a gun that wears a scope - only some guns have one.)
			const FString Bare = FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_BodyBare"), G, G);
			if (FPackageName::DoesPackageExist(Bare))
			{
				Add(Bare + FString::Printf(TEXT(".SM_%s_BodyBare"), G));
			}
			// (Round 6 review: the iron sights' own parts and the scope guns' cut body - MountIrons swaps them in on every gun,
			// the Reich's too, and parts load on the spot, so the first drop with each gun loaded them on its frame.)
			for (const TCHAR* Part : { TEXT("IronRear"), TEXT("IronFront"), TEXT("BodyBare6"), TEXT("NM"), TEXT("Mag"), TEXT("TopCover") })
			{
				const FString P = FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_%s"), G, G, Part);
				if (FPackageName::DoesPackageExist(P))
				{
					Add(P + TEXT(".") + FPackageName::GetShortName(P));
				}
			}
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Animations/Hands/A_ZS_Hand_%s.A_ZS_Hand_%s"), G, G));
		}
		for (const TCHAR* O : { TEXT("DE4x"), TEXT("US4x"), TEXT("DE2x"), TEXT("US2x") })
		{
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_%s.SM_ZS_%s"), O, O));
		}
		const int32 Guns = Paths.Num() - GunsFrom;

		// Round 6 (the owner's play log: 156 ms at 6.6 s, 160 ms at 10.3 s): the battle's explosions, fires and impacts.
		// In the editor's game (-game, uncooked) a Niagara system that is loaded defers its compile until it is first
		// used - "Compiling System ... took 0.16 s" on that frame. Loaded here, and their compiles started when the
		// preload is done (below), they are ready before the first shell lands.
		const int32 FxFrom = Paths.Num();
		for (int32 i = 1; i <= 3; ++i) { Add(FString::Printf(TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_%d.NS_Explosion_Big_%d"), i, i)); }
		for (int32 i = 1; i <= 4; ++i) { Add(FString::Printf(TEXT("/Game/AllExplosions/Niagara/Medium/NS_Explosion_Medium_%d.NS_Explosion_Medium_%d"), i, i)); }
		for (int32 i = 1; i <= 5; ++i) { Add(FString::Printf(TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_%02d.NS_FireFloor_%02d"), i, i)); }
		for (const TCHAR* P : {
			TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Debris_FX.NS_Debris_FX"), TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Fire_Trail.NS_Fire_Trail"),
			TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Grenade_Ex_01.NS_Grenade_Ex_01"), TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_Grenade_Ex_02.NS_Grenade_Ex_02"),
			TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_S_Ex_01.NS_General_S_Ex_01"), TEXT("/Game/PyroVFX/Niagara_FX/Explosions/NS_General_M_Ex_01.NS_General_M_Ex_01"),
			TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_01.NS_Fire_FX_System_01"), TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_02.NS_Fire_FX_System_02"),
			TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1"), TEXT("/Game/RealisticFireFX/FX/Spark/Burst/NS_Spark_01.NS_Spark_01"),
			TEXT("/Game/RealisticFireFX/FX/Structure/NS_FireWindow_1.NS_FireWindow_1"), TEXT("/Game/RealisticFireFX/FX/Structure/NS_FireWall_1.NS_FireWall_1"),
			TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_High.NS_Impact_Dirt_High"), TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_Low.NS_Impact_Dirt_Low"),
			TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Brickwall/NS_Impact_Brickwall_High.NS_Impact_Brickwall_High"),
			TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Plank/NS_Impact_Plank_High.NS_Impact_Plank_High") })
		{
			Add(P);
		}
		const int32 Fx = Paths.Num() - FxFrom;

		if (Paths.Num() == 0)
		{
			return nullptr;
		}
		const double Began = FPlatformTime::Seconds();
		const int32 Count = Paths.Num();
		TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate(),
			FStreamableManager::DefaultAsyncLoadPriority, false, false, TEXT("ZSWarPreload"));
		if (Handle.IsValid())
		{
			const TWeakPtr<FStreamableHandle> Weak = Handle;
			auto Done = [Began, Count, Weak]()
			{
				// (The effects' deferred compiles started now, in the background - see the Niagara note above.)
				int32 Compiling = 0;
#if WITH_EDITORONLY_DATA
				if (const TSharedPtr<FStreamableHandle> H = Weak.Pin())
				{
					TArray<UObject*> Loaded;
					H->GetLoadedAssets(Loaded);
					for (UObject* O : Loaded)
					{
						if (UNiagaraSystem* Sys = Cast<UNiagaraSystem>(O); Sys && !Sys->PollForCompilationComplete(true))
						{
							++Compiling;
						}
					}
				}
#endif
				UE_LOG(LogZS, Log, TEXT("War preload: done in %.2f s (%d assets; %d effects still compiling in the background)."), FPlatformTime::Seconds() - Began, Count, Compiling);
			};
			if (Handle->HasLoadCompleted())
			{
				Done();
			}
			else
			{
				Handle->BindCompleteDelegate(FStreamableDelegate::CreateLambda(Done));
			}
		}
		UE_LOG(LogZS, Log, TEXT("War preload: %d assets in the background (loot %d, blood %d, bodies %d%s, guns %d, effects %d; %d not on this PC)."), Count, Loot, Blood, BodyCount,
			bLeader ? TEXT(" with the Commander") : TEXT(""), Guns, Fx, Missing);
		return Handle;
	}
}

// ---- Round 7: the mission's files, read in the menu ----------------------------------------------------------------

static TAutoConsoleVariable<int32> CVarZSWarMenuPreload(TEXT("zs.War.MenuPreload"), 1,
	TEXT("1947: the next mission's files are read in the background while the menu is up (0 = all of them when the mission opens)."));
static TAutoConsoleVariable<int32> CVarZSWarMenuBatch(TEXT("zs.War.MenuBatch"), 6,
	TEXT("1947: how many of those files are read at a time."));

FString UZSWarFilesSubsystem::ListPath(int32 Kind)
{
	return FPaths::ProjectSavedDir() / FString::Printf(TEXT("WarFiles_%s.txt"), Kind == 1 ? TEXT("Defend") : Kind == 2 ? TEXT("Final") : TEXT("Contract"));
}

void UZSWarFilesSubsystem::Deinitialize()
{
	StopReading();
	Held.Reset();
	Before.Reset();
	Super::Deinitialize();
}

bool UZSWarFilesSubsystem::TakeList(int32 Kind)
{
	Held.Reset();
	Waiting.Reset();
	Effects.Reset();
	bEffectsGathered = false;
	NextFile = 0;
	LastBatch = 0;
	ReadKind = Kind;
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *ListPath(Kind)))
	{
		return false;
	}
	for (const FString& Line : Lines)
	{
		const FSoftObjectPath P(Line.TrimStartAndEnd());
		// (Only our own content, and only what is still there.)
		if (!P.IsNull() && P.GetLongPackageName().StartsWith(TEXT("/Game/")) && FPackageName::DoesPackageExist(P.GetLongPackageName()))
		{
			Waiting.Add(P);
		}
	}
	return Waiting.Num() > 0;
}

void UZSWarFilesSubsystem::StartReading(float InSettle)
{
	if (Ticker.IsValid())
	{
		return;
	}
	LongestFrame = 0.f;
	NextEffect = 0.f;
	Settle = InSettle;
	Began = FPlatformTime::Seconds();
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UZSWarFilesSubsystem::Tick));
}

void UZSWarFilesSubsystem::ReadInMenu(int32 Kind)
{
	bInMission = false;
	if (CVarZSWarMenuPreload.GetValueOnGameThread() == 0)
	{
		return;
	}
	StopReading();
	{
		// (The list read again each time: the last mission's fight has added to it. What is held already stays held
		// meanwhile, so only the new names cost anything.)
		if (ReadKind == Kind) { Before = MoveTemp(Held); }
		if (!TakeList(Kind))
		{
			UE_LOG(LogZS, Log, TEXT("War files: no list from an earlier mission of this kind yet - nothing read in the menu."));
			return;
		}
	}
	StartReading(2.f);   // (the menu's own scene first)
}

bool UZSWarFilesSubsystem::Tick(float Dt)
{
	if (Settle > 0.f)
	{
		Settle -= FMath::Min(Dt, 0.05f);
		return true;
	}
	if (NextFile > 0)
	{
		LongestFrame = FMath::Max(LongestFrame, Dt);
		if (Dt > 0.15f && !bEffectsGathered)
		{
			FString Names;
			for (int32 i = FMath::Max(0, NextFile - LastBatch); i < NextFile && i < Waiting.Num(); ++i) { Names += Waiting[i].GetAssetName() + TEXT(" "); }
			UE_LOG(LogZS, Log, TEXT("War files: a frame of %.0f ms, reading %s(%d of %d)."), Dt * 1000.f, *Names, NextFile, Waiting.Num());
		}
	}
	if (Held.Num() > 0 && Held.Last().IsValid() && Held.Last()->IsLoadingInProgress())
	{
		return true;
	}
	if (NextFile >= Waiting.Num())
	{
#if WITH_EDITORONLY_DATA
		if (!bEffectsGathered && !bInMission)   // (the mission's own preload starts them there)
		{
			bEffectsGathered = true;
			ReadDone = FPlatformTime::Seconds();
			for (const TSharedPtr<FStreamableHandle>& H : Held)
			{
				TArray<UObject*> Loaded;
				if (H.IsValid()) { H->GetLoadedAssets(Loaded); }
				for (UObject* O : Loaded) { if (UNiagaraSystem* Sys = Cast<UNiagaraSystem>(O)) { Effects.Add(Sys); } }
			}
		}
		if (!bInMission && Effects.Num() > 0 && FPlatformTime::Seconds() - ReadDone < 90.0)
		{
			// (One at a time, round and round, until each is ready - and four a second, not one a frame: starting one takes
			// 40 to 90 ms, and one after another they had the menu at 20 frames a second for three seconds.)
			if ((NextEffect -= Dt) > 0.f)
			{
				return true;
			}
			NextEffect = 0.25f;
			const TWeakObjectPtr<UNiagaraSystem> Sys = Effects[0];
			Effects.RemoveAt(0);
			if (Sys.IsValid() && !Sys->PollForCompilationComplete(true)) { Effects.Add(Sys); }
			return true;
		}
#endif
		UE_LOG(LogZS, Log, TEXT("War files: %d read in the %s in %.1f s (longest frame %.0f ms)."), Waiting.Num(), bInMission ? TEXT("mission") : TEXT("menu"), FPlatformTime::Seconds() - Began, LongestFrame * 1000.f);
		Before.Reset();
		Ticker.Reset();
		return false;
	}
	const int32 Num = FMath::Min(FMath::Clamp(CVarZSWarMenuBatch.GetValueOnGameThread(), 1, 200), Waiting.Num() - NextFile);
	LastBatch = Num;
	TArray<FSoftObjectPath> Batch(Waiting.GetData() + NextFile, Num);
	NextFile += Num;
	if (TSharedPtr<FStreamableHandle> H = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Batch), FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority, false, false, TEXT("ZSWarFiles")))
	{
		Held.Add(H);
	}
	return true;
}

void UZSWarFilesSubsystem::StopReading()
{
	if (Ticker.IsValid())
	{
		UE_LOG(LogZS, Log, TEXT("War files: %d of %d read when the menu closed (%.1f s, longest frame %.0f ms)."), FMath::Min(NextFile, Waiting.Num()), Waiting.Num(),
			FPlatformTime::Seconds() - Began, LongestFrame * 1000.f);
		FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
		Ticker.Reset();
	}
}

int32 UZSWarFilesSubsystem::WriteList(int32 Kind) const
{
	// What is on the list already, in its order, and after it whatever else is loaded now.
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *ListPath(Kind));
	Lines.RemoveAll([](const FString& L) { return L.TrimStartAndEnd().IsEmpty(); });
	const int32 WasNum = Lines.Num();
	TSet<FString> Have(Lines);
	for (UClass* Class : { UStaticMesh::StaticClass(), USkeletalMesh::StaticClass(), UMaterialInterface::StaticClass(), UNiagaraSystem::StaticClass(),
		UAnimSequence::StaticClass(), USoundBase::StaticClass(), UTexture2D::StaticClass() })
	{
		const bool bPictures = Class == UTexture2D::StaticClass();   // (the HUD's own: the rest come with their materials)
		TArray<FString> New;
		ForEachObjectOfClass(Class, [&](UObject* O)
		{
			if (!O->IsAsset() || (bPictures && static_cast<UTexture2D*>(O)->LODGroup != TEXTUREGROUP_UI))
			{
				return;
			}
			const FString Path = O->GetPathName();
			if (Path.StartsWith(TEXT("/Game/")) && !Have.Contains(Path)) { New.Add(Path); Have.Add(Path); }
		}, true, RF_ClassDefaultObject | RF_Transient);
		Algo::Sort(New);
		Lines.Append(New);
	}
	if (Lines.Num() > WasNum && !FFileHelper::SaveStringArrayToFile(Lines, *ListPath(Kind), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogZS, Log, TEXT("War files: the list could not be written."));
	}
	return Lines.Num() - WasNum;
}

void UZSWarFilesSubsystem::MissionStands(int32 Kind)
{
	const int32 New = WriteList(Kind);
	UE_LOG(LogZS, Log, TEXT("War files: the mission stands; %d new on its list."), New);
	bInMission = true;
	if (CVarZSWarMenuPreload.GetValueOnGameThread() == 0)
	{
		Held.Reset();
		Before.Reset();
		ReadKind = -1;
		return;
	}
	// (Straight into a mission, or sooner than the menu could read: the rest of it now, behind the briefing.)
	if ((ReadKind == Kind && Held.Num() > 0) || TakeList(Kind))
	{
		StartReading(0.f);
	}
}

void UZSWarFilesSubsystem::MissionOver(int32 Kind)
{
	const int32 New = WriteList(Kind);
	UE_LOG(LogZS, Log, TEXT("War files: the mission is over; %d new on its list."), New);
}
