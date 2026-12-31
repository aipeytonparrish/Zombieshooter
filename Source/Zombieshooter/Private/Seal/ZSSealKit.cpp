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
#include "Seal/ZSSealMenus.h"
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
			{ TEXT("WOLF"), TEXT("Wolf Grey"), nullptr, FLinearColor(0.17f, 0.175f, 0.175f), 60.f, 1200, 1 },
			{ TEXT("DCU"), TEXT("Desert Tricolour"), ZS_CAMO("DCU"), W, 95.f, 2000, 1 },
			{ TEXT("M81"), TEXT("Old School Woodland"), ZS_CAMO("M81"), W, 85.f, 2500, 1 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.022f, 0.022f, 0.024f), 60.f, 3500, 2 },
			{ TEXT("NAVY"), TEXT("Deep Navy"), nullptr, FLinearColor(0.025f, 0.034f, 0.062f), 60.f, 3500, 2 },
			{ TEXT("SNOW"), TEXT("High Pass White"), nullptr, FLinearColor(0.56f, 0.56f, 0.54f), 60.f, 6000, 3 } };
		static const TArray<FDye> Shirt = [W]() { TArray<FDye> A = { { TEXT("PLAIDR"), TEXT("Red Flannel"), ZS_CAMO("PlaidRed"), W, 56.f, 1500, 1 }, { TEXT("PLAIDG"), TEXT("Green Flannel"), ZS_CAMO("PlaidGreen"), W, 56.f, 1500, 1 } }; A.Append(Cloth); return A; }();
		static const TArray<FDye> Glove = {
			{ TEXT("ISSUE"), TEXT("As issued"), nullptr, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0, 0 },
			{ TEXT("COYOTE"), TEXT("Coyote"), nullptr, FLinearColor(0.215f, 0.125f, 0.055f), 0.f, 0, 0 },
			{ TEXT("BLACK"), TEXT("Black"), nullptr, FLinearColor(0.02f, 0.02f, 0.022f), 0.f, 300, 0 },
			{ TEXT("GREEN"), TEXT("Sage Green"), nullptr, FLinearColor(0.12f, 0.14f, 0.08f), 0.f, 300, 0 },
			{ TEXT("TAN"), TEXT("Sand"), nullptr, FLinearColor(0.36f, 0.26f, 0.15f), 0.f, 300, 0 },
			{ TEXT("GREY"), TEXT("Wolf Grey"), nullptr, FLinearColor(0.15f, 0.15f, 0.155f), 0.f, 600, 1 },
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
			{ TEXT("GREY"), TEXT("Grey and black"), nullptr, FLinearColor(0.30f, 0.30f, 0.31f), 0.f, 400, 0 },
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
			{ TEXT("Mountain Team"), TEXT("Insulation, a wool cap and a long walk above the snow line."), TEXT("FACE=FACE_F/HEAD=HAT_BEANIE:COYOTE/NVG=-/EARS=EARS_BAND:COYOTE/EYES=-/NECK=-/TOP=TOP_PUFFER:RANGER/VEST=PC_SLIM:MULTI/PACK=PACK_ASSAULT:MULTI/BELT=-/HOLSTER=HOL_DROP:ISSUE/LEGS=LEGS_PADS:MULTI/HANDS=HANDS_LEATHER:ISSUE/FEET=FEET_TALL:BROWN") } };
		return P;
	}

	bool Needed(ESlot S) { return S == ESlot::Face || S == ESlot::Top || S == ESlot::Legs || S == ESlot::Hands || S == ESlot::Feet; }

	/** Puts right what cannot be: an empty shirt, goggles on a cap, a headband through a helmet. */
	static FKit Sane(FKit K)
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
		if (!bHelm) { K.Item[static_cast<int32>(ESlot::Nvg)] = NAME_None; }
		FName& Ears = K.Item[static_cast<int32>(ESlot::Ears)];
		if (Ears == TEXT("EARS_BAND") && bHelm) { Ears = TEXT("EARS_RAIL"); }
		if (Ears == TEXT("EARS_RAIL") && !bHelm) { Ears = TEXT("EARS_BAND"); }
		if (Head == TEXT("HAT_GHILLIE")) { Ears = NAME_None; }
		return K;
	}

	FKit FromSave(const FZSSealState& St)
	{
		FKit K = Issue();
		for (int32 n = 0; n < Slots; ++n)
		{
			const FName Id(Slot(static_cast<ESlot>(n)).Id);
			if (const FName* I = St.KitItem.Find(Id)) { const FItem* It = Find(*I); K.Item[n] = It && Owns(St, *It) ? *I : NAME_None; }
			if (const FName* D = St.KitDye.Find(Id)) { K.Dye[n] = *D; }
		}
		return Sane(K);
	}

	void ToSave(const FKit& Kit, FZSSealState& St)
	{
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
		FKit K = St ? FromSave(*St) : Issue();
		FString Test = CVarSealWear.GetValueOnGameThread();
#if !UE_BUILD_SHIPPING
		if (Test.IsEmpty()) { FParse::Value(FCommandLine::Get(), TEXT("ZSWear="), Test, false); }
#endif
		if (Test.StartsWith(TEXT("#"))) { const int32 P = FCString::Atoi(*Test.RightChop(1)); if (Presets().IsValidIndex(P)) { Test = Presets()[P].Kit; } }
		return Test.IsEmpty() ? K : Sane(Parse(Test, K));
	}

	FName DyeKey(EDye Kind, const FDye& D) { return FName(*FString::Printf(TEXT("DYE%d_%s"), Kind == EDye::Shirt ? 1 : static_cast<int32>(Kind), D.Id)); }
	bool Owns(const FZSSealState& St, const FItem& I) { return I.Price == 0 || St.OwnedKit.Contains(FName(I.Id)); }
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
		default: return FLinearColor(0.288f, 0.117f, 0.069f);
		}
	}

	static void Paint(USkeletalMeshComponent* C, const FItem* I, FName DyeId, const FLinearColor& SkinTo)
	{
		if (!C || !C->GetSkeletalMeshAsset()) { return; }
		C->EmptyOverrideMaterials();
		const FDye* D = I ? FindDye(I->Dye, DyeId) : nullptr;
		// (Which man's skin the piece was made with: Op<X>.)
		const FString Name = C->GetSkeletalMeshAsset()->GetName();
		const int32 At = Name.Find(TEXT("_Op"), ESearchCase::CaseSensitive);
		const FLinearColor Own = At >= 0 ? Skin(Name[At + 3]) : SkinTo;
		for (int32 m = 0; m < C->GetNumMaterials(); ++m)
		{
			UMaterialInstanceDynamic* MID = C->CreateAndSetMaterialInstanceDynamic(m);
			if (!MID) { continue; }
			MID->SetVectorParameterValue(TEXT("SkinTint"), FLinearColor(SkinTo.R / Own.R, SkinTo.G / Own.G, SkinTo.B / Own.B));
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
		const bool bLow = Hat == TEXT("HAT_BEANIE"), bFace = Neck == TEXT("NECK_GAITER") || Neck == TEXT("NECK_MASK");
		// (Vests and belts come in two sizes: over a shirt, and "_l" over the thick tops - fit_gear.py --jacket, make_belt.py.)
		const FName Top = Kit.Item[static_cast<int32>(ESlot::Top)];
		const bool bJacket = Top == TEXT("TOP_SOFTSHELL") || Top == TEXT("TOP_PUFFER") || Top == TEXT("TOP_ANORAK");
		auto Sized = [bJacket](const FString& Path)
		{
			if (!bJacket) { return Path; }
			const FString Name = FPackageName::ObjectPathToObjectName(Path) + TEXT("_l"), Pkg = FPackageName::ObjectPathToPackageName(Path) + TEXT("_l");
			return FPackageName::DoesPackageExist(Pkg) ? Pkg + TEXT(".") + Name : Path;
		};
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
				const TCHAR* Under = Neck == TEXT("NECK_BALACLAVA") ? TEXT("_HeadMask") : bFace ? (Hat.IsNone() ? TEXT("_HeadGait") : bLow ? TEXT("_HeadGaitLow") : TEXT("_HeadGaitCap")) : Hat.IsNone() ? TEXT("_Head") : bLow ? TEXT("_HeadLow") : TEXT("_HeadCap");
				const FString Fitted = Path.Replace(TEXT("_Head"), Under);
				Path = FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Fitted)) ? Fitted : Hat.IsNone() ? Path : Path.Replace(TEXT("_Head"), TEXT("_HeadCap"));
			}
			// (The headset's band goes over a soft cap, and under a brim; a pair of glasses ends at its cups, or under a knit cap's edge.)
			if (I && S == ESlot::Ears && !Hat.IsNone() && Kit.Item[n] == TEXT("EARS_BAND")) { Path = Path.Replace(TEXT("g_head_comtac"), Hat == TEXT("HAT_BOONIE") || Hat == TEXT("HAT_PAKOL") ? TEXT("g_head_comrail") : TEXT("g_head_comover")); }
			if (I && S == ESlot::Eyes && (bLow || !Kit.Item[static_cast<int32>(ESlot::Ears)].IsNone())) { Path = Path.Replace(TEXT("g_eye_wrap"), TEXT("g_eye_wrapshort")); }
			if (I && S == ESlot::Eyes && Neck == TEXT("NECK_BALACLAVA")) { Path = Path.Replace(TEXT("g_eye_goggles"), TEXT("g_eye_gogglesmask")); }      // (their strap goes over the cloth)
			if (I && (S == ESlot::Vest || S == ESlot::Belt)) { Path = Sized(Path); }
			Out.Add(Path);
			OutSlot.Add(n);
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
			C->SetLeaderPoseComponent(Body, true);
			C->SetLightingChannels(Body->LightingChannels.bChannel0, Body->LightingChannels.bChannel1, Body->LightingChannels.bChannel2);
			C->SetVisibility(Body->IsVisible());
			Paint(C, Find(Kit.Item[SlotOf[i]]), Kit.Dye[SlotOf[i]], Tone);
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
		OutSet = H == TEXT("HANDS_FINGERLESS") || H == TEXT("HANDS_BARE") ? 2 : H == TEXT("HANDS_LEATHER") ? 3 : H == TEXT("HANDS_KNUCKLE") ? 7 : H == TEXT("HANDS_FLIGHT") ? 1 : H == TEXT("HANDS_WINTER") ? 8 : H == TEXT("HANDS_MECHANIC") ? 9 : 0;
		const FDye* G = FindDye(EDye::Glove, Kit.Dye[static_cast<int32>(ESlot::Hands)]);
		OutGlove = G ? G->Colour : FLinearColor(0.f, 0.f, 0.f, 0.f);
		if (OutGlove.A <= 0.f)      // (as issued: each pair's own colour, read off its scan)
		{
			OutGlove = H == TEXT("HANDS_FLIGHT") ? FLinearColor(0.24f, 0.165f, 0.10f) : H == TEXT("HANDS_KNUCKLE") ? FLinearColor(0.022f, 0.021f, 0.02f) : H == TEXT("HANDS_FINGERLESS") || H == TEXT("HANDS_BARE") ? FLinearColor(0.085f, 0.078f, 0.04f)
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
