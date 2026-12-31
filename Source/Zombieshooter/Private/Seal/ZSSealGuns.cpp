#include "Seal/ZSSealGuns.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "Profile/ZSSaveGame.h"

namespace ZSSealGuns
{
	static constexpr uint8 O = 1 << uint8(EPlace::Optic), M = 1 << uint8(EPlace::Muzzle), U = 1 << uint8(EPlace::Under), R = 1 << uint8(EPlace::Rail), F = 1 << uint8(EPlace::Finish);

	const TArray<FGun>& Guns()
	{
		static const TArray<FGun> G = {
			{ TEXT("SF_CQB"), false, 0, 0, TEXT("Ten-inch barrel, suppressor and foregrip already on. Quick to the shoulder and the right one for rooms."), O | F, TEXT("MUZ_SUPPRESSOR") },
			{ TEXT("SF_M4"), false, 0, 0, TEXT("The rifle everything else is compared with. Takes anything that clamps to a rail."), O | M | U | R | F, TEXT("MUZ_SUPPRESSOR") },
			{ TEXT("SF_416"), false, 7000, 2, TEXT("A piston where the gas tube used to be. Runs clean, runs wet, runs suppressed all night."), O | M | U | R | F, TEXT("MUZ_SUPPRESSOR") },
			{ TEXT("SF_SCAR"), false, 5000, 1, TEXT("Twenty rounds of 7.62. Slower, heavier, and one or two is enough."), O | M | R | F, TEXT("MUZ_SUPPRESSOR") },
			{ TEXT("SF_PDW"), false, 4000, 1, TEXT("Small enough for a helicopter seat, forty rounds, and nothing past the end of the street."), O | M | R | F, TEXT("") },
			{ TEXT("SF_SHOT"), false, 6000, 1, TEXT("Settles anything inside a room. Outside, stay close to the man with the rifle."), O | F, TEXT("") },
			{ TEXT("SF_DMR"), false, 8000, 1, TEXT("Glass and a long suppressed barrel. Take the towers before they know you are in the valley."), U | F, TEXT("MUZ_SUPPRESSOR") },
			{ TEXT("SF_BOLT"), false, 14000, 3, TEXT("Five rounds of .300 magnum and a bolt to work between them. Reaches the far ridge."), O | M | U | F, TEXT("UB_BIPOD") },
			{ TEXT("SF_LMG"), false, 12000, 2, TEXT("Belt-fed 5.56, light enough to run with. Nobody puts his head up while it talks."), O | M | F, TEXT("") },
			{ TEXT("SF_MK48"), false, 16000, 3, TEXT("The same gun in 7.62. Heavier, slower, and it goes through the wall."), O | M | F, TEXT("OPT_ELCAN") },
			{ TEXT("SF_PISTOL"), true, 0, 0, TEXT("The teams' sidearm for thirty years. Fifteen rounds of 9 mm, light under the barrel."), F, TEXT("") },
			{ TEXT("SF_COMPACT"), true, 2500, 1, TEXT("Smaller, lighter, thirteen rounds. The one nobody sees."), F, TEXT("") } };
		return G;
	}
	const FGun* FindGun(FName Id) { return Guns().FindByPredicate([Id](const FGun& X) { return Id == FName(X.Id); }); }

	const TArray<FPart>& Parts()
	{
		static const TArray<FPart> P = {
			// The holographic sight is what every flat-topped gun comes with; a scoped gun asks for it by name.
			{ TEXT("OPT_HOLO"), EPlace::Optic, TEXT("Holographic Sight"), TEXT("Both eyes open, one ring, one dot."), 0, 0 },
			{ TEXT("OPT_MICRO"), EPlace::Optic, TEXT("Micro Red Dot"), TEXT("A thimble with a dot in it, on a riser. The gun comes up quicker."), 900, 0 },
			{ TEXT("OPT_PRISM"), EPlace::Optic, TEXT("Compact 4x Prism"), TEXT("Fixed four-power. No batteries, no knobs, no excuses."), 2200, 1 },
			{ TEXT("OPT_ELCAN"), EPlace::Optic, TEXT("Combat Scope, 4x"), TEXT("The big armoured one. Made for a gun that hammers."), 3600, 2 },
			{ TEXT("OPT_LPVO"), EPlace::Optic, TEXT("Variable Scope"), TEXT("Turned up to four. Made for the far side of a field."), 4200, 2 },

			{ TEXT("MUZ_NONE"), EPlace::Muzzle, TEXT("Bare Muzzle"), TEXT("Shorter, lighter, and everybody hears it."), 0, 0 },
			{ TEXT("MUZ_SUPPRESSOR"), EPlace::Muzzle, TEXT("Rifle Suppressor"), TEXT("Takes the flash and the worst of the crack. The next house may not wake."), 0, 0 },
			{ TEXT("MUZ_CAN"), EPlace::Muzzle, TEXT("Heavy Suppressor"), TEXT("Thicker walls for a gun that gets hot."), 1800, 1 },

			{ TEXT("UB_NONE"), EPlace::Under, TEXT("Bare Rail"), TEXT("Nothing under the handguard but his hand."), 0, 0 },
			{ TEXT("UB_VGRIP"), EPlace::Under, TEXT("Vertical Grip"), TEXT("Pulls the gun back into the shoulder. Climbs less."), 800, 0 },
			{ TEXT("UB_BIPOD"), EPlace::Under, TEXT("Folding Bipod"), TEXT("For the man who lies down and waits. Steadier on the sights, slower to them."), 1400, 1 },

			{ TEXT("LAS_NONE"), EPlace::Rail, TEXT("Nothing"), TEXT("Clean rails."), 0, 0 },
			{ TEXT("LAS_LASER"), EPlace::Rail, TEXT("Aiming Laser"), TEXT("Puts a dot where the gun points when there is no time to look down it."), 1200, 1 },
			{ TEXT("LAS_LIGHT"), EPlace::Rail, TEXT("Scout Light"), TEXT("White light for rooms with no windows. [L] works it."), 900, 0 },
			{ TEXT("LAS_COMBO"), EPlace::Rail, TEXT("Laser and Light"), TEXT("One on top, one on the side. Everything a night raid asks for."), 2400, 2 },

			{ TEXT("FIN_NONE"), EPlace::Finish, TEXT("As Issued"), TEXT("The way it came from the armourer, handling marks and all."), 0, 0 },
			{ TEXT("FIN_BLACK"), EPlace::Finish, TEXT("Flat Black"), TEXT("Baked on. Hides nothing in the desert, but it looks new."), 400, 0, FLinearColor(0.018f, 0.018f, 0.019f), nullptr, 0.25f },
			{ TEXT("FIN_TAN"), EPlace::Finish, TEXT("Desert Tan"), TEXT("A rattle can on the tailgate, the way it is really done."), 600, 0, FLinearColor(0.30f, 0.205f, 0.115f) },
			{ TEXT("FIN_EARTH"), EPlace::Finish, TEXT("Dark Earth"), TEXT("A shade darker than the ground here."), 600, 0, FLinearColor(0.145f, 0.095f, 0.055f) },
			{ TEXT("FIN_GREEN"), EPlace::Finish, TEXT("Ranger Green"), TEXT("For the orchards."), 600, 0, FLinearColor(0.060f, 0.070f, 0.040f) },
			{ TEXT("FIN_GREY"), EPlace::Finish, TEXT("Wolf Grey"), TEXT("For rock and bad light."), 900, 1, FLinearColor(0.120f, 0.125f, 0.130f) },
			{ TEXT("FIN_ARID"), EPlace::Finish, TEXT("Arid Digital"), TEXT("Matched to the uniform."), 2200, 1, FLinearColor::White, TEXT("T_ZS_Camo_AOR1") },
			{ TEXT("FIN_WOODDIG"), EPlace::Finish, TEXT("Woodland Digital"), TEXT("Matched to the uniform."), 2200, 1, FLinearColor::White, TEXT("T_ZS_Camo_AOR2") },
			{ TEXT("FIN_MULTI"), EPlace::Finish, TEXT("Multi-Terrain"), TEXT("Dipped, not sprayed. The armourer took a week over it."), 2800, 2, FLinearColor::White, TEXT("T_ZS_Camo_MultiCam") },
			{ TEXT("FIN_TRI"), EPlace::Finish, TEXT("Desert Tricolour"), TEXT("Somebody's older brother carried one like it."), 2800, 2, FLinearColor::White, TEXT("T_ZS_Camo_DCU") },
			{ TEXT("FIN_WOOD"), EPlace::Finish, TEXT("Old School Woodland"), TEXT("Black, brown and two greens."), 2800, 2, FLinearColor::White, TEXT("T_ZS_Camo_M81") },
			{ TEXT("FIN_SNOW"), EPlace::Finish, TEXT("Winter Wash"), TEXT("Whitewash over black, half of it already gone."), 5000, 3, FLinearColor(0.50f, 0.50f, 0.48f), nullptr, 0.85f } };
		return P;
	}
	const FPart* FindPart(FName Id) { return Parts().FindByPredicate([Id](const FPart& X) { return Id == FName(X.Id); }); }

	const TCHAR* PlaceName(EPlace P)
	{
		static const TCHAR* N[] = { TEXT("OPTIC"), TEXT("MUZZLE"), TEXT("UNDERBARREL"), TEXT("LASER AND LIGHT"), TEXT("FINISH") };
		return N[FMath::Min<int32>(int32(P), UE_ARRAY_COUNT(N) - 1)];
	}

	static const TCHAR* Bare(EPlace P)
	{
		static const TCHAR* N[] = { TEXT("OPT_HOLO"), TEXT("MUZ_NONE"), TEXT("UB_NONE"), TEXT("LAS_NONE"), TEXT("FIN_NONE") };
		return N[int32(P)];
	}

	TArray<const FPart*> PartsFor(FName Gun, EPlace P)
	{
		TArray<const FPart*> Out;
		const FGun* G = FindGun(Gun);
		if (!G || !(G->Takes & (1 << uint8(P)))) { return Out; }
		for (const FPart& X : Parts())
		{
			const FName Id(X.Id);
			if (X.Place != P) { continue; }
			// (A bipod wants a long gun, a foregrip a short one; the little gun has no room for the long glass.)
			if (Id == TEXT("UB_VGRIP") && (Gun == TEXT("SF_DMR") || Gun == TEXT("SF_BOLT"))) { continue; }
			if (Gun == TEXT("SF_PDW") && (Id == TEXT("OPT_LPVO") || Id == TEXT("OPT_ELCAN"))) { continue; }
			if (Gun == TEXT("SF_SHOT") && Id == TEXT("OPT_LPVO")) { continue; }
			if (Gun == TEXT("SF_BOLT") && (Id == TEXT("OPT_HOLO") || Id == TEXT("OPT_MICRO"))) { continue; }
			Out.Add(&X);
		}
		return Out;
	}

	static const FZSSealState* StateOf(const UObject* W)
	{
		const UZSProfileSubsystem* P = W ? UZSProfileSubsystem::Get(W) : nullptr;
		const UZSSaveGame* Save = P ? P->GetSave() : nullptr;
		return Save ? &Save->Seal : nullptr;
	}

	bool OwnsGun(const FZSSealState& St, FName Gun) { const FGun* G = FindGun(Gun); return G && (G->Price == 0 || St.OwnedGuns.Contains(Gun)); }
	bool OwnsPart(const FZSSealState& St, const FPart& P)
	{
		return P.Price == 0 || St.OwnedParts.Contains(FName(P.Id));
	}

	static FName Key(FName Gun, EPlace P) { return FName(FString::Printf(TEXT("%s.%d"), *Gun.ToString(), int32(P))); }

	/** The armourer's own choice for this place. */
	static FName IssueOf(FName Gun, EPlace P)
	{
		const FGun* G = FindGun(Gun);
		if (!G || !(G->Takes & (1 << uint8(P)))) { return NAME_None; }
		TArray<FString> Each;
		FString(G->Issue).ParseIntoArray(Each, TEXT(","));
		for (const FString& E : Each) { if (const FPart* X = FindPart(FName(*E)); X && X->Place == P) { return FName(X->Id); } }
		if (P == EPlace::Optic && (Gun == TEXT("SF_SCAR") || Gun == TEXT("SF_BOLT"))) { return TEXT("OPT_LPVO"); }
		return Bare(P);
	}

	FName On(const FZSSealState* St, FName Gun, EPlace P)
	{
		const FName Def = IssueOf(Gun, P);
		if (!St || Def.IsNone()) { return Def; }
		const FName* Is = P == EPlace::Finish ? St->GunFinish.Find(Gun) : St->GunPart.Find(Key(Gun, P));
		if (!Is) { return Def; }
		const TArray<const FPart*> Can = PartsFor(Gun, P);
		return Can.ContainsByPredicate([Is](const FPart* X) { return *Is == FName(X->Id); }) ? *Is : Def;
	}

	void Put(FZSSealState& St, FName Gun, EPlace P, FName Part)
	{
		if (P == EPlace::Finish) { St.GunFinish.Add(Gun, Part); }
		else { St.GunPart.Add(Key(Gun, P), Part); }
	}

	TArray<FName> FittedWith(const UObject* World, FName Gun, EPlace Try, FName Part)
	{
		TArray<FName> Out;
		const FGun* G = FindGun(Gun);
		if (!G) { return Out; }
		const FZSSealState* St = StateOf(World);
		// (What is moulded on is on, whatever the places say.)
		TArray<FString> Each;
		FString(G->Issue).ParseIntoArray(Each, TEXT(","));
		for (const FString& E : Each) { if (const FPart* X = FindPart(FName(*E)); X && !(G->Takes & (1 << uint8(X->Place)))) { Out.Add(FName(X->Id)); } }
		for (int32 i = 0; i < int32(EPlace::Num); ++i)
		{
			const EPlace P = static_cast<EPlace>(i);
			if (!(G->Takes & (1 << i))) { continue; }
			const FName Is = P == Try ? Part : On(St, Gun, P);
			if (Is.IsNone() || Is.ToString().EndsWith(TEXT("_NONE"))) { continue; }
			Out.Add(Is);
			if (Is == TEXT("MUZ_CAN")) { Out.Add(TEXT("MUZ_SUPPRESSOR")); }      // (it is one: the look alone is its own)
		}
		return Out;
	}
	TArray<FName> Fitted(const UObject* World, FName Gun) { return FittedWith(World, Gun, EPlace::Num, NAME_None); }

	FName Primary(const UObject* World)
	{
		const FZSSealState* St = StateOf(World);
		const FGun* G = St ? FindGun(St->Primary) : nullptr;
		return G && !G->bSidearm && OwnsGun(*St, St->Primary) ? St->Primary : FName(TEXT("SF_CQB"));
	}
	FName Sidearm(const UObject* World)
	{
		const FZSSealState* St = StateOf(World);
		const FGun* G = St ? FindGun(St->Sidearm) : nullptr;
		return G && G->bSidearm && OwnsGun(*St, St->Sidearm) ? St->Sidearm : FName(TEXT("SF_PISTOL"));
	}

	void Paint(const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, const TArray<TObjectPtr<UStaticMeshComponent>>& Not, const TArray<FName>& Attachments, UObject* Outer)
	{
		const FPart* Fin = nullptr;
		for (const FName A : Attachments) { if (const FPart* X = FindPart(A); X && X->Place == EPlace::Finish && X->Colour.A > 0.f) { Fin = X; } }
		if (!Fin) { return; }
		int32 Done = 0;
		UTexture* Cloth = Fin->Texture ? LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Kit/Camo/%s.%s"), Fin->Texture, Fin->Texture), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		for (UStaticMeshComponent* C : Meshes)
		{
			if (!C || Not.Contains(C)) { continue; }
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				UMaterialInterface* Own = C->GetMaterial(i);
				if (!Own || !Own->GetPathName().Contains(TEXT("/Weapons/Collection/SF"))) { continue; }
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Own, Outer);
				D->SetScalarParameterValue(TEXT("Paint"), 1.f);
				D->SetScalarParameterValue(TEXT("PaintWear"), Fin->Wear);
				D->SetScalarParameterValue(TEXT("PaintCamoOn"), Cloth ? 1.f : 0.f);
				D->SetVectorParameterValue(TEXT("PaintColour"), Fin->Colour);
				if (Cloth) { D->SetTextureParameterValue(TEXT("Camo"), Cloth); }
				C->SetMaterial(i, D);
				++Done;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("Armoury: %s on %d of %d pieces, first material %s."), Fin->Id, Done, Meshes.Num(), Meshes.Num() > 0 && Meshes[0] && Meshes[0]->GetMaterial(0) ? *Meshes[0]->GetMaterial(0)->GetPathName() : TEXT("none"));
	}
}
