#pragma once

#include "CoreMinimal.h"

class AZSWeaponBase;
struct FZSWeaponStats;

enum class EZSAttachmentSlot : uint8
{
	Optic,
	Muzzle,
	Underbarrel,
	Magazine,
	Stock,
	Laser,
	Ammo
};

/**
 * Weapons and attachments the profile can own, with prices and unlock levels (FZSWeaponRow / FZSAttachmentRow
 * DataTables later). Attachments are bought for a specific gun and stay on it - and are lost with it.
 */
namespace ZSWeaponCatalog
{
	struct FEntry
	{
		FName ItemId;
		TSubclassOf<AZSWeaponBase> Class;
		FText DisplayName;
		bool bStarter = false;      // always for sale in the market
		bool bPrimary = true;       // primary vs sidearm slot
		int32 Price = 1000;
		int32 RequiredLevel = 1;
		TArray<FName> Attachments;  // compatible attachment ids
		FText Description;
	};

	struct FAttachment
	{
		FName Id;
		FText DisplayName;
		EZSAttachmentSlot Slot = EZSAttachmentSlot::Muzzle;
		int32 Price = 500;
		int32 RequiredLevel = 1;
		FText Description;
		/** Applies the attachment to a weapon's stats. */
		void (*Apply)(FZSWeaponStats& Stats) = nullptr;
	};

	ZOMBIESHOOTER_API const TArray<FEntry>& All();
	ZOMBIESHOOTER_API const FEntry* Find(FName ItemId);
	ZOMBIESHOOTER_API FText DisplayName(FName ItemId);

	ZOMBIESHOOTER_API const TArray<FAttachment>& Attachments();
	ZOMBIESHOOTER_API const FAttachment* FindAttachment(FName Id);
	ZOMBIESHOOTER_API FText SlotName(EZSAttachmentSlot Slot);

	/** Camos: a pattern overlay on the gun (M_ZS_Camo), unlocked by the gun's level. "NONE" is the factory finish. */
	struct FCamo
	{
		FName Id;
		FText DisplayName;
		int32 RequiredLevel = 1;
		FLinearColor A, B, C;       // pattern colours (dark, mid, light)
		float Scale = 1.f;          // pattern size
		float Metal = 0.f;          // 1 = polished metal (gold)
		float Emissive = 0.f;       // glow (dark matter)
		/** A real camo pattern (texture under /Game/ZS_Imported/Camo) wrapped round the gun by M_ZS_CamoTex; null = the
		 *  procedural 3-colour blotch of M_ZS_Camo. A/B/C still give the menu swatch. */
		const TCHAR* Texture = nullptr;
		float TexScale = 0.035f;    // pattern tiles per cm
		FLinearColor Tint = FLinearColor::White;
		/** > 0: a premium camo, bought once with cash and then worn on any gun (no level needed). */
		int32 Price = 0;
		/** Our own patterns live under /Game/ZS/Textures/Camo; the pack's under /Game/ZS_Imported/Camo. */
		bool bOwnTexture = false;
		/** The top camos also colour the gun's tracers (alpha 0 = the standard warm tracer). TracerName names it in the menu. */
		FLinearColor Tracer = FLinearColor::Transparent;
		FText TracerName;
	};
	/** The camo's pattern texture, as an object path (empty for the procedural ones). */
	ZOMBIESHOOTER_API FString CamoTexturePath(const FCamo& C);
	ZOMBIESHOOTER_API const TArray<FCamo>& Camos();
	ZOMBIESHOOTER_API const FCamo* FindCamo(FName Id);

	/** Charms: a trinket on a short chain, hung off the gun's left side. Bought once with cash, hung on any gun. */
	struct FCharm
	{
		FName Id;
		FText DisplayName;
		int32 Price = 0;
		const TCHAR* Mesh = nullptr;        // static mesh object path (null = nothing: the NONE entry)
		FVector Scale = FVector::OneVector;
		FRotator Rotation = FRotator::ZeroRotator;   // how the trinket hangs from the chain's end
		const TCHAR* MaterialFrom = nullptr;  // optional: take material 0 of this mesh instead
		FText Blurb;
	};
	ZOMBIESHOOTER_API const TArray<FCharm>& Charms();
	ZOMBIESHOOTER_API const FCharm* FindCharm(FName Id);

	/** Max attachments on one gun. */
	constexpr int32 MaxAttachments = 7;
}
