#include "War/ZSWarPreload.h"
#include "Zombieshooter.h"
#include "War/ZSWarMarket.h"
#include "Core/ZSCharacterCatalog.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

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
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Animations/Hands/A_ZS_Hand_%s.A_ZS_Hand_%s"), G, G));
		}
		for (const TCHAR* O : { TEXT("DE4x"), TEXT("US4x"), TEXT("DE2x"), TEXT("US2x") })
		{
			Add(FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_%s.SM_ZS_%s"), O, O));
		}
		const int32 Guns = Paths.Num() - GunsFrom;

		if (Paths.Num() == 0)
		{
			return nullptr;
		}
		const double Began = FPlatformTime::Seconds();
		const int32 Count = Paths.Num();
		TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths,
			FStreamableDelegate::CreateLambda([Began, Count]()
			{
				UE_LOG(LogZS, Log, TEXT("War preload: done in %.2f s (%d assets)."), FPlatformTime::Seconds() - Began, Count);
			}),
			FStreamableManager::DefaultAsyncLoadPriority, false, false, TEXT("ZSWarPreload"));
		UE_LOG(LogZS, Log, TEXT("War preload: %d assets in the background (loot %d, blood %d, bodies %d%s, guns %d; %d not on this PC)."), Count, Loot, Blood, BodyCount,
			bLeader ? TEXT(" with the Commander") : TEXT(""), Guns, Missing);
		return Handle;
	}
}
