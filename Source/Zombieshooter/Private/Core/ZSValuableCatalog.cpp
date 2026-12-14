#include "Core/ZSValuableCatalog.h"
#include "Profile/ZSProfileTypes.h"

namespace ZSValuableCatalog
{
	const TArray<FEntry>& All()
	{
		static const TArray<FEntry> Entries = {
			// Cheap: what's lying everywhere.
			{ TEXT("CannedFood"), TEXT("Canned food"), 0, 40, 90, TEXT("/Game/UndergroundBunker/Meshes/SM_Tincan.SM_Tincan"), 13.f },
			{ TEXT("CannedMeat"), TEXT("Canned meat"), 0, 60, 120, TEXT("/Game/UndergroundBunker/Meshes/SM_Tincan2.SM_Tincan2"), 13.f },
			{ TEXT("Water"), TEXT("Bottled water"), 0, 50, 110, TEXT("/Game/UndergroundBunker/Meshes/SM_Bottle.SM_Bottle"), 30.f },
			{ TEXT("Rations"), TEXT("Ration box"), 0, 90, 200, TEXT("/Game/UndergroundBunker/Meshes/SM_Food_box.SM_Food_box"), 38.f },
			{ TEXT("Book"), TEXT("Field manual"), 0, 40, 100, TEXT("/Game/UndergroundBunker/Meshes/SM_Book_1.SM_Book_1"), 24.f },
			{ TEXT("Clock"), TEXT("Brass clock"), 0, 80, 180, TEXT("/Game/UndergroundBunker/Meshes/SM_Clock.SM_Clock"), 28.f },
			{ TEXT("Phone"), TEXT("Old phone"), 0, 70, 160, TEXT("/Game/UndergroundBunker/Meshes/SM_Phone.SM_Phone"), 22.f },
			{ TEXT("Mug"), TEXT("Tin mug"), 0, 25, 60, TEXT("/Game/UndergroundBunker/Meshes/SM_Cup.SM_Cup"), 12.f },
			// Medium: worth going out of your way for.
			{ TEXT("Radio"), TEXT("Field radio"), 1, 450, 900, TEXT("/Game/UndergroundBunker/Meshes/SM_Radio2.SM_Radio2"), 42.f },
			{ TEXT("Fuel"), TEXT("Fuel canister"), 1, 350, 700, TEXT("/Game/UndergroundBunker/Meshes/SM_GasTank.SM_GasTank"), 48.f },
			{ TEXT("Computer"), TEXT("Field computer"), 1, 600, 1200, TEXT("/Game/UndergroundBunker/Meshes/SM_Comp.SM_Comp"), 50.f },
			{ TEXT("Evidence"), TEXT("Evidence box"), 1, 400, 950, TEXT("/Game/UndergroundBunker/Meshes/SM_EvidenceBox.SM_EvidenceBox"), 45.f },
			{ TEXT("Stims"), TEXT("Medical stims"), 1, 500, 1000, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Props/Meshes/SM_TFA_Syringe.SM_TFA_Syringe"), 20.f },
			{ TEXT("AmmoRifle"), TEXT("Rifle ammo can"), 1, 300, 650, TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed"), 32.f },
			{ TEXT("AmmoPistol"), TEXT("Pistol ammo can"), 1, 250, 550, TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_9mm_Closed.SM_Ammobox_9mm_Closed"), 28.f },
			{ TEXT("GoBag"), TEXT("Go-bag"), 1, 500, 1100, TEXT("/Game/PostApocalypticPack/Models/Props/SM_bag.SM_bag"), 55.f },
			{ TEXT("Scanner"), TEXT("Signal scanner"), 1, 700, 1300, TEXT("/Game/UndergroundBunker/Meshes/SM_Device_1.SM_Device_1"), 40.f },
			// Rare: the big scores, more of them deeper into the city.
			{ TEXT("GunCase"), TEXT("Rifle case"), 2, 1800, 3500, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Meshes/SM_TFA_AR_GunCase.SM_TFA_AR_GunCase"), 105.f },
			{ TEXT("ArmsCrate"), TEXT("Military arms crate"), 2, 2500, 4500, TEXT("/Game/UndergroundBunker/Meshes/SM_WeaponBox.SM_WeaponBox"), 110.f },
			{ TEXT("DataCore"), TEXT("Encrypted data core"), 2, 2200, 4200, TEXT("/Game/UndergroundBunker/Meshes/SM_Device_2.SM_Device_2"), 45.f },
			{ TEXT("Gold"), TEXT("Gold bar"), 2, 3000, 5000, nullptr, 22.f },
		};
		return Entries;
	}

	const FEntry* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FEntry& E) { return E.Id == Id; });
	}

	const FEntry& Pick(uint8 Tier, FRandomStream& Rand)
	{
		TArray<const FEntry*, TInlineAllocator<16>> Of;
		for (const FEntry& E : All())
		{
			if (E.Tier == Tier) { Of.Add(&E); }
		}
		return Of.Num() ? *Of[Rand.RandRange(0, Of.Num() - 1)] : All()[0];
	}

	FZSValuable Roll(const FEntry& Entry, FRandomStream& Rand)
	{
		FZSValuable V;
		V.Id = Entry.Id;
		V.Name = Entry.Name;
		V.Tier = Entry.Tier;
		V.Value = FMath::Max(5, FMath::RoundToInt(Rand.FRandRange(Entry.MinValue, Entry.MaxValue) / 5.f) * 5);
		return V;
	}

	FLinearColor TierColor(uint8 Tier)
	{
		switch (Tier)
		{
		case 2: return FLinearColor(1.f, 0.72f, 0.18f, 1.f);    // gold
		case 1: return FLinearColor(0.35f, 0.75f, 1.f, 1.f);    // blue
		default: return FLinearColor(0.85f, 0.85f, 0.8f, 1.f);  // plain
		}
	}

	FText TierName(uint8 Tier)
	{
		switch (Tier)
		{
		case 2: return NSLOCTEXT("ZS", "TierRare", "RARE");
		case 1: return NSLOCTEXT("ZS", "TierMedium", "VALUABLE");
		default: return NSLOCTEXT("ZS", "TierCheap", "SCRAP");
		}
	}
}
