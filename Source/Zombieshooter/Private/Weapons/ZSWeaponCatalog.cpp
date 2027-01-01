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
			E.Add({ TEXT("SF_PISTOL"), AZSWeapon_SFPistol::StaticClass(), NSLOCTEXT("ZS", "Cat_SFPistol", "MK25 Pistol"), false, false, 250, 1,
				{ TEXT("MAG_EXT") },
				NSLOCTEXT("ZS", "Cat_SFPistolD", "The team's sidearm: fifteen rounds of 9 mm and a light under the barrel.") });
			E.Add({ TEXT("SF_COMPACT"), AZSWeapon_SFCompact::StaticClass(), NSLOCTEXT("ZS", "Cat_SFCompact", "MK27 Pistol"), false, false, 250, 1, {},
				NSLOCTEXT("ZS", "Cat_SFCompactD", "Smaller, lighter, thirteen rounds of 9 mm.") });
			E.Add({ TEXT("SF_P45"), AZSWeapon_SFP45::StaticClass(), NSLOCTEXT("ZS", "Cat_SFP45", "Full-Size .45 Pistol"), false, false, 250, 1, {},
				NSLOCTEXT("ZS", "Cat_SFP45D", "Twelve rounds of .45 and a threaded barrel. Big, and it knows it.") });
			E.Add({ TEXT("SF_P1911"), AZSWeapon_SFP1911::StaticClass(), NSLOCTEXT("ZS", "Cat_SFP1911", "M1911 .45 Pistol"), false, false, 250, 1, {},
				NSLOCTEXT("ZS", "Cat_SFP1911D", "Eight rounds of .45 behind walnut. A hundred years old and still first choice for some.") });
			E.Add({ TEXT("AR_M4"), AZSWeapon_TacticalAR::StaticClass(), NSLOCTEXT("ZS", "Cat_M4", "M4 Tactical"), true, true, 900, 1,
				{ TEXT("OPT_REDDOT"), TEXT("MUZ_SUPPRESSOR"), TEXT("MUZ_BRAKE"), TEXT("UB_VGRIP"), TEXT("MAG_EXT"), TEXT("STK_LIGHT") },
				NSLOCTEXT("ZS", "Cat_M4D", "Versatile 5.56 rifle. Auto / burst / semi, 30 rounds, controllable recoil.") });
			E.Add({ TEXT("AR_RD704"), AZSWeapon_RD704::StaticClass(), NSLOCTEXT("ZS", "Cat_RD704", "RD-704"), false, true, 2400, 4,
				{ TEXT("MUZ_SUPPRESSOR"), TEXT("MUZ_BRAKE"), TEXT("UB_VGRIP"), TEXT("MAG_EXT"), TEXT("STK_LIGHT") },
				NSLOCTEXT("ZS", "Cat_RD704D", "Hard-hitting 7.62 AK platform with a Bravo4 optic. Punches through thin walls and the man behind them.") });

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
			Gun(TEXT("AR_AKS74"), AZSWeapon_AKS74::StaticClass(), NSLOCTEXT("ZS", "Cat_AKS74", "AKS-74"), false, 1400, 3,
				NSLOCTEXT("ZS", "Cat_AKS74D", "5.45 Kalashnikov with a folding stock and iron sights. Rugged, steady, everywhere."));
			Gun(TEXT("AR_AKS74T"), AZSWeapon_AKS74T::StaticClass(), NSLOCTEXT("ZS", "Cat_AKS74T", "AKS-74 Tactical"), false, 2000, 6,
				NSLOCTEXT("ZS", "Cat_AKS74TD", "The AKS-74 in a polymer kit on a 60-round drum. Long bursts, slower reloads."));
			Gun(TEXT("SMG_MP5"), AZSWeapon_MP5::StaticClass(), NSLOCTEXT("ZS", "Cat_MP5", "MP5"), false, 900, 1,
				NSLOCTEXT("ZS", "Cat_MP5D", "The classic 9 mm room-clearer. Smooth, accurate and easy to hold on target in a doorway."));
			Gun(TEXT("AR_A15"), AZSWeapon_A15::StaticClass(), NSLOCTEXT("ZS", "Cat_A15", "A15 Carbine"), false, 1200, 2,
				NSLOCTEXT("ZS", "Cat_A15D", "5.56 carbine on iron sights. Light, quick to the shoulder, the pattern every team knows."));
			Gun(TEXT("SMG_UMP45"), AZSWeapon_UMP45::StaticClass(), NSLOCTEXT("ZS", "Cat_UMP45", "UMP45"), false, 1500, 4,
				NSLOCTEXT("ZS", "Cat_UMP45D", "Slow, heavy .45: hits like a rifle inside a room, 25 rounds."));
			Gun(TEXT("AR_T21"), AZSWeapon_T21::StaticClass(), NSLOCTEXT("ZS", "Cat_T21", "T21 Bullpup"), false, 1900, 5,
				NSLOCTEXT("ZS", "Cat_T21D", "Bullpup 5.56: a full-length barrel in a carbine's length. Handy in rooms, steady at range."));
			Gun(TEXT("AR_SCARL"), AZSWeapon_SCARL::StaticClass(), NSLOCTEXT("ZS", "Cat_SCARL", "SCAR-L"), false, 1700, 4,
				NSLOCTEXT("ZS", "Cat_SCARLD", "Accurate 5.56 rifle with a Romeo8T. Auto / burst / semi."));
			Gun(TEXT("SMG_EVO3"), AZSWeapon_EVO3::StaticClass(), NSLOCTEXT("ZS", "Cat_EVO3", "Scorpion EVO 3"), false, 1600, 5,
				NSLOCTEXT("ZS", "Cat_EVO3D", "Czech 9 mm SMG, 35 rounds, steady in long bursts."));
			Gun(TEXT("SMG_MPX"), AZSWeapon_MPX::StaticClass(), NSLOCTEXT("ZS", "Cat_MPX", "SIG MPX"), false, 1800, 7,
				NSLOCTEXT("ZS", "Cat_MPXD", "Hard-hitting 9 mm carbine on iron sights. Fast, flat, forgiving."));
			Gun(TEXT("AR_M4A1"), AZSWeapon_M4A1::StaticClass(), NSLOCTEXT("ZS", "Cat_M4A1", "M4A1 Drum"), false, 2600, 8,
				NSLOCTEXT("ZS", "Cat_M4A1D", "5.56 carbine on a 60-round drum. Long suppressing bursts without a reload."));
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
				NSLOCTEXT("ZS", "Cat_SCARHD", "7.62 SCAR: heavy rounds that go through cover and plate carriers."));
			Gun(TEXT("DMR_RSASS"), AZSWeapon_RSASS::StaticClass(), NSLOCTEXT("ZS", "Cat_RSASS", "R11 RSASS"), false, 3400, 15,
				NSLOCTEXT("ZS", "Cat_RSASSD", "Precision semi-auto with a Razor HD scope. Headshots from across the street."));
			Gun(TEXT("DMR_G28"), AZSWeapon_G28::StaticClass(), NSLOCTEXT("ZS", "Cat_G28", "HK G28"), false, 3800, 17,
				NSLOCTEXT("ZS", "Cat_G28D", "Long-range marksman rifle with a 3-20x scope."));
			Gun(TEXT("DMR_MK18"), AZSWeapon_MK18::StaticClass(), NSLOCTEXT("ZS", "Cat_MK18", "Mk18 Mjolnir .338"), false, 5000, 20,
				NSLOCTEXT("ZS", "Cat_MK18D", ".338 Lapua: ten rounds, each one through a mud wall and out the other side."));
			// 1947 (the owner's Meshy AI guns): the US's blue-lit guns and the Reich's red-lit ones. Level 1, so a mission
			// can issue them on any profile; not starters, so the zombie modes' market does not offer them.
			Gun(TEXT("WW_THOMPSON"), AZSWeapon_Thompson::StaticClass(), NSLOCTEXT("ZS", "Cat_WWThompson", "M1A1 Thompson-X"), false, 1200, 1,
				NSLOCTEXT("ZS", "Cat_WWThompsonD", "The .45 Thompson rebuilt round a charge cell: 30 rounds, heavy, steady in a room."));
			Gun(TEXT("WW_GARAND"), AZSWeapon_Garand::StaticClass(), NSLOCTEXT("ZS", "Cat_WWGarand", "M1 Garand-X"), false, 1400, 1,
				NSLOCTEXT("ZS", "Cat_WWGarandD", "Eight charged .30-06 rounds under a reflex sight. Two hits put a converted man down."));
			Gun(TEXT("WW_BAR"), AZSWeapon_BAR::StaticClass(), NSLOCTEXT("ZS", "Cat_WWBAR", "M1918 BAR-X"), false, 1800, 1,
				NSLOCTEXT("ZS", "Cat_WWBARD", "The Browning Automatic Rifle on a bipod: 30 rounds of .30-06 on full auto."));
			Gun(TEXT("WW_G41B"), AZSWeapon_G41B::StaticClass(), NSLOCTEXT("ZS", "Cat_WWG41B", "Gewehr 41 (captured)"), false, 1600, 1,
				NSLOCTEXT("ZS", "Cat_WWG41BD", "A Reich rifle the US took and refitted with a blue magnifier: ten rounds, reaching."));
			Gun(TEXT("WW_MP40"), AZSWeapon_MP40::StaticClass(), NSLOCTEXT("ZS", "Cat_WWMP40", "MP 40/47"), false, 1200, 1,
				NSLOCTEXT("ZS", "Cat_WWMP40D", "The Reich's 9 mm machine pistol with a red cell in the magazine. Slow-firing, easy to hold."));
			Gun(TEXT("WW_G41"), AZSWeapon_G41::StaticClass(), NSLOCTEXT("ZS", "Cat_WWG41", "Gewehr 41/47"), false, 1400, 1,
				NSLOCTEXT("ZS", "Cat_WWG41D", "Semi-automatic 7.92 mm rifle, a red-lit barrel and a reflex sight."));
			Gun(TEXT("WW_MG42"), AZSWeapon_MG42::StaticClass(), NSLOCTEXT("ZS", "Cat_WWMG42", "MG 42/47"), false, 2400, 1,
				NSLOCTEXT("ZS", "Cat_WWMG42D", "The buzz-saw on a 75-round drum. Pins a squad down at any range."));
			// The SEAL raid's own (Tools/Seal): issued by the raid, not sold in the zombie modes' market.
			Gun(TEXT("SF_CQB"), AZSWeapon_SFCQB::StaticClass(), NSLOCTEXT("ZS", "Cat_SFCQB", "MK18 Carbine"), false, 1800, 1,
				NSLOCTEXT("ZS", "Cat_SFCQBD", "Short 5.56 carbine under a holographic sight. Made for doorways; still honest at a hundred metres."));
			Gun(TEXT("SF_SCAR"), AZSWeapon_SFSCAR::StaticClass(), NSLOCTEXT("ZS", "Cat_SFSCAR", "MK17 Battle Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFSCARD", "Full-power 7.62 in twenties. It goes through the door, the man and the wall behind him."));
			Gun(TEXT("SF_DMR"), AZSWeapon_SFDMR::StaticClass(), NSLOCTEXT("ZS", "Cat_SFDMR", "MK11 Marksman Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFDMRD", "A long, quiet barrel under a real scope. One round a man, if you wait for it."));
			Gun(TEXT("SF_LMG"), AZSWeapon_SFLMG::StaticClass(), NSLOCTEXT("ZS", "Cat_SFLMG", "MK46 Machine Gun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFLMGD", "A hundred linked rounds in a soft pouch. Heavy, slow to the shoulder, and nobody looks up while it talks."));
			Gun(TEXT("SF_SHOT"), AZSWeapon_SFShot::StaticClass(), NSLOCTEXT("ZS", "Cat_SFShot", "Breaching Shotgun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFShotD", "Seven shells for the far side of a door."));
			Gun(TEXT("SF_M4"), AZSWeapon_SFM4::StaticClass(), NSLOCTEXT("ZS", "Cat_SFM4", "M4A1 Carbine"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFM4D", "The rifle everything else is compared with."));
			Gun(TEXT("SF_416"), AZSWeapon_SF416::StaticClass(), NSLOCTEXT("ZS", "Cat_SF416", "Type 416 Carbine"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SF416D", "A piston where the gas tube used to be."));
			Gun(TEXT("SF_MK48"), AZSWeapon_SFMK48::StaticClass(), NSLOCTEXT("ZS", "Cat_SFMK48", "MK48 Machine Gun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFMK48D", "A hundred rounds of 7.62 in a soft pouch."));
			Gun(TEXT("SF_BOLT"), AZSWeapon_SFBolt::StaticClass(), NSLOCTEXT("ZS", "Cat_SFBolt", "MK13 Sniper Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFBoltD", "Five rounds of .300 magnum and a bolt to work between them."));
			Gun(TEXT("SF_PDW"), AZSWeapon_SFPDW::StaticClass(), NSLOCTEXT("ZS", "Cat_SFPDW", "Compact PDW"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFPDWD", "Small, quick, forty rounds."));
			Gun(TEXT("SF_SMG"), AZSWeapon_SFSMG::StaticClass(), NSLOCTEXT("ZS", "Cat_SFSMG", "SD9 Submachine Gun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFSMGD", "Nine millimetre with the suppressor built round the barrel. The bolt is the loudest part of it."));
			Gun(TEXT("SF_BLK"), AZSWeapon_SFBLK::StaticClass(), NSLOCTEXT("ZS", "Cat_SFBLK", ".300 Quiet Carbine"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFBLKD", "A heavy slow bullet and a suppressor nobody takes off."));
			Gun(TEXT("SF_LONG"), AZSWeapon_SFLong::StaticClass(), NSLOCTEXT("ZS", "Cat_SFLong", "M16A4 Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFLongD", "Twenty inches of barrel and a carrying handle. No glass, no rails, no trouble."));
			Gun(TEXT("SF_SPR"), AZSWeapon_SFSPR::StaticClass(), NSLOCTEXT("ZS", "Cat_SFSPR", "MK12 Special Purpose Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFSPRD", "A 5.56 built for the far end of the orchard. Kicks like nothing at all."));
			Gun(TEXT("SF_EBR"), AZSWeapon_SFEBR::StaticClass(), NSLOCTEXT("ZS", "Cat_SFEBR", "Scout Chassis Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFEBRD", "Ten rounds of 7.62 and a short bolt in an aluminium chassis. Half the weight of the big one."));
			Gun(TEXT("SF_AR10"), AZSWeapon_SFAR10::StaticClass(), NSLOCTEXT("ZS", "Cat_SFAR10", "M110K Carbine"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFAR10D", "The carbine he already knows, in 7.62."));
			Gun(TEXT("SF_AUTO"), AZSWeapon_SFAuto::StaticClass(), NSLOCTEXT("ZS", "Cat_SFAuto", "M1014 Shotgun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFAutoD", "Seven shells as fast as he can pull. Nobody has to work the forend."));
			Gun(TEXT("SF_FIFTY"), AZSWeapon_SFFifty::StaticClass(), NSLOCTEXT("ZS", "Cat_SFFifty", "M107 Anti-Materiel Rifle"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFFiftyD", "Half an inch across. It was made for engines."));
			Gun(TEXT("SF_MG60"), AZSWeapon_SFMG60::StaticClass(), NSLOCTEXT("ZS", "Cat_SFMG60", "MK43 Machine Gun"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFMG60D", "The old Teams' gun, cut down, with a grip under the barrel. Slow, and it does not stop."));
			Gun(TEXT("SF_AKS"), AZSWeapon_SFAKS::StaticClass(), NSLOCTEXT("ZS", "Cat_SFAKS", "Captured Short AK"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFAKSD", "Folded, it fits under a coat. It came out from under one."));
			Gun(TEXT("SF_AK"), AZSWeapon_SFAK::StaticClass(), NSLOCTEXT("ZS", "Cat_SFAK", "AKM"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFAKD", "Taken off the valley's men: old wood, worn steel, still hits hard."));
			Gun(TEXT("SF_PKM"), AZSWeapon_SFPKM::StaticClass(), NSLOCTEXT("ZS", "Cat_SFPKM", "PKM"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFPKMD", "Their belt-fed gun, and the reason you do not cross open ground."));
			Gun(TEXT("SF_SVD"), AZSWeapon_SFSVD::StaticClass(), NSLOCTEXT("ZS", "Cat_SFSVD", "SVD"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFSVDD", "Their marksman's rifle: ten rounds and an old glass."));
			Gun(TEXT("SF_RPG"), AZSWeapon_SFRPG::StaticClass(), NSLOCTEXT("ZS", "Cat_SFRPG", "RPG-7"), false, 2200, 1,
				NSLOCTEXT("ZS", "Cat_SFRPGD", "One round at a time, and everybody on the street hears somebody shout its name."));
			// (30 December, the owner: "make sure nothing from the previous game is in this game, meaning nothing from the World
			// War II or any of those guns or characters". The older games' guns are off the list: nothing can hand one out. A
			// save that owns one keeps its line; it is never shown.)
			E.RemoveAll([](const FEntry& X) { return !X.ItemId.ToString().StartsWith(TEXT("SF_")); });
			// Every gun takes the three loads (the ammo slot).
			for (FEntry& X : E)
			{
				X.Attachments.Append({ TEXT("AMMO_HP"), TEXT("AMMO_AP"), TEXT("AMMO_INC") });
			}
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
			A.Add({ TEXT("OPT_MICRO"), NSLOCTEXT("ZS", "Att_Micro", "Micro Dot"), EZSAttachmentSlot::Optic, 350, 2,
				NSLOCTEXT("ZS", "Att_MicroD", "A tiny, low dot sight. Fastest aim-down-sights (-15 %), no zoom."),
				[](FZSWeaponStats& S) { S.ADSTime *= 0.85f; } });
			A.Add({ TEXT("OPT_HOLO"), NSLOCTEXT("ZS", "Att_Holo", "Holographic Sight"), EZSAttachmentSlot::Optic, 550, 5,
				NSLOCTEXT("ZS", "Att_HoloD", "Open window, big bright dot: -8 % aim-down-sights time, -10 % spread while aiming on the move."),
				[](FZSWeaponStats& S) { S.ADSTime *= 0.92f; S.MoveSpread *= 0.9f; } });
			A.Add({ TEXT("MUZ_SUPPRESSOR"), NSLOCTEXT("ZS", "Att_Supp", "Suppressor"), EZSAttachmentSlot::Muzzle, 700, 8,
				NSLOCTEXT("ZS", "Att_SuppD", "-10 % recoil, quieter, but -15 % damage range."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R *= 0.9f; } S.FalloffStart *= 0.85f; S.FalloffEnd *= 0.85f; S.MuzzlePoint.X += 16.f; } });
			// The SEAL armoury's own (ZSSealGuns).
			A.Add({ TEXT("OPT_PRISM"), NSLOCTEXT("ZS", "Att_Prism", "Compact 4x Prism"), EZSAttachmentSlot::Optic, 2200, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.05f; } });
			A.Add({ TEXT("OPT_ELCAN"), NSLOCTEXT("ZS", "Att_Elcan", "Combat Scope, 4x"), EZSAttachmentSlot::Optic, 3600, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.08f; for (FVector2D& R : S.RecoilPattern) { R *= 0.96f; } } });
			A.Add({ TEXT("OPT_LPVO"), NSLOCTEXT("ZS", "Att_Lpvo", "Variable Scope"), EZSAttachmentSlot::Optic, 4200, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.1f; } });
			A.Add({ TEXT("MUZ_CAN"), NSLOCTEXT("ZS", "Att_Can", "Heavy Suppressor"), EZSAttachmentSlot::Muzzle, 1800, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.04f; for (FVector2D& R : S.RecoilPattern) { R *= 0.95f; } } });
			A.Add({ TEXT("UB_BIPOD"), NSLOCTEXT("ZS", "Att_Bipod", "Folding Bipod"), EZSAttachmentSlot::Underbarrel, 1400, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.05f; S.SwayScale *= 0.7f; } });
			A.Add({ TEXT("OPT_REFLEX"), NSLOCTEXT("ZS", "Att_Reflex7", "Mini Reflex"), EZSAttachmentSlot::Optic, 1100, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.86f; } });
			A.Add({ TEXT("OPT_TUBE"), NSLOCTEXT("ZS", "Att_Tube7", "Long Tube Red Dot"), EZSAttachmentSlot::Optic, 1300, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.93f; S.MoveSpread *= 0.92f; } });
			A.Add({ TEXT("OPT_HYBRID"), NSLOCTEXT("ZS", "Att_Hybrid7", "Holo and Magnifier, 3x"), EZSAttachmentSlot::Optic, 2600, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.03f; } });
			A.Add({ TEXT("OPT_PIGGY"), NSLOCTEXT("ZS", "Att_Piggy7", "Six-Power and Backup Dot"), EZSAttachmentSlot::Optic, 6200, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.12f; } });
			A.Add({ TEXT("OPT_TEN"), NSLOCTEXT("ZS", "Att_Ten7", "Long Range Scope, 8 to 12x"), EZSAttachmentSlot::Optic, 7800, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.18f; S.SwayScale *= 0.9f; } });
			A.Add({ TEXT("MUZ_SHORT"), NSLOCTEXT("ZS", "Att_Short7", "Short Suppressor"), EZSAttachmentSlot::Muzzle, 1500, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.97f; } });
			A.Add({ TEXT("MUZ_PRONG"), NSLOCTEXT("ZS", "Att_Prong7", "Four-Prong Flash Hider"), EZSAttachmentSlot::Muzzle, 700, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.98f; } });
			A.Add({ TEXT("UB_STUBBY"), NSLOCTEXT("ZS", "Att_Stubby7", "Stubby Grip"), EZSAttachmentSlot::Underbarrel, 700, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.96f; for (FVector2D& R : S.RecoilPattern) { R *= 0.93f; } } });
			A.Add({ TEXT("UB_ANGLED"), NSLOCTEXT("ZS", "Att_Angled7", "Angled Grip"), EZSAttachmentSlot::Underbarrel, 950, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.93f; for (FVector2D& R : S.RecoilPattern) { R *= 0.95f; } } });
			A.Add({ TEXT("UB_STOP"), NSLOCTEXT("ZS", "Att_Stop7", "Hand Stop"), EZSAttachmentSlot::Underbarrel, 450, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 0.95f; } });
			A.Add({ TEXT("UB_POD"), NSLOCTEXT("ZS", "Att_Pod7", "Grip With Legs"), EZSAttachmentSlot::Underbarrel, 1900, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.ADSTime *= 1.03f; S.SwayScale *= 0.8f; for (FVector2D& R : S.RecoilPattern) { R *= 0.92f; } } });
			A.Add({ TEXT("LAS_MINI"), NSLOCTEXT("ZS", "Att_Mini7", "Pocket Laser"), EZSAttachmentSlot::Laser, 700, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.bLaser = true; S.HipSpread *= 0.8f; } });
			A.Add({ TEXT("LAS_DUAL"), NSLOCTEXT("ZS", "Att_Dual7", "Twin Beam Unit"), EZSAttachmentSlot::Laser, 3400, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.bLaser = true; S.bTacLight = true; S.HipSpread *= 0.7f; } });
			A.Add({ TEXT("LAS_BIG"), NSLOCTEXT("ZS", "Att_Big7", "Long Throw Light"), EZSAttachmentSlot::Laser, 1700, 1, FText::GetEmpty(), [](FZSWeaponStats& S) { S.bTacLight = true; S.HipSpread *= 0.92f; } });
			A.Add({ TEXT("MUZ_BRAKE"), NSLOCTEXT("ZS", "Att_Brake", "Muzzle Brake"), EZSAttachmentSlot::Muzzle, 550, 4,
				NSLOCTEXT("ZS", "Att_BrakeD", "-18 % vertical recoil."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R.Y *= 0.82f; } } });
			A.Add({ TEXT("UB_VGRIP"), NSLOCTEXT("ZS", "Att_VGrip", "Vertical Grip"), EZSAttachmentSlot::Underbarrel, 500, 6,
				NSLOCTEXT("ZS", "Att_VGripD", "-12 % recoil, -10 % hip-fire spread."),
				[](FZSWeaponStats& S) { for (FVector2D& R : S.RecoilPattern) { R *= 0.88f; } S.HipSpread *= 0.9f; } });
			A.Add({ TEXT("MAG_EXT"), NSLOCTEXT("ZS", "Att_ExtMag", "Extended Mag"), EZSAttachmentSlot::Magazine, 650, 10,
				NSLOCTEXT("ZS", "Att_ExtMagD", "+50 % magazine size, reloads 10 % slower."),
				[](FZSWeaponStats& S) { S.MagSize = FMath::RoundToInt(S.MagSize * 1.5f); S.TacticalReloadTime *= 1.1f; S.EmptyReloadTime *= 1.1f; } });
			A.Add({ TEXT("LAS_LIGHT"), NSLOCTEXT("ZS", "Att_TacLight", "Tactical Light"), EZSAttachmentSlot::Laser, 500, 2,
				NSLOCTEXT("ZS", "Att_TacLightD", "Gun-mounted light: your flashlight [L] gets brighter and longer, and anyone caught in its beam is dazzled and takes +10 % damage. -10 % hip-fire spread."),
				[](FZSWeaponStats& S) { S.bTacLight = true; S.HipSpread *= 0.9f; } });
			A.Add({ TEXT("LAS_LASER"), NSLOCTEXT("ZS", "Att_Laser", "Laser Sight"), EZSAttachmentSlot::Laser, 650, 4,
				NSLOCTEXT("ZS", "Att_LaserD", "A red beam and dot show where your hip-fire goes. -30 % hip-fire spread."),
				[](FZSWeaponStats& S) { S.bLaser = true; S.HipSpread *= 0.7f; } });
			A.Add({ TEXT("LAS_COMBO"), NSLOCTEXT("ZS", "Att_Combo", "Light + Laser Module"), EZSAttachmentSlot::Laser, 950, 9,
				NSLOCTEXT("ZS", "Att_ComboD", "Both in one housing: the laser (-20 % hip-fire spread) and the bright weapon light."),
				[](FZSWeaponStats& S) { S.bLaser = true; S.bTacLight = true; S.HipSpread *= 0.8f; } });
			// Ammo: the answer to plate carriers (or a harder-hitting load for men without them).
			A.Add({ TEXT("AMMO_HP"), NSLOCTEXT("ZS", "Att_AmmoHP", "Hollow-Point Rounds"), EZSAttachmentSlot::Ammo, 600, 3,
				NSLOCTEXT("ZS", "Att_AmmoHPD", "+15 % damage to flesh, but they flatten on armour plates (half damage to plates)."),
				[](FZSWeaponStats& S) { S.Damage *= 1.15f; S.ArmorDamageScale = 0.5f; } });
			A.Add({ TEXT("AMMO_AP"), NSLOCTEXT("ZS", "Att_AmmoAP", "Armour-Piercing Rounds"), EZSAttachmentSlot::Ammo, 750, 6,
				NSLOCTEXT("ZS", "Att_AmmoAPD", "Strip armour plates over twice as fast and punch through one more body. -10 % damage to flesh."),
				[](FZSWeaponStats& S) { S.Damage *= 0.9f; S.ArmorDamageScale = 2.2f; S.MaxPenetrations += 1; } });
			A.Add({ TEXT("AMMO_INC"), NSLOCTEXT("ZS", "Att_AmmoInc", "Incendiary Rounds"), EZSAttachmentSlot::Ammo, 950, 10,
				NSLOCTEXT("ZS", "Att_AmmoIncD", "Hits can set a target alight: a 2 s burn that catches anyone right beside him. -5 % damage."),
				[](FZSWeaponStats& S) { S.Damage *= 0.95f; S.bIncendiary = true; } });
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
		case EZSAttachmentSlot::Laser:       return NSLOCTEXT("ZS", "Slot_Laser", "Laser / Light");
		case EZSAttachmentSlot::Ammo:        return NSLOCTEXT("ZS", "Slot_Ammo", "Ammo");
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
			// Real patterns (tileable textures, wrapped round the gun). Ids kept from the old blotch camos so saves carry over.
			auto AddTex = [&C](const TCHAR* Id, FText Name, int32 Level, const TCHAR* Tex, FLinearColor A, FLinearColor B, FLinearColor Cc, float TexScale = 0.035f, FLinearColor Tint = FLinearColor::White)
			{
				FCamo X{ FName(Id), Name, Level, A, B, Cc, 1.f };
				X.Texture = Tex;
				X.TexScale = TexScale;
				X.Tint = Tint;
				C.Add(X);
			};
			Add(TEXT("NONE"), NSLOCTEXT("ZS", "CamoNone", "Factory"), 1, FLinearColor::Black, FLinearColor::Black, FLinearColor::Black, 1.f);
			AddTex(TEXT("WOODLAND"), NSLOCTEXT("ZS", "CamoWood", "Woodland"), 2, TEXT("T_Camo_WoodlandA_Tile"), FLinearColor(0.03f, 0.03f, 0.02f), FLinearColor(0.12f, 0.2f, 0.08f), FLinearColor(0.35f, 0.27f, 0.15f));
			AddTex(TEXT("FLECKTARN"), NSLOCTEXT("ZS", "CamoFleck", "Flecktarn"), 3, TEXT("T_Camo_Flecktarn_Tile"), FLinearColor(0.04f, 0.04f, 0.03f), FLinearColor(0.2f, 0.22f, 0.12f), FLinearColor(0.4f, 0.3f, 0.18f), 0.045f);
			AddTex(TEXT("TERRAIN"), NSLOCTEXT("ZS", "CamoTerrain", "Multi-Terrain"), 4, TEXT("T_Camo_MulticamA_Tile"), FLinearColor(0.25f, 0.2f, 0.12f), FLinearColor(0.45f, 0.38f, 0.25f), FLinearColor(0.6f, 0.55f, 0.4f));
			AddTex(TEXT("DESERT"), NSLOCTEXT("ZS", "CamoDesert", "Desert Digital"), 5, TEXT("T_Camo_PixelA_Tile"), FLinearColor(0.3f, 0.3f, 0.18f), FLinearColor(0.5f, 0.45f, 0.3f), FLinearColor(0.7f, 0.65f, 0.5f), 0.05f);
			AddTex(TEXT("SANDSTORM"), NSLOCTEXT("ZS", "CamoSand", "Sandstorm"), 7, TEXT("T_Camo_PixelB_Tile"), FLinearColor(0.4f, 0.36f, 0.26f), FLinearColor(0.6f, 0.55f, 0.42f), FLinearColor(0.8f, 0.75f, 0.62f), 0.025f);
			AddTex(TEXT("JUNGLE"), NSLOCTEXT("ZS", "CamoJungle", "Jungle"), 8, TEXT("T_Camo_MulticamB_Tile"), FLinearColor(0.05f, 0.08f, 0.04f), FLinearColor(0.15f, 0.25f, 0.1f), FLinearColor(0.35f, 0.4f, 0.2f));
			AddTex(TEXT("URBAN"), NSLOCTEXT("ZS", "CamoUrban", "Urban"), 9, TEXT("T_Camo_MulticamC_Tile"), FLinearColor(0.03f, 0.03f, 0.035f), FLinearColor(0.15f, 0.15f, 0.17f), FLinearColor(0.4f, 0.4f, 0.42f));
			AddTex(TEXT("MARSH"), NSLOCTEXT("ZS", "CamoMarsh", "Marsh Digital"), 11, TEXT("T_Camo_PixelC_Tile"), FLinearColor(0.05f, 0.04f, 0.03f), FLinearColor(0.2f, 0.25f, 0.12f), FLinearColor(0.45f, 0.3f, 0.18f), 0.05f);
			AddTex(TEXT("ARCTIC"), NSLOCTEXT("ZS", "CamoArctic", "Arctic Digital"), 12, TEXT("T_Camo_PixelD_Tile"), FLinearColor(0.3f, 0.32f, 0.33f), FLinearColor(0.55f, 0.58f, 0.6f), FLinearColor(0.85f, 0.87f, 0.88f), 0.05f, FLinearColor(1.25f, 1.28f, 1.32f));
			AddTex(TEXT("REDROCK"), NSLOCTEXT("ZS", "CamoRedRock", "Red Rock"), 13, TEXT("T_Camo_PixelE_Tile"), FLinearColor(0.35f, 0.18f, 0.1f), FLinearColor(0.6f, 0.42f, 0.3f), FLinearColor(0.82f, 0.7f, 0.58f), 0.05f);
			Add(TEXT("TIGER"), NSLOCTEXT("ZS", "CamoTiger", "Tiger"), 15, FLinearColor(0.01f, 0.008f, 0.005f), FLinearColor(0.35f, 0.12f, 0.02f), FLinearColor(0.6f, 0.25f, 0.04f), 0.6f);
			Add(TEXT("CRIMSON"), NSLOCTEXT("ZS", "CamoCrimson", "Crimson"), 18, FLinearColor(0.03f, 0.0f, 0.0f), FLinearColor(0.2f, 0.01f, 0.01f), FLinearColor(0.45f, 0.03f, 0.02f), 0.9f);
			Add(TEXT("BLOODSOAKED"), NSLOCTEXT("ZS", "CamoBlood", "Blood-Soaked"), 21, FLinearColor(0.015f, 0.0f, 0.0f), FLinearColor(0.09f, 0.004f, 0.002f), FLinearColor(0.05f, 0.05f, 0.05f), 1.6f);
			Add(TEXT("GOLD"), NSLOCTEXT("ZS", "CamoGold", "Gold"), 25, FLinearColor(0.6f, 0.4f, 0.1f), FLinearColor(0.85f, 0.62f, 0.22f), FLinearColor(1.f, 0.8f, 0.4f), 2.f, 1.f);
			Add(TEXT("DARKMATTER"), NSLOCTEXT("ZS", "CamoDark", "Abyss"), 30, FLinearColor(0.01f, 0.0f, 0.02f), FLinearColor(0.08f, 0.0f, 0.15f), FLinearColor(0.3f, 0.05f, 0.6f), 0.7f, 0.3f, 2.f);
			// Our own patterns (Tools/Art/gen_camos.py): four more earned by levelling the gun, four premium ones bought once.
			auto AddOwn = [&C](const TCHAR* Id, FText Name, int32 Level, int32 Price, const TCHAR* Tex, FLinearColor A, FLinearColor B, FLinearColor Cc, float TexScale = 0.03f)
			{
				FCamo X{ FName(Id), Name, Level, A, B, Cc, 1.f };
				X.Texture = Tex;
				X.TexScale = TexScale;
				X.Price = Price;
				X.bOwnTexture = true;
				C.Add(X);
			};
			AddOwn(TEXT("SPLINTER"), NSLOCTEXT("ZS", "CamoSplinter", "Splinter"), 6, 0, TEXT("T_ZS_Camo_Splinter"), FLinearColor(0.1f, 0.11f, 0.09f), FLinearColor(0.3f, 0.33f, 0.25f), FLinearColor(0.49f, 0.5f, 0.42f));
			AddOwn(TEXT("RUST"), NSLOCTEXT("ZS", "CamoRust", "Rust"), 10, 0, TEXT("T_ZS_Camo_Rust"), FLinearColor(0.23f, 0.12f, 0.07f), FLinearColor(0.64f, 0.32f, 0.12f), FLinearColor(0.84f, 0.54f, 0.24f), 0.025f);
			AddOwn(TEXT("BONEYARD"), NSLOCTEXT("ZS", "CamoBoneyard", "Boneyard"), 14, 0, TEXT("T_ZS_Camo_Boneyard"), FLinearColor(0.16f, 0.15f, 0.14f), FLinearColor(0.56f, 0.53f, 0.46f), FLinearColor(0.85f, 0.82f, 0.73f), 0.025f);
			AddOwn(TEXT("CARBON"), NSLOCTEXT("ZS", "CamoCarbon", "Carbon Weave"), 17, 0, TEXT("T_ZS_Camo_Carbon"), FLinearColor(0.05f, 0.05f, 0.05f), FLinearColor(0.12f, 0.12f, 0.13f), FLinearColor(0.2f, 0.2f, 0.21f), 0.06f);
			AddOwn(TEXT("HIVE"), NSLOCTEXT("ZS", "CamoHive", "Hive"), 1, 1500, TEXT("T_ZS_Camo_Hive"), FLinearColor(0.08f, 0.08f, 0.08f), FLinearColor(0.16f, 0.15f, 0.13f), FLinearColor(0.76f, 0.33f, 0.1f));
			AddOwn(TEXT("TOXIC"), NSLOCTEXT("ZS", "CamoToxic", "Toxic"), 1, 2500, TEXT("T_ZS_Camo_Toxic"), FLinearColor(0.04f, 0.05f, 0.04f), FLinearColor(0.11f, 0.14f, 0.08f), FLinearColor(0.55f, 1.f, 0.18f));
			AddOwn(TEXT("EMBER"), NSLOCTEXT("ZS", "CamoEmber", "Ember"), 1, 3500, TEXT("T_ZS_Camo_Ember"), FLinearColor(0.05f, 0.04f, 0.04f), FLinearColor(0.72f, 0.22f, 0.05f), FLinearColor(1.f, 0.76f, 0.35f));
			AddOwn(TEXT("DAMASCUS"), NSLOCTEXT("ZS", "CamoDamascus", "Foldsteel"), 1, 5000, TEXT("T_ZS_Camo_Damascus"), FLinearColor(0.18f, 0.19f, 0.2f), FLinearColor(0.42f, 0.44f, 0.46f), FLinearColor(0.66f, 0.68f, 0.69f), 0.02f);
			// The late mastery camos and the premium ones colour the gun's tracers too: the finish shows in a fight.
			auto Tracer = [&C](const TCHAR* Id, FLinearColor Colour, FText Name)
			{
				if (FCamo* X = C.FindByPredicate([Id](const FCamo& K) { return K.Id == FName(Id); })) { X->Tracer = Colour; X->TracerName = Name; }
			};
			Tracer(TEXT("CRIMSON"), FLinearColor(1.f, 0.1f, 0.06f), NSLOCTEXT("ZS", "TrRed", "red"));
			Tracer(TEXT("BLOODSOAKED"), FLinearColor(0.85f, 0.02f, 0.02f), NSLOCTEXT("ZS", "TrBlood", "blood-red"));
			Tracer(TEXT("GOLD"), FLinearColor(1.f, 0.85f, 0.35f), NSLOCTEXT("ZS", "TrGold", "gold"));
			Tracer(TEXT("DARKMATTER"), FLinearColor(1.f, 0.15f, 0.8f), NSLOCTEXT("ZS", "TrAbyss", "magenta"));
			Tracer(TEXT("TOXIC"), FLinearColor(0.45f, 1.f, 0.12f), NSLOCTEXT("ZS", "TrToxic", "acid-green"));
			Tracer(TEXT("EMBER"), FLinearColor(1.f, 0.3f, 0.04f), NSLOCTEXT("ZS", "TrEmber", "ember-orange"));
			Tracer(TEXT("DAMASCUS"), FLinearColor(0.55f, 0.8f, 1.f), NSLOCTEXT("ZS", "TrSteel", "white-blue"));
			Tracer(TEXT("HIVE"), FLinearColor(1.f, 0.7f, 0.05f), NSLOCTEXT("ZS", "TrHive", "amber"));
			return C;
		}();
		return List;
	}

	const TArray<FCharm>& Charms()
	{
		static const TArray<FCharm> List = []()
		{
			TArray<FCharm> L;
			auto Add = [&L](const TCHAR* Id, FText Name, int32 Price, const TCHAR* Mesh, FVector Scale, FRotator Rot, FText Blurb, const TCHAR* MatFrom = nullptr)
			{
				FCharm C;
				C.Id = FName(Id); C.DisplayName = Name; C.Price = Price; C.Mesh = Mesh; C.Scale = Scale; C.Rotation = Rot; C.Blurb = Blurb; C.MaterialFrom = MatFrom;
				L.Add(C);
			};
			Add(TEXT("NONE"), NSLOCTEXT("ZS", "CharmNone", "No Charm"), 0, nullptr, FVector::OneVector, FRotator::ZeroRotator, NSLOCTEXT("ZS", "CharmNoneB", "A clean gun."));
			Add(TEXT("LUCKY_ROUND"), NSLOCTEXT("ZS", "CharmLucky", "Lucky Round"), 300,
				TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Meshes/SM_TFA_AR_Bullet.SM_TFA_AR_Bullet"), FVector(1.8f), FRotator::ZeroRotator,
				NSLOCTEXT("ZS", "CharmLuckyB", "The round that didn't go off. Kept it ever since."));
			Add(TEXT("BUCKSHOT"), NSLOCTEXT("ZS", "CharmBuck", "Buckshot"), 300,
				TEXT("/Game/ProFPSAnimationBundleV2/SawedOffShotgun/Meshes/Shell/SM_Shell.SM_Shell"), FVector(1.45f), FRotator::ZeroRotator,
				NSLOCTEXT("ZS", "CharmBuckB", "A red shell on a ball chain."));
			Add(TEXT("FIFTY"), NSLOCTEXT("ZS", "CharmFifty", "Fifty"), 500,
				TEXT("/Game/ProFPSAnimationBundleV2/SniperWeaponAnimation/Meshes/Bullet/SM_Bullet.SM_Bullet"), FVector(1.3f), FRotator::ZeroRotator,
				NSLOCTEXT("ZS", "CharmFiftyB", "One big round. For the big ones."));
			Add(TEXT("BRASS_TAG"), NSLOCTEXT("ZS", "CharmTag", "Brass Tag"), 750,
				TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0.004f, 0.022f, 0.032f), FRotator::ZeroRotator,
				NSLOCTEXT("ZS", "CharmTagB", "A stamped brass tag. Whose, nobody says."),
				TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Meshes/SM_TFA_AR_Bullet_Casing.SM_TFA_AR_Bullet_Casing"));
			return L;
		}();
		return List;
	}

	const FCharm* FindCharm(FName Id)
	{
		return Charms().FindByPredicate([Id](const FCharm& C) { return C.Id == Id; });
	}

	FString CamoTexturePath(const FCamo& C)
	{
		if (!C.Texture) { return FString(); }
		return C.bOwnTexture ? FString::Printf(TEXT("/Game/ZS/Textures/Camo/%s.%s"), C.Texture, C.Texture)
			: FString::Printf(TEXT("/Game/ZS_Imported/Camo/%s.%s"), C.Texture, C.Texture);
	}

	const FCamo* FindCamo(FName Id)
	{
		return Camos().FindByPredicate([Id](const FCamo& C) { return C.Id == Id; });
	}
}
