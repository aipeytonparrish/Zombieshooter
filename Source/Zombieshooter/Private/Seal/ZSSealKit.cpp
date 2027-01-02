#include "Seal/ZSSealKit.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Engine/World.h"
#include "Seal/ZSGameMode_Lake.h"
#include "Seal/ZSSealMenus.h"
#include "Seal/ZSSealProgress.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<FString> CVarSealWear(TEXT("zs.Seal.Wear"), TEXT(""),
	TEXT("SEAL: wear these instead of what is saved, for a test: \"HEAD=HELM_MICH:AOR2/VEST=PC_SLIM:COYOTE/EYES=-\" (- = nothing). Nothing is saved."));

namespace ZSSealKit
{
	const FSlot& Slot(ESlot S)
	{
		static const FSlot All[Slots] = {
			{ TEXT("FACE"), TEXT("OPERATOR"), TEXT("The man himself.") },
			{ TEXT("HEAD"), TEXT("HEADGEAR"), TEXT("Ballistic, bump or soft.") },
			{ TEXT("NVG"), TEXT("NIGHT VISION"), TEXT("Goes on any helmet with a shroud.") },
			{ TEXT("EARS"), TEXT("COMMS"), TEXT("Hearing protection and the team's radio.") },
			{ TEXT("EYES"), TEXT("EYEWEAR"), TEXT("Against dust, rotor wash and brass.") },
			{ TEXT("NECK"), TEXT("FACE AND NECK"), TEXT("Scarves, gaiters and masks.") },
			{ TEXT("TOP"), TEXT("UPPER BODY"), TEXT("Shirts and jackets.") },
			{ TEXT("VEST"), TEXT("PLATE CARRIER"), TEXT("Plates, magazines and radio.") },
			{ TEXT("PACK"), TEXT("BACK"), TEXT("What the mission needs carried.") },
			{ TEXT("BELT"), TEXT("BELT"), TEXT("First line: what stays on when the carrier comes off.") },
			{ TEXT("HOLSTER"), TEXT("HOLSTER"), TEXT("Where the sidearm lives.") },
			{ TEXT("LEGS"), TEXT("TROUSERS"), TEXT("Combat, field and cold weather.") },
			{ TEXT("HANDS"), TEXT("GLOVES"), TEXT("These are the hands you see in first person.") },
			{ TEXT("FEET"), TEXT("BOOTS"), TEXT("Suede, leather and trail shoes.") } };
		return All[FMath::Clamp(static_cast<int32>(S), 0, Slots - 1)];
	}

	const TArray<FItem>& Items()
	{
		static const TArray<FItem> All = {
#include "ZSSealKitItems.inl"
		};
		return All;
	}

	const FItem* Find(FName Id)
	{
		if (Id.IsNone()) { return nullptr; }
		static TMap<FName, const FItem*> Map;
		if (Map.Num() == 0) { for (const FItem& I : Items()) { Map.Add(FName(I.Id), &I); } }
		const FItem* const* F = Map.Find(Id);
		return F ? *F : nullptr;
	}

	static FString MeshPath(const FItem& I)
	{
		const FString N = FString(I.Mesh).StartsWith(TEXT("Op")) ? FString(TEXT("SK_ZS_")) + I.Mesh : FString(TEXT("SK_ZS_g_")) + I.Mesh;
		return TEXT("/Game/ZS_Imported/Seal/Kit/") + N + TEXT(".") + N;
	}
	static USkeletalMesh* Load(const FString& Path) { return LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }

	TArray<const FItem*> Of(ESlot S)
	{
		TArray<const FItem*> Out;
		for (const FItem& I : Items())
		{
			// (A piece whose model is not on this PC is not offered.)
			static TMap<const FItem*, bool> Here;
			bool* B = Here.Find(&I);
			if (!B) { B = &Here.Add(&I, FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(I.Slot == ESlot::Face ? MeshPath(I).Replace(TEXT("OpX"), TEXT("OpA")) : MeshPath(I)))); }
			if (I.Slot == S && *B) { Out.Add(&I); }
		}
		if (S != ESlot::Face) { Out.StableSort([](const FItem& A, const FItem& B) { return A.Price < B.Price; }); }      // (what he is issued first, then dearer and dearer)
		return Out;
	}

	const TArray<FDye>& Dyes(EDye Kind)
	{
#define ZS_CAMO(N) TEXT("/Game/ZS_Imported/Seal/Kit/Camo/T_ZS_Camo_" N ".T_ZS_Camo_" N)
		const FLinearColor W = FLinearColor::White;
		static const TArray<FDye> None;
		static const TArray<FDye> Cloth = {
			{ TEXT("AOR1"), TEXT("Arid Digital"), ZS_CAMO("AOR1"), W, 60.f, 0, 0 },
			{ TEXT("AOR2"), TEXT("Woodland Digital"), ZS_CAMO("AOR2"), W, 60.f, 0, 0 },
			{ TEXT("MULTI"), TEXT("Multi-Terrain"), ZS_CAMO("MultiCam"), W, 62.f, 0, 0 },
			{ TEXT("COYOTE"), TEXT("Coyote"), nullptr, FLinearColor(0.215f, 0.125f, 0.055f), 60.f, 0, 0 },
			{ TEXT("KHAKI"), TEXT("Khaki"), nullptr, FLinearColor(0.37f, 0.275f, 0.16f), 60.f, 800, 0 },
			{ TEXT("RANGER"), TEXT("Ranger Green"), nullptr, FLinearColor(0.105f, 0.115f, 0.062f), 60.f, 800, 0 },
			{ TEXT("WOLF"), TEXT("Wolf Gray"), nullptr, FLinearColor(0.17f, 0.175f, 0.175f), 60.f, 1200, 1 },
			{ TEXT("DCU"), TEXT("Desert Tricolor"), ZS_CAMO("DCU"), W, 95.f, 2000, 1 },
			{ TEXT("M81"), TEXT("Old School Woodland"), ZS_CAMO("M81"), W, 85.f, 2500, 1 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.022f, 0.022f, 0.024f), 60.f, 3500, 2 },
			{ TEXT("NAVY"), TEXT("Deep Navy"), nullptr, FLinearColor(0.025f, 0.034f, 0.062f), 60.f, 3500, 2 },
			{ TEXT("SNOW"), TEXT("High Pass White"), nullptr, FLinearColor(0.56f, 0.56f, 0.54f), 60.f, 6000, 3 },
			{ TEXT("MARID"), TEXT("Arid Multi-Terrain"), ZS_CAMO("MultiArid"), W, 62.f, 1500, 1 },
			{ TEXT("SIXCOL"), TEXT("Six-Color Desert"), ZS_CAMO("SixColour"), W, 90.f, 2200, 1 },
			{ TEXT("NGRID"), TEXT("Night Grid"), ZS_CAMO("NightGrid"), W, 46.f, 2200, 1 },
			{ TEXT("FLECK"), TEXT("Forest Fleck"), ZS_CAMO("Fleck"), W, 60.f, 3000, 2 },
			{ TEXT("BRUSH"), TEXT("Brushstroke"), ZS_CAMO("Brush"), W, 80.f, 3500, 2 },
			{ TEXT("TIGER"), TEXT("Tiger Stripe"), ZS_CAMO("Tiger"), W, 70.f, 4000, 2 },
			{ TEXT("MBLACK"), TEXT("Midnight Multi-Terrain"), ZS_CAMO("MultiBlack"), W, 62.f, 5000, 3 },
			{ TEXT("ALPINE"), TEXT("Alpine Multi-Terrain"), ZS_CAMO("MultiAlpine"), W, 62.f, 6000, 3 },
			{ TEXT("SLATE"), TEXT("Slate Blue"), nullptr, FLinearColor(0.075f, 0.105f, 0.15f), 60.f, 1200, 1 },
			{ TEXT("BARK"), TEXT("Bark Brown"), nullptr, FLinearColor(0.085f, 0.052f, 0.03f), 60.f, 1200, 1 },
			{ TEXT("UDIG"), TEXT("Urban Digital"), ZS_CAMO("UrbanDig"), W, 60.f, 2600, 1 },
			{ TEXT("ASH"), TEXT("Ash Stripe"), ZS_CAMO("Ash"), W, 70.f, 3200, 2 },
			{ TEXT("FSPL"), TEXT("Field Splinter"), ZS_CAMO("SplinterField"), W, 75.f, 3000, 2 },
			{ TEXT("USPL"), TEXT("Gray Splinter"), ZS_CAMO("SplinterGrey"), W, 75.f, 3400, 1 },
			{ TEXT("TIDE"), TEXT("Night Tide"), ZS_CAMO("NightTide"), W, 62.f, 4200, 1 } };
		static const TArray<FDye> Shirt = [W]() { TArray<FDye> A = { { TEXT("PLAIDR"), TEXT("Red Flannel"), ZS_CAMO("PlaidRed"), W, 56.f, 1500, 1 }, { TEXT("PLAIDG"), TEXT("Green Flannel"), ZS_CAMO("PlaidGreen"), W, 56.f, 1500, 1 } }; A.Append(Cloth); return A; }();
		static const TArray<FDye> Glove = {
			{ TEXT("ISSUE"), TEXT("As issued"), nullptr, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0, 0 },
			{ TEXT("COYOTE"), TEXT("Coyote"), nullptr, FLinearColor(0.215f, 0.125f, 0.055f), 0.f, 0, 0 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 300, 0 },
			{ TEXT("GREEN"), TEXT("Sage Green"), nullptr, FLinearColor(0.12f, 0.14f, 0.08f), 0.f, 300, 0 },
			{ TEXT("TAN"), TEXT("Sand"), nullptr, FLinearColor(0.36f, 0.26f, 0.15f), 0.f, 300, 0 },
			{ TEXT("GREY"), TEXT("Wolf Gray"), nullptr, FLinearColor(0.15f, 0.15f, 0.155f), 0.f, 600, 1 },
			{ TEXT("OXBLOOD"), TEXT("Oxblood"), nullptr, FLinearColor(0.12f, 0.024f, 0.016f), 0.f, 1800, 2 } };
		static const TArray<FDye> Boot = {
			{ TEXT("ISSUE"), TEXT("As issued"), nullptr, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0, 0 },
			{ TEXT("COYOTE"), TEXT("Coyote"), nullptr, FLinearColor(0.205f, 0.118f, 0.053f), 0.f, 0, 0 },
			{ TEXT("SAND"), TEXT("Desert Sand"), nullptr, FLinearColor(0.38f, 0.28f, 0.17f), 0.f, 300, 0 },
			{ TEXT("BROWN"), TEXT("Dark Earth"), nullptr, FLinearColor(0.085f, 0.047f, 0.025f), 0.f, 300, 0 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 600, 1 },
			{ TEXT("GREEN"), TEXT("Sage Green"), nullptr, FLinearColor(0.10f, 0.115f, 0.065f), 0.f, 600, 1 } };
		static const TArray<FDye> Hard = {
			{ TEXT("ISSUE"), TEXT("As issued"), nullptr, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0, 0 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 0, 0 },
			{ TEXT("COYOTE"), TEXT("Coyote"), nullptr, FLinearColor(0.215f, 0.125f, 0.055f), 0.f, 400, 0 },
			{ TEXT("GREEN"), TEXT("Ranger Green"), nullptr, FLinearColor(0.09f, 0.10f, 0.055f), 0.f, 400, 0 } };
		static const TArray<FDye> Scarf = {
			{ TEXT("ISSUE"), TEXT("Sand and black"), nullptr, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0, 0 },
			{ TEXT("OLIVE"), TEXT("Olive and black"), nullptr, FLinearColor(0.20f, 0.21f, 0.10f), 0.f, 400, 0 },
			{ TEXT("GREY"), TEXT("Gray and black"), nullptr, FLinearColor(0.30f, 0.30f, 0.31f), 0.f, 400, 0 },
			{ TEXT("BRICK"), TEXT("Brick and black"), nullptr, FLinearColor(0.30f, 0.085f, 0.055f), 0.f, 900, 1 },
			{ TEXT("BLUE"), TEXT("Slate and black"), nullptr, FLinearColor(0.095f, 0.135f, 0.20f), 0.f, 900, 1 } };
#undef ZS_CAMO
		switch (Kind)
		{
		case EDye::Cloth: return Cloth;
		case EDye::Shirt: return Shirt;
		case EDye::Glove: return Glove;
		case EDye::Boot: return Boot;
		case EDye::Hard: return Hard;
		case EDye::Scarf: return Scarf;
		default: return None;
		}
	}

	const FDye* FindDye(EDye Kind, FName Id)
	{
		const TArray<FDye>& A = Dyes(Kind);
		const FDye* D = A.FindByPredicate([Id](const FDye& X) { return Id == FName(X.Id); });
		return D ? D : A.Num() > 0 ? &A[0] : nullptr;
	}

	FString FKit::Key() const
	{
		FString K;
		for (int32 i = 0; i < Slots; ++i) { K += Item[i].ToString() + TEXT(":") + Dye[i].ToString() + TEXT("/"); }
		return K;
	}

	FKit Parse(const FString& Text, const FKit& Base)
	{
		FKit K = Base;
		TArray<FString> Each;
		Text.ParseIntoArray(Each, TEXT("/"));
		for (const FString& E : Each)
		{
			FString S, V, I, D;
			if (!E.Split(TEXT("="), &S, &V)) { continue; }
			if (!V.Split(TEXT(":"), &I, &D)) { I = V; }
			for (int32 n = 0; n < Slots; ++n)
			{
				if (S.Equals(Slot(static_cast<ESlot>(n)).Id, ESearchCase::IgnoreCase))
				{
					K.Item[n] = I == TEXT("-") ? NAME_None : FName(*I);
					if (!D.IsEmpty()) { K.Dye[n] = FName(*D); }
				}
			}
		}
		return K;
	}

	FString Text(const FKit& Kit)
	{
		FString T;
		for (int32 i = 0; i < Slots; ++i) { T += FString::Printf(TEXT("%s=%s:%s/"), Slot(static_cast<ESlot>(i)).Id, Kit.Item[i].IsNone() ? TEXT("-") : *Kit.Item[i].ToString(), Kit.Dye[i].IsNone() ? TEXT("") : *Kit.Dye[i].ToString()); }
		return T;
	}

	FKit Issue()
	{
		static const FKit K = Parse(TEXT("FACE=FACE_A/HEAD=HELM_HIGHCUT:COYOTE/NVG=NVG_TWIN/EARS=EARS_RAIL:ISSUE/EYES=-/NECK=-/TOP=TOP_COMBAT:AOR1/VEST=PC_ASSAULT:COYOTE/PACK=-:COYOTE/BELT=BELT_WAR:COYOTE/HOLSTER=HOL_DROP:ISSUE/LEGS=LEGS_COMBAT:AOR1/HANDS=HANDS_ASSAULT:ISSUE/FEET=FEET_ASSAULT:ISSUE"), FKit());
		return K;
	}

	const TArray<FPreset>& Presets()
	{
		static const TArray<FPreset> P = {
			{ TEXT("Assaulter"), TEXT("First through the door. High-cut helmet, full plate carrier, arid digital."), TEXT("FACE=FACE_A/HEAD=HELM_HIGHCUT:COYOTE/NVG=NVG_TWIN/EARS=EARS_RAIL:ISSUE/EYES=-/NECK=-/TOP=TOP_COMBAT:AOR1/VEST=PC_ASSAULT:COYOTE/PACK=-/BELT=BELT_WAR:COYOTE/HOLSTER=HOL_DROP:ISSUE/LEGS=LEGS_COMBAT:AOR1/HANDS=HANDS_ASSAULT:ISSUE/FEET=FEET_ASSAULT:ISSUE") },
			{ TEXT("Breacher"), TEXT("Side plates, charges on the back. Doors are a suggestion."), TEXT("FACE=FACE_D/HEAD=HELM_COVER:AOR1/NVG=NVG_TWIN/EARS=EARS_RAIL:ISSUE/EYES=EYES_GOGGLES/NECK=-/TOP=TOP_FIELD:AOR1/VEST=PC_HEAVY:AOR1/PACK=PACK_BREACH:KHAKI/BELT=BELT_WAR:AOR1/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_PADS:AOR1/HANDS=HANDS_KNUCKLE:ISSUE/FEET=FEET_HIKER:ISSUE") },
			{ TEXT("Recce"), TEXT("Boonie, chest rig, light feet. Sees them first."), TEXT("FACE=FACE_F/HEAD=HAT_BOONIE:MULTI/NVG=-/EARS=-/EYES=-/NECK=NECK_SHEMAGH:OLIVE/TOP=TOP_ROLLED:MULTI/VEST=RIG_CHEST:RANGER/PACK=PACK_ASSAULT:RANGER/BELT=BELT_WAR:RANGER/HOLSTER=-/LEGS=LEGS_CARGO:MULTI/HANDS=HANDS_FINGERLESS:GREEN/FEET=FEET_TRAIL:ISSUE") },
			{ TEXT("Corpsman"), TEXT("The team's medic: trauma pack and the same rifle as everyone else."), TEXT("FACE=FACE_C/HEAD=HELM_MICH:AOR2/NVG=NVG_TWIN/EARS=EARS_RAIL:GREEN/EYES=EYES_WRAP/NECK=-/TOP=TOP_COMBAT:AOR2/VEST=PC_SLIM:AOR2/PACK=PACK_MEDIC:RANGER/BELT=BELT_WAR:RANGER/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_COMBAT:AOR2/HANDS=HANDS_FLIGHT:ISSUE/FEET=FEET_LACE:ISSUE") },
			{ TEXT("Communicator"), TEXT("The man with the long antenna. Everyone's way home."), TEXT("FACE=FACE_E/HEAD=HELM_BUMP:KHAKI/NVG=NVG_TWIN/EARS=EARS_RAIL:COYOTE/EYES=-/NECK=NECK_GAITER:KHAKI/TOP=TOP_ROLLED:KHAKI/VEST=PC_ASSAULT:MULTI/PACK=PACK_RADIO:MULTI/BELT=BELT_WAR:MULTI/HOLSTER=HOL_DROP:ISSUE/LEGS=LEGS_COMBAT:MULTI/HANDS=HANDS_FLIGHT:TAN/FEET=FEET_TALL:ISSUE") },
			{ TEXT("Low Profile"), TEXT("T-shirt, ball cap and a slick carrier. From a distance, nobody."), TEXT("FACE=FACE_C/HEAD=HAT_BALLCAP:KHAKI/NVG=-/EARS=EARS_BAND:ISSUE/EYES=EYES_WRAP/NECK=-/TOP=TOP_TEE:WOLF/VEST=PC_COVERT:RANGER/PACK=-/BELT=-/HOLSTER=-/LEGS=LEGS_CARGO:KHAKI/HANDS=HANDS_BARE/FEET=FEET_TRAIL:ISSUE") },
			{ TEXT("Night Raid"), TEXT("Four tubes and the hour before dawn."), TEXT("FACE=FACE_B/HEAD=HELM_HIGHCUT:AOR2/NVG=NVG_QUAD/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_GAITER:BLACK/TOP=TOP_COMBAT:AOR2/VEST=PC_SLIM:RANGER/PACK=PACK_HYDRO:RANGER/BELT=BELT_WAR:RANGER/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_COMBAT:AOR2/HANDS=HANDS_KNUCKLE:BLACK/FEET=FEET_HIKER:BLACK") },
			{ TEXT("Mountain Team"), TEXT("Insulation, a wool cap and a long walk above the snow line."), TEXT("FACE=FACE_F/HEAD=HAT_BEANIE:COYOTE/NVG=-/EARS=EARS_BAND:COYOTE/EYES=-/NECK=-/TOP=TOP_PUFFER:RANGER/VEST=PC_SLIM:MULTI/PACK=PACK_ASSAULT:MULTI/BELT=-/HOLSTER=HOL_DROP:ISSUE/LEGS=LEGS_PADS:MULTI/HANDS=HANDS_LEATHER:ISSUE/FEET=FEET_TALL:BROWN") },
			{ TEXT("Overwatch"), TEXT("Drag bag, desert cap and all day to wait."), TEXT("FACE=FACE_J/HEAD=HAT_FLAPCAP:DCU/NVG=-/EARS=-/EYES=EYES_SPORT/NECK=NECK_SCARF:KHAKI/TOP=TOP_SMOCK:DCU/VEST=RIG_RECCE:KHAKI/PACK=PACK_DRAG:KHAKI/BELT=BELT_PATROL:KHAKI/HOLSTER=-/LEGS=LEGS_BATTLE:DCU/HANDS=HANDS_FINGERLESS:TAN/FEET=FEET_TRAIL:ISSUE") },
			{ TEXT("Boarding Team"), TEXT("For ships, rivers and anything else that floats."), TEXT("FACE=FACE_H/HEAD=HELM_CARBON:BLACK/NVG=NVG_FUSION/EARS=EARS_DEFEND:BLACK/EYES=-/NECK=NECK_HALF:BLACK/TOP=TOP_RAIN:NAVY/VEST=PC_MARITIME:SLATE/PACK=-/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_RAIN:NAVY/HANDS=HANDS_FLIGHT:BLACK/FEET=FEET_ASSAULT:BLACK") },
			{ TEXT("Machine Gunner"), TEXT("Five hundred rounds, and a man to carry them."), TEXT("FACE=FACE_M/HEAD=HELM_COVER:FLECK/NVG=NVG_TWIN/EARS=EARS_DEFEND:GREEN/EYES=EYES_GOGGLES/NECK=-/TOP=TOP_COMBAT:FLECK/VEST=PC_GUNNER:RANGER/PACK=PACK_AMMO:RANGER/BELT=BELT_WAR:RANGER/HOLSTER=HOL_DROP:GREEN/LEGS=LEGS_ASSAULT:FLECK/HANDS=HANDS_KNUCKLE:GREEN/FEET=FEET_HIKER:ISSUE") },
			{ TEXT("Sapper"), TEXT("Ladder, tools, and a helmet that stops the door coming back."), TEXT("FACE=FACE_L/HEAD=HELM_VISOR:M81/NVG=-/EARS=EARS_RAIL:GREEN/EYES=-/NECK=-/TOP=TOP_FIELD:M81/VEST=PC_BREACHER:RANGER/PACK=PACK_LADDER:RANGER/BELT=BELT_SAPPER:RANGER/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_PATCH:M81/HANDS=HANDS_KNUCKLE:BLACK/FEET=FEET_LACE:ISSUE") },
			{ TEXT("Old Frogman"), TEXT("Tiger stripe and a harness. He was doing this before the rails."), TEXT("FACE=FACE_I/HEAD=HAT_BANDANA:RANGER/NVG=-/EARS=-/EYES=EYES_AVIATOR/NECK=-/TOP=TOP_ROLLED:TIGER/VEST=RIG_BANDOLEER:RANGER/PACK=-/BELT=BELT_PATROL:RANGER/HOLSTER=HOL_LEATHER/LEGS=LEGS_BATTLE:TIGER/HANDS=HANDS_BARE/FEET=FEET_LACE:ISSUE") },
			{ TEXT("Winter Patrol"), TEXT("Fur, fleece and rope, for the pass above the valley."), TEXT("FACE=FACE_N/HEAD=HAT_TRAPPER:WOLF/NVG=-/EARS=-/EYES=EYES_GLACIER/NECK=-/TOP=TOP_ANORAK:SNOW/VEST=PC_SLIM:WOLF/PACK=PACK_ROPE:WOLF/BELT=-/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_SOFTSHELL:SNOW/HANDS=HANDS_LEATHER:ISSUE/FEET=FEET_TALL:BLACK") },
			{ TEXT("Drone Team"), TEXT("Eyes a mile up and a screen on his back."), TEXT("FACE=FACE_O/HEAD=HAT_CAPBACK:WOLF/NVG=-/EARS=EARS_BAND:BLACK/EYES=EYES_WRAP/NECK=NECK_BANDANA:WOLF/TOP=TOP_HOODIE:WOLF/VEST=PC_COVERT:WOLF/PACK=PACK_DRONE:WOLF/BELT=-/HOLSTER=-/LEGS=LEGS_CLIMB:KHAKI/HANDS=HANDS_FINGERLESS:BLACK/FEET=FEET_TRAIL:BLACK") },
			{ TEXT("Direct Action"), TEXT("Jaw guard, side plates, black from the boots up."), TEXT("FACE=FACE_K/HEAD=HELM_MANDIBLE:MBLACK/NVG=NVG_QUAD/EARS=-/EYES=EYES_TURBO/NECK=-/TOP=TOP_COMBAT:MBLACK/VEST=PC_HEAVY:MBLACK/PACK=PACK_HYDRO:MBLACK/BELT=BELT_WAR:MBLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_PADS:MBLACK/HANDS=HANDS_ASSAULT:BLACK/FEET=FEET_ASSAULT:BLACK") },
			{ TEXT("Basic Black"), TEXT("What the team hands you. It does the job."), TEXT("HEAD=HELM_HIGHCUT:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_GAITER:BLACK/TOP=TOP_COMBAT:BLACK/VEST=PC_SLIM:BLACK/PACK=-/BELT=BELT_WAR:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_COMBAT:BLACK/HANDS=HANDS_FLIGHT:BLACK/FEET=FEET_TALL:BLACK"), true },
			{ TEXT("Frogman"), TEXT("Neoprene, mask and fins. Straight off the lake bed."), TEXT("HEAD=-/NVG=-/EARS=-/EYES=EYES_NIGHT_DIVE/NECK=NECK_NIGHT_HOOD:BLACK/TOP=TOP_NIGHT_WET:BLACK/VEST=PC_SLIM:BLACK/PACK=PACK_NIGHT_FINS:BLACK/BELT=-/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_WET:BLACK/HANDS=HANDS_NIGHT_WET:BLACK/FEET=FEET_NIGHT_WET:BLACK"), true },
			{ TEXT("Cold Water"), TEXT("A sealed suit for the months nobody else swims."), TEXT("HEAD=HELM_BUMP:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_HALF:BLACK/TOP=TOP_NIGHT_DRY:BLACK/VEST=PC_MARITIME:BLACK/PACK=PACK_NIGHT_DRY:BLACK/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_NIGHT_DRY:BLACK/HANDS=HANDS_NIGHT_DRY:BLACK/FEET=FEET_NIGHT_DRY:BLACK"), true },
			{ TEXT("Night Tide"), TEXT("Blue over black. Gone at the waterline."), TEXT("HEAD=HELM_CARBON:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_NIGHT_HOOD:BLACK/TOP=TOP_NIGHT_WET:TIDE/VEST=PC_NIGHT_SLIM:NAVY/PACK=-/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_NIGHT_WET:TIDE/HANDS=HANDS_NIGHT_WET:BLACK/FEET=FEET_NIGHT_WET:BLACK"), true },
			{ TEXT("Silent Entry"), TEXT("Ribbed, quilted, soft-soled. The door never heard him."), TEXT("HEAD=HELM_NIGHT_RAID:BLACK/NVG=-/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_BALACLAVA:BLACK/TOP=TOP_NIGHT_STEALTH:BLACK/VEST=PC_NIGHT_SLIM:BLACK/PACK=-/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_NIGHT_STEALTH:BLACK/HANDS=HANDS_NIGHT_STEALTH:BLACK/FEET=FEET_NIGHT_STEALTH:BLACK"), true },
			{ TEXT("Shadow"), TEXT("Four tubes and a stealth suit in midnight pattern."), TEXT("HEAD=HELM_CARBON:BLACK/NVG=NVG_QUAD:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_BALACLAVA:BLACK/TOP=TOP_NIGHT_STEALTH:MBLACK/VEST=PC_NIGHT_SLIM:MBLACK/PACK=PACK_HYDRO:MBLACK/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_STEALTH:MBLACK/HANDS=HANDS_NIGHT_STEALTH:BLACK/FEET=FEET_NIGHT_STEALTH:BLACK"), true },
			{ TEXT("No Bubbles"), TEXT("Full mask, rebreather and a dry suit. He was never there."), TEXT("HEAD=-/NVG=-/EARS=-/EYES=-/NECK=NECK_NIGHT_FULL/TOP=TOP_NIGHT_DRY:BLACK/VEST=PC_NIGHT_REBREATHER:BLACK/PACK=PACK_NIGHT_FINS:BLACK/BELT=-/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_DRY:BLACK/HANDS=HANDS_NIGHT_DRY:BLACK/FEET=FEET_NIGHT_DRY:BLACK"), true },
			{ TEXT("Gray Ghost"), TEXT("Hard gray splinter, for stone and moonlight."), TEXT("HEAD=HELM_HIGHCUT:USPL/NVG=NVG_FUSION:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_GAITER:BLACK/TOP=TOP_NIGHT_STEALTH:USPL/VEST=PC_NIGHT_SLIM:SLATE/PACK=PACK_NIGHT_DRY:SLATE/BELT=BELT_WAR:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_STEALTH:USPL/HANDS=HANDS_NIGHT_STEALTH:BLACK/FEET=FEET_NIGHT_STEALTH:BLACK"), true },
			{ TEXT("Night Hammer"), TEXT("Plates from the shoulder to the shin. He uses the front door."), TEXT("HEAD=HELM_MANDIBLE:BLACK/NVG=NVG_TWIN:BLACK/EARS=-/EYES=EYES_TURBO/NECK=-/TOP=TOP_NIGHT_ARMOR:BLACK/VEST=PC_HEAVY:BLACK/PACK=PACK_BREACH:BLACK/BELT=BELT_WAR:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_ARMOR:BLACK/HANDS=HANDS_NIGHT_ARMOR:BLACK/FEET=FEET_NIGHT_ARMOR:BLACK"), true },
			{ TEXT("Last Light"), TEXT("The whole store in one suit. They will talk about it."), TEXT("HEAD=-/NVG=-/EARS=-/EYES=-/NECK=NECK_NIGHT_FULL/TOP=TOP_NIGHT_ARMOR:MBLACK/VEST=PC_NIGHT_SLIM:MBLACK/PACK=PACK_NIGHT_DRY:MBLACK/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_NIGHT_ARMOR:MBLACK/HANDS=HANDS_NIGHT_ARMOR:BLACK/FEET=FEET_NIGHT_ARMOR:BLACK"), true } };
		return P;
	}

	bool Needed(ESlot S) { return S == ESlot::Face || S == ESlot::Top || S == ESlot::Legs || S == ESlot::Hands || S == ESlot::Feet; }

	bool TakesNvg(FName Head) { return Head.ToString().StartsWith(TEXT("HELM_")) && Head != TEXT("HELM_VISOR") && Head != TEXT("HELM_NIGHT_RAID") && Head != TEXT("HELM_NET") && Head != TEXT("HELM_CLIMB"); }

	/** Puts right what cannot be: an empty shirt, goggles on a cap, a headband through a helmet. */
	FKit Sane(FKit K)
	{
		const FKit I0 = Issue();
		for (int32 n = 0; n < Slots; ++n)
		{
			const FItem* I = Find(K.Item[n]);
			if (I && static_cast<int32>(I->Slot) != n) { I = nullptr; K.Item[n] = NAME_None; }
			if (!I && Needed(static_cast<ESlot>(n))) { K.Item[n] = I0.Item[n]; }
		}
		const FString Head = K.Item[static_cast<int32>(ESlot::Head)].ToString();
		const bool bHelm = Head.StartsWith(TEXT("HELM_"));
		if (!TakesNvg(FName(*Head))) { K.Item[static_cast<int32>(ESlot::Nvg)] = NAME_None; }
		FName& Cloth = K.Item[static_cast<int32>(ESlot::Neck)];
		FName& Glass = K.Item[static_cast<int32>(ESlot::Eyes)];
		if (Cloth == TEXT("NECK_MASK") || Cloth == TEXT("NECK_NIGHT_FULL")) { Glass = NAME_None; }      // (it has its own window)
		if (Cloth == TEXT("NECK_NIGHT_FULL")) { K.Item[static_cast<int32>(ESlot::Head)] = K.Item[static_cast<int32>(ESlot::Nvg)] = K.Item[static_cast<int32>(ESlot::Ears)] = NAME_None; return K; }      // (a diver's mask, its straps over a rubber hood: no helmet goes on that)
		if (Head == TEXT("HELM_MANDIBLE") && (Cloth == TEXT("NECK_MASK") || Cloth == TEXT("NECK_NIGHT_FULL") || Cloth == TEXT("NECK_MESH") || Cloth == TEXT("NECK_HALF") || Cloth == TEXT("NECK_BANDANA"))) { Cloth = NAME_None; }      // (the jaw guard is where they would be)
		if ((Head == TEXT("HELM_VISOR") || Head == TEXT("HELM_NIGHT_RAID")) && (Glass == TEXT("EYES_GOGGLES") || Glass == TEXT("EYES_TURBO") || Glass == TEXT("EYES_NIGHT_DIVE"))) { Glass = NAME_None; }
		FName& Ears = K.Item[static_cast<int32>(ESlot::Ears)];
		if (Ears == TEXT("EARS_BAND") && bHelm) { Ears = TEXT("EARS_RAIL"); }
		if (Ears == TEXT("EARS_RAIL") && !bHelm) { Ears = TEXT("EARS_BAND"); }
		if (Head == TEXT("HAT_GHILLIE") || Head == TEXT("HAT_TRAPPER") || Head == TEXT("HAT_FLAPCAP") || Head == TEXT("HELM_MANDIBLE")) { Ears = NAME_None; }      // (these cover his ears themselves)
		return K;
	}

	FKit NightIssue()
	{
		static const FKit K = Parse(TEXT("FACE=FACE_A/HEAD=HELM_HIGHCUT:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_GAITER:BLACK/TOP=TOP_COMBAT:BLACK/VEST=PC_SLIM:BLACK/PACK=-:BLACK/BELT=BELT_WAR:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_COMBAT:BLACK/HANDS=HANDS_FLIGHT:BLACK/FEET=FEET_TALL:BLACK"), FKit());
		return K;
	}
	bool ForNight(const FItem& I)
	{
		static const TSet<FName> Yes = { TEXT("HELM_HIGHCUT"), TEXT("HELM_MICH"), TEXT("HELM_COVER"), TEXT("HELM_BUMP"), TEXT("HELM_CARBON"), TEXT("HELM_VISOR"), TEXT("HELM_MANDIBLE"), TEXT("HAT_BEANIE"), TEXT("EYES_GOGGLES"), TEXT("EYES_TURBO"),
			TEXT("NECK_GAITER"), TEXT("NECK_BALACLAVA"), TEXT("NECK_MASK"), TEXT("NECK_HALF"), TEXT("TOP_COMBAT"), TEXT("TOP_FIELD"), TEXT("TOP_SOFTSHELL"), TEXT("TOP_ANORAK"), TEXT("TOP_FLEECE"), TEXT("TOP_RAIN"),
			TEXT("PC_ASSAULT"), TEXT("PC_SLIM"), TEXT("PC_HEAVY"), TEXT("PC_COVERT"), TEXT("PC_MARITIME"), TEXT("PC_BREACHER"), TEXT("PC_GRENADIER"), TEXT("RIG_CHEST"), TEXT("PACK_HYDRO"), TEXT("PACK_ASSAULT"), TEXT("PACK_BREACH"), TEXT("PACK_RADIO"),
			TEXT("BELT_WAR"), TEXT("BELT_SLICK"), TEXT("BELT_SAPPER"), TEXT("HOL_DROP"), TEXT("HOL_MAGLIGHT"), TEXT("LEGS_COMBAT"), TEXT("LEGS_FIELD"), TEXT("LEGS_PADS"), TEXT("LEGS_ASSAULT"), TEXT("LEGS_SOFTSHELL"), TEXT("LEGS_RAIN"),
			TEXT("HANDS_ASSAULT"), TEXT("HANDS_FLIGHT"), TEXT("HANDS_KNUCKLE"), TEXT("HANDS_DIVE"), TEXT("HANDS_ARMOUR"), TEXT("HANDS_ROPE"), TEXT("FEET_ASSAULT"), TEXT("FEET_TALL"), TEXT("FEET_BLACK"), TEXT("FEET_DIVE"), TEXT("FEET_ZIP"), TEXT("FEET_ALPINE") };
		return I.Slot == ESlot::Face || I.Slot == ESlot::Nvg || I.Slot == ESlot::Ears || Yes.Contains(I.Id) || FString(I.Id).Contains(TEXT("_NIGHT_"));
	}
	bool ForNight(EDye Kind, const FDye& D)
	{
		if (Kind == EDye::None) { return true; }
		if (Kind != EDye::Cloth && Kind != EDye::Shirt) { return D.Id == FString(TEXT("BLACK")); }
		static const TSet<FString> Yes = { TEXT("BLACK"), TEXT("NAVY"), TEXT("MBLACK"), TEXT("NGRID"), TEXT("SLATE"), TEXT("WOLF"), TEXT("TIDE"), TEXT("USPL"), TEXT("UDIG"), TEXT("ASH") };
		return Yes.Contains(D.Id);
	}
	bool& NightRoom() { static bool b = false; return b; }
	bool AtNight(const UObject* W)
	{
		const UWorld* World = W ? W->GetWorld() : nullptr;
		if (!World) { return false; }
		return World->GetAuthGameMode<AZSGameMode_Lake>() != nullptr || (NightRoom() && World->GetAuthGameMode<AZSFrontEndGameMode>() != nullptr);
	}

	FKit FromSave(const FZSSealState& St, bool bNight)
	{
		if (bNight)
		{
			FKit K = NightIssue();
			// (The man is the same man; the rest is the suit.)
			if (const FName* F = St.KitItem.Find(Slot(ESlot::Face).Id); F && Find(*F)) { K.Item[0] = *F; }
			for (int32 n = 1; n < Slots; ++n)
			{
				const FName Id(Slot(static_cast<ESlot>(n)).Id);
				if (const FName* I = St.NightItem.Find(Id))
				{
					const FItem* It = Find(*I);
					if (I->IsNone()) { K.Item[n] = NAME_None; }
					else if (It && ForNight(*It) && Owns(St, *It)) { K.Item[n] = *I; }
				}
				const FItem* On = Find(K.Item[n]);
				const FName* D = St.NightDye.Find(Id);
				const FDye* Dye = On && D ? FindDye(On->Dye, *D) : nullptr;
				K.Dye[n] = Dye && ForNight(On->Dye, *Dye) && (D->ToString() == TEXT("BLACK") || OwnsDye(St, On->Dye, *Dye)) ? *D : FName(TEXT("BLACK"));
			}
			return Sane(K);
		}
		FKit K = Issue();
		for (int32 n = 0; n < Slots; ++n)
		{
			const FName Id(Slot(static_cast<ESlot>(n)).Id);
			if (const FName* I = St.KitItem.Find(Id)) { const FItem* It = Find(*I); K.Item[n] = I->IsNone() ? NAME_None : It && Owns(St, *It) ? *I : K.Item[n]; }      // (lost, and none left: the issue one until he buys another)
			if (const FName* D = St.KitDye.Find(Id)) { K.Dye[n] = *D; }
		}
		return Sane(K);
	}

	void ToSave(const FKit& Kit, FZSSealState& St, bool bNight)
	{
		if (bNight)
		{
			St.KitItem.Add(Slot(ESlot::Face).Id, Kit.Item[0]);
			for (int32 n = 1; n < Slots; ++n)
			{
				const FName Id(Slot(static_cast<ESlot>(n)).Id);
				St.NightItem.Add(Id, Kit.Item[n]);
				St.NightDye.Add(Id, Kit.Dye[n]);
			}
			return;
		}
		for (int32 n = 0; n < Slots; ++n)
		{
			const FName Id(Slot(static_cast<ESlot>(n)).Id);
			St.KitItem.Add(Id, Kit.Item[n]);
			St.KitDye.Add(Id, Kit.Dye[n]);
		}
	}

	FKit Current(const UObject* W)
	{
		const FZSSealState* St = ZSSealMenus::State(W);
		const bool bNight = AtNight(W);
		FKit K = St ? FromSave(*St, bNight) : bNight ? NightIssue() : Issue();
		FString Test = CVarSealWear.GetValueOnGameThread();
#if !UE_BUILD_SHIPPING
		if (Test.IsEmpty()) { FParse::Value(FCommandLine::Get(), TEXT("ZSWear="), Test, false); }
#endif
		if (Test.StartsWith(TEXT("#"))) { const int32 P = FCString::Atoi(*Test.RightChop(1)); if (Presets().IsValidIndex(P)) { Test = Presets()[P].Kit; } }
		return Test.IsEmpty() ? K : Sane(Parse(Test, K));
	}

	FName DyeKey(EDye Kind, const FDye& D) { return FName(*FString::Printf(TEXT("DYE%d_%s"), Kind == EDye::Shirt ? 1 : static_cast<int32>(Kind), D.Id)); }
	bool Owns(const FZSSealState& St, const FItem& I) { return I.Price == 0 || ZSSealProgress::Stock(St, FName(I.Id)) > 0; }
	bool OwnsDye(const FZSSealState& St, EDye Kind, const FDye& D) { return D.Price == 0 || St.OwnedKit.Contains(DyeKey(Kind, D)); }

	void Count(int32& OutItems, int32& OutLooks, int32& OutOwned, const FZSSealState* St)
	{
		OutItems = OutLooks = OutOwned = 0;
		for (int32 n = 0; n < Slots; ++n)
		{
			for (const FItem* I : Of(static_cast<ESlot>(n)))
			{
				++OutItems;
				OutLooks += FMath::Max(1, Dyes(I->Dye).Num());
				if (St && Owns(*St, *I)) { ++OutOwned; }
			}
		}
	}

	USkeletalMesh* LeaderMesh(const FKit& Kit)
	{
		const FItem* Top = Find(Kit.Item[static_cast<int32>(ESlot::Top)]);
		return Top ? Load(MeshPath(*Top)) : nullptr;
	}

	/** Each face's own skin, as the bare hands and arms of the others are toned to it (linear, against face C's). */
	static FLinearColor Skin(TCHAR Face)
	{
		switch (Face)
		{
		case 'A': return FLinearColor(0.445f, 0.181f, 0.136f);
		case 'B': return FLinearColor(0.102f, 0.034f, 0.019f);
		case 'D': return FLinearColor(0.485f, 0.212f, 0.162f);
		case 'E': return FLinearColor(0.418f, 0.209f, 0.138f);
		case 'F': return FLinearColor(0.330f, 0.135f, 0.086f);
		case 'G': return FLinearColor(0.440f, 0.200f, 0.140f);
		case 'H': return FLinearColor(0.260f, 0.115f, 0.065f);
		case 'I': return FLinearColor(0.440f, 0.215f, 0.155f);
		case 'J': return FLinearColor(0.150f, 0.050f, 0.024f);
		case 'K': return FLinearColor(0.480f, 0.225f, 0.165f);
		case 'L': return FLinearColor(0.336f, 0.132f, 0.072f);
		case 'M': return FLinearColor(0.510f, 0.220f, 0.158f);
		case 'N': return FLinearColor(0.400f, 0.162f, 0.094f);
		case 'O': return FLinearColor(0.450f, 0.208f, 0.122f);
		case 'P': return FLinearColor(0.430f, 0.185f, 0.130f);
		default: return FLinearColor(0.288f, 0.117f, 0.069f);
		}
	}

	/** The skin a piece was scanned with. Arms and hands are not the colour of the same man's face (his hands were a shade darker and redder; on cut-off gloves only the fingertips count). */
	static FLinearColor PieceSkin(const FString& Mesh, TCHAR Man)
	{
		const bool bHands = Mesh.EndsWith(TEXT("_Hands"));
		if (bHands || Mesh.EndsWith(TEXT("_Top")))
		{
			switch (Man)
			{
			case 'C': return bHands ? FLinearColor(0.238f, 0.083f, 0.051f) : FLinearColor(0.263f, 0.098f, 0.053f);
			case 'E': return bHands ? FLinearColor(0.505f, 0.270f, 0.225f) : FLinearColor(0.393f, 0.189f, 0.127f);
			case 'G': return bHands ? FLinearColor(0.356f, 0.167f, 0.112f) : FLinearColor(0.387f, 0.182f, 0.121f);
			case 'I': return bHands ? FLinearColor(0.575f, 0.278f, 0.235f) : Skin(Man);
			case 'L': return bHands ? FLinearColor(0.280f, 0.105f, 0.059f) : FLinearColor(0.297f, 0.116f, 0.065f);
			default: break;
			}
		}
		return Skin(Man);
	}

	static void Paint(USkeletalMeshComponent* C, const FItem* I, FName DyeId, const FLinearColor& SkinTo)
	{
		if (!C || !C->GetSkeletalMeshAsset()) { return; }
		C->EmptyOverrideMaterials();
		const FDye* D = I ? FindDye(I->Dye, DyeId) : nullptr;
		// (Which man's skin the piece was made with: Op<X>.)
		const FString Name = C->GetSkeletalMeshAsset()->GetName();
		const int32 At = Name.Find(TEXT("_Op"), ESearchCase::CaseSensitive);
		const FLinearColor Own = At >= 0 ? PieceSkin(Name, Name[At + 3]) : SkinTo;
		for (int32 m = 0; m < C->GetNumMaterials(); ++m)
		{
			UMaterialInstanceDynamic* MID = C->CreateAndSetMaterialInstanceDynamic(m);
			if (!MID) { continue; }
			MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(SkinTo.R / Own.R, SkinTo.G / Own.G, SkinTo.B / Own.B));
			if (I && (I->Slot == ESlot::Top || I->Slot == ESlot::Legs))
			{
				// (Hems and trouser legs move in the wind: how far in cm, below what height, eased in over what length.)
				const bool bTop = I->Slot == ESlot::Top;
				MID->SetScalarParameterValue(TEXT("Flutter"), bTop ? 0.7f : 0.6f);
				MID->SetScalarParameterValue(TEXT("FlutterTop"), bTop ? 98.f : 62.f);
				MID->SetScalarParameterValue(TEXT("FlutterSpan"), bTop ? 14.f : 34.f);
				MID->SetScalarParameterValue(TEXT("FlutterPhase"), FMath::Frac(C->GetUniqueID() * 0.137f));
			}
			if (!D) { continue; }
			if (I->Dye == EDye::Cloth || I->Dye == EDye::Shirt)
			{
				UTexture2D* T = D->Texture ? LoadObject<UTexture2D>(nullptr, D->Texture, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
				if (T) { MID->SetTextureParameterValue(TEXT("Camo"), T); }
				MID->SetVectorParameterValue(TEXT("ClothTint"), T || !D->Texture ? D->Colour : FLinearColor(0.25f, 0.18f, 0.1f));
				MID->SetScalarParameterValue(TEXT("CamoSize"), D->Size);
			}
			else
			{
				MID->SetScalarParameterValue(TEXT("TintOn"), D->Colour.A > 0.f ? 1.f : 0.f);
				MID->SetVectorParameterValue(TEXT("Tint"), D->Colour);
			}
		}
	}

	static TArray<FString> PartMeshes(const FKit& Kit, TArray<int32>& OutSlot)
	{
		TArray<FString> Out;
		OutSlot.Reset();
		const FName Hat = Kit.Item[static_cast<int32>(ESlot::Head)], Neck = Kit.Item[static_cast<int32>(ESlot::Neck)];
		const bool bLow = Hat == TEXT("HAT_BEANIE"), bHood = Neck == TEXT("NECK_BALACLAVA") || Neck == TEXT("NECK_NIGHT_HOOD") || Neck == TEXT("NECK_NIGHT_FULL"), bFace = Neck == TEXT("NECK_GAITER") || Neck == TEXT("NECK_MASK") || Neck == TEXT("NECK_BANDANA") || Neck == TEXT("NECK_HALF") || Neck == TEXT("NECK_MESH");
		const bool bBrim = Hat == TEXT("HAT_BOONIE") || Hat == TEXT("HAT_PAKOL") || Hat == TEXT("HAT_STETSON");
		// (Vests and belts come in two sizes: over a shirt, and "_l" over the thick tops - fit_gear.py --jacket, make_belt.py.)
		const FName Top = Kit.Item[static_cast<int32>(ESlot::Top)];
		const bool bJacket = Top == TEXT("TOP_SOFTSHELL") || Top == TEXT("TOP_PUFFER") || Top == TEXT("TOP_ANORAK") || Top == TEXT("TOP_SMOCK") || Top == TEXT("TOP_HOODIE") || Top == TEXT("TOP_CHORE") || Top == TEXT("TOP_RAIN") || Top == TEXT("TOP_GILET") || Top == TEXT("TOP_FLEECE") || Top == TEXT("TOP_NIGHT_DRY");
		auto Sized = [bJacket](const FString& Path)
		{
			if (!bJacket) { return Path; }
			const FString Name = FPackageName::ObjectPathToObjectName(Path) + TEXT("_l"), Pkg = FPackageName::ObjectPathToPackageName(Path) + TEXT("_l");
			return FPackageName::DoesPackageExist(Pkg) ? Pkg + TEXT(".") + Name : Path;
		};
		// (Trousers bloused into tall boots are let down for low shoes, and a tall boot under trousers that hang over it is drawn in: fit_legs.py.)
		auto Refit = [](const FItem* I, const TCHAR* From, const TCHAR* To)
		{
			const FString Path = I ? MeshPath(*I).Replace(From, To, ESearchCase::CaseSensitive) : FString();
			return !Path.IsEmpty() && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)) ? Path : FString();
		};
		const FString Down = Refit(Find(Kit.Item[static_cast<int32>(ESlot::Legs)]), TEXT("_Legs"), TEXT("_LegsLong")), In = Refit(Find(Kit.Item[static_cast<int32>(ESlot::Feet)]), TEXT("_Feet"), TEXT("_FeetIn"));
		// (The head's own pieces first: the player's are hidden from his own eyes on the sights.)
		static const ESlot Order[] = { ESlot::Face, ESlot::Head, ESlot::Nvg, ESlot::Ears, ESlot::Eyes, ESlot::Neck, ESlot::Legs, ESlot::Vest, ESlot::Pack, ESlot::Belt, ESlot::Holster, ESlot::Hands, ESlot::Feet };
		for (const ESlot S : Order)
		{
			const int32 n = static_cast<int32>(S);
			const FItem* I = Find(Kit.Item[n]);
			FString Path = I ? MeshPath(*I) : FString();
			if (I && S == ESlot::Face)
			{
				// (Under a hat, a gaiter or a balaclava his hair, beard and ears lie flat: cut_body.py makes a head for each.)
				Path = Path.Replace(TEXT("OpX"), *FString::Printf(TEXT("Op%c"), I->Id[5]));
				const TCHAR* Under = bHood ? TEXT("_HeadMask") : bFace ? (Hat.IsNone() ? TEXT("_HeadGait") : bLow ? TEXT("_HeadGaitLow") : TEXT("_HeadGaitCap")) : Hat.IsNone() ? TEXT("_Head") : bLow ? TEXT("_HeadLow") : TEXT("_HeadCap");
				FString Fitted = Path.Replace(TEXT("_Head"), Under);
				// (Round 8: a tube of cloth has nothing under it that could come through when he turns his head: head_tuck.py.)
				if (const FString Tucked = Neck == TEXT("NECK_GAITER") ? Fitted.Replace(TEXT("_HeadGait"), TEXT("_HeadTube")) : bHood ? Fitted.Replace(TEXT("_HeadMask"), TEXT("_HeadHood")) : FString();
					!Tucked.IsEmpty() && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Tucked))) { Fitted = Tucked; }
				Path = FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Fitted)) ? Fitted : Hat.IsNone() ? Path : Path.Replace(TEXT("_Head"), TEXT("_HeadCap"));
			}
			// (The headset's band goes over a soft cap, and under a brim; a pair of glasses ends at its cups, under a knit cap's edge, or in a balaclava's cloth.)
			if (I && S == ESlot::Ears && !Hat.IsNone() && Kit.Item[n] == TEXT("EARS_BAND")) { Path = Path.Replace(TEXT("g_head_comtac"), bBrim ? TEXT("g_head_comrail") : TEXT("g_head_comover")); }
			if (I && S == ESlot::Ears && !Hat.IsNone() && Kit.Item[n] == TEXT("EARS_DEFEND")) { Path = Path.Replace(TEXT("g_ears_defend"), bBrim || Hat.ToString().StartsWith(TEXT("HELM_")) ? TEXT("g_ears_defendrail") : TEXT("g_ears_defendover")); }
			if (I && S == ESlot::Eyes && (bLow || bHood || !Kit.Item[static_cast<int32>(ESlot::Ears)].IsNone())) { for (const TCHAR* G : { TEXT("g_eye_wrap"), TEXT("g_eye_sport"), TEXT("g_eye_aviator"), TEXT("g_eye_glacier") }) { Path = Path.Replace(G, *(FString(G) + TEXT("short"))); } }
			if (I && S == ESlot::Eyes && bHood) { Path = Path.Replace(TEXT("g_eye_goggles"), TEXT("g_eye_gogglesmask")).Replace(TEXT("g_eye_turbo"), TEXT("g_eye_turbomask")).Replace(TEXT("g_eye_dive"), TEXT("g_eye_divemask")); }      // (their strap goes over the cloth)
			if (I && (S == ESlot::Vest || S == ESlot::Belt)) { Path = Sized(Path); }
			// (A ghillie hood goes over the hood or the high collar of a jacket in a wider cut of its own: ghillie_over.py.)
			if (I && S == ESlot::Head && Hat == TEXT("HAT_GHILLIE"))
			{
				const FItem* T = Find(Top);
				const FString Worn = T ? MeshPath(*T) : FString();
				int32 At = Worn.Find(TEXT("SK_ZS_Op"), ESearchCase::CaseSensitive, ESearchDir::FromEnd), Ch = 0;
				if (At != INDEX_NONE && Worn.IsValidIndex(At + 8) && FString(TEXT("ABDHKMO")).FindChar(Worn[At + 8], Ch))
				{
					const FString Wide = Path.Replace(TEXT("g_hat_ghillie"), TEXT("g_hat_ghillie_l"));
					if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Wide))) { Path = Wide; }
				}
			}
			if (S == ESlot::Legs && !Down.IsEmpty() && In.IsEmpty()) { Path = Down; }
			if (S == ESlot::Feet && !In.IsEmpty() && Down.IsEmpty()) { Path = In; }
			Out.Add(Path);
			OutSlot.Add(n);
			// (The rubber hood the straps of a diver's full mask go over: its place is always there, or the pieces after it would change places.)
			if (S == ESlot::Neck)
			{
				Out.Add(Neck == TEXT("NECK_NIGHT_FULL") ? TEXT("/Game/ZS_Imported/Seal/Kit/SK_ZS_g_face_hood.SK_ZS_g_face_hood")
					: Neck == TEXT("NECK_NIGHT_HOOD") ? TEXT("/Game/ZS_Imported/Seal/Kit/SK_ZS_g_face_balaclava.SK_ZS_g_face_balaclava") : TEXT(""));      // (the rubber hood is open wider than the heads are cut for: a thin one under it)
				OutSlot.Add(-2);
			}
			if (S == ESlot::Head)
			{
				// (Round 8: the chin strap is each man's own, pulled tight round his jaw and round whatever covers it: chin_strap.py. Never dyed.)
				const FItem* Face = Find(Kit.Item[static_cast<int32>(ESlot::Face)]);
				const FString Over = Neck.ToString();
				const TCHAR* Kind = Over == TEXT("NECK_GAITER") ? TEXT("_gaiter") : bHood ? TEXT("_balaclava") : Over == TEXT("NECK_MASK") || Over == TEXT("NECK_NIGHT_FULL") ? TEXT("_mask") : Over == TEXT("NECK_BANDANA") ? TEXT("_bandana") : Over == TEXT("NECK_HALF") ? TEXT("_half") : Over == TEXT("NECK_MESH") ? TEXT("_mesh") : TEXT("");
				const FString Name = Face ? FString::Printf(TEXT("SK_ZS_g_strap_%c%s"), Face->Id[5], Kind) : FString();
				Out.Add(Face && Hat.ToString().StartsWith(TEXT("HELM_")) && Hat != TEXT("HELM_MANDIBLE") ? FString::Printf(TEXT("/Game/ZS_Imported/Seal/Kit/%s.%s"), *Name, *Name) : FString());
				OutSlot.Add(-1);
			}
		}
		// (A belt with nothing on the thigh carries the sidearm on the hip; always the last part, worn or not.)
		const bool bHip = !Kit.Item[static_cast<int32>(ESlot::Belt)].IsNone() && Kit.Item[static_cast<int32>(ESlot::Holster)].IsNone();
		Out.Add(bHip ? Sized(TEXT("/Game/ZS_Imported/Seal/Kit/SK_ZS_g_belt_hip.SK_ZS_g_belt_hip")) : FString());
		OutSlot.Add(static_cast<int32>(ESlot::Belt));
		return Out;
	}

	void Dress(AActor* Owner, USkeletalMeshComponent* Body, const FKit& KitIn, TArray<TObjectPtr<USkeletalMeshComponent>>& Parts)
	{
		if (!Owner || !Body) { return; }
		const FKit Kit = Sane(KitIn);
		const FItem* Face = Find(Kit.Item[0]);
		const FLinearColor Tone = Skin(Face ? Face->Id[5] : 'A');
		Paint(Body, Find(Kit.Item[static_cast<int32>(ESlot::Top)]), Kit.Dye[static_cast<int32>(ESlot::Top)], Tone);
		Body->bForceMipStreaming = true;
		TArray<int32> SlotOf;
		const TArray<FString> Paths = PartMeshes(Kit, SlotOf);
		if (Parts.Num() < Paths.Num()) { Parts.SetNum(Paths.Num()); }
		for (int32 i = 0; i < Paths.Num(); ++i)
		{
			USkeletalMesh* Mesh = Paths[i].IsEmpty() ? nullptr : Load(Paths[i]);
			TObjectPtr<USkeletalMeshComponent>& C = Parts[i];
			if (!Mesh)
			{
				if (!Paths[i].IsEmpty()) { UE_LOG(LogZS, Warning, TEXT("Seal kit: %s is not on this PC."), *Paths[i]); }
				if (C) { C->SetSkeletalMeshAsset(nullptr); C->SetVisibility(false); }
				continue;
			}
			if (!C)
			{
				C = NewObject<USkeletalMeshComponent>(Owner, *FString::Printf(TEXT("SealKit%d"), i));
				C->SetupAttachment(Body);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetGenerateOverlapEvents(false);
				C->bReceivesDecals = false;
				C->SetCastShadow(true);
				C->bUseBoundsFromLeaderPoseComponent = true;
				C->bForceMipStreaming = true;
				C->RegisterComponent();
				C->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			}
			C->SetSkeletalMeshAsset(Mesh);
			// (A smooth neck threw the short contact shadows on itself, in rows of little dark squares: pieces still throw them on him.)
			C->SetCastContactShadow(!Paths[i].Contains(TEXT("_Head")) && !Paths[i].Contains(TEXT("trapper")));      // (and the fur hat speckled the whole face)
			C->SetLeaderPoseComponent(Body, true);
			C->SetLightingChannels(Body->LightingChannels.bChannel0, Body->LightingChannels.bChannel1, Body->LightingChannels.bChannel2);
			C->SetVisibility(Body->IsVisible());
			Paint(C, SlotOf[i] == -2 ? Find(TEXT("NECK_NIGHT_HOOD")) : SlotOf[i] < 0 ? nullptr : Find(Kit.Item[SlotOf[i]]), SlotOf[i] == -2 ? FName(TEXT("BLACK")) : SlotOf[i] < 0 ? NAME_None : Kit.Dye[SlotOf[i]], Tone);
		}
	}

	void Preload(const FKit& Kit, TArray<TObjectPtr<UObject>>& Keep)
	{
		TArray<int32> SlotOf;
		for (const FString& P : PartMeshes(Kit, SlotOf)) { if (UObject* O = P.IsEmpty() ? nullptr : Load(P)) { Keep.Add(O); } }
		if (UObject* O = LeaderMesh(Kit)) { Keep.Add(O); }
		for (int32 n = 0; n < Slots; ++n)
		{
			const FItem* I = Find(Kit.Item[n]);
			const FDye* D = I ? FindDye(I->Dye, Kit.Dye[n]) : nullptr;
			if (UObject* T = D && D->Texture ? LoadObject<UTexture2D>(nullptr, D->Texture, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr) { Keep.Add(T); }
		}
	}

	UMaterialInstanceDynamic* Sleeve(const FKit& Kit, UMaterialInterface* Was, UObject* Outer)
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_SealSleeve.M_ZS_SealSleeve"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const FItem* Top = Find(Kit.Item[static_cast<int32>(ESlot::Top)]);
		const FDye* D = Top ? FindDye(Top->Dye, Kit.Dye[static_cast<int32>(ESlot::Top)]) : nullptr;
		if (!M || !D) { return nullptr; }
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, Outer);
		UTexture* T = D->Texture ? LoadObject<UTexture>(nullptr, D->Texture, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (T) { MID->SetTextureParameterValue(TEXT("Camo"), T); }
		MID->SetVectorParameterValue(TEXT("ClothTint"), T || !D->Texture ? D->Colour : FLinearColor(0.25f, 0.18f, 0.1f));
		MID->SetScalarParameterValue(TEXT("CamoSize"), D->Size);
		for (const TCHAR* Name : { TEXT("BC"), TEXT("NM") })      // (the arm model's own creases)
		{
			UTexture* Own = nullptr;
			if (Was && Was->GetTextureParameterValue(FHashedMaterialParameterInfo(Name), Own) && Own) { MID->SetTextureParameterValue(Name, Own); }
		}
		return MID;
	}

	void Arms(const FKit& Kit, int32& OutSet, FLinearColor& OutGlove, FLinearColor& OutSleeve)
	{
		const FName H = Kit.Item[static_cast<int32>(ESlot::Hands)];
		auto Is = [H](std::initializer_list<const TCHAR*> Names) { for (const TCHAR* N : Names) { if (H == N) { return true; } } return false; };
		OutSet = Is({ TEXT("HANDS_FINGERLESS"), TEXT("HANDS_BARE"), TEXT("HANDS_SHOOTING") }) ? 2 : Is({ TEXT("HANDS_LEATHER"), TEXT("HANDS_ROPE"), TEXT("HANDS_RAWHIDE") }) ? 3 : Is({ TEXT("HANDS_KNUCKLE"), TEXT("HANDS_ARMOUR"), TEXT("HANDS_NIGHT_ARMOR") }) ? 7
			: Is({ TEXT("HANDS_FLIGHT"), TEXT("HANDS_MEDICAL"), TEXT("HANDS_WOOL") }) ? 1 : Is({ TEXT("HANDS_WINTER"), TEXT("HANDS_DIVE"), TEXT("HANDS_NIGHT_WET"), TEXT("HANDS_NIGHT_DRY") }) ? 8 : Is({ TEXT("HANDS_MECHANIC"), TEXT("HANDS_KNIT") }) ? 9 : 0;
		const FDye* G = FindDye(EDye::Glove, Kit.Dye[static_cast<int32>(ESlot::Hands)]);
		OutGlove = G ? G->Colour : FLinearColor(0.f, 0.f, 0.f, 0.f);
		if (OutGlove.A <= 0.f)      // (as issued: each pair's own colour, read off its scan)
		{
			OutGlove = Is({ TEXT("HANDS_ROPE"), TEXT("HANDS_RAWHIDE") }) ? FLinearColor(0.40f, 0.21f, 0.08f) : Is({ TEXT("HANDS_ARMOUR"), TEXT("HANDS_MEDICAL"), TEXT("HANDS_DIVE"), TEXT("HANDS_NIGHT_WET"), TEXT("HANDS_NIGHT_DRY"), TEXT("HANDS_NIGHT_STEALTH"), TEXT("HANDS_NIGHT_ARMOR") }) ? FLinearColor(0.02f, 0.02f, 0.021f) : H == TEXT("HANDS_WOOL") ? FLinearColor(0.10f, 0.09f, 0.055f)
				: H == TEXT("HANDS_KNIT") ? FLinearColor(0.05f, 0.052f, 0.055f) : H == TEXT("HANDS_SHOOTING") ? FLinearColor(0.12f, 0.07f, 0.035f) : H == TEXT("HANDS_FLIGHT") ? FLinearColor(0.24f, 0.165f, 0.10f) : H == TEXT("HANDS_KNUCKLE") ? FLinearColor(0.022f, 0.021f, 0.02f) : H == TEXT("HANDS_FINGERLESS") || H == TEXT("HANDS_BARE") ? FLinearColor(0.085f, 0.078f, 0.04f)
				: H == TEXT("HANDS_LEATHER") ? FLinearColor(0.42f, 0.19f, 0.055f) : H == TEXT("HANDS_MECHANIC") ? FLinearColor(0.02f, 0.02f, 0.02f) : H == TEXT("HANDS_WINTER") ? FLinearColor(0.20f, 0.135f, 0.075f) : FLinearColor(0.058f, 0.034f, 0.023f);
		}
		const FItem* Top = Find(Kit.Item[static_cast<int32>(ESlot::Top)]);
		const FDye* D = Top ? FindDye(Top->Dye, Kit.Dye[static_cast<int32>(ESlot::Top)]) : nullptr;
		// (A camouflage as one colour, for the sleeve where the cloth itself cannot be laid on.)
		const FName Id = D ? FName(D->Id) : NAME_None;
		OutSleeve = Id == TEXT("AOR1") ? FLinearColor(0.38f, 0.27f, 0.16f) : Id == TEXT("AOR2") ? FLinearColor(0.12f, 0.14f, 0.07f) : Id == TEXT("MULTI") ? FLinearColor(0.23f, 0.18f, 0.11f) : Id == TEXT("DCU") ? FLinearColor(0.42f, 0.33f, 0.2f)
			: Id == TEXT("M81") ? FLinearColor(0.10f, 0.10f, 0.055f) : Id == TEXT("PLAIDR") ? FLinearColor(0.17f, 0.03f, 0.025f) : Id == TEXT("PLAIDG") ? FLinearColor(0.08f, 0.10f, 0.055f) : D ? D->Colour : FLinearColor(0.38f, 0.27f, 0.16f);
	}
}
