#pragma once

#include "CoreMinimal.h"

/**
 * The menus' item pictures: shot in-engine by the icon studio (ZSCaptureIcons -> Saved/Icons) and imported by
 * Tools/Import/import_icons.py to /Game/ZS/UI/Icons/<Kind>/T_Icon_<Id>. These build the object paths the menus draw
 * (FZSMenuItem::Image); a missing picture just leaves the tile with its name.
 */
namespace ZSIcons
{
	inline FString Path(const TCHAR* Kind, FName Id)
	{
		const FString Name = FString::Printf(TEXT("T_Icon_%s"), *Id.ToString());
		return FString::Printf(TEXT("/Game/ZS/UI/Icons/%s/%s.%s"), Kind, *Name, *Name);
	}
	inline FString Weapon(FName ItemId) { return Path(TEXT("Weapons"), ItemId); }
	inline FString Camo(FName CamoId) { return Path(TEXT("Camos"), CamoId); }
	inline FString Charm(FName CharmId) { return Path(TEXT("Charms"), CharmId); }
	inline FString Attachment(FName AttId)
	{
		// The loads have no part of their own: a cartridge (the charms' rounds) stands for each.
		const FString S = AttId.ToString();
		if (S == TEXT("AMMO_HP")) { return Path(TEXT("Charms"), TEXT("LUCKY_ROUND")); }
		if (S == TEXT("AMMO_AP")) { return Path(TEXT("Charms"), TEXT("FIFTY")); }
		if (S == TEXT("AMMO_INC")) { return Path(TEXT("Charms"), TEXT("BUCKSHOT")); }
		if (S == TEXT("LAS_LIGHT")) { return Path(TEXT("Attachments"), AttId) + TEXT("|") + Path(TEXT("Attachments"), TEXT("LAS_COMBO")); }   // no part of its own on any gun
		return Path(TEXT("Attachments"), AttId);
	}
	inline FString Gear(FName GearId) { return Path(TEXT("Gear"), GearId); }
	inline FString Valuable(FName ValuableId) { return Path(TEXT("Valuables"), ValuableId); }
	/** The survivor bodies (ZSCharacterCatalog::Bodies) and glove sets (Arms), by index. */
	inline FString Body(int32 Index) { return Path(TEXT("Bodies"), FName(*FString::Printf(TEXT("BODY_%d"), Index))); }
	inline FString Gloves(int32 Index) { return Path(TEXT("Gloves"), FName(*FString::Printf(TEXT("ARMS_%d"), Index))); }
	/** The zombies (CITY, DOCTOR, and *_HEAD close-ups), for the contracts. */
	inline FString Zombie(const TCHAR* Id) { return Path(TEXT("Zombies"), FName(Id)); }
	/** Pictures for the market's counters and other pages that stand for a kind of thing (one item of that kind). */
	inline FString Misc(const TCHAR* Name)
	{
		const FString S(Name);
		if (S == TEXT("Valuables")) { return Valuable(TEXT("GunCase")) + TEXT("|") + Valuable(TEXT("Radio")); }
		if (S == TEXT("Gear")) { return Gear(TEXT("BACK_PACK")) + TEXT("|") + Gear(TEXT("FACE_BANDANA_RED")); }
		if (S == TEXT("Attachments")) { return Attachment(TEXT("OPT_HOLO")) + TEXT("|") + Attachment(TEXT("MUZ_SUPPRESSOR")); }
		return Path(TEXT("Misc"), FName(Name));
	}
}
