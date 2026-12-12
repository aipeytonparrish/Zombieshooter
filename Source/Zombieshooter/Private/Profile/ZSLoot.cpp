#include "Profile/ZSLoot.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSWeaponCatalog.h"

namespace ZSLoot
{
FText RarityName(EZSRarity Rarity)
{
	switch (Rarity)
	{
	case EZSRarity::Uncommon: return NSLOCTEXT("ZS", "RarUncommon", "UNCOMMON");
	case EZSRarity::Rare:     return NSLOCTEXT("ZS", "RarRare", "RARE");
	case EZSRarity::Epic:     return NSLOCTEXT("ZS", "RarEpic", "EPIC");
	case EZSRarity::Exotic:   return NSLOCTEXT("ZS", "RarExotic", "EXOTIC");
	default:                  return NSLOCTEXT("ZS", "RarCommon", "COMMON");
	}
}

FLinearColor RarityColor(EZSRarity Rarity)
{
	switch (Rarity)
	{
	case EZSRarity::Uncommon: return FLinearColor(0.25f, 0.95f, 0.3f);
	case EZSRarity::Rare:     return FLinearColor(0.2f, 0.55f, 1.f);
	case EZSRarity::Epic:     return FLinearColor(0.72f, 0.3f, 1.f);
	case EZSRarity::Exotic:   return FLinearColor(1.f, 0.55f, 0.08f);
	default:                  return FLinearColor(0.85f, 0.85f, 0.85f);
	}
}

FText BonusText(const FZSRolledStat& B)
{
	const FText V = FText::AsNumber(FMath::RoundToInt(B.Value));
	switch (B.Stat)
	{
	case EZSBonusStat::Damage:      return FText::Format(NSLOCTEXT("ZS", "BonDmg", "+{0}% damage"), V);
	case EZSBonusStat::FireRate:    return FText::Format(NSLOCTEXT("ZS", "BonRpm", "+{0}% fire rate"), V);
	case EZSBonusStat::MagSize:     return FText::Format(NSLOCTEXT("ZS", "BonMag", "+{0}% magazine"), V);
	case EZSBonusStat::ReloadSpeed: return FText::Format(NSLOCTEXT("ZS", "BonRel", "+{0}% reload speed"), V);
	case EZSBonusStat::Handling:    return FText::Format(NSLOCTEXT("ZS", "BonHan", "+{0}% handling"), V);
	case EZSBonusStat::Headshot:    return FText::Format(NSLOCTEXT("ZS", "BonHs", "+{0}% headshot damage"), V);
	default:                        return FText::GetEmpty();
	}
}

EZSRarity PickRarity(FRandomStream& Rng, float Luck)
{
	// Uncommon 85 / Rare 10 / Epic 4 / Exotic 1 %, shifted up by Luck (late rounds, brutes, the boss).
	// Top near 0 = rare. Raising a 0..1 roll to a power > 1 pushes it toward 0, so luck makes rarer tiers likelier.
	const float Top = FMath::Pow(Rng.FRand(), 1.f + 0.6f * FMath::Clamp(Luck, 0.f, 1.5f));   // max luck: ~5% exotic
	if (Top < 0.01f) return EZSRarity::Exotic;
	if (Top < 0.05f) return EZSRarity::Epic;
	if (Top < 0.15f) return EZSRarity::Rare;
	return EZSRarity::Uncommon;   // dropped guns are never plain Common
}

FZSInventoryWeapon Roll(FName ItemId, EZSRarity Rarity, int32 Round, FRandomStream& Rng)
{
	FZSInventoryWeapon W;
	W.InstanceId = FGuid::NewGuid();
	W.ItemId = ItemId;
	W.Rarity = Rarity;
	static const int32 Counts[] = { 0, 1, 2, 2, 3 };
	static const float Ranges[][2] = { { 0.f, 0.f }, { 6.f, 10.f }, { 6.f, 11.f }, { 8.f, 14.f }, { 11.f, 17.f } };
	const int32 Tier = (int32)Rarity;
	TArray<EZSBonusStat> Pool = { EZSBonusStat::Damage, EZSBonusStat::FireRate, EZSBonusStat::MagSize, EZSBonusStat::ReloadSpeed, EZSBonusStat::Handling, EZSBonusStat::Headshot };
	const float RoundScale = 1.f + FMath::Clamp(Round, 0, 30) / 60.f;   // up to +50% at round 30
	for (int32 i = 0; i < Counts[Tier] && Pool.Num() > 0; ++i)
	{
		const int32 Pick = Rng.RandRange(0, Pool.Num() - 1);
		FZSRolledStat& B = W.Bonuses.AddDefaulted_GetRef();
		B.Stat = Pool[Pick];
		B.Value = FMath::Min(20.f, FMath::RoundToFloat(Rng.FRandRange(Ranges[Tier][0], Ranges[Tier][1]) * RoundScale));
		Pool.RemoveAtSwap(Pick);
		// Damage and fire rate never stack on one gun (that pair doubles DPS).
		if (B.Stat == EZSBonusStat::Damage) { Pool.Remove(EZSBonusStat::FireRate); }
		if (B.Stat == EZSBonusStat::FireRate) { Pool.Remove(EZSBonusStat::Damage); }
	}
	W.GearScore = GearScore(W);
	return W;
}

int32 GearScore(const FZSInventoryWeapon& W)
{
	if (W.GearScore > 0)
	{
		return W.GearScore;
	}
	float Score = 100.f + 40.f * (int32)W.Rarity;
	for (const FZSRolledStat& B : W.Bonuses)
	{
		Score += B.Value * 2.f;
	}
	return FMath::RoundToInt(Score);
}

void ApplyBonuses(const TArray<FZSRolledStat>& Bonuses, FZSWeaponStats& S)
{
	for (const FZSRolledStat& B : Bonuses)
	{
		const float P = B.Value / 100.f;
		switch (B.Stat)
		{
		case EZSBonusStat::Damage:      S.Damage *= 1.f + P; break;
		case EZSBonusStat::FireRate:    S.FireRateRPM *= 1.f + P; S.SemiMaxRPM *= 1.f + P; break;
		case EZSBonusStat::MagSize:     S.MagSize = FMath::Max(S.MagSize + 1, FMath::RoundToInt(S.MagSize * (1.f + P))); break;
		case EZSBonusStat::ReloadSpeed: S.TacticalReloadTime /= 1.f + P; S.EmptyReloadTime /= 1.f + P; break;
		case EZSBonusStat::Handling:    S.ADSTime /= 1.f + P; S.EquipTime /= 1.f + P; S.SprintToFireTime /= 1.f + P; break;
		case EZSBonusStat::Headshot:    S.HeadshotMultiplier *= 1.f + P; break;
		default: break;
		}
	}
}

FText Describe(const FZSInventoryWeapon& W)
{
	return FText::Format(NSLOCTEXT("ZS", "LootDescribe", "{0}  {1}  GS {2}"), RarityName(W.Rarity), ZSWeaponCatalog::DisplayName(W.ItemId), FText::AsNumber(GearScore(W)));
}

int32 SellValue(int32 BasePrice, EZSRarity Rarity)
{
	return FMath::RoundToInt(BasePrice * 0.4f * (1.f + 0.15f * (int32)Rarity) / 10.f) * 10;
}
}
