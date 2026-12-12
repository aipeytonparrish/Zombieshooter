#include "Core/ZSGearCatalog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkinnedAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"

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
		Add(TEXT("FACE_SHEMAGH"), NSLOCTEXT("ZS", "GShemagh", "Long Shemagh"), ESlot::Face, 3, Grey, 2200, 12, 22.f, NSLOCTEXT("ZS", "GShemaghD", "Covers the neck too. +22 max armor."));
		Add(TEXT("HEAD_HOOD_BLK"), NSLOCTEXT("ZS", "GHoodBlk", "Black Head Wrap"), ESlot::Head, 9, Black, 1000, 2, 15.f, NSLOCTEXT("ZS", "GHoodD", "+15 max armor."));
		Add(TEXT("HEAD_HOOD_OLIVE"), NSLOCTEXT("ZS", "GHoodOlive", "Olive Head Wrap"), ESlot::Head, 11, Olive, 1600, 6, 20.f, NSLOCTEXT("ZS", "GHoodOliveD", "+20 max armor."));
		Add(TEXT("HEAD_FULL_NAVY"), NSLOCTEXT("ZS", "GFullNavy", "Night Balaclava"), ESlot::Head, 13, Navy, 2500, 10, 25.f, NSLOCTEXT("ZS", "GFullNavyD", "Face and head in one. +25 max armor."));
		Add(TEXT("HEAD_FULL_RED"), NSLOCTEXT("ZS", "GFullRed", "Crimson Balaclava"), ESlot::Head, 15, Red, 4000, 15, 32.f, NSLOCTEXT("ZS", "GFullRedD", "Seen it all. +32 max armor."));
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
	return Slot == ESlot::Face ? NSLOCTEXT("ZS", "GSlotFace", "FACE") : NSLOCTEXT("ZS", "GSlotHead", "HEAD");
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
		C->SetupAttachment(Body, TEXT("head"));
		C->SetRelativeTransform(Rel);
		if (Paint)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, C);
			MID->SetVectorParameterValue(TEXT("Color"), G->Color);
			C->SetMaterial(0, MID);
		}
		C->RegisterComponent();
		Parts.Add(C);
	}
}
}
