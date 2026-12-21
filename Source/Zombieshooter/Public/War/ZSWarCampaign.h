#pragma once

#include "CoreMinimal.h"

struct FZSWarState;
class UObject;
class AActor;
class USkeletalMeshComponent;
class USkeletalMesh;

/**
 * The campaign (Docs/War1947.md, "The campaign" and "20 Dec round: one life, levels and unlocks"): one hero, the war
 * map, and how the war ends.
 * - You play one soldier, the Vanguard commando in the green jumpsuit. His gear (helmets, a chest rig, guns, captured
 *   Reich guns among them) is unlocked by his level (ZSWarProgress) and fitted to him before a run; plate adds armour.
 *   Whatever was bought at the old market before the 20 December round stays his.
 * - One life a mission. A win takes 30% off the enemy where it was fought (at nothing the territory is yours, at 100%);
 *   a loss (going down, or walking away) gives them 30% back. A loss where they already stood at 100% makes the Reich
 *   strike one of yours near it, 30-40%. If that strike would take the President's headquarters (Paris), the next
 *   mission is to defend him instead: lose that and the war is lost.
 * - Berlin is the last mission: the Reich's Dread Commander is there. Kill him and the war is won.
 * - After the war (won or lost) you can fight a new war with the same soldier (his level, stats, guns' levels and gear)
 *   or start over.
 */
namespace ZSWarGear
{
	enum class ESlot : uint8 { Head, Chest, Gun };

	/** One piece of gear. To add one: a row in Items() (ZSWarCampaign.cpp) with the level that unlocks it. A gun's Asset
	 *  is its ZSWeaponCatalog id; a helmet's or rig's, a skeletal mesh on the hero's skeleton. */
	struct FItem
	{
		FName Id;
		const TCHAR* Name;
		const TCHAR* Desc;
		ESlot Slot;
		/** What the merchants ask for it (ZSWarMarket; 0: free, the rifle every man starts with). */
		int32 Price;
		/** Armour it adds to the hero (raids: points of armour on top of his health). */
		float Armour;
		/** Head and chest: the skeletal mesh fitted to the hero's skeleton (follows his bones). Guns: the gun's id. */
		const TCHAR* Asset;
		/** The hero's level that unlocks it (ZSWarProgress::Level). */
		int32 Level;
	};

	/** Every piece, in the order the levels unlock them. */
	ZOMBIESHOOTER_API const TArray<FItem>& Items();
	ZOMBIESHOOTER_API const FItem* Find(FName Id);
	/** The gun item whose Asset is this gun id (null: not a gun the hero can be given). */
	ZOMBIESHOOTER_API const FItem* FindGun(FName GunId);
	/** The hero has it: bought (War.Owned; what he had unlocked by level before the market came back is in there too), or free. */
	ZOMBIESHOOTER_API bool Owns(const FZSWarState& War, FName Id);
	/** The guns the hero may take: those he has (the rifle always). The Reich's side takes any of its own. */
	ZOMBIESHOOTER_API bool CanCarry(const FZSWarState& War, FName GunId);
	ZOMBIESHOOTER_API float ArmourOf(const FZSWarState& War);
	/** The gun the hero takes into a mission: the one fitted if he may carry it, else the rifle. */
	ZOMBIESHOOTER_API FName CarriedGun(const FZSWarState& War);
	/** Dresses a hero body in the fitted gear: one skeletal mesh component per piece, following Body's bones (made and
	 *  kept in Parts; a piece no longer fitted is hidden). Head and Chest overridden (non-none) for a preview. */
	ZOMBIESHOOTER_API void Dress(AActor* Owner, USkeletalMeshComponent* Body, const FZSWarState& War, TArray<TObjectPtr<USkeletalMeshComponent>>& Parts,
		FName HeadOverride = NAME_None, FName ChestOverride = NAME_None);
}

namespace ZSWarCampaign
{
	enum class EKind : uint8 { Contract, Defend, Final };

	/** The President's forward headquarters, and the Reich's heart (the last mission). */
	ZOMBIESHOOTER_API FName PresidentSeat();
	ZOMBIESHOOTER_API FName FinalTerritory();
	ZOMBIESHOOTER_API FString PresidentName();     // "President Harlan Whitcomb"
	ZOMBIESHOOTER_API FString CommanderName();     // "the Dread Commander, Konrad Vael"
	/** What the next mission is (tests: -ZSWarMission=Defend / Final / Contract). */
	ZOMBIESHOOTER_API EKind MissionKind(const UObject* WorldContext);

	/** How hard the Reich strikes back (zs.War.LossStrike, "30 40": a percentage between the two). */
	ZOMBIESHOOTER_API void StrikeRange(float& Min, float& Max);
	/** The Reich's answer to a mission lost where it already stood at 100%. */
	struct FStrike
	{
		/** The territory struck (none: nothing of yours to strike). */
		FName Territory;
		float Before = 0.f;
		float After = 0.f;
		float Hit = 0.f;
		/** It went over to them (at 100%). */
		bool bFell = false;
		/** It was the President's city: it holds, but he is in danger (the next mission is to defend him). */
		bool bPresident = false;
	};
	/** The Reich picks one of your territories near Attacked: of those on its border, the weakest (a tie: the one whose
	 *  fall opens the most of yours to them, then the nearest the President - or for the Reich's side, Berlin); if none
	 *  borders it, the nearest of yours on the map. Hit 30-40%; at nothing it is theirs, at 100%. Written into War. */
	ZOMBIESHOOTER_API FStrike StrikeBack(FZSWarState& War, FName Attacked);
	/** A new war after the last one ended: the map and the squad as in the spring. bKeepSoldier keeps the hero (his
	 *  level, stats, guns' levels, reticles and finishes, gear and what he wears); otherwise everything starts over. */
	ZOMBIESHOOTER_API void NewWar(FZSWarState& War, bool bKeepSoldier);
}
