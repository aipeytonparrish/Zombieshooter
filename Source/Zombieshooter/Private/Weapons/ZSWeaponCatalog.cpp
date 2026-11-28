#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSWeapon_TacticalAR.h"
#include "Weapons/ZSWeapon_Pistol.h"
#include "Weapons/ZSWeapon_RD704.h"
#include "Weapons/ZSWeapon_Collection.h"

namespace ZSWeaponCatalog
{
	const TArray<FEntry>& All()
	{
		static const TArray<FEntry> Entries = []()
		{
			TArray<FEntry> E;
			E.Add({ TEXT("PST_P9"), AZSWeapon_Pistol::StaticClass(), NSLOCTEXT("ZS", "Cat_P9", "P9 Sidearm"), true, false, 250, 1,
				{ TEXT("MUZ_SUPPRESSOR"), TEXT("MAG_EXT") },
				NSLOCTEXT("ZS", "Cat_P9D", "Reliable semi-auto sidearm. Cheap to replace, 12 rounds, fast handling.") });
			E.Add({ TEXT("AR_M4"), AZSWeapon_TacticalAR::StaticClass(), NSLOCTEXT("ZS", "Cat_M4", "M4 Tactical"), true, true, 900, 1,
				{ TEXT("OPT_REDDOT"), TEXT("MUZ_SUPPRESSOR"), TEXT("MUZ_BRAKE"), TEXT("UB_VGRIP"), TEXT("MAG_EXT"), TEXT("STK_LIGHT") },
				NSLOCTEXT("ZS", "Cat_M4D", "Versatile 5.56 rifle. Auto / burst / semi, 30 rounds, controllable recoil.") });
			E.Add({ TEXT("AR_RD704"), AZSWeapon_RD704::StaticClass(), NSLOCTEXT("ZS", "Cat_RD704", "RD-704"), false, true, 2400, 4,
				{ TEXT("MUZ_SUPPRESSOR"), TEXT("MUZ_BRAKE"), TEXT("UB_VGRIP"), TEXT("MAG_EXT"), TEXT("STK_LIGHT") },
				NSLOCTEXT("ZS", "Cat_RD704D", "Hard-hitting 7.62 AK platform with a Bravo4 optic. Punches through thin walls and zombie crowds.") });

			// The owner's weapon collection (AZSWeapon_Collection): SMGs, rifles, marksman rifles, each with its own optic;
			// its suppressor, muzzle brake and vertical grip show when those attachments are fitted.
			auto Gun = [&E](const TCHAR* Id, UClass* Class, FText Name, bool bStarter, int32 Price, int32 Level, FText Desc)
			{
				// The gun's name in the import = its class name after "ZSWeapon_".
				const FString Short = Class->GetName().RightChop(FString(TEXT("ZSWeapon_")).Len());
				E.Add({ FName(Id), Class, Name, bStarter, true, Price, Level, AZSWeapon_Collection::AttachmentsFor(*Short), Desc });
			};
			Gun(TEXT("SMG_MP9"), AZSWeapon_MP9::StaticClass(), NSLOCTEXT("ZS", "Cat_MP9", "MP9"), false, 1100, 2,
				NSLOCTEXT("ZS", "Cat_MP9D", "Compact 9 mm SMG with a red dot. 1000 rounds a minute, light in the hands."));
			Gun(TEXT("SMG_MP7"), AZSWeapon_MP7A2::StaticClass(), NSLOCTEXT("ZS", "Cat_MP7", "MP7A2"), false, 1500, 3,
				NSLOCTEXT("ZS", "Cat_MP7D", "4.6 mm PDW, 40-round mags, a Romeo5 dot. Shreds anything up close."));
			Gun(TEXT("AR_SCARL"), AZSWeapon_SCARL::StaticClass(), NSLOCTEXT("ZS", "Cat_SCARL", "SCAR-L"), false, 1700, 4,
				NSLOCTEXT("ZS", "Cat_SCARLD", "Accurate 5.56 rifle with a Romeo8T. Auto / burst / semi."));
			Gun(TEXT("SMG_EVO3"), AZSWeapon_EVO3::StaticClass(), NSLOCTEXT("ZS", "Cat_EVO3", "Scorpion EVO 3"), false, 1600, 5,
				NSLOCTEXT("ZS", "Cat_EVO3D", "Czech 9 mm SMG, 35 rounds, steady in long bursts."));
			Gun(TEXT("SMG_MPX"), AZSWeapon_MPX::StaticClass(), NSLOCTEXT("ZS", "Cat_MPX", "SIG MPX"), false, 1800, 7,
				NSLOCTEXT("ZS", "Cat_MPXD", "Hard-hitting 9 mm carbine on iron sights. Fast, flat, forgiving."));
			Gun(TEXT("AR_M4A1"), AZSWeapon_M4A1::StaticClass(), NSLOCTEXT("ZS", "Cat_M4A1", "M4A1 Drum"), false, 2600, 8,
				NSLOCTEXT("ZS", "Cat_M4A1D", "5.56 carbine on a 60-round drum. Holds the line through a whole wave."));
			Gun(TEXT("SMG_VECTOR"), AZSWeapon_Vector::StaticClass(), NSLOCTEXT("ZS", "Cat_Vector", "Vector .45"), false, 2200, 9,
				NSLOCTEXT("ZS", "Cat_VectorD", "1100 rounds a minute with almost no climb. Empties fast."));
			Gun(TEXT("AR_MK47"), AZSWeapon_MK47::StaticClass(), NSLOCTEXT("ZS", "Cat_MK47", "Mk47 Mutant"), false, 2400, 10,
				NSLOCTEXT("ZS", "Cat_MK47D", "7.62 AK punch on an AR body, with a HAMR scope."));
			Gun(TEXT("DMR_G28P"), AZSWeapon_G28P::StaticClass(), NSLOCTEXT("ZS", "Cat_G28P", "G28 Patrol"), false, 2800, 11,
				NSLOCTEXT("ZS", "Cat_G28PD", "Light marksman rifle with a 1-8x scope. Fast follow-ups, one-shots early rounds."));
			Gun(TEXT("AR_SA58"), AZSWeapon_SA58::StaticClass(), NSLOCTEXT("ZS", "Cat_SA58", "SA-58 FAL"), false, 2600, 12,
				NSLOCTEXT("ZS", "Cat_SA58D", "Full-power 7.62 battle rifle with an EOTech. Kicks hard, hits harder."));
			Gun(TEXT("DMR_SR25"), AZSWeapon_SR25::StaticClass(), NSLOCTEXT("ZS", "Cat_SR25", "SR-25"), false, 3200, 13,
				NSLOCTEXT("ZS", "Cat_SR25D", "Semi-auto 7.62 marksman rifle with a 6x scope."));
			Gun(TEXT("AR_SCARH"), AZSWeapon_SCARH::StaticClass(), NSLOCTEXT("ZS", "Cat_SCARH", "SCAR-H"), false, 3000, 14,
				NSLOCTEXT("ZS", "Cat_SCARHD", "7.62 SCAR: heavy rounds that go through two zombies."));
			Gun(TEXT("DMR_RSASS"), AZSWeapon_RSASS::StaticClass(), NSLOCTEXT("ZS", "Cat_RSASS", "R11 RSASS"), false, 3400, 15,
				NSLOCTEXT("ZS", "Cat_RSASSD", "Precision semi-auto with a Razor HD scope. Headshots from across the street."));
			Gun(TEXT("DMR_G28"), AZSWeapon_G28::StaticClass(), NSLOCTEXT("ZS", "Cat_G28", "HK G28"), false, 3800, 17,
				NSLOCTEXT("ZS", "Cat_G28D", "Long-range marksman rifle with a 3-20x scope."));
			Gun(TEXT("DMR_MK18"), AZSWeapon_MK18::StaticClass(), NSLOCTEXT("ZS", "Cat_MK18", "Mk18 Mjolnir .338"), false, 5000, 20,
				NSLOCTEXT("ZS", "Cat_MK18D", ".338 Lapua: ten rounds, each one goes through a whole line of the dead."));
			return E;
		}();
		return Entries;
	}

	const FEntry* Find(FName ItemId)
	{
		return All().FindByPredicate([ItemId](const FEntry& E) { return E.ItemId == ItemId; });
	}

	FText DisplayName(FName ItemId)
	{
		const FEntry* E = Find(ItemId);
		return E ? E->DisplayName : FText::FromName(ItemId);
	}

	const TArray<FAttachment>& Attachments()
	{
		static const TArray<FAttachment> List = []()
		{
			TArray<FAttachment> A;
			A.Add({ TEXT("OPT_REDDOT"), NSLOCTEXT("ZS", "Att_RedDot", "Reflex Sight"), EZSAttachmentSlot::Optic, 450, 2,
				NSLOCTEXT("ZS", "Att_RedDotD", "Faster aim-down-sights (-12 %) and a little more zoom."),
				[](FZSWeaponStats& S) { S.ADSTime *= 0.88f; S.ADSFOVMultiplier = FMath::Min(S.ADSFOVMultiplier, 0.78f); } });
			A.Add({ TEXT("MUZ_SUPPRESSOR"), NSLOCTEXT("ZS", "Att_Supp", "Suppressor"), EZSAttachmentSlot::Muzzle, 700, 8,
				NSLOCTEXT("ZS", "Att_SuppD", "-10 % recoil, quieter, but -15 % damage range."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R *= 0.9f; } S.FalloffStart *= 0.85f; S.FalloffEnd *= 0.85f; S.MuzzlePoint.X += 16.f; } });
			A.Add({ TEXT("MUZ_BRAKE"), NSLOCTEXT("ZS", "Att_Brake", "Muzzle Brake"), EZSAttachmentSlot::Muzzle, 550, 4,
				NSLOCTEXT("ZS", "Att_BrakeD", "-18 % vertical recoil."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R.Y *= 0.82f; } } });
			A.Add({ TEXT("UB_VGRIP"), NSLOCTEXT("ZS", "Att_VGrip", "Vertical Grip"), EZSAttachmentSlot::Underbarrel, 500, 6,
				NSLOCTEXT("ZS", "Att_VGripD", "-12 % recoil, -10 % hip-fire spread."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R *= 0.88f; } S.HipSpread *= 0.9f; } });
			A.Add({ TEXT("MAG_EXT"), NSLOCTEXT("ZS", "Att_ExtMag", "Extended Mag"), EZSAttachmentSlot::Magazine, 650, 10,
				NSLOCTEXT("ZS", "Att_ExtMagD", "+50 % magazine size, reloads 10 % slower."),
				[](FZSWeaponStats& S) { S.MagSize = FMath::RoundToInt(S.MagSize * 1.5f); S.TacticalReloadTime *= 1.1f; S.EmptyReloadTime *= 1.1f; } });
			A.Add({ TEXT("STK_LIGHT"), NSLOCTEXT("ZS", "Att_Stock", "Light Stock"), EZSAttachmentSlot::Stock, 400, 12,
				NSLOCTEXT("ZS", "Att_StockD", "-15 % aim-down-sights time, -15 % moving spread, +5 % recoil."),
				[](FZSWeaponStats& S) { S.ADSTime *= 0.85f; S.MoveSpread *= 0.85f; for (FVector2D& R : S.RecoilPattern) { R *= 1.05f; } } });
			return A;
		}();
		return List;
	}

	const FAttachment* FindAttachment(FName Id)
	{
		return Attachments().FindByPredicate([Id](const FAttachment& A) { return A.Id == Id; });
	}

	FText SlotName(EZSAttachmentSlot Slot)
	{
		switch (Slot)
		{
		case EZSAttachmentSlot::Optic:       return NSLOCTEXT("ZS", "Slot_Optic", "Optic");
		case EZSAttachmentSlot::Muzzle:      return NSLOCTEXT("ZS", "Slot_Muzzle", "Muzzle");
		case EZSAttachmentSlot::Underbarrel: return NSLOCTEXT("ZS", "Slot_Under", "Underbarrel");
		case EZSAttachmentSlot::Magazine:    return NSLOCTEXT("ZS", "Slot_Mag", "Magazine");
		case EZSAttachmentSlot::Stock:       return NSLOCTEXT("ZS", "Slot_Stock", "Stock");
		}
		return FText::GetEmpty();
	}

	const TArray<FCamo>& Camos()
	{
		static const TArray<FCamo> List = []()
		{
			TArray<FCamo> C;
			auto Add = [&C](const TCHAR* Id, FText Name, int32 Level, FLinearColor A, FLinearColor B, FLinearColor Cc, float Scale, float Metal = 0.f, float Emissive = 0.f)
			{
				C.Add({ FName(Id), Name, Level, A, B, Cc, Scale, Metal, Emissive });
			};
			Add(TEXT("NONE"), NSLOCTEXT("ZS", "CamoNone", "Factory"), 1, FLinearColor::Black, FLinearColor::Black, FLinearColor::Black, 1.f);
			Add(TEXT("WOODLAND"), NSLOCTEXT("ZS", "CamoWood", "Woodland"), 3, FLinearColor(0.02f, 0.025f, 0.012f), FLinearColor(0.07f, 0.09f, 0.03f), FLinearColor(0.16f, 0.13f, 0.07f), 1.f);
			Add(TEXT("DESERT"), NSLOCTEXT("ZS", "CamoDesert", "Desert"), 6, FLinearColor(0.2f, 0.14f, 0.07f), FLinearColor(0.36f, 0.27f, 0.15f), FLinearColor(0.52f, 0.43f, 0.28f), 1.3f);
			Add(TEXT("URBAN"), NSLOCTEXT("ZS", "CamoUrban", "Urban"), 9, FLinearColor(0.02f, 0.02f, 0.022f), FLinearColor(0.12f, 0.12f, 0.13f), FLinearColor(0.4f, 0.4f, 0.42f), 0.8f);
			Add(TEXT("ARCTIC"), NSLOCTEXT("ZS", "CamoArctic", "Arctic"), 12, FLinearColor(0.25f, 0.28f, 0.32f), FLinearColor(0.55f, 0.6f, 0.66f), FLinearColor(0.85f, 0.88f, 0.9f), 1.2f);
			Add(TEXT("TIGER"), NSLOCTEXT("ZS", "CamoTiger", "Tiger"), 15, FLinearColor(0.01f, 0.008f, 0.005f), FLinearColor(0.35f, 0.12f, 0.02f), FLinearColor(0.6f, 0.25f, 0.04f), 0.6f);
			Add(TEXT("CRIMSON"), NSLOCTEXT("ZS", "CamoCrimson", "Crimson"), 18, FLinearColor(0.03f, 0.0f, 0.0f), FLinearColor(0.2f, 0.01f, 0.01f), FLinearColor(0.45f, 0.03f, 0.02f), 0.9f);
			Add(TEXT("BLOODSOAKED"), NSLOCTEXT("ZS", "CamoBlood", "Blood-Soaked"), 21, FLinearColor(0.015f, 0.0f, 0.0f), FLinearColor(0.09f, 0.004f, 0.002f), FLinearColor(0.05f, 0.05f, 0.05f), 1.6f);
			Add(TEXT("GOLD"), NSLOCTEXT("ZS", "CamoGold", "Gold"), 25, FLinearColor(0.6f, 0.4f, 0.1f), FLinearColor(0.85f, 0.62f, 0.22f), FLinearColor(1.f, 0.8f, 0.4f), 2.f, 1.f);
			Add(TEXT("DARKMATTER"), NSLOCTEXT("ZS", "CamoDark", "Dark Matter"), 30, FLinearColor(0.01f, 0.0f, 0.02f), FLinearColor(0.08f, 0.0f, 0.15f), FLinearColor(0.3f, 0.05f, 0.6f), 0.7f, 0.3f, 2.f);
			return C;
		}();
		return List;
	}

	const FCamo* FindCamo(FName Id)
	{
		return Camos().FindByPredicate([Id](const FCamo& C) { return C.Id == Id; });
	}
}
