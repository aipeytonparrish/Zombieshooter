#include "War/ZSWarCampaign.h"
#include "War/ZSWar.h"
#include "War/ZSWarProgress.h"
#include "Profile/ZSProfileTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Zombieshooter.h"

// (20 December: zs.War.StrikeRate and zs.War.PayRate are gone. The Reich no longer strikes after every mission, only
// after a loss where it already stood at 100%; and contracts no longer pay: gear is unlocked by the hero's level.)
static TAutoConsoleVariable<FString> CVarZSWarLossStrike(TEXT("zs.War.LossStrike"), TEXT("30 40"),
	TEXT("1947: a mission lost where the enemy already stood at 100% - how hard they strike one of your territories near it: a percentage between the two numbers (\"30 40\")."));

namespace ZSWarGear
{
	const TArray<FItem>& Items()
	{
		// In the order the hero's levels unlock them. (The old market's prices are kept in the rows for the record.)
		static const TArray<FItem> L = {
			{ TEXT("GUN_GARAND"), TEXT("M1 GARAND"), TEXT("RIFLE\nEvery Vanguard man starts with one: eight rounds, long reach, one aimed shot at a time. Burns blue."),
				ESlot::Gun, 0, 0.f, TEXT("WW_GARAND"), 1 },
			{ TEXT("GUN_THOMPSON"), TEXT("M1 THOMPSON"), TEXT("CLOSE QUARTERS\nA fast-firing gun for the streets and the rooms. Burns blue."),
				ESlot::Gun, 800, 0.f, TEXT("WW_THOMPSON"), 2 },
			{ TEXT("HEAD_POT"), TEXT("M1 STEEL POT"), TEXT("The infantry's steel helmet, rebuilt for the machine war: a lamp, a headset and a net over the crown."),
				ESlot::Head, 600, 25.f, TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Gear_HelmetPot/SK_ZS_Gear_HelmetPot.SK_ZS_Gear_HelmetPot"), 3 },
			{ TEXT("CHEST_RIG"), TEXT("MODULAR CHEST RIG"), TEXT("Plates front and back, shoulder guards, codex cells, and pouches for six magazines."),
				ESlot::Chest, 1800, 80.f, TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Gear_ChestRig/SK_ZS_Gear_ChestRig.SK_ZS_Gear_ChestRig"), 5 },
			{ TEXT("GUN_G41B"), TEXT("G41 (CAPTURED, REFITTED)"), TEXT("MARKSMAN\nA Reich rifle the Vanguard took and refitted with a blue magnifier. Ten rounds, long reach."),
				ESlot::Gun, 1100, 0.f, TEXT("WW_G41B"), 6 },
			{ TEXT("GUN_BAR"), TEXT("M1918 BAR"), TEXT("SUPPORT\nHeavy, slow to bring round, and it does not stop. Twenty rounds from below."),
				ESlot::Gun, 1500, 0.f, TEXT("WW_BAR"), 8 },
			{ TEXT("HEAD_PARA"), TEXT("AIRBORNE HUD HELMET"), TEXT("The paratroopers' helmet: a glass sight-screen over the eyes and a steel jaw guard."),
				ESlot::Head, 1400, 40.f, TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Gear_HelmetPara/SK_ZS_Gear_HelmetPara.SK_ZS_Gear_HelmetPara"), 10 },
			// Captured: the Reich's own guns, taken off their dead. They are not refitted, so they still burn red.
			{ TEXT("GUN_MP40"), TEXT("MP 40/47 (CAPTURED)"), TEXT("CLOSE QUARTERS\nThe Reich's machine pistol, taken off their dead. Light and quick in a room. Still burns red."),
				ESlot::Gun, 1300, 0.f, TEXT("WW_MP40"), 12 },
			{ TEXT("GUN_G41"), TEXT("GEWEHR 41/47 (CAPTURED)"), TEXT("RIFLE\nThe Reich's rifle as their soldiers carry it: ten rounds, hard hitting. Still burns red."),
				ESlot::Gun, 1700, 0.f, TEXT("WW_G41"), 14 },
			{ TEXT("HEAD_RESP"), TEXT("HEAVY RESPIRATOR HELM"), TEXT("Sealed against gas and splinters: the whole head in plate, the eyes behind lit glass, twin filters."),
				ESlot::Head, 2200, 60.f, TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Gear_HelmetResp/SK_ZS_Gear_HelmetResp.SK_ZS_Gear_HelmetResp"), 17 },
			{ TEXT("GUN_MG42"), TEXT("MG 42/47 (CAPTURED)"), TEXT("SUPPORT\nThe Reich's machine gun: seventy-five rounds and a rate of fire like tearing cloth. Heavy. Still burns red."),
				ESlot::Gun, 3600, 0.f, TEXT("WW_MG42"), 20 },
		};
		return L;
	}

	const FItem* Find(FName Id)
	{
		for (const FItem& I : Items()) { if (I.Id == Id) { return &I; } }
		return nullptr;
	}

	const FItem* FindGun(FName GunId)
	{
		for (const FItem& I : Items()) { if (I.Slot == ESlot::Gun && GunId == FName(I.Asset)) { return &I; } }
		return nullptr;
	}

	bool Owns(const FZSWarState& War, FName Id)
	{
		if (War.Owned.Contains(Id))
		{
			return true;   // (bought, or unlocked by level before the market came back: his for good)
		}
		// (20 December, evening: the market is back. Gear is bought from the merchants (ZSWarMarket); only the rifle every
		// man starts with is free. ZSWarProgress::Migrate put everything a soldier had unlocked by level into Owned once.)
		const FItem* I = Find(Id);
		return I && I->Price <= 0;
	}

	bool CanCarry(const FZSWarState& War, FName GunId)
	{
		if (War.Side == static_cast<uint8>(EZSWarSide::Reich) || GunId == ZSWar::GunFor(EZSWarSide::US, 0))
		{
			return true;
		}
		const FItem* I = FindGun(GunId);
		return I && Owns(War, I->Id);
	}

	float ArmourOf(const FZSWarState& War)
	{
		float A = 0.f;
		for (const FName& Id : { War.FitHead, War.FitChest })
		{
			if (const FItem* I = Find(Id)) { A += I->Armour; }
		}
		return A;
	}

	FName CarriedGun(const FZSWarState& War)
	{
		const EZSWarSide Side = War.Side == static_cast<uint8>(EZSWarSide::Reich) ? EZSWarSide::Reich : EZSWarSide::US;
		if (!War.Primary.IsNone() && (Side == EZSWarSide::Reich ? ZSWar::GunsOf(Side).Contains(War.Primary) : CanCarry(War, War.Primary)))
		{
			return War.Primary;
		}
		return ZSWar::GunFor(Side, 0);
	}

	void Dress(AActor* Owner, USkeletalMeshComponent* Body, const FZSWarState& War, TArray<TObjectPtr<USkeletalMeshComponent>>& Parts, FName HeadOverride, FName ChestOverride)
	{
		if (!Owner || !Body)
		{
			return;
		}
		const FName Want[2] = { HeadOverride.IsNone() ? War.FitHead : HeadOverride, ChestOverride.IsNone() ? War.FitChest : ChestOverride };
		Parts.SetNum(2);
		for (int32 S = 0; S < 2; ++S)
		{
			const FItem* I = Find(Want[S]);
			// (Only a helmet or a rig is a mesh on his skeleton: a gun's Asset is its catalog id.)
			USkeletalMesh* Mesh = I && I->Slot != ESlot::Gun ? LoadObject<USkeletalMesh>(nullptr, I->Asset, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
			TObjectPtr<USkeletalMeshComponent>& C = Parts[S];
			if (!Mesh)
			{
				if (C) { C->SetVisibility(false); }
				continue;
			}
			if (!C)
			{
				C = NewObject<USkeletalMeshComponent>(Owner, S == 0 ? TEXT("WarGearHead") : TEXT("WarGearChest"));
				C->SetupAttachment(Body);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetGenerateOverlapEvents(false);
				C->bReceivesDecals = false;
				C->SetCastShadow(true);
				C->RegisterComponent();
				C->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			}
			C->SetSkeletalMeshAsset(Mesh);
			C->SetLeaderPoseComponent(Body);
			C->SetVisibility(true);
		}
	}
}

namespace ZSWarCampaign
{
	FName PresidentSeat() { return TEXT("Paris"); }
	FName FinalTerritory() { return TEXT("Berlin"); }
	FString PresidentName() { return TEXT("President Harlan Whitcomb"); }
	FString CommanderName() { return TEXT("the Dread Commander, Konrad Vael"); }

	EKind MissionKind(const UObject* WorldContext)
	{
#if !UE_BUILD_SHIPPING
		FString Forced;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZSWarMission="), Forced))
		{
			return Forced.StartsWith(TEXT("D")) ? EKind::Defend : Forced.StartsWith(TEXT("F")) ? EKind::Final : EKind::Contract;
		}
#endif
		const FZSWarState* War = ZSWar::State(WorldContext);
		if (War && War->bPresidentThreatened && ZSWar::PlayerSide(WorldContext) == EZSWarSide::US)
		{
			return EKind::Defend;
		}
		return ZSWar::MissionTerritory(WorldContext) == FinalTerritory() ? EKind::Final : EKind::Contract;
	}

	void StrikeRange(float& Min, float& Max)
	{
		const FString Spec = CVarZSWarLossStrike.GetValueOnGameThread();
		TArray<FString> Parts;
		Spec.ParseIntoArrayWS(Parts);
		Min = Parts.Num() > 0 ? FCString::Atof(*Parts[0]) : 30.f;
		Max = Parts.Num() > 1 ? FCString::Atof(*Parts[1]) : Min;
		Min = FMath::Clamp(Min, 0.f, 100.f);
		Max = FMath::Clamp(Max, 0.f, 100.f);
		if (Max < Min)
		{
			Swap(Min, Max);
		}
	}

	/** How far apart two territories are on the map (degrees, the longitude closed up for the latitude: near enough
	 *  across Western Europe). */
	static double MapDistance(const ZSWar::FTerritory& A, const ZSWar::FTerritory& B)
	{
		const double CosLat = FMath::Cos(FMath::DegreesToRadians((A.Lat + B.Lat) * 0.5));
		const double DX = (B.Lon - A.Lon) * CosLat, DY = B.Lat - A.Lat;
		return FMath::Sqrt(DX * DX + DY * DY);
	}

	FStrike StrikeBack(FZSWarState& War, FName Attacked)
	{
		FStrike Out;
		const EZSWarSide You = War.Side == static_cast<uint8>(EZSWarSide::Reich) ? EZSWarSide::Reich : EZSWarSide::US;
		const EZSWarSide Them = ZSWar::Enemy(You);
		const ZSWar::FTerritory* From = ZSWar::FindTerritory(Attacked);
		// (What they drive on: the President's city, or for the Reich's side its capital.)
		const ZSWar::FTerritory* Heart = ZSWar::FindTerritory(You == EZSWarSide::US ? PresidentSeat() : FinalTerritory());
		// How many of yours border a territory: what its fall would open to them.
		auto Opens = [&War, You](FName Id)
		{
			int32 N = 0;
			for (const ZSWar::FTerritory& T : ZSWar::Territories())
			{
				N += T.Id != Id && ZSWar::HolderOf(War, T.Id) == You && ZSWar::Borders(T.Id, Id) ? 1 : 0;
			}
			return N;
		};
		const ZSWar::FTerritory* Pick = nullptr;
		bool bPickBorders = false;
		float PickStr = 0.f;
		int32 PickOpens = 0;
		double PickDist = 0.0;
		for (const ZSWar::FTerritory& T : ZSWar::Territories())
		{
			if (ZSWar::HolderOf(War, T.Id) != You)
			{
				continue;
			}
			const bool bBorders = ZSWar::Borders(T.Id, Attacked);
			const float Str = ZSWar::StrengthOf(War, T.Id);
			const int32 Op = Opens(T.Id);
			// (On its border the tie goes to the nearest their heart is aiming at; off it, the nearest the attacked one.)
			const double Dist = bBorders ? (Heart ? MapDistance(T, *Heart) : 0.0) : (From ? MapDistance(T, *From) : 0.0);
			bool bBetter = false;
			if (!Pick)
			{
				bBetter = true;
			}
			else if (bBorders != bPickBorders)
			{
				bBetter = bBorders;   // (one on the attacked territory's border before any further off)
			}
			else if (bBorders)
			{
				// On its border: the weakest; a tie, the one whose fall opens the most of yours; then the nearest Paris.
				if (FMath::Abs(Str - PickStr) > 0.5f) { bBetter = Str < PickStr; }
				else if (Op != PickOpens) { bBetter = Op > PickOpens; }
				else { bBetter = Dist < PickDist; }
			}
			else
			{
				// None of yours on its border: the nearest of yours on the map (a tie, the weakest).
				if (FMath::Abs(Dist - PickDist) > 0.01) { bBetter = Dist < PickDist; }
				else { bBetter = Str < PickStr; }
			}
			if (bBetter)
			{
				Pick = &T;
				bPickBorders = bBorders;
				PickStr = Str;
				PickOpens = Op;
				PickDist = Dist;
			}
		}
		if (!Pick)
		{
			return Out;
		}
		float Min = 30.f, Max = 40.f;
		StrikeRange(Min, Max);
		Out.Territory = Pick->Id;
		Out.Before = PickStr;
		Out.Hit = FMath::RoundToFloat(FMath::FRandRange(Min, Max));
		float After = PickStr - Out.Hit;
		if (You == EZSWarSide::US && Pick->Id == PresidentSeat() && After <= 0.f)
		{
			// The President's city never just falls: the Reich has to come for him (the next mission defends him).
			After = FMath::Min(PickStr, 5.f);
			War.bPresidentThreatened = true;
			Out.bPresident = true;
		}
		else if (After <= 0.f)
		{
			// Taken: it goes over to them, held at full strength.
			War.Holder.Add(Pick->Id, static_cast<uint8>(Them));
			After = 100.f;
			Out.bFell = true;
		}
		Out.After = FMath::Clamp(After, 0.f, 100.f);
		War.Strength.Add(Pick->Id, Out.After);
		UE_LOG(LogZS, Log, TEXT("War: %s strikes back at %s (%s, %d of yours behind it): %.0f%% -> %.0f%% (hit %.0f)%s%s."), *ZSWar::SideName(Them), Pick->Name,
			bPickBorders ? TEXT("on the border") : TEXT("the nearest"), PickOpens, Out.Before, Out.After, Out.Hit, Out.bFell ? TEXT(" - LOST") : TEXT(""),
			Out.bPresident ? TEXT(" - THE PRESIDENT IS IN DANGER") : TEXT(""));
		return Out;
	}

	void NewWar(FZSWarState& War, bool bKeepSoldier)
	{
		const FZSWarState Old = War;
		War = FZSWarState();
		War.Side = Old.Side != 0 ? Old.Side : static_cast<uint8>(EZSWarSide::US);
		// (Either way there is no older record to turn into experience: a kept soldier brings his own, a new one starts at 0.)
		War.ProgressVersion = FMath::Max(1, Old.ProgressVersion);
		if (bKeepSoldier)
		{
			War.Credits = Old.Credits;
			War.Owned = Old.Owned;
			War.FitHead = Old.FitHead;
			War.FitChest = Old.FitChest;
			War.Primary = Old.Primary;
			War.Contracts = Old.Contracts;
			War.Wars = Old.Wars + 1;
			// The soldier himself: his level, his stats, and each gun's level, reticle and finish.
			War.XP = Old.XP;
			War.StatPoints = Old.StatPoints;
			War.GunXP = Old.GunXP;
			War.GunReticle = Old.GunReticle;
			War.GunFinish = Old.GunFinish;
			// (20 Dec, evening: and what he paid for and carried out - his implants, the unsold stash, his record.)
			War.Stash = Old.Stash;
			War.Implants = Old.Implants;
			War.LootBanked = Old.LootBanked;
			War.CreditsEarned = Old.CreditsEarned;
		}
		UE_LOG(LogZS, Log, TEXT("War: a new war (%s)."), bKeepSoldier ? TEXT("the same soldier: his level, stats, guns and gear") : TEXT("starting over"));
	}
}
