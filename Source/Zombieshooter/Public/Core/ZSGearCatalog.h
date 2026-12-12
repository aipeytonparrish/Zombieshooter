#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class AActor;
struct FZSCharacterLook;

/**
 * Wearable gear (build 4): face masks and headwear the survivor wears over their outfit, bought in the safe house's
 * locker and kept for good (like outfits). Each piece adds max armor in a run - the looter-RPG layer's gear side.
 * Meshes come from the owner's mask / bandana collection (Tools/Import/import_headwear.py), recoloured per item.
 */
namespace ZSGearCatalog
{
	/** Face / Head: masks and headwear (any body). Top..Kit: the modular survivor's own parts. */
	enum class ESlot : uint8 { Face, Head, Top, Legs, Back, Belt, Kit, Count };

	struct FGear
	{
		FName Id;
		FText DisplayName;
		ESlot Slot = ESlot::Face;
		const TCHAR* Mesh = nullptr;   // /Game/ZS_Imported/Gear/Headwear/SM_Mask_NNN
		FLinearColor Color = FLinearColor::Gray;
		int32 Price = 1000;
		int32 RequiredLevel = 1;
		float Armor = 10.f;            // added to max armor in a run
		FText Description;
		/** Modular survivor parts: these material slots are shown (all optional parts are hidden otherwise)... */
		TArray<FName> Show;
		/** ...and this material slot is repainted with this material (a colourway). */
		FName MatSlot;
		const TCHAR* Material = nullptr;
		/** Only on the modular survivor (its parts, not a mesh of our own). */
		bool bModularOnly = false;
	};

	ZOMBIESHOOTER_API const TArray<FGear>& All();
	ZOMBIESHOOTER_API const FGear* Find(FName Id);
	ZOMBIESHOOTER_API FText SlotName(ESlot Slot);
	/** Max armor added by the worn pieces. */
	ZOMBIESHOOTER_API float ArmorBonus(FName Face, FName Head);
	/** Max armor added by everything worn (modular parts count only on the modular survivor). */
	ZOMBIESHOOTER_API float ArmorBonus(const FZSCharacterLook& Look, bool bModularBody);
	/** The look's field for a slot. */
	ZOMBIESHOOTER_API FName& WornIn(FZSCharacterLook& Look, ESlot Slot);
	ZOMBIESHOOTER_API FName WornIn(const FZSCharacterLook& Look, ESlot Slot);
	/** True for a body whose parts can be shown, hidden and recoloured (the modular survivor). */
	ZOMBIESHOOTER_API bool IsModularBody(const USkeletalMeshComponent* Body);
	/** Modular survivor: show the worn parts, hide the rest, paint the colourways. Does nothing on other bodies. */
	ZOMBIESHOOTER_API void ApplyOutfit(USkeletalMeshComponent* Body, const FZSCharacterLook& Look);
	/** The modular survivor's mesh for this look: with the respirator, or the face version without it. Other bodies unchanged. */
	ZOMBIESHOOTER_API class USkeletalMesh* OutfitMesh(class USkeletalMesh* Body, FName Face);
	/** Shows the worn pieces on a body: (re)creates two static mesh components attached to its head bone. */
	ZOMBIESHOOTER_API void ApplyToBody(AActor* Owner, USkeletalMeshComponent* Body, FName Face, FName Head, TArray<TObjectPtr<UStaticMeshComponent>>& InOutParts);
}
