#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class AActor;

/**
 * Wearable gear (build 4): face masks and headwear the survivor wears over their outfit, bought in the safe house's
 * locker and kept for good (like outfits). Each piece adds max armor in a run - the looter-RPG layer's gear side.
 * Meshes come from the owner's mask / bandana collection (Tools/Import/import_headwear.py), recoloured per item.
 */
namespace ZSGearCatalog
{
	enum class ESlot : uint8 { Face, Head };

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
	};

	ZOMBIESHOOTER_API const TArray<FGear>& All();
	ZOMBIESHOOTER_API const FGear* Find(FName Id);
	ZOMBIESHOOTER_API FText SlotName(ESlot Slot);
	/** Max armor added by the worn pieces. */
	ZOMBIESHOOTER_API float ArmorBonus(FName Face, FName Head);
	/** Shows the worn pieces on a body: (re)creates two static mesh components attached to its head bone. */
	ZOMBIESHOOTER_API void ApplyToBody(AActor* Owner, USkeletalMeshComponent* Body, FName Face, FName Head, TArray<TObjectPtr<UStaticMeshComponent>>& InOutParts);
}
