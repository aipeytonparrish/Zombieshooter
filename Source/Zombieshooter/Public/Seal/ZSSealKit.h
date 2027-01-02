#pragma once

#include "CoreMinimal.h"
#include "Profile/ZSProfileTypes.h"

class USkeletalMeshComponent;
class USkeletalMesh;

/**
 * The operator's wardrobe: who he is and what he wears, slot by slot. Every piece is its own mesh on the one skeleton
 * (Tools/Seal: cut_body.py, fit_gear.py, import_kit.py) and every piece of cloth can be printed with any camouflage he owns.
 */
namespace ZSSealKit
{
	enum class ESlot : uint8 { Face, Head, Nvg, Ears, Eyes, Neck, Top, Vest, Pack, Belt, Holster, Legs, Hands, Feet, MAX };
	constexpr int32 Slots = static_cast<int32>(ESlot::MAX);
	struct FSlot { const TCHAR* Id; const TCHAR* Name; const TCHAR* Line; };
	const FSlot& Slot(ESlot S);

	/** What the piece's colour list is. */
	enum class EDye : uint8 { None, Cloth, Glove, Boot, Hard, Scarf, Shirt };
	/** Price 0: issued. Tier 0 issue, 1 specialist, 2 veteran, 3 tier one (the colour of its card, nothing else). */
	struct FItem { const TCHAR* Id; ESlot Slot; const TCHAR* Name; const TCHAR* Line; const TCHAR* Mesh; EDye Dye; int32 Price; uint8 Tier; };
	const TArray<FItem>& Items();
	const FItem* Find(FName Id);
	TArray<const FItem*> Of(ESlot S);

	/** A camouflage or a colour. Texture null: a plain dye. */
	struct FDye { const TCHAR* Id; const TCHAR* Name; const TCHAR* Texture; FLinearColor Colour; float Size; int32 Price; uint8 Tier; };
	const TArray<FDye>& Dyes(EDye Kind);
	const FDye* FindDye(EDye Kind, FName Id);

	/** What he has on: an item and its dye in each slot (none = bare, or the issue where a man cannot be bare). */
	struct FKit
	{
		FName Item[Slots];
		FName Dye[Slots];
		FString Key() const;
	};
	FKit Issue();
	/** The black suit he starts with, for the night mission. */
	FKit NightIssue();
	/** What may be worn there: dark pieces in dark colours, and nothing else. */
	bool ForNight(const FItem& I);
	bool ForNight(EDye Kind, const FDye& D);
	/** In the menus: the black suit is what he is dressing in just now. (In the night mission itself it is always the one he wears.) */
	bool& NightRoom();
	bool AtNight(const UObject* WorldContext);
	FKit FromSave(const FZSSealState& St, bool bNight = false);
	void ToSave(const FKit& Kit, FZSSealState& St, bool bNight = false);
	FKit Current(const UObject* WorldContext);
	/** Ready-made kits: the seven roles, all in pieces he could put together himself. */
	struct FPreset { const TCHAR* Name; const TCHAR* Line; const TCHAR* Kit; bool bNight = false; };
	const TArray<FPreset>& Presets();
	FKit Parse(const FString& Text, const FKit& Base);
	/** The kit as Parse reads it. */
	FString Text(const FKit& Kit);
	/** Puts right what cannot be: an empty shirt, goggles on a cap, a headband through a helmet. */
	FKit Sane(FKit K);
	/** Slots that cannot be left empty. */
	bool Needed(ESlot S);
	/** Whether night vision clips to this (a helmet with a shroud at the front). */
	bool TakesNvg(FName Head);
	bool Owns(const FZSSealState& St, const FItem& I);
	bool OwnsDye(const FZSSealState& St, EDye Kind, const FDye& D);
	FName DyeKey(EDye Kind, const FDye& D);
	/** Pieces, and pieces times what they can be dyed. */
	void Count(int32& OutItems, int32& OutLooks, int32& OutOwned, const FZSSealState* St);

	/** The mesh the body itself shows (his shirt): the one with the bones and the physics. */
	USkeletalMesh* LeaderMesh(const FKit& Kit);
	/** Puts the kit on a body whose mesh is LeaderMesh: the rest as parts that copy its pose. Parts[0] and the head's pieces come first. */
	void Dress(AActor* Owner, USkeletalMeshComponent* Body, const FKit& Kit, TArray<TObjectPtr<USkeletalMeshComponent>>& Parts);
	/** Loads everything a kit needs, ahead of time. */
	void Preload(const FKit& Kit, TArray<TObjectPtr<UObject>>& Keep);
	/** The first-person arms to go with it: which glove set, the gloves' colour, the sleeve's colour. */
	/** His sleeve in first person, in the cloth of the shirt he has on (null: the arms pack's own). */
	class UMaterialInstanceDynamic* Sleeve(const FKit& Kit, class UMaterialInterface* Was, UObject* Outer);
	void Arms(const FKit& Kit, int32& OutSet, FLinearColor& OutGlove, FLinearColor& OutSleeve);
}
