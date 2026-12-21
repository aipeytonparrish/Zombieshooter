#include "Core/ZSGearCatalog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkinnedAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Profile/ZSProfileTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Materials/MaterialInterface.h"

// Fit: from the head bone's rest pose, in the body's component space (+Y forward, +Z up). Sized to sit over the survivors' hoods.
static TAutoConsoleVariable<FString> CVarGearOffset(TEXT("zs.GearOffset"), TEXT("0,-1,-4"),
	TEXT("Dev: worn gear's offset from the head's rest position, X,Y,Z in the body's space (cm; Y forward, Z up)."));
static TAutoConsoleVariable<FString> CVarGearRot(TEXT("zs.GearRot"), TEXT("0,0,0"),
	TEXT("Dev: worn gear's extra rotation in the body's space, pitch,yaw,roll (deg)."));
static TAutoConsoleVariable<float> CVarGearScale(TEXT("zs.GearScale"), 1.08f, TEXT("Dev: worn gear's scale."));

namespace ZSGearCatalog
{
const TArray<FGear>& All()
{
	static const TArray<FGear> Gear = []()
	{
		TArray<FGear> G;
		auto Add = [&G](const TCHAR* Id, FText Name, ESlot Slot, int32 Mesh, FLinearColor Color, int32 Price, int32 Level, float Armor, FText Desc)
		{
			FGear& E = G.AddDefaulted_GetRef();
			E.Id = Id; E.DisplayName = Name; E.Slot = Slot; E.Color = Color; E.Price = Price; E.RequiredLevel = Level; E.Armor = Armor; E.Description = Desc;
			static TArray<FString> Paths;   // keeps each path's TCHAR* alive (reserved: no reallocation)
			Paths.Reserve(32);
			Paths.Add(FString::Printf(TEXT("/Game/ZS_Imported/Gear/Headwear/SM_Mask_%03d.SM_Mask_%03d"), Mesh, Mesh));
			E.Mesh = *Paths.Last();
		};
		const FLinearColor Black(0.03f, 0.03f, 0.035f), Olive(0.16f, 0.17f, 0.08f), Red(0.35f, 0.03f, 0.02f), Sand(0.45f, 0.36f, 0.22f), Grey(0.25f, 0.25f, 0.26f), Navy(0.04f, 0.06f, 0.14f);
		Add(TEXT("FACE_BANDANA_BLK"), NSLOCTEXT("ZS", "GBandanaBlk", "Black Bandana"), ESlot::Face, 1, Black, 600, 1, 10.f, NSLOCTEXT("ZS", "GBandanaD", "Keeps the dust and the spatter out. +10 max armor."));
		Add(TEXT("FACE_BANDANA_RED"), NSLOCTEXT("ZS", "GBandanaRed", "Red Bandana"), ESlot::Face, 2, Red, 800, 3, 12.f, NSLOCTEXT("ZS", "GBandanaRedD", "A raider's colours. +12 max armor."));
		Add(TEXT("FACE_WRAP_OLIVE"), NSLOCTEXT("ZS", "GWrapOlive", "Olive Face Wrap"), ESlot::Face, 4, Olive, 1200, 5, 15.f, NSLOCTEXT("ZS", "GWrapD", "Layered cloth, tied tight. +15 max armor."));
		Add(TEXT("FACE_WRAP_SAND"), NSLOCTEXT("ZS", "GWrapSand", "Desert Wrap"), ESlot::Face, 5, Sand, 1500, 8, 18.f, NSLOCTEXT("ZS", "GWrapSandD", "Heavy weave. +18 max armor."));
		Add(TEXT("FACE_SHEMAGH"), NSLOCTEXT("ZS", "GShemagh", "Long Shemagh"), ESlot::Face, 3, FLinearColor(0.1f, 0.092f, 0.075f), 2200, 12, 22.f, NSLOCTEXT("ZS", "GShemaghD", "Covers the neck too. +22 max armor."));
		Add(TEXT("HEAD_HOOD_BLK"), NSLOCTEXT("ZS", "GHoodBlk", "Black Head Wrap"), ESlot::Head, 9, Black, 1000, 2, 15.f, NSLOCTEXT("ZS", "GHoodD", "+15 max armor."));
		Add(TEXT("HEAD_HOOD_OLIVE"), NSLOCTEXT("ZS", "GHoodOlive", "Olive Head Wrap"), ESlot::Head, 11, Olive, 1600, 6, 20.f, NSLOCTEXT("ZS", "GHoodOliveD", "+20 max armor."));
		Add(TEXT("HEAD_FULL_NAVY"), NSLOCTEXT("ZS", "GFullNavy", "Night Balaclava"), ESlot::Head, 13, Navy, 2500, 10, 25.f, NSLOCTEXT("ZS", "GFullNavyD", "Face and head in one. +25 max armor."));
		Add(TEXT("HEAD_FULL_RED"), NSLOCTEXT("ZS", "GFullRed", "Crimson Balaclava"), ESlot::Head, 15, Red, 4000, 15, 32.f, NSLOCTEXT("ZS", "GFullRedD", "Seen it all. +32 max armor."));

		// ---- The modular survivor's own kit: parts of the Post-Apocalyptic Survivor mesh, shown / recoloured.
		auto Part = [&G](const TCHAR* Id, FText Name, ESlot Slot, int32 Price, int32 Level, float Armor, FText Desc,
			std::initializer_list<const TCHAR*> Show, const TCHAR* MatSlot = nullptr, const TCHAR* Material = nullptr)
		{
			FGear& E = G.AddDefaulted_GetRef();
			E.Id = Id; E.DisplayName = Name; E.Slot = Slot; E.Price = Price; E.RequiredLevel = Level; E.Armor = Armor; E.Description = Desc;
			for (const TCHAR* S : Show) { E.Show.Add(S); }
			E.MatSlot = MatSlot ? FName(MatSlot) : NAME_None;
			E.Material = Material;
			E.bModularOnly = true;
		};
		const TCHAR* M = TEXT("/Game/PostApoSurvivor/Materials/");
		static TArray<FString> MatPaths;   // keeps each path's TCHAR* alive
		MatPaths.Reserve(32);
		auto Mat = [M](const TCHAR* Name) { MatPaths.Add(FString::Printf(TEXT("%s%s.%s"), M, Name, Name)); return *MatPaths.Last(); };
		Part(TEXT("FACE_RESPIRATOR"), NSLOCTEXT("ZS", "GResp", "Scavenger Respirator"), ESlot::Face, 1400, 3, 16.f, NSLOCTEXT("ZS", "GRespD", "Filters the rot out of the air. +16 max armor."), { TEXT("M_Mask") });
		Part(TEXT("TOP_HOODIE_2"), NSLOCTEXT("ZS", "GHood2", "Rust Hoodie"), ESlot::Top, 800, 2, 4.f, NSLOCTEXT("ZS", "GHood2D", "Weathered canvas. +4 max armor."), {}, TEXT("M_Outfit_Hoodie"), Mat(TEXT("M_Outfit_Hoodie_2nd")));
		Part(TEXT("TOP_HOODIE_3"), NSLOCTEXT("ZS", "GHood3", "Ash Hoodie"), ESlot::Top, 1500, 5, 6.f, NSLOCTEXT("ZS", "GHood3D", "+6 max armor."), {}, TEXT("M_Outfit_Hoodie"), Mat(TEXT("M_Outfit_Hoodie_3rd")));
		Part(TEXT("TOP_HOODIE_4"), NSLOCTEXT("ZS", "GHood4", "Night Hoodie"), ESlot::Top, 2600, 9, 9.f, NSLOCTEXT("ZS", "GHood4D", "Dark and quiet. +9 max armor."), {}, TEXT("M_Outfit_Hoodie"), Mat(TEXT("M_Outfit_Hoodie_4th")));
		Part(TEXT("LEGS_PANTS_2"), NSLOCTEXT("ZS", "GPants2", "Work Trousers"), ESlot::Legs, 700, 2, 4.f, NSLOCTEXT("ZS", "GPants2D", "+4 max armor."), {}, TEXT("M_Outfit_Pants"), Mat(TEXT("M_T_Outfit_Pants_2nd")));
		Part(TEXT("LEGS_PANTS_3"), NSLOCTEXT("ZS", "GPants3", "Field Cargo"), ESlot::Legs, 1600, 6, 7.f, NSLOCTEXT("ZS", "GPants3D", "Reinforced knees. +7 max armor."), {}, TEXT("M_Outfit_Pants"), Mat(TEXT("M_T_Outfit_Pants_3rd")));
		Part(TEXT("BACK_PACK"), NSLOCTEXT("ZS", "GPack", "Scavenger Pack"), ESlot::Back, 1800, 3, 10.f, NSLOCTEXT("ZS", "GPackD", "A frame pack with a coil of rope. +10 max armor."), { TEXT("M_Backpack"), TEXT("M_Rope_a"), TEXT("M_Carabiners") });
		Part(TEXT("BACK_RIG"), NSLOCTEXT("ZS", "GRig", "Climber's Rig"), ESlot::Back, 3200, 7, 15.f, NSLOCTEXT("ZS", "GRigD", "Pack, both ropes, every clip. +15 max armor."), { TEXT("M_Backpack"), TEXT("M_Rope_a"), TEXT("M_Rope_b"), TEXT("M_Carabiners") });
		Part(TEXT("BELT_PACK_1"), NSLOCTEXT("ZS", "GBelt1", "Waist Pack"), ESlot::Belt, 600, 1, 5.f, NSLOCTEXT("ZS", "GBelt1D", "+5 max armor."), { TEXT("M_Waist_Pack") }, TEXT("M_Waist_Pack"), Mat(TEXT("M_Waist_Pack_1st")));
		Part(TEXT("BELT_PACK_2"), NSLOCTEXT("ZS", "GBelt2", "Olive Waist Pack"), ESlot::Belt, 900, 2, 6.f, NSLOCTEXT("ZS", "GBelt2D", "+6 max armor."), { TEXT("M_Waist_Pack") }, TEXT("M_Waist_Pack"), Mat(TEXT("M_Waist_Pack_2nd")));
		Part(TEXT("BELT_PACK_3"), NSLOCTEXT("ZS", "GBelt3", "Sand Waist Pack"), ESlot::Belt, 1200, 4, 7.f, NSLOCTEXT("ZS", "GBelt3D", "+7 max armor."), { TEXT("M_Waist_Pack") }, TEXT("M_Waist_Pack"), Mat(TEXT("M_Waist_Pack_3rd")));
		Part(TEXT("BELT_PACK_4"), NSLOCTEXT("ZS", "GBelt4", "Black Waist Pack"), ESlot::Belt, 1500, 6, 8.f, NSLOCTEXT("ZS", "GBelt4D", "+8 max armor."), { TEXT("M_Waist_Pack") }, TEXT("M_Waist_Pack"), Mat(TEXT("M_Waist_Pack_4th")));
		Part(TEXT("BELT_POUCHES"), NSLOCTEXT("ZS", "GPouch", "Pouch Belt"), ESlot::Belt, 2400, 8, 12.f, NSLOCTEXT("ZS", "GPouchD", "Waist pack plus every pouch you could find. +12 max armor."), { TEXT("M_Waist_Pack"), TEXT("M_Small_Bags") }, TEXT("M_Waist_Pack"), Mat(TEXT("M_Waist_Pack_5th")));
		Part(TEXT("KIT_FLASHLIGHT"), NSLOCTEXT("ZS", "GTorch", "Flashlight"), ESlot::Kit, 500, 1, 3.f, NSLOCTEXT("ZS", "GTorchD", "Clipped to the strap. +3 max armor."), { TEXT("M_Flashlight") });
		Part(TEXT("KIT_AXE"), NSLOCTEXT("ZS", "GAxe", "Fire Axe"), ESlot::Kit, 1300, 3, 8.f, NSLOCTEXT("ZS", "GAxeD", "On your back for when the gun runs dry. +8 max armor."), { TEXT("M_Axe") });
		Part(TEXT("KIT_SHOVEL"), NSLOCTEXT("ZS", "GShovel", "Entrenching Tool"), ESlot::Kit, 1100, 3, 7.f, NSLOCTEXT("ZS", "GShovelD", "+7 max armor."), { TEXT("M_Shovel") });
		Part(TEXT("KIT_RADIO"), NSLOCTEXT("ZS", "GRadio", "Radio and Light"), ESlot::Kit, 2000, 6, 10.f, NSLOCTEXT("ZS", "GRadioD", "Hand radio and flashlight. +10 max armor."), { TEXT("M_Radio"), TEXT("M_Flashlight") });
		Part(TEXT("KIT_FULL"), NSLOCTEXT("ZS", "GFullKit", "Full Kit"), ESlot::Kit, 4500, 12, 18.f, NSLOCTEXT("ZS", "GFullKitD", "Axe, shovel, radio and light. +18 max armor."), { TEXT("M_Axe"), TEXT("M_Shovel"), TEXT("M_Radio"), TEXT("M_Flashlight") });
		return G;
	}();
	return Gear;
}

const FGear* Find(FName Id)
{
	return Id.IsNone() ? nullptr : All().FindByPredicate([Id](const FGear& G) { return G.Id == Id; });
}

FText SlotName(ESlot Slot)
{
	switch (Slot)
	{
	case ESlot::Face: return NSLOCTEXT("ZS", "GSlotFace", "FACE");
	case ESlot::Head: return NSLOCTEXT("ZS", "GSlotHead", "HEAD");
	case ESlot::Top:  return NSLOCTEXT("ZS", "GSlotTop", "TOP");
	case ESlot::Legs: return NSLOCTEXT("ZS", "GSlotLegs", "LEGS");
	case ESlot::Back: return NSLOCTEXT("ZS", "GSlotBack", "BACK");
	case ESlot::Belt: return NSLOCTEXT("ZS", "GSlotBelt", "BELT");
	default:          return NSLOCTEXT("ZS", "GSlotKit", "KIT");
	}
}

FName& WornIn(FZSCharacterLook& L, ESlot Slot)
{
	switch (Slot)
	{
	case ESlot::Face: return L.Face;
	case ESlot::Head: return L.Head;
	case ESlot::Top:  return L.Top;
	case ESlot::Legs: return L.Legs;
	case ESlot::Back: return L.Back;
	case ESlot::Belt: return L.Belt;
	default:          return L.Kit;
	}
}

FName WornIn(const FZSCharacterLook& L, ESlot Slot)
{
	return WornIn(const_cast<FZSCharacterLook&>(L), Slot);
}

bool IsModularBody(const USkeletalMeshComponent* Body)
{
	const USkeletalMesh* Mesh = Body ? Cast<USkeletalMesh>(Body->GetSkinnedAsset()) : nullptr;
	if (!Mesh)
	{
		return false;
	}
	for (const FSkeletalMaterial& M : Mesh->GetMaterials())
	{
		if (M.MaterialSlotName == TEXT("M_Outfit_Hoodie"))
		{
			return true;
		}
	}
	return false;
}

float ArmorBonus(const FZSCharacterLook& Look, bool bModularBody)
{
	float A = 0.f;
	for (int32 i = 0; i < (int32)ESlot::Count; ++i)
	{
		if (const FGear* G = Find(WornIn(Look, (ESlot)i)))
		{
			if (!G->bModularOnly || bModularBody) { A += G->Armor; }
		}
	}
	return FMath::Min(A, 60.f);   // a full kit is a big help, not a second health bar
}

static const TCHAR* ModularMasked = TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a.SK_Post_Apo_Survivor_a");
static const TCHAR* ModularFace = TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a_Maskless.SK_Post_Apo_Survivor_a_Maskless");

USkeletalMesh* OutfitMesh(USkeletalMesh* Body, FName Face)
{
	if (!Body || !Body->GetPathName().StartsWith(TEXT("/Game/PostApoSurvivor/")))
	{
		return Body;
	}
	const FGear* G = Find(Face);
	const bool bMask = G && G->Show.Contains(FName(TEXT("M_Mask")));
	USkeletalMesh* Want = LoadObject<USkeletalMesh>(nullptr, bMask ? ModularMasked : ModularFace, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Want)
	{
		return Body;
	}
	// The face version ships its own copy of the UE5 mannequin skeleton: let the mannequin clips play on it.
	static const TCHAR* Manny = TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin");
	USkeleton* Mine = Want->GetSkeleton();
	USkeleton* MannySkel = LoadObject<USkeleton>(nullptr, Manny, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Mine && MannySkel && Mine != MannySkel && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(MannySkel)))
	{
		Mine->AddCompatibleSkeleton(MannySkel);
	}
	return Want;
}

void ApplyOutfit(USkeletalMeshComponent* Body, const FZSCharacterLook& Look)
{
	USkeletalMesh* Mesh = Body ? Cast<USkeletalMesh>(Body->GetSkinnedAsset()) : nullptr;
	if (!Mesh)
	{
		return;
	}
	// Start clean (switching from the modular survivor to another body must not carry its paint or hidden parts).
	Body->EmptyOverrideMaterials();
	if (const FSkeletalMeshRenderData* RD0 = Mesh->GetResourceForRendering())
	{
		for (int32 Lod = 0; Lod < RD0->LODRenderData.Num(); ++Lod) { Body->ShowAllMaterialSections(Lod); }
	}
	if (!IsModularBody(Body))
	{
		return;
	}
	if (USkeletalMesh* Want = OutfitMesh(Mesh, Look.Face); Want != Mesh)
	{
		Body->SetSkeletalMeshAsset(Want);
		Mesh = Want;
	}
	// Optional parts are hidden unless something worn shows them; the clothes themselves always show.
	static const TSet<FName> Optional = { TEXT("M_Axe"), TEXT("M_Backpack"), TEXT("M_Carabiners"), TEXT("M_Flashlight"), TEXT("M_Mask"),
		TEXT("M_Radio"), TEXT("M_Rope_a"), TEXT("M_Rope_b"), TEXT("M_Shovel"), TEXT("M_Small_Bags"), TEXT("M_Waist_Pack") };
	TSet<FName> Shown;
	TMap<FName, UMaterialInterface*> Paint;
	for (int32 i = 0; i < (int32)ESlot::Count; ++i)
	{
		const FGear* G = Find(WornIn(Look, (ESlot)i));
		if (!G || !G->bModularOnly)
		{
			continue;
		}
		Shown.Append(G->Show);
		if (!G->MatSlot.IsNone() && G->Material)
		{
			if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, G->Material, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Paint.Add(G->MatSlot, Mat);
			}
		}
	}
	const TArray<FSkeletalMaterial>& Mats = Mesh->GetMaterials();
	Body->EmptyOverrideMaterials();
	for (int32 m = 0; m < Mats.Num(); ++m)
	{
		if (UMaterialInterface* const* P = Paint.Find(Mats[m].MaterialSlotName))
		{
			Body->SetMaterial(m, *P);
		}
	}
	const FSkeletalMeshRenderData* RD = Mesh->GetResourceForRendering();
	if (!RD)
	{
		return;
	}
	for (int32 Lod = 0; Lod < RD->LODRenderData.Num(); ++Lod)
	{
		const TArray<FSkelMeshRenderSection>& Sections = RD->LODRenderData[Lod].RenderSections;
		for (int32 s = 0; s < Sections.Num(); ++s)
		{
			int32 MatIndex = Sections[s].MaterialIndex;
			if (const FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(Lod); Info && Info->LODMaterialMap.IsValidIndex(s) && Info->LODMaterialMap[s] != INDEX_NONE)
			{
				MatIndex = Info->LODMaterialMap[s];
			}
			if (!Mats.IsValidIndex(MatIndex))
			{
				continue;
			}
			const FName SlotName = Mats[MatIndex].MaterialSlotName;
			const bool bShow = !Optional.Contains(SlotName) || Shown.Contains(SlotName);
			Body->ShowMaterialSection(MatIndex, s, bShow, Lod);
		}
	}
}

float ArmorBonus(FName Face, FName Head)
{
	float A = 0.f;
	if (const FGear* F = Find(Face)) { A += F->Armor; }
	if (const FGear* H = Find(Head)) { A += H->Armor; }
	return A;
}

void ApplyToBody(AActor* Owner, USkeletalMeshComponent* Body, FName Face, FName Head, TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
{
	for (UStaticMeshComponent* P : Parts)
	{
		if (P) { P->DestroyComponent(); }
	}
	Parts.Reset();
	if (!Owner || !Body || !Body->DoesSocketExist(TEXT("head")))
	{
		return;
	}
	auto Vec = [](const FString& S, const FVector& Def)
	{
		TArray<FString> P;
		S.Replace(TEXT("_"), TEXT(",")).ParseIntoArray(P, TEXT(","));
		return P.Num() >= 3 ? FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])) : Def;
	};
	// Offset / rotation are in the body's component space (+Y forward, +Z up), from the head bone's rest position:
	// the pieces are modelled upright facing forward, so they line up with any skeleton's rest pose.
	const FVector Off = Vec(CVarGearOffset.GetValueOnGameThread(), FVector(0.f, 0.f, 0.f));
	const FVector Rot = Vec(CVarGearRot.GetValueOnGameThread(), FVector(0.f, 0.f, 0.f));
	FTransform HeadRest = FTransform::Identity;
	if (const USkinnedAsset* Asset = Body->GetSkinnedAsset())
	{
		const FReferenceSkeleton& RS = Asset->GetRefSkeleton();
		for (int32 B = RS.FindBoneIndex(TEXT("head")); B != INDEX_NONE; B = RS.GetParentIndex(B))
		{
			HeadRest = HeadRest * RS.GetRefBonePose()[B];
		}
	}
	const float Scale = CVarGearScale.GetValueOnGameThread();
	const FTransform GearRest(FRotator(Rot.X, Rot.Y, Rot.Z), HeadRest.GetLocation() + Off, FVector(Scale));
	const FTransform Rel = GearRest.GetRelativeTransform(HeadRest);
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const FName Id : { Head, Face })
	{
		const FGear* G = Find(Id);
		UStaticMesh* Mesh = G ? LoadObject<UStaticMesh>(nullptr, G->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (!Mesh)
		{
			continue;
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetReceivesDecals(false);   // (blood and bullet holes swim on what a man wears)
		C->SetupAttachment(Body, TEXT("head"));
		C->SetRelativeTransform(Rel);
		if (Paint)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, C);
			MID->SetVectorParameterValue(TEXT("Color"), G->Color);
			// Every slot: the head wrap's knot is a second one, and left alone it kept the pack's white.
			for (int32 m = 0; m < FMath::Max(Mesh->GetStaticMaterials().Num(), 1); ++m)
			{
				C->SetMaterial(m, MID);
			}
		}
		C->RegisterComponent();
		Parts.Add(C);
	}
}
}
