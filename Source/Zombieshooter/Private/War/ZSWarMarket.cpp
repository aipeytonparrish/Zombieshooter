#include "War/ZSWarMarket.h"
#include "Zombieshooter.h"
#include "Profile/ZSProfileTypes.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarProgress.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Combat/ZSHealthComponent.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarZSLootDrop(TEXT("zs.Loot.DropChance"), 0.34f,
	TEXT("1947 (the market, 20 Dec evening): the chance a fallen Reich soldier drops a piece of loot (cyborgs of tier 3 and up always do; the SCAVENGER implant adds to it)."));
static TAutoConsoleVariable<float> CVarZSLootReach(TEXT("zs.Loot.Reach"), 190.f,
	TEXT("1947: how near (cm) the hero must walk to a piece of loot to pick it up (the SCAVENGER implant adds 150 a rank)."));
static TAutoConsoleVariable<float> CVarZSDealOff(TEXT("zs.Market.DealOff"), 0.25f,
	TEXT("1947: the share off the deal of the day (one gun or piece of gear; it changes after every contract)."));

namespace ZSWarMarket
{
	FLinearColor RarityColor(int32 Rarity)
	{
		switch (Rarity)
		{
		case 4: return FLinearColor(1.f, 0.62f, 0.08f);    // legendary: orange-gold
		case 3: return FLinearColor(0.72f, 0.32f, 1.f);    // prized: violet
		case 2: return FLinearColor(0.22f, 0.58f, 1.f);    // rare: blue
		case 1: return FLinearColor(0.36f, 0.88f, 0.32f);  // salvage: green
		default: return FLinearColor(0.78f, 0.78f, 0.74f); // scrap: grey-white
		}
	}

	FString RarityName(int32 Rarity)
	{
		static const TCHAR* Names[] = { TEXT("SCRAP"), TEXT("SALVAGE"), TEXT("RARE"), TEXT("PRIZED"), TEXT("LEGENDARY") };
		return Names[FMath::Clamp(Rarity, 0, NumRarities - 1)];
	}

	const TArray<FLoot>& LootTable()
	{
		// Things a 1947 battlefield gives up: soldiers' kit, the Reich's machine parts, an officer's valuables. (Meshes from
		// the packs already in the project; nothing from the harbor pack.)
		static const TArray<FLoot> L = {
			{ TEXT("RationTin"), TEXT("Ration tin"), 0, 15, 35, TEXT("/Game/UndergroundBunker/Meshes/SM_Tincan.SM_Tincan"), 13.f },
			{ TEXT("TinMug"), TEXT("Tin mug"), 0, 10, 25, TEXT("/Game/UndergroundBunker/Meshes/SM_Cup.SM_Cup"), 12.f },
			{ TEXT("Manual"), TEXT("Field manual"), 0, 15, 40, TEXT("/Game/UndergroundBunker/Meshes/SM_Book_1.SM_Book_1"), 24.f },
			{ TEXT("Schnapps"), TEXT("Bottle of schnapps"), 0, 20, 45, TEXT("/Game/UndergroundBunker/Meshes/SM_Bottle.SM_Bottle"), 30.f },
			{ TEXT("BrassClock"), TEXT("Brass clock"), 1, 60, 130, TEXT("/Game/UndergroundBunker/Meshes/SM_Clock.SM_Clock"), 28.f },
			{ TEXT("FieldPhone"), TEXT("Field telephone"), 1, 70, 150, TEXT("/Game/UndergroundBunker/Meshes/SM_Phone.SM_Phone"), 22.f },
			{ TEXT("RationCrate"), TEXT("Ration crate"), 1, 80, 160, TEXT("/Game/UndergroundBunker/Meshes/SM_Food_box.SM_Food_box"), 38.f },
			{ TEXT("AmmoTin"), TEXT("Ammunition tin"), 1, 60, 140, TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_9mm_Closed.SM_Ammobox_9mm_Closed"), 28.f },
			{ TEXT("FieldRadio"), TEXT("Field radio"), 2, 200, 380, TEXT("/Game/UndergroundBunker/Meshes/SM_Radio2.SM_Radio2"), 42.f },
			{ TEXT("FuelCan"), TEXT("Fuel canister"), 2, 180, 340, TEXT("/Game/UndergroundBunker/Meshes/SM_GasTank.SM_GasTank"), 48.f },
			{ TEXT("MorphineKit"), TEXT("Morphine kit"), 2, 220, 400, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Props/Meshes/SM_TFA_Syringe.SM_TFA_Syringe"), 20.f },
			{ TEXT("ServoMotor"), TEXT("Servo motor"), 2, 240, 420, TEXT("/Game/UndergroundBunker/Meshes/SM_Device_1.SM_Device_1"), 40.f },
			{ TEXT("Strongbox"), TEXT("Officer's strongbox"), 3, 550, 900, TEXT("/Game/UndergroundBunker/Meshes/SM_EvidenceBox.SM_EvidenceBox"), 45.f },
			{ TEXT("PowerCell"), TEXT("Cyborg power cell"), 3, 600, 950, TEXT("/Game/UndergroundBunker/Meshes/SM_Device_2.SM_Device_2"), 45.f },
			{ TEXT("ArmsCrate"), TEXT("Arms crate"), 3, 650, 1000, TEXT("/Game/UndergroundBunker/Meshes/SM_WeaponBox.SM_WeaponBox"), 90.f },
			{ TEXT("GoldBar"), TEXT("Gold bar"), 4, 1300, 2000, nullptr, 22.f },
			{ TEXT("RifleCase"), TEXT("Commander's rifle case"), 4, 1400, 2200, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Meshes/SM_TFA_AR_GunCase.SM_TFA_AR_GunCase"), 100.f },
		};
		return L;
	}

	const FLoot* FindLoot(FName Id)
	{
		for (const FLoot& E : LootTable()) { if (E.Id == Id) { return &E; } }
		return nullptr;
	}

	FZSValuable RollLoot(float Luck, int32 MinRarity)
	{
		// Mostly scrap and salvage; luck (a cyborg's tier, the PROSPECTOR implant) moves the weight up the ladder.
		static const float Base[NumRarities] = { 52.f, 28.f, 13.f, 5.5f, 1.5f };
		float W[NumRarities], Sum = 0.f;
		for (int32 r = 0; r < NumRarities; ++r)
		{
			W[r] = r < MinRarity ? 0.f : Base[r] * (1.f + FMath::Clamp(Luck, 0.f, 2.f) * r * 1.4f);
			Sum += W[r];
		}
		float Pick = FMath::FRand() * Sum;
		int32 Rarity = NumRarities - 1;
		for (int32 r = 0; r < NumRarities; ++r)
		{
			if (Pick < W[r]) { Rarity = r; break; }
			Pick -= W[r];
		}
		TArray<const FLoot*> Pool;
		for (const FLoot& E : LootTable()) { if (E.Rarity == Rarity) { Pool.Add(&E); } }
		if (Pool.Num() == 0) { Pool.Add(&LootTable()[0]); }
		const FLoot& E = *Pool[FMath::RandRange(0, Pool.Num() - 1)];
		FZSValuable V;
		V.Id = E.Id;
		V.Name = E.Name;
		V.Tier = E.Rarity;
		// (Luck past the rarity roll: the PROSPECTOR's "worth more" - up to 10% on top for each 0.18 of luck it gives.)
		V.Value = FMath::RoundToInt32(FMath::RandRange(float(E.MinValue), float(E.MaxValue)) * (1.f + 0.55f * FMath::Clamp(Luck - 0.5f, 0.f, 1.f)) / 5.f) * 5;
		return V;
	}

	FString Money(int64 Credits)
	{
		return TEXT("$") + FText::AsNumber(Credits).ToString();
	}

	FReward MissionReward(int32 YourKills, int32 AllKills, int32 Orbs, bool bIntel, uint8 Kind)
	{
		// (28 Dec, the owner: "you get massively rewarded for it". A clean run is worth five to eight thousand, and what he carried on
		// top: an implant or a good gun every time out. It was $250, $15 a kill and $60 a job.)
		const float K = Kind == 2 ? 2.f : 1.f;   // (Berlin)
		FReward R;
		R.Job = FMath::RoundToInt32(2000 * K);
		R.Kills = 75 * FMath::Max(0, YourKills) + 20 * FMath::Max(0, AllKills - YourKills);
		R.Boss = Kind == 1 ? 0 : FMath::RoundToInt32(1000 * K);
		R.Intel = bIntel ? FMath::RoundToInt32(1500 * K) : 0;
		R.Orbs = 150 * FMath::Max(0, Orbs);
		return R;
	}

	FString FReward::Text() const
	{
		FString T = FString::Printf(TEXT("JOB %s   KILLS %s"), *Money(Job), *Money(Kills));
		if (Boss > 0) { T += FString::Printf(TEXT("   BOSS %s"), *Money(Boss)); }
		if (Intel > 0) { T += FString::Printf(TEXT("   INTEL %s"), *Money(Intel)); }
		if (Orbs > 0) { T += FString::Printf(TEXT("   ORBS %s"), *Money(Orbs)); }
		return T;
	}

	// ---- Implants ----

	const TArray<FImplant>& Implants()
	{
		static const TArray<FImplant> L = {
			{ TEXT("IRON_HEART"), TEXT("IRON HEART"), TEXT("A pump of Vanguard steel beside your own heart: +15 HEALTH a rank."), { 700, 1600, 3200 }, 1, 3, TEXT("T_B47_Stat_Health") },
			{ TEXT("SCAVENGER"), TEXT("SCAVENGER'S NOSE"), TEXT("A sniffer wired to your eye: the fallen drop loot more often (+8 in a hundred), and you pick it up 1.5 m further off, a rank."), { 600, 1400, 2800 }, 1, 3, TEXT("T_B47_Stat_Weight") },
			{ TEXT("NANITE_BLOOD"), TEXT("NANITE BLOOD"), TEXT("Machines in the blood: your health starts coming back 25% sooner, and 35% faster, a rank."), { 800, 1800, 3500 }, 2, 3, TEXT("T_B47_Stat_CyberEnergy") },
			{ TEXT("DERMAL_PLATE"), TEXT("DERMAL PLATING"), TEXT("Plate under the skin: +20 ARMOUR a rank, on top of your helmet and rig."), { 900, 2000, 3800 }, 3, 3, TEXT("T_B47_Icon_Armour") },
			{ TEXT("SILVER_TONGUE"), TEXT("SILVER TONGUE"), TEXT("A voice box that drives a bargain: the fence pays 8% more a rank."), { 900, 2100, 4200 }, 3, 3, TEXT("T_B47_Stat_Morale") },
			{ TEXT("SERVO_LEGS"), TEXT("SERVO LEGS"), TEXT("Pistons in the thighs: you move 4% faster a rank."), { 1000, 2200, 4000 }, 4, 3, TEXT("T_B47_Stat_Speed") },
			{ TEXT("TARGET_EYE"), TEXT("TARGETING EYE"), TEXT("A ranging lens in your eye: up on the sights 10% quicker, 7% less kick, a rank."), { 1200, 2600, 4800 }, 5, 3, TEXT("T_B47_Icon_Crosshair") },
			{ TEXT("PROSPECTOR"), TEXT("PROSPECTOR CHIP"), TEXT("A valuation chip: what the fallen drop is rarer and worth more, a rank."), { 1500, 3200, 6000 }, 6, 3, TEXT("T_B47_Stat_Accuracy") },
			{ TEXT("SECOND_WIND"), TEXT("SECOND WIND"), TEXT("A defibrillator in the chest: once a mission, the blow that would kill you leaves you standing at full health."), { 7500, 0, 0 }, 8, 1, TEXT("T_B47_Stat_Stamina") },
		};
		return L;
	}

	const FImplant* FindImplant(FName Id)
	{
		for (const FImplant& I : Implants()) { if (I.Id == Id) { return &I; } }
		return nullptr;
	}

	int32 Rank(const FZSWarState& War, FName Implant)
	{
		const int32* R = War.Implants.Find(Implant);
		return R ? FMath::Clamp(*R, 0, MaxRank) : 0;
	}

	int32 NextPrice(const FZSWarState& War, FName Implant)
	{
		const FImplant* I = FindImplant(Implant);
		const int32 R = Rank(War, Implant);
		return I && R < I->Ranks ? I->Price[R] : 0;
	}

	FString ImplantEffect(FName Id, int32 R)
	{
		if (R <= 0) { return TEXT("NOT FITTED"); }
		if (Id == TEXT("IRON_HEART")) { return FString::Printf(TEXT("+%d HEALTH"), 15 * R); }
		if (Id == TEXT("SCAVENGER")) { return FString::Printf(TEXT("+%d IN 100 DROP, +%.1f M REACH"), 8 * R, 1.5f * R); }
		if (Id == TEXT("NANITE_BLOOD")) { return FString::Printf(TEXT("HEALS %d%% SOONER, %d%% FASTER"), 25 * R, 35 * R); }
		if (Id == TEXT("DERMAL_PLATE")) { return FString::Printf(TEXT("+%d ARMOUR"), 20 * R); }
		if (Id == TEXT("SILVER_TONGUE")) { return FString::Printf(TEXT("THE FENCE PAYS +%d%%"), 8 * R); }
		if (Id == TEXT("SERVO_LEGS")) { return FString::Printf(TEXT("+%d%% SPEED"), 4 * R); }
		if (Id == TEXT("TARGET_EYE")) { return FString::Printf(TEXT("AIMS %d%% QUICKER, %d%% LESS KICK"), 10 * R, 7 * R); }
		if (Id == TEXT("PROSPECTOR")) { return FString::Printf(TEXT("LUCK +%d"), R); }
		if (Id == TEXT("SECOND_WIND")) { return TEXT("ONE DEATH CHEATED A MISSION"); }
		return FString();
	}

	bool BuyImplant(FZSWarState& War, FName Id, int32 Level)
	{
		const FImplant* I = FindImplant(Id);
		const int32 Price = NextPrice(War, Id);
		if (!I || Price <= 0 || Level < I->Level || War.Credits < Price)
		{
			return false;
		}
		War.Credits -= Price;
		War.Implants.FindOrAdd(Id) = Rank(War, Id) + 1;
		UE_LOG(LogZS, Log, TEXT("Market: the clinic fitted %s rank %d for %s (%s left)."), I->Name, Rank(War, Id), *Money(Price), *Money(War.Credits));
		return true;
	}

	void ApplyToHealth(const FZSWarState& War, UZSHealthComponent* Health)
	{
		if (!Health) { return; }
		// (His own tier, bought with orbs on the SQUAD page, as his men's: +15% health a tier above the first. Before 20 Dec it
		// was sold and did nothing - a QA review.)
		Health->MaxHealth *= 1.f + 0.15f * FMath::Max(0, int32(War.Tier) - 1);
		Health->MaxHealth += 15.f * Rank(War, TEXT("IRON_HEART"));
		Health->MaxArmor += 20.f * Rank(War, TEXT("DERMAL_PLATE"));
		Health->StartingArmor = Health->MaxArmor;
		const int32 Blood = Rank(War, TEXT("NANITE_BLOOD"));
		if (Blood > 0)
		{
			Health->RegenDelay *= FMath::Max(0.25f, 1.f - 0.25f * Blood);
			Health->RegenRate *= 1.f + 0.35f * Blood;
		}
		Health->bCheatDeath = Health->bCheatDeath || Rank(War, TEXT("SECOND_WIND")) > 0;
	}

	int32 TotalArmour(const FZSWarState& War)
	{
		return FMath::RoundToInt32(ZSWarGear::ArmourOf(War)) + 20 * Rank(War, TEXT("DERMAL_PLATE"));
	}

	float PaceScale(const FZSWarState& War)
	{
		return 1.f + 0.04f * Rank(War, TEXT("SERVO_LEGS"));
	}

	void ApplyToGun(const FZSWarState& War, FZSWeaponStats& S)
	{
		const int32 Eye = Rank(War, TEXT("TARGET_EYE"));
		if (Eye <= 0) { return; }
		S.ADSTime *= 1.f - 0.1f * Eye;
		const float Kick = 1.f - 0.07f * Eye;
		for (FVector2D& R : S.RecoilPattern) { R *= Kick; }
		S.RecoilRandomYaw *= Kick;
	}

	float LootReach(const FZSWarState& War)
	{
		return CVarZSLootReach.GetValueOnGameThread() + 150.f * Rank(War, TEXT("SCAVENGER"));
	}

	float LootLuck(const FZSWarState& War)
	{
		return 0.18f * Rank(War, TEXT("PROSPECTOR"));
	}

	float DropChance(const FZSWarState* War)
	{
		return FMath::Clamp(CVarZSLootDrop.GetValueOnGameThread() + (War ? 0.08f * Rank(*War, TEXT("SCAVENGER")) : 0.f), 0.f, 1.f);
	}

	int32 SellPrice(const FZSWarState& War, const FZSValuable& Item)
	{
		return FMath::RoundToInt32(Item.Value * (1.f + 0.08f * Rank(War, TEXT("SILVER_TONGUE"))));
	}

	int32 StashValue(const FZSWarState& War)
	{
		int32 Sum = 0;
		for (const FZSValuable& V : War.Stash) { Sum += SellPrice(War, V); }
		return Sum;
	}

	// ---- The merchants ----

	FString MerchantName(EMerchant M)
	{
		switch (M)
		{
		case EMerchant::Fence: return TEXT("MAGPIE'S PAWN");
		case EMerchant::Gunrunner: return TEXT("RUSTY'S GUNS");
		case EMerchant::Quartermaster: return TEXT("THE QUARTERMASTER");
		default: return TEXT("DOC VOSS'S CLINIC");
		}
	}

	FString MerchantLine(EMerchant M)
	{
		switch (M)
		{
		case EMerchant::Fence: return TEXT("\"Whatever you dragged out of there, Magpie buys. Gold, valves, a dead man's watch - no questions, cash on the counter.\"");
		case EMerchant::Gunrunner: return TEXT("\"Every gun of the war, ours and theirs, oiled and zeroed. You bring the credits, Rusty brings the iron.\"");
		case EMerchant::Quartermaster: return TEXT("\"Helmets and plate, signed out to you for good. Wear them, soldier: I don't take returns full of holes.\"");
		default: return TEXT("\"Lie back. A little steel here, a few machines in the blood there, and you'll walk out better than God made you.\"");
		}
	}

	int32 MarketLevel(const ZSWarGear::FItem& I)
	{
		// (The merchants sell well ahead of the old unlock ladder: a level-20 machine gun is on the rack from level 10.)
		return FMath::Max(1, (I.Level + 1) / 2);
	}

	FName DealOfTheDay(const FZSWarState& War)
	{
		// (From every priced piece, owned or not, so buying something does not move the deal: it changes only with the
		// contract count. A deal on something he already has is no deal - none today. A review, 20 Dec: picked from the
		// pieces not owned, each purchase re-rolled it and everything could be had at a quarter off in one visit.)
		TArray<FName> Pool;
		for (const ZSWarGear::FItem& I : ZSWarGear::Items())
		{
			if (I.Price > 0) { Pool.Add(I.Id); }
		}
		if (Pool.Num() == 0) { return NAME_None; }
		const FName Pick = Pool[(War.Contracts * 7 + War.Wars * 3) % Pool.Num()];
		return ZSWarGear::Owns(War, Pick) ? NAME_None : Pick;
	}

	int32 GearPrice(const FZSWarState& War, FName GearId)
	{
		const ZSWarGear::FItem* I = ZSWarGear::Find(GearId);
		if (!I) { return 0; }
		return GearId == DealOfTheDay(War) ? FMath::RoundToInt32(I->Price * (1.f - CVarZSDealOff.GetValueOnGameThread()) / 10.f) * 10 : I->Price;
	}

	bool BuyGear(FZSWarState& War, FName GearId, int32 Level)
	{
		const ZSWarGear::FItem* I = ZSWarGear::Find(GearId);
		const int32 Price = GearPrice(War, GearId);
		if (!I || ZSWarGear::Owns(War, GearId) || Level < MarketLevel(*I) || War.Credits < Price)
		{
			return false;
		}
		War.Credits -= Price;
		War.Owned.AddUnique(GearId);
		UE_LOG(LogZS, Log, TEXT("Market: bought %s for %s (%s left)."), I->Name, *Money(Price), *Money(War.Credits));
		return true;
	}

	int32 SellOne(FZSWarState& War, int32 Index)
	{
		if (!War.Stash.IsValidIndex(Index)) { return 0; }
		const int32 Got = SellPrice(War, War.Stash[Index]);
		UE_LOG(LogZS, Log, TEXT("Market: sold %s for %s."), *War.Stash[Index].Name, *Money(Got));
		War.Stash.RemoveAt(Index);
		War.Credits += Got;
		War.CreditsEarned += Got;
		return Got;
	}

	int32 SellAll(FZSWarState& War)
	{
		const int32 Got = StashValue(War);
		UE_LOG(LogZS, Log, TEXT("Market: sold the whole stash (%d pieces) for %s."), War.Stash.Num(), *Money(Got));
		War.Stash.Reset();
		War.Credits += Got;
		War.CreditsEarned += Got;
		return Got;
	}
}
