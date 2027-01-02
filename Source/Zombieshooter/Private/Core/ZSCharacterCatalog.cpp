#include "Core/ZSCharacterCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Player/ZSBodyGlovesComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "Core/ZSGearCatalog.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "GameFramework/Actor.h"

static TAutoConsoleVariable<FString> CVarZSReichGrade(TEXT("zs.War.ReichGrade"), TEXT("0.42 0.86 0.92 0.97"),
	TEXT("1947, round 4: a Reich man worn on a US model (his own not imported yet) is dressed in field grey in code: \"saturation r g b\" - how much of the colour is kept (the Converted keeps 0.6 of it), and the tint over it. Read as each one spawns."));
static TAutoConsoleVariable<FString> CVarZSReichEyeAt(TEXT("zs.War.EyeAt"), TEXT("3.2 9.5 9"),
	TEXT("1947, round 4: where the Converted's red eye sits (on a US model, his own not imported yet): \"left forward up\" from the head bone, cm, in the model's own reference pose."));

static TAutoConsoleVariable<int32> CVarZSBodyGloves(TEXT("zs.BodyGloves"), 1,
	TEXT("1 = the survivor's body wears the gloves you picked (third person, the locker, the menu). 0 = first-person arms only. ")
	TEXT("The modular body (the SEAL team issue) keeps its own tactical gloves either way: bought gloves do not sit on its hands."));

static TAutoConsoleVariable<FString> CVarSealGoggles(TEXT("zs.Seal.Goggles"), TEXT("15 19 95 0.95"),
	TEXT("SEAL raid: the night goggles folded up on the team's helmets: \"forward up pitch size\" - cm from the head bone in the body's reference pose, degrees folded back, scale (size 0 = none). Read as each man spawns."));

namespace ZSCharacterCatalog
{
	/** Night goggles (the scan SFNVG: lenses along +X, its helmet plate behind and above) on the helmets that have the bracket for them. */
	static void FitGoggles(USkeletalMeshComponent* Body, int32 Index)
	{
		AActor* Owner = Body->GetOwner();
		UStaticMeshComponent* Pair = nullptr;
		TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
		for (UStaticMeshComponent* P : Parts) { if (P->ComponentHasTag(TEXT("ZSGoggles"))) { Pair = P; break; } }
		TArray<FString> V;
		CVarSealGoggles.GetValueOnGameThread().ParseIntoArray(V, TEXT(" "));
		const bool bWant = (Index == SealBody || Index == SealBody + 1 || Index == MarksmanBody) && V.Num() > 3 && FCString::Atof(*V[3]) > 0.f && Body->GetSkinnedAsset();
		UStaticMesh* Mesh = bWant ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Weapons/Collection/SFNVG/SM_SFNVG_Body.SM_SFNVG_Body"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		const FReferenceSkeleton* Ref = Mesh ? &Body->GetSkinnedAsset()->GetRefSkeleton() : nullptr;
		const int32 Bone = Ref ? Ref->FindBoneIndex(TEXT("head")) : INDEX_NONE;
		if (Bone == INDEX_NONE)
		{
			if (Pair) { Pair->SetVisibility(false); }
			return;
		}
		if (!Pair)
		{
			Pair = NewObject<UStaticMeshComponent>(Owner, TEXT("Goggles"));
			Pair->ComponentTags.Add(TEXT("ZSGoggles"));
			Pair->SetStaticMesh(Mesh);
			Pair->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Pair->SetGenerateOverlapEvents(false);
			Pair->SetCullDistance(4500.f);
			Pair->SetupAttachment(Body, TEXT("head"));
			Pair->RegisterComponent();
		}
		FTransform HeadCS = FTransform::Identity;
		for (int32 b = Bone; b != INDEX_NONE; b = Ref->GetParentIndex(b)) { HeadCS = HeadCS * Ref->GetRefBonePose()[b]; }
		// (The body faces +Y in its own space.)
		const FTransform InBody(FRotator(FCString::Atof(*V[2]), 90.f, 0.f), HeadCS.GetLocation() + FVector(0.f, FCString::Atof(*V[0]), FCString::Atof(*V[1])), FVector(FCString::Atof(*V[3])));
		HeadCS.SetScale3D(FVector::OneVector);
		Pair->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
		Pair->SetRelativeTransform(InBody.GetRelativeTransform(HeadCS));
		Pair->SetVisibility(Body->IsVisible());
	}

	static const TCHAR* WarIdle = TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Idle.Rifle_Idle");
	static const TCHAR* WarRun = TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_RunFwdLoop.Rifle_RunFwdLoop");

	bool IsWarBody(const USkeletalMeshComponent* Body)
	{
		const USkinnedAsset* Mesh = Body ? Body->GetSkinnedAsset() : nullptr;
		return Mesh && (Mesh->GetPathName().StartsWith(TEXT("/Game/ZS_Imported/Meshy/")) || Mesh->GetPathName().StartsWith(TEXT("/Game/ZS_Imported/Seal/")));
	}

	const TArray<FBody>& Bodies()
	{
		static const TArray<FBody> List = {
			{ NSLOCTEXT("ZS", "Body1", "Gas-Mask Scout"),  TEXT("/Game/SurvivorsMegaPack/Survivor1/Mesh/SK_Survivor1.SK_Survivor1"),
				TEXT("/Game/SurvivorsMegaPack/Survivor1/Animations/Demo/ThirdPersonIdle.ThirdPersonIdle"), TEXT("/Game/SurvivorsMegaPack/Survivor1/Animations/Demo/ThirdPersonRun.ThirdPersonRun"), 0, 0, 1 },
			{ NSLOCTEXT("ZS", "Body2", "Street Runner"),   TEXT("/Game/SurvivorsMegaPack/Survivor2/Mesh/SK_Survivor2.SK_Survivor2"),
				TEXT("/Game/SurvivorsMegaPack/Survivor2/Animations/Demo/ThirdPersonIdle.ThirdPersonIdle"), TEXT("/Game/SurvivorsMegaPack/Survivor2/Animations/Demo/ThirdPersonRun.ThirdPersonRun"), 1, 0, 1 },
			{ NSLOCTEXT("ZS", "Body3", "Salvager"),        TEXT("/Game/SurvivorsMegaPack/Survivor3/Mesh/SK_Survivor3.SK_Survivor3"),
				TEXT("/Game/SurvivorsMegaPack/Survivor3/Animations/Demo/ThirdPersonIdle.ThirdPersonIdle"), TEXT("/Game/SurvivorsMegaPack/Survivor3/Animations/Demo/ThirdPersonRun.ThirdPersonRun"), 2, 3, 3 },
			{ NSLOCTEXT("ZS", "Body4", "Hazmat Worker"),   TEXT("/Game/SurvivorsMegaPack/Survivor4/Mesh/SK_Survivor4.SK_Survivor4"),
				TEXT("/Game/SurvivorsMegaPack/Survivor4/Animations/Demo/ThirdPersonIdle.ThirdPersonIdle"), TEXT("/Game/SurvivorsMegaPack/Survivor4/Animations/Demo/ThirdPersonRun.ThirdPersonRun"), 6, 2, 6 },
			{ NSLOCTEXT("ZS", "Body5", "Night Watch"),     TEXT("/Game/SurvivorsMegaPack/Survivor5/Mesh/SK_Survivor5.SK_Survivor5"),
				TEXT("/Game/SurvivorsMegaPack/Survivor5/Animations/Demo/ThirdPersonIdle.ThirdPersonIdle"), TEXT("/Game/SurvivorsMegaPack/Survivor5/Animations/Demo/ThirdPersonRun.ThirdPersonRun"), 8, 1, 10 },
			// The modular survivor (Post-Apocalyptic Survivor pack, UE5 Manny skeleton): every piece of kit is its own
			// part, worn or not and recoloured from the locker (ZSGearCatalog outfit slots).
			{ NSLOCTEXT("ZS", "Body6", "Scavenger"), TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a.SK_Post_Apo_Survivor_a"),
				TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"), TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"), 0, 1, 1 },
			// 1947 (the owner's Meshy AI soldiers, rigged onto the UE4 skeleton in Blender by Tools/Blender/rig_meshy.py,
			// each keeping its own build): the US's four tiers, man to machine, and the Reich's converted heavy.
			{ NSLOCTEXT("ZS", "BodyUS1", "US Rifleman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T1/SK_ZS_US_T1.SK_ZS_US_T1"), WarIdle, WarRun, 0, 0, 1 },
			{ NSLOCTEXT("ZS", "BodyUS2", "US Veteran"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T2/SK_ZS_US_T2.SK_ZS_US_T2"), WarIdle, WarRun, 0, 0, 1 },
			{ NSLOCTEXT("ZS", "BodyUS3", "US Heavy Infantry"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T3/SK_ZS_US_T3.SK_ZS_US_T3"), WarIdle, WarRun, 0, 0, 1 },
			{ NSLOCTEXT("ZS", "BodyUS4", "US Cyber Commando"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T4/SK_ZS_US_T4.SK_ZS_US_T4"), WarIdle, WarRun, 0, 0, 1 },
			{ NSLOCTEXT("ZS", "BodyDE1", "Reich Converted Heavy"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_DE_Heavy/SK_ZS_DE_Heavy.SK_ZS_DE_Heavy"), WarIdle, WarRun, 0, 0, 1 },
			// The campaign: the hero (the modular commando base, gear fitted on him by Tools/Blender/fit_gear.py) and the
			// Reich's Dread Commander (his red sword rigged rigidly to the right hand).
			{ NSLOCTEXT("ZS", "BodyHero", "Vanguard Commando"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Hero/SK_ZS_Hero.SK_ZS_Hero"), WarIdle, WarRun, 0, 0, 1 },
			{ NSLOCTEXT("ZS", "BodyLeader", "The Dread Commander"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_DE_Leader/SK_ZS_DE_Leader.SK_ZS_DE_Leader"), WarIdle, WarRun, 0, 0, 1 },
			// Round 4: the Reich's men, tiers 1-3 (WarReichMenBody). The owner's US models re-dressed as the Reich's in
			// Blender (Tools/Blender/reich_men.py: field grey, the US marks painted out, the lights red, half the Converted's
			// face steel), brought in by Tools/Import/import_reich_men.py. Not imported yet: the US model, graded in code.
			// (To use other models for a tier, change its Mesh here.)
			{ NSLOCTEXT("ZS", "BodyDE_T1", "Reich Grenadier"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_DE_T1/SK_ZS_DE_T1.SK_ZS_DE_T1"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T1/SK_ZS_US_T1.SK_ZS_US_T1") },
			{ NSLOCTEXT("ZS", "BodyDE_T2", "Reich Converted"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_DE_T2/SK_ZS_DE_T2.SK_ZS_DE_T2"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T2/SK_ZS_US_T2.SK_ZS_US_T2") },
			{ NSLOCTEXT("ZS", "BodyDE_T3", "Reich Iron Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_DE_T3/SK_ZS_DE_T3.SK_ZS_DE_T3"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_US_T3/SK_ZS_US_T3.SK_ZS_US_T3") },
			// The SEAL raid in Afghanistan (29 Dec 2026): made with the owner's Meshy account, brought in by Tools/Seal. The seven
			// SEALs are the outfits the player picks from; then their fighters and their commander, two villagers and the aircrew.
			{ NSLOCTEXT("ZS", "BodySealAssault", "Assaulter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealBreacher", "Breacher"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Breacher/SK_ZS_Seal_Breacher.SK_ZS_Seal_Breacher"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealRecon", "Recon"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Recon/SK_ZS_Seal_Recon.SK_ZS_Seal_Recon"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealMedic", "Corpsman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Medic/SK_ZS_Seal_Medic.SK_ZS_Seal_Medic"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealNight", "Night Raider"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Night/SK_ZS_Seal_Night.SK_ZS_Seal_Night"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealDesert", "Desert Patrol"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Desert/SK_ZS_Seal_Desert.SK_ZS_Seal_Desert"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealMountain", "Mountain Team"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Mountain/SK_ZS_Seal_Mountain.SK_ZS_Seal_Mountain"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodyFighterA", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyFighterB", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyFighterC", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_C/SK_ZS_Seal_Fighter_C.SK_ZS_Seal_Fighter_C"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyFighterD", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_D/SK_ZS_Seal_Fighter_D.SK_ZS_Seal_Fighter_D"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyQuartermaster", "The Quartermaster"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Commander/SK_ZS_Seal_Commander.SK_ZS_Seal_Commander"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyCivMan", "Villager"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyCivWoman", "Villager"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman/SK_ZS_Seal_Civ_Woman.SK_ZS_Seal_Civ_Woman"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyAircrew", "Aircrew"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Aircrew/SK_ZS_Seal_Aircrew.SK_ZS_Seal_Aircrew"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			// Round 3 (30 Dec): two more of the team in the same camouflage, and four more faces among the fighters.
			{ NSLOCTEXT("ZS", "BodySealMarksman", "Marksman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Marksman/SK_ZS_Seal_Marksman.SK_ZS_Seal_Marksman"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodySealCorps", "Corpsman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Corpsman/SK_ZS_Seal_Corpsman.SK_ZS_Seal_Corpsman"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			{ NSLOCTEXT("ZS", "BodyFighterE", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_E/SK_ZS_Seal_Fighter_E.SK_ZS_Seal_Fighter_E"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyFighterF", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_F/SK_ZS_Seal_Fighter_F.SK_ZS_Seal_Fighter_F"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B") },
			{ NSLOCTEXT("ZS", "BodyFighterG", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_G/SK_ZS_Seal_Fighter_G.SK_ZS_Seal_Fighter_G"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_C/SK_ZS_Seal_Fighter_C.SK_ZS_Seal_Fighter_C") },
			{ NSLOCTEXT("ZS", "BodyFighterH", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_H/SK_ZS_Seal_Fighter_H.SK_ZS_Seal_Fighter_H"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_D/SK_ZS_Seal_Fighter_D.SK_ZS_Seal_Fighter_D") },
			{ NSLOCTEXT("ZS", "BodyKit", "Operator"), TEXT("/Game/ZS_Imported/Seal/Kit/SK_ZS_OpA_Top.SK_ZS_OpA_Top"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Assault/SK_ZS_Seal_Assault.SK_ZS_Seal_Assault") },
			// Round 6 (30 Dec): six more fighters.
			{ NSLOCTEXT("ZS", "BodyFighterI", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_I/SK_ZS_Seal_Fighter_I.SK_ZS_Seal_Fighter_I"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B") },
			{ NSLOCTEXT("ZS", "BodyFighterJ", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_J/SK_ZS_Seal_Fighter_J.SK_ZS_Seal_Fighter_J"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_C/SK_ZS_Seal_Fighter_C.SK_ZS_Seal_Fighter_C") },
			{ NSLOCTEXT("ZS", "BodyFighterK", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_K/SK_ZS_Seal_Fighter_K.SK_ZS_Seal_Fighter_K"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_D/SK_ZS_Seal_Fighter_D.SK_ZS_Seal_Fighter_D") },
			{ NSLOCTEXT("ZS", "BodyFighterL", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_L/SK_ZS_Seal_Fighter_L.SK_ZS_Seal_Fighter_L"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_H/SK_ZS_Seal_Fighter_H.SK_ZS_Seal_Fighter_H") },
			{ NSLOCTEXT("ZS", "BodyFighterM", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_M/SK_ZS_Seal_Fighter_M.SK_ZS_Seal_Fighter_M"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B") },
			{ NSLOCTEXT("ZS", "BodyFighterN", "Fighter"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_N/SK_ZS_Seal_Fighter_N.SK_ZS_Seal_Fighter_N"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			// Round 6 (31 Dec): three more of the village.
			{ NSLOCTEXT("ZS", "BodyCivElder", "Villager"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Elder/SK_ZS_Seal_Civ_Elder.SK_ZS_Seal_Civ_Elder"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man") },
			{ NSLOCTEXT("ZS", "BodyCivWoman2", "Villager"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman2/SK_ZS_Seal_Civ_Woman2.SK_ZS_Seal_Civ_Woman2"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman/SK_ZS_Seal_Civ_Woman.SK_ZS_Seal_Civ_Woman") },
			{ NSLOCTEXT("ZS", "BodyCivYoung", "Villager"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Young/SK_ZS_Seal_Civ_Young.SK_ZS_Seal_Civ_Young"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man") },
			// Round 9 (1 Jan): the lake and the hospital.
			{ NSLOCTEXT("ZS", "BodyLakeGuard", "Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusGuard/SK_ZS_Seal_RusGuard.SK_ZS_Seal_RusGuard"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyLakeHeavy", "Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusHeavy/SK_ZS_Seal_RusHeavy.SK_ZS_Seal_RusHeavy"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B") },
			{ NSLOCTEXT("ZS", "BodyLakeLeader", "The Colonel"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusLeader/SK_ZS_Seal_RusLeader.SK_ZS_Seal_RusLeader"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Commander/SK_ZS_Seal_Commander.SK_ZS_Seal_Commander") },
			{ NSLOCTEXT("ZS", "BodyLakePatrol", "Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusPatrol/SK_ZS_Seal_RusPatrol.SK_ZS_Seal_RusPatrol"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_C/SK_ZS_Seal_Fighter_C.SK_ZS_Seal_Fighter_C") },
			{ NSLOCTEXT("ZS", "BodyLakeRifleman", "Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusRifleman/SK_ZS_Seal_RusRifleman.SK_ZS_Seal_RusRifleman"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_D/SK_ZS_Seal_Fighter_D.SK_ZS_Seal_Fighter_D") },
			{ NSLOCTEXT("ZS", "BodyLakeTech", "Guard"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_RusTech/SK_ZS_Seal_RusTech.SK_ZS_Seal_RusTech"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_H/SK_ZS_Seal_Fighter_H.SK_ZS_Seal_Fighter_H") },
			{ NSLOCTEXT("ZS", "BodyDiver", "Diver"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Diver/SK_ZS_Seal_Diver.SK_ZS_Seal_Diver"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyHospGuard", "Soldier"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_OccGuard/SK_ZS_Seal_OccGuard.SK_ZS_Seal_OccGuard"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_A/SK_ZS_Seal_Fighter_A.SK_ZS_Seal_Fighter_A") },
			{ NSLOCTEXT("ZS", "BodyHospGunner", "Soldier"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_OccGunner/SK_ZS_Seal_OccGunner.SK_ZS_Seal_OccGunner"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_B/SK_ZS_Seal_Fighter_B.SK_ZS_Seal_Fighter_B") },
			{ NSLOCTEXT("ZS", "BodyHospOfficer", "Officer"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_OccOfficer/SK_ZS_Seal_OccOfficer.SK_ZS_Seal_OccOfficer"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Commander/SK_ZS_Seal_Commander.SK_ZS_Seal_Commander") },
			{ NSLOCTEXT("ZS", "BodyHospRifleman", "Soldier"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_OccRifleman/SK_ZS_Seal_OccRifleman.SK_ZS_Seal_OccRifleman"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_C/SK_ZS_Seal_Fighter_C.SK_ZS_Seal_Fighter_C") },
			{ NSLOCTEXT("ZS", "BodyHospTanker", "Soldier"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_OccTanker/SK_ZS_Seal_OccTanker.SK_ZS_Seal_OccTanker"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Fighter_D/SK_ZS_Seal_Fighter_D.SK_ZS_Seal_Fighter_D") },
			{ NSLOCTEXT("ZS", "BodyHospDoctor", "Doctor"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_HospDoctor/SK_ZS_Seal_HospDoctor.SK_ZS_Seal_HospDoctor"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man") },
			{ NSLOCTEXT("ZS", "BodyHospNurse", "Nurse"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_HospNurse/SK_ZS_Seal_HospNurse.SK_ZS_Seal_HospNurse"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman/SK_ZS_Seal_Civ_Woman.SK_ZS_Seal_Civ_Woman") },
			{ NSLOCTEXT("ZS", "BodyHospPatientM", "Patient"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_HospPatientM/SK_ZS_Seal_HospPatientM.SK_ZS_Seal_HospPatientM"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man") },
			{ NSLOCTEXT("ZS", "BodyHospPatientF", "Patient"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_HospPatientF/SK_ZS_Seal_HospPatientF.SK_ZS_Seal_HospPatientF"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman/SK_ZS_Seal_Civ_Woman.SK_ZS_Seal_Civ_Woman") },
			{ NSLOCTEXT("ZS", "BodyGulfManRobe", "Man"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_GulfManRobe/SK_ZS_Seal_GulfManRobe.SK_ZS_Seal_GulfManRobe"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Man/SK_ZS_Seal_Civ_Man.SK_ZS_Seal_Civ_Man") },
			{ NSLOCTEXT("ZS", "BodyGulfManShirt", "Man"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_GulfManShirt/SK_ZS_Seal_GulfManShirt.SK_ZS_Seal_GulfManShirt"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Young/SK_ZS_Seal_Civ_Young.SK_ZS_Seal_Civ_Young") },
			{ NSLOCTEXT("ZS", "BodyGulfWomanBlack", "Woman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_GulfWomanBlack/SK_ZS_Seal_GulfWomanBlack.SK_ZS_Seal_GulfWomanBlack"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman2/SK_ZS_Seal_Civ_Woman2.SK_ZS_Seal_Civ_Woman2") },
			{ NSLOCTEXT("ZS", "BodyGulfWomanGreen", "Woman"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_GulfWomanGreen/SK_ZS_Seal_GulfWomanGreen.SK_ZS_Seal_GulfWomanGreen"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Woman2/SK_ZS_Seal_Civ_Woman2.SK_ZS_Seal_Civ_Woman2") },
			{ NSLOCTEXT("ZS", "BodyGulfOldMan", "Old man"), TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_GulfOldMan/SK_ZS_Seal_GulfOldMan.SK_ZS_Seal_GulfOldMan"), WarIdle, WarRun, 0, 0, 1,
				TEXT("/Game/ZS_Imported/Meshy/SK_ZS_Seal_Civ_Elder/SK_ZS_Seal_Civ_Elder.SK_ZS_Seal_Civ_Elder") },
		};
		return List;
	}

	bool IsReichMan(int32 Index)
	{
		return Index >= WarReichMenBody && Index < WarReichMenBody + 3;
	}

	/** Whether a body's own Mesh is on this PC (asked once per body: a missing package is looked for only the once). */
	static bool HasOwnMesh(int32 Index)
	{
		static TMap<int32, bool> Known;
		if (const bool* B = Known.Find(Index))
		{
			return *B;
		}
		bool bHas = Bodies().IsValidIndex(Index) && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(Bodies()[Index].Mesh)));
		Known.Add(Index, bHas);
		return bHas;
	}

	const TArray<FArms>& Arms()
	{
		static const TArray<FArms> List = []()
		{
			TArray<FArms> A;
			const TCHAR* Names[] = { TEXT("Tactical Gloves"), TEXT("Work Gloves"), TEXT("Fingerless"), TEXT("Leather"), TEXT("Combat"),
				TEXT("Padded"), TEXT("Rubber"), TEXT("Knuckle Guard"), TEXT("Winter"), TEXT("Mechanic"), TEXT("Rider") };
			for (int32 i = 1; i <= 11; ++i)
			{
				A.Add({ FText::FromString(Names[i - 1]), nullptr, i <= 3 ? 1 : (i <= 6 ? 2 : (i <= 9 ? 5 : 8)) });
			}
			return A;
		}();
		return List;
	}

	static FString ArmsPath(int32 Index)
	{
		const int32 N = FMath::Clamp(Index, 0, 10) + 1;
		return FString::Printf(TEXT("/Game/%s/Modules/SK_Arms_%02d.SK_Arms_%02d"), N <= 5 ? TEXT("AAA_FPS_Gloves") : TEXT("AAA_FPS_Gloves_Vol2"), N, N);
	}

	const TArray<FTint>& Tints()
	{
		static const TArray<FTint> List = {
			{ NSLOCTEXT("ZS", "TintNone", "Factory"),    FLinearColor(1.f, 1.f, 1.f, 0.f) },
			{ NSLOCTEXT("ZS", "TintBlack", "Blackout"),  FLinearColor(0.03f, 0.03f, 0.035f, 1.f) },
			{ NSLOCTEXT("ZS", "TintOlive", "Olive"),     FLinearColor(0.12f, 0.14f, 0.06f, 1.f) },
			{ NSLOCTEXT("ZS", "TintTan", "Desert Tan"),  FLinearColor(0.42f, 0.32f, 0.2f, 1.f) },
			{ NSLOCTEXT("ZS", "TintNavy", "Navy"),       FLinearColor(0.04f, 0.06f, 0.15f, 1.f) },
			{ NSLOCTEXT("ZS", "TintRed", "Blood Red"),   FLinearColor(0.35f, 0.03f, 0.03f, 1.f) },
			{ NSLOCTEXT("ZS", "TintArctic", "Arctic"),   FLinearColor(0.7f, 0.72f, 0.75f, 1.f) },
			{ NSLOCTEXT("ZS", "TintGrey", "Urban Grey"), FLinearColor(0.2f, 0.2f, 0.21f, 1.f) },
			// Prestige-exclusive (Milestone 13).
			{ NSLOCTEXT("ZS", "TintBronze", "Bronze Rank"),     FLinearColor(0.45f, 0.22f, 0.08f, 1.f), 1 },
			{ NSLOCTEXT("ZS", "TintHazard", "Hazard Orange"),   FLinearColor(0.8f, 0.25f, 0.02f, 1.f), 3 },
			{ NSLOCTEXT("ZS", "TintSilver", "Silver Rank"),     FLinearColor(0.55f, 0.58f, 0.62f, 1.f), 5 },
			{ NSLOCTEXT("ZS", "TintToxic", "Toxic"),            FLinearColor(0.2f, 0.65f, 0.05f, 1.f), 8 },
			{ NSLOCTEXT("ZS", "TintGold", "Gold Rank"),         FLinearColor(0.85f, 0.6f, 0.12f, 1.f), 10 },
			{ NSLOCTEXT("ZS", "TintBone", "Bone"),              FLinearColor(0.75f, 0.7f, 0.58f, 1.f), 12 },
			{ NSLOCTEXT("ZS", "TintPlatinum", "Platinum Rank"), FLinearColor(0.6f, 0.85f, 0.9f, 1.f), 15 },
			{ NSLOCTEXT("ZS", "TintEmber", "Ember"),            FLinearColor(0.6f, 0.08f, 0.02f, 1.f), 18 },
			{ NSLOCTEXT("ZS", "TintObsidian", "Obsidian Rank"), FLinearColor(0.12f, 0.03f, 0.2f, 1.f), 20 },
			{ NSLOCTEXT("ZS", "TintMaster", "Master Crimson"),  FLinearColor(0.9f, 0.02f, 0.05f, 1.f), 25 },
		};
		return List;
	}

	int32 ResolveArms(const FZSCharacterLook& Look)
	{
		if (Look.bMatchArms && Bodies().IsValidIndex(Look.Body))
		{
			return Bodies()[Look.Body].MatchingArms;
		}
		return FMath::Clamp(Look.Arms, 0, Arms().Num() - 1);
	}

	int32 ResolveTint(const FZSCharacterLook& Look)
	{
		if (Look.bMatchArms && Bodies().IsValidIndex(Look.Body))
		{
			return Bodies()[Look.Body].MatchingTint;
		}
		return FMath::Clamp(Look.Tint, 0, Tints().Num() - 1);
	}

	USkeletalMesh* LoadBody(int32 Index)
	{
		if (!Bodies().IsValidIndex(Index))
		{
			return nullptr;
		}
		const FBody& B = Bodies()[Index];
		if (B.Fallback && !HasOwnMesh(Index))
		{
			return LoadObject<USkeletalMesh>(nullptr, B.Fallback, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return LoadObject<USkeletalMesh>(nullptr, B.Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	void ApplyWarGrade(USkeletalMeshComponent* Body, int32 Index)
	{
		AActor* Owner = Body ? Body->GetOwner() : nullptr;
		if (!Owner)
		{
			return;
		}
		FitGoggles(Body, Index);
		UStaticMeshComponent* Eye = nullptr;
		{
			TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
			for (UStaticMeshComponent* P : Parts)
			{
				if (P->ComponentHasTag(TEXT("ZSReichEye"))) { Eye = P; break; }
			}
		}
		const USkinnedAsset* Worn = Body->GetSkinnedAsset();
		const bool bFallback = IsReichMan(Index) && Worn && Bodies()[Index].Fallback && Worn->GetPathName() == Bodies()[Index].Fallback;
		const int32 Tier = Index - WarReichMenBody + 1;
		if (!bFallback)
		{
			if (Eye) { Eye->SetVisibility(false); }
			return;
		}
		// Field grey: the olive pulled toward grey (the Converted greyer still, the colour going out of his skin), a cold
		// tint over it.
		TArray<FString> G;
		CVarZSReichGrade.GetValueOnGameThread().ParseIntoArray(G, TEXT(" "));
		const float Sat = G.Num() > 0 ? FCString::Atof(*G[0]) : 0.42f;
		const FLinearColor Tint(G.Num() > 3 ? FCString::Atof(*G[1]) : 0.86f, G.Num() > 3 ? FCString::Atof(*G[2]) : 0.92f, G.Num() > 3 ? FCString::Atof(*G[3]) : 0.97f, 1.f);
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = Body->CreateDynamicMaterialInstance(i))
			{
				MID->SetScalarParameterValue(TEXT("Saturation"), Tier == 2 ? Sat * 0.6f : Sat);
				MID->SetVectorParameterValue(TEXT("Tint"), Tier == 3 ? Tint * 0.8f : Tint);
				MID->SetScalarParameterValue(TEXT("GlowStrength"), 0.f);   // (their lights are the US's cyan: dark on a Reich man)
			}
		}
		if (Tier != 2)
		{
			if (Eye) { Eye->SetVisibility(false); }
			return;
		}
		// The Converted: a red eye where his left eye was (on the head bone; zs.War.EyeAt places it).
		if (!Eye)
		{
			UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Laser.M_ZS_Laser"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Ball || !Glow)
			{
				return;
			}
			Eye = NewObject<UStaticMeshComponent>(Owner, TEXT("ReichEye"));
			Eye->ComponentTags.Add(TEXT("ZSReichEye"));
			Eye->SetStaticMesh(Ball);
			Eye->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Eye->SetGenerateOverlapEvents(false);
			Eye->SetCastShadow(false);
			Eye->bReceivesDecals = false;
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Glow, Eye);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.04f, 0.02f, 1.f));
			MID->SetScalarParameterValue(TEXT("Intensity"), 60.f);
			Eye->SetMaterial(0, MID);
			Eye->SetupAttachment(Body, TEXT("head"));
			Eye->RegisterComponent();
		}
		// Where: from the head bone as the model stands in its reference pose (left, forward, up in the mesh's space, cm),
		// turned into the bone's own frame.
		TArray<FString> E;
		CVarZSReichEyeAt.GetValueOnGameThread().ParseIntoArray(E, TEXT(" "));
		const FVector Off(E.Num() > 2 ? FCString::Atof(*E[0]) : 3.2f, E.Num() > 2 ? FCString::Atof(*E[1]) : 9.5f, E.Num() > 2 ? FCString::Atof(*E[2]) : 9.f);
		const FReferenceSkeleton& Ref = Worn->GetRefSkeleton();
		int32 Bone = Ref.FindBoneIndex(TEXT("head"));
		if (Bone == INDEX_NONE)
		{
			Eye->SetVisibility(false);
			return;
		}
		FTransform HeadCS = FTransform::Identity;
		for (int32 b = Bone; b != INDEX_NONE; b = Ref.GetParentIndex(b))
		{
			HeadCS = HeadCS * Ref.GetRefBonePose()[b];
		}
		// (The mesh faces +Y in its own space, its left is +X.)
		Eye->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
		Eye->SetRelativeLocation(HeadCS.InverseTransformPositionNoScale(HeadCS.GetLocation() + FVector(Off.X, Off.Y, Off.Z)));
		Eye->SetRelativeScale3D(FVector(0.024f));
		Eye->SetVisibility(Body->IsVisible());
	}

	USkeletalMesh* LoadArms(int32 Index)
	{
		return LoadObject<USkeletalMesh>(nullptr, *ArmsPath(Index), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	USkeletalMesh* LoadGloves(int32 Index)
	{
		const int32 N = FMath::Clamp(Index, 0, 10) + 1;
		const FString Path = FString::Printf(TEXT("/Game/%s/Modules/_Meshes/SK_Gloves_%02d.SK_Gloves_%02d"), N <= 5 ? TEXT("AAA_FPS_Gloves") : TEXT("AAA_FPS_Gloves_Vol2"), N, N);
		return LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UZSBodyGlovesComponent* ApplyBodyGloves(USkeletalMeshComponent* Body, UZSBodyGlovesComponent* Gloves, const FZSCharacterLook& Look)
	{
		if (!Body || !Body->GetOwner())
		{
			return Gloves;
		}
		// The modular survivor's own tactical gloves are part of the uniform (bought gloves sit off its hands).
		const bool bOwnGloves = ZSGearCatalog::IsModularBody(Body) || IsWarBody(Body);   // (1947's soldiers: their own hands)
		USkeletalMesh* Mesh = CVarZSBodyGloves.GetValueOnGameThread() != 0 && !bOwnGloves ? LoadGloves(ResolveArms(Look)) : nullptr;
		if (!Gloves && Mesh)
		{
			Gloves = NewObject<UZSBodyGlovesComponent>(Body->GetOwner(), TEXT("BodyGloves"));
			Gloves->SetupAttachment(Body);
			Gloves->RegisterComponent();
		}
		// The body's own hands go (bare, or the modular survivor's built-in gloves): the picked gloves are the hands.
		// (Hidden bones are per mesh, so this is done again after every change of body.)
		static const FName Hands[] = { TEXT("hand_l"), TEXT("hand_r") };
		for (const FName Hand : Hands)
		{
			if (Mesh) { Body->HideBoneByName(Hand, EPhysBodyOp::PBO_None); }
			else { Body->UnHideBoneByName(Hand); }
		}
		if (!Gloves)
		{
			return nullptr;   // the glove packs are not on this PC
		}
		if (Gloves->GetSkinnedAsset() != Mesh)
		{
			Gloves->SetSkinnedAssetAndUpdate(Mesh);
		}
		Gloves->SetBody(Body);
		Gloves->SetLightingChannels(Body->LightingChannels.bChannel0, Body->LightingChannels.bChannel1, Body->LightingChannels.bChannel2);
		Gloves->SetVisibility(Mesh != nullptr && Body->IsVisible());
		ApplyTint(Gloves, ResolveTint(Look));
		return Gloves;
	}

	UAnimSequence* LoadIdle(int32 Body)
	{
		return Bodies().IsValidIndex(Body) ? LoadObject<UAnimSequence>(nullptr, Bodies()[Body].Idle, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	}

	UAnimSequence* LoadRun(int32 Body)
	{
		return Bodies().IsValidIndex(Body) ? LoadObject<UAnimSequence>(nullptr, Bodies()[Body].Run, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	}

	void ApplyTint(USkinnedMeshComponent* Comp, int32 Tint)
	{
		if (!Comp || !Comp->GetSkinnedAsset())
		{
			return;
		}
		const FTint& T = Tints()[FMath::Clamp(Tint, 0, Tints().Num() - 1)];
		Comp->EmptyOverrideMaterials();
		if (T.Color.A <= 0.f)
		{
			return;
		}
		for (int32 i = 0; i < Comp->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(i))
			{
				FLinearColor C = T.Color;
				C.A = 1.f;
				MID->SetVectorParameterValue(TEXT("Tint A"), C);
			}
		}
	}
}
