#include "Seal/ZSSealProgress.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "Seal/ZSSealGuns.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Zombieshooter.h"

namespace ZSSealProgress
{
	int32 GunLevel(FName Gun)
	{
		static const TMap<FName, int32> L = {
			{ TEXT("SF_AKS"), 3 }, { TEXT("SF_COMPACT"), 3 }, { TEXT("SF_SPR"), 4 }, { TEXT("SF_LONG"), 5 }, { TEXT("SF_SMG"), 7 }, { TEXT("SF_PDW"), 10 }, { TEXT("SF_P45"), 12 },
			{ TEXT("SF_SCAR"), 14 }, { TEXT("SF_SHOT"), 17 }, { TEXT("SF_DMR"), 20 }, { TEXT("SF_416"), 24 }, { TEXT("SF_P1911"), 28 }, { TEXT("SF_BLK"), 32 }, { TEXT("SF_AUTO"), 37 },
			{ TEXT("SF_AR10"), 42 }, { TEXT("SF_LMG"), 47 }, { TEXT("SF_EBR"), 53 }, { TEXT("SF_BOLT"), 59 }, { TEXT("SF_MG60"), 66 }, { TEXT("SF_MK48"), 74 }, { TEXT("SF_FIFTY"), 85 } };
		return L.Contains(Gun) ? L[Gun] : 1;
	}

	/** By how good it is, and within that by what it costs: the first things in a few missions, the last near the top. */
	static int32 ByPrice(int32 Price, uint8 Tier, FName Id)
	{
		if (Price <= 0) { return 1; }
		// (So that two things of one price do not all open on the same day.)
		const int32 Apart = int32(GetTypeHash(Id.ToString().ToUpper()) % 5) - 2;
		float L = 1.f;
		switch (Tier)
		{
		case 0: L = FMath::GetMappedRangeValueClamped(FVector2f(300.f, 2000.f), FVector2f(2.f, 20.f), float(Price)); break;
		case 1: L = FMath::GetMappedRangeValueClamped(FVector2f(900.f, 3900.f), FVector2f(12.f, 42.f), float(Price)); break;
		case 2: L = FMath::GetMappedRangeValueClamped(FVector2f(1700.f, 6300.f), FVector2f(38.f, 74.f), float(Price)); break;
		default: L = FMath::GetMappedRangeValueClamped(FVector2f(5000.f, 12000.f), FVector2f(70.f, 97.f), float(Price)); break;
		}
		return FMath::Clamp(FMath::RoundToInt32(L) + (Tier == 0 ? FMath::Max(Apart, 0) : Apart), 2, 99);
	}
	int32 KitLevel(const ZSSealKit::FItem& I)
	{
		// (The black suits open all the way up the ladder, the first at once: one mission needs them from the start.)
		static const TMap<FName, int32> Night = {
			{ TEXT("FEET_NIGHT_WET"), 2 }, { TEXT("HANDS_NIGHT_WET"), 2 }, { TEXT("LEGS_NIGHT_WET"), 3 }, { TEXT("TOP_NIGHT_WET"), 4 }, { TEXT("NECK_NIGHT_HOOD"), 5 }, { TEXT("EYES_NIGHT_DIVE"), 6 },
			{ TEXT("PACK_NIGHT_FINS"), 9 }, { TEXT("FEET_NIGHT_DRY"), 12 }, { TEXT("HANDS_NIGHT_DRY"), 13 }, { TEXT("LEGS_NIGHT_DRY"), 15 }, { TEXT("TOP_NIGHT_DRY"), 17 }, { TEXT("PACK_NIGHT_DRY"), 19 },
			{ TEXT("PC_NIGHT_SLIM"), 24 }, { TEXT("FEET_NIGHT_STEALTH"), 27 }, { TEXT("HANDS_NIGHT_STEALTH"), 29 }, { TEXT("LEGS_NIGHT_STEALTH"), 32 }, { TEXT("TOP_NIGHT_STEALTH"), 35 }, { TEXT("HELM_NIGHT_RAID"), 40 },
			{ TEXT("PC_NIGHT_REBREATHER"), 46 }, { TEXT("NECK_NIGHT_FULL"), 52 }, { TEXT("FEET_NIGHT_ARMOR"), 56 }, { TEXT("HANDS_NIGHT_ARMOR"), 60 }, { TEXT("LEGS_NIGHT_ARMOR"), 65 }, { TEXT("TOP_NIGHT_ARMOR"), 70 } };
		if (const int32* N = Night.Find(FName(I.Id))) { return *N; }
		return I.Slot == ZSSealKit::ESlot::Face ? 1 : ByPrice(I.Price, I.Tier, I.Id);
	}
	int32 DyeLevel(const ZSSealKit::FDye& D) { return ByPrice(D.Price, D.Tier, D.Id); }

	int32 PartLevel(FName Part)
	{
		static const TMap<FName, int32> L = {
			{ TEXT("OPT_MICRO"), 2 }, { TEXT("UB_STOP"), 2 }, { TEXT("MUZ_PRONG"), 3 }, { TEXT("LAS_MINI"), 3 }, { TEXT("UB_STUBBY"), 4 }, { TEXT("LAS_LIGHT"), 4 }, { TEXT("OPT_REFLEX"), 5 },
			{ TEXT("UB_VGRIP"), 6 }, { TEXT("MUZ_SHORT"), 7 }, { TEXT("OPT_TUBE"), 7 }, { TEXT("UB_ANGLED"), 8 }, { TEXT("LAS_LASER"), 9 }, { TEXT("OPT_PRISM"), 10 }, { TEXT("MUZ_BRAKE"), 11 },
			{ TEXT("UB_BIPOD"), 12 }, { TEXT("LAS_BIG"), 13 }, { TEXT("OPT_HYBRID"), 14 }, { TEXT("MUZ_CAN"), 16 }, { TEXT("OPT_ELCAN"), 17 }, { TEXT("UB_POD"), 18 }, { TEXT("LAS_COMBO"), 19 },
			{ TEXT("OPT_LPVO"), 20 }, { TEXT("LAS_DUAL"), 23 }, { TEXT("OPT_PIGGY"), 25 }, { TEXT("OPT_TEN"), 28 } };
		return L.Contains(Part) ? L[Part] : 1;
	}

	int32 Stock(const FZSSealState& St, FName Id) { return St.Stock.FindRef(Id); }
	void Add(FZSSealState& St, FName Id, int32 Count)
	{
		if (Id.IsNone() || Count <= 0) { return; }
		int32& N = St.Stock.FindOrAdd(Id);
		N = FMath::Clamp(N + Count, 0, 99);
		if (!ZSSealGuns::FindPart(Id)) { St.Known.AddUnique(Id); }      // (an attachment is opened by each gun's own level)
	}
	bool Knows(const FZSSealState& St, FName Id) { return St.Known.Contains(Id); }

	static constexpr int32 RulesNow = 11, EachKept = 3;

	void CarryOver(FZSSealState& St, int32 Level)
	{
		if (St.Rules >= RulesNow) { return; }
		St.Rules = RulesNow;
		int32 Things = 0;
		auto Keep = [&St, &Things](FName Id) { if (Stock(St, Id) < EachKept) { Add(St, Id, EachKept - Stock(St, Id)); St.Known.AddUnique(Id); ++Things; } };
		for (const FName G : St.OwnedGuns) { if (ZSSealGuns::FindGun(G)) { Keep(G); } }
		for (const FName P : St.OwnedParts) { if (const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(P); X && X->Place != ZSSealGuns::EPlace::Finish) { Keep(P); } }
		for (const FName K : St.OwnedKit) { if (ZSSealKit::Find(K)) { Keep(K); } }
		UE_LOG(LogZS, Log, TEXT("Seal: progress carried over to the new rules: level %d kept, %d things in the store room, %d of each."), Level, Things, EachKept);
	}

	TArray<FLoss> TakeLosses(FZSSealState& St, const TArray<FZSInventoryWeapon>& Guns, const ZSSealKit::FKit& Kit)
	{
		TArray<FLoss> Out;
		TSet<FName> Seen;
		auto Take = [&](FName Id, const FString& Name, int32 Price)
		{
			if (Price <= 0 || Seen.Contains(Id)) { return; }
			Seen.Add(Id);
			int32* N = St.Stock.Find(Id);
			if (!N || *N <= 0) { return; }
			--*N;
			FLoss& L = Out.AddDefaulted_GetRef();
			L.Name = Name.ToUpper(); L.Price = Price; L.Left = *N;
		};
		for (const FZSInventoryWeapon& W : Guns)
		{
			const ZSSealGuns::FGun* G = ZSSealGuns::FindGun(W.ItemId);
			if (!G) { continue; }
			const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId);
			Take(W.ItemId, E ? E->DisplayName.ToString() : W.ItemId.ToString(), G->Price);
			for (const FName A : W.Attachments)
			{
				const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(A);
				if (!X || X->Place == ZSSealGuns::EPlace::Finish || ZSSealGuns::CameWith(W.ItemId, X->Place, A)) { continue; }      // (the paint is his; what came on the gun went with the gun)
				Take(A, X->Name, X->Price);
			}
		}
		for (int32 i = 1; i < ZSSealKit::Slots; ++i)
		{
			if (const ZSSealKit::FItem* I = ZSSealKit::Find(Kit.Item[i])) { Take(I->Id, I->Name, I->Price); }
		}
		Out.StableSort([](const FLoss& A, const FLoss& B) { return A.Price > B.Price; });
		FString All;
		for (const FLoss& L : Out) { All += FString::Printf(TEXT("%s (%d left) "), *L.Name, L.Left); }
		UE_LOG(LogZS, Log, TEXT("Seal: lost with the mission: %s"), Out.Num() ? *All : TEXT("nothing he paid for"));
		return Out;
	}

	int32 Short(const FZSSealState& St, TArray<FName>& Ids)
	{
		Ids.Reset();
		int32 Cost = 0;
		auto Want = [&](FName Id, int32 Price) { if (Price > 0 && !Ids.Contains(Id) && Stock(St, Id) <= 0) { Ids.Add(Id); Cost += Price; } };
		for (const bool bSide : { false, true })
		{
			const FName Gun = bSide ? St.Sidearm : St.Primary;
			const ZSSealGuns::FGun* G = ZSSealGuns::FindGun(Gun);
			if (!G) { continue; }
			Want(Gun, G->Price);
			for (int32 i = 0; i < int32(ZSSealGuns::EPlace::Finish); ++i)
			{
				const ZSSealGuns::EPlace P = static_cast<ZSSealGuns::EPlace>(i);
				const FName Is = ZSSealGuns::Chosen(St, Gun, P);
				const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(Is);
				if (X && !ZSSealGuns::CameWith(Gun, P, Is)) { Want(Is, X->Price); }
			}
		}
		for (const TPair<FName, FName>& K : St.KitItem) { if (const ZSSealKit::FItem* I = ZSSealKit::Find(K.Value)) { Want(K.Value, I->Price); } }
		for (const TPair<FName, FName>& K : St.NightItem) { if (const ZSSealKit::FItem* I = ZSSealKit::Find(K.Value)) { Want(K.Value, I->Price); } }
		return Cost;
	}

	float Multiplier(int32 Prestige) { return 1.f + 0.1f * FMath::Clamp(Prestige, 0, UZSProfileSubsystem::MaxPrestige); }

	/** Everything that opens by level, once. */
	struct FOpening { int32 Level; int32 Price; FString Name; };
	static const TArray<FOpening>& Openings()
	{
		static const TArray<FOpening> All = []()
		{
			TArray<FOpening> A;
			for (const ZSSealGuns::FGun& G : ZSSealGuns::Guns())
			{
				const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(G.Id);
				// (A gun is worth saying before a hat of any price.)
				if (G.Price > 0 && E) { A.Add({ GunLevel(G.Id), G.Price + 100000, E->DisplayName.ToString().ToUpper() }); }
			}
			for (const ZSSealKit::FItem& I : ZSSealKit::Items()) { if (I.Price > 0 && I.Slot != ZSSealKit::ESlot::Face) { A.Add({ KitLevel(I), I.Price, FString(I.Name).ToUpper() }); } }
			for (const ZSSealKit::FDye& D : ZSSealKit::Dyes(ZSSealKit::EDye::Cloth)) { if (D.Price > 0) { A.Add({ DyeLevel(D), D.Price, FString(D.Name).ToUpper() + TEXT(" CLOTH") }); } }
			A.Sort([](const FOpening& X, const FOpening& Y) { return X.Level != Y.Level ? X.Level < Y.Level : X.Price > Y.Price; });
			return A;
		}();
		return All;
	}
	TArray<FString> OpensAt(int32 Level)
	{
		TArray<FString> Out;
		for (const FOpening& O : Openings()) { if (O.Level == Level) { Out.Add(O.Name); } }
		return Out;
	}
	int32 NextOpening(int32 Level, FString& Name)
	{
		for (const FOpening& O : Openings()) { if (O.Level > Level) { Name = O.Name; return O.Level; } }
		return 0;
	}
	int32 NextPart(FName Gun, int32 Level, FString& Name)
	{
		int32 Best = 0;
		for (int32 i = 0; i < int32(ZSSealGuns::EPlace::Finish); ++i)
		{
			const ZSSealGuns::EPlace P = static_cast<ZSSealGuns::EPlace>(i);
			for (const ZSSealGuns::FPart* X : ZSSealGuns::PartsFor(Gun, P))
			{
				const int32 L = PartLevel(X->Id);
				if (L <= Level || X->Price <= 0 || ZSSealGuns::CameWith(Gun, P, X->Id) || (Best > 0 && L >= Best)) { continue; }
				Best = L; Name = FString(X->Name).ToUpper();
			}
		}
		return Best;
	}

	const TArray<FBadge>& Badges()
	{
		static const TArray<FBadge> B = {
			{ TEXT("First Light"), TEXT("He went round once, and went again.") },
			{ TEXT("Low Tide"), TEXT("Out of the water, and nobody saw it happen.") },
			{ TEXT("Broken Anchor"), TEXT("It held until it did not. He went on without it.") },
			{ TEXT("Night Heron"), TEXT("Stands still longer than anything else alive.") },
			{ TEXT("Cold Iron"), TEXT("Four times through, and not a mark on him that shows.") },
			{ TEXT("Crossed Oars"), TEXT("Everything worth doing was done by rowing there.") },
			{ TEXT("Kestrel"), TEXT("Hangs in the wind, and then it does not.") },
			{ TEXT("Black Water"), TEXT("He knows what is under it. He goes in anyway.") },
			{ TEXT("Long Watch"), TEXT("Somebody has to be awake.") },
			{ TEXT("Silver Wake"), TEXT("Ten times. They tell the new men about him.") },
			{ TEXT("Trident Fang"), TEXT("Three points, and every one of them has been used.") },
			{ TEXT("Storm Petrel"), TEXT("The bird that comes before bad weather.") },
			{ TEXT("Iron Tide"), TEXT("It comes in twice a day, and it does not stop for walls.") },
			{ TEXT("Dead Reckoning"), TEXT("No stars, no lights, and he was forty meters out.") },
			{ TEXT("Grey Wolf"), TEXT("The others watch where he puts his feet.") },
			{ TEXT("Sea Serpent"), TEXT("Old charts had it in the corner. They were right.") },
			{ TEXT("Burning Compass"), TEXT("He has run out of places to be sent.") },
			{ TEXT("Gold Leviathan"), TEXT("Very large, very deep, seldom seen.") },
			{ TEXT("Reaper's Lantern"), TEXT("Nineteen. He leaves it lit for whoever comes next.") },
			{ TEXT("The Last Frogman"), TEXT("Twenty times to the top. There is nothing above this.") } };
		return B;
	}
	FString BadgePicture(int32 Rank) { return FString::Printf(TEXT("/Game/ZS_Imported/Seal/UI/T_SealBadge_%02d.T_SealBadge_%02d"), Rank, Rank); }
}
