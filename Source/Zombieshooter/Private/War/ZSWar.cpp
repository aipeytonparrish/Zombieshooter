#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarProgress.h"
#include "Core/ZSCharacterCatalog.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSSaveGame.h"
#include "Profile/ZSProfileTypes.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarZSWar(TEXT("zs.War"), 1,
	TEXT("1947 (the default): the front end, PLAY and the mission are the futuristic Second World War's. 0 = the SEAL game's menus and mission. Read when the menu opens."));
// (20 December: zs.War.TakeRate - 0.6% a kill, 12% a win - is gone. A mission now moves the map by a fixed step either
// way, and the kills go into the soldier's experience instead.)
static TAutoConsoleVariable<float> CVarZSWarWinTake(TEXT("zs.War.WinTake"), 30.f,
	TEXT("1947: a mission won in an enemy territory takes this much (percent) off the enemy's strength there. At 0 the territory is yours, at 100%."));
static TAutoConsoleVariable<float> CVarZSWarLossGive(TEXT("zs.War.LossGive"), 30.f,
	TEXT("1947: a mission lost in an enemy territory (going down, or walking away) gives the enemy this much (percent) back there, up to 100. Lost where they already stood at 100%, they strike one of yours instead (zs.War.LossStrike)."));

namespace ZSWar
{
	bool IsOn()
	{
		return CVarZSWar.GetValueOnGameThread() != 0;
	}

	EZSWarSide Enemy(EZSWarSide Side)
	{
		return Side == EZSWarSide::Reich ? EZSWarSide::US : EZSWarSide::Reich;
	}

	FString SideName(EZSWarSide Side)
	{
		return Side == EZSWarSide::Reich ? TEXT("THE REICH") : TEXT("UNITED STATES");
	}

	FString ArmyName(EZSWarSide Side)
	{
		return Side == EZSWarSide::Reich ? TEXT("the Reich's Second Wave") : TEXT("the US Vanguard");
	}

	FLinearColor SideColor(EZSWarSide Side)
	{
		return Side == EZSWarSide::Reich ? FLinearColor(0.86f, 0.16f, 0.12f) : FLinearColor(0.18f, 0.48f, 1.f);
	}

	FLinearColor BoltColor(EZSWarSide Side)
	{
		return Side == EZSWarSide::Reich ? FLinearColor(1.f, 0.07f, 0.03f) : FLinearColor(0.06f, 0.36f, 1.f);
	}

	int32 BodyFor(EZSWarSide Side, int32 Tier)
	{
		// Round 4 (the owner): the Reich's soldiers are men - the Grenadier with a machine forearm, the Converted with half
		// a steel face, the Iron Guard in plate - and only tier 4, the Machine Knight, is the big cyborg.
		Tier = FMath::Clamp(Tier, 1, MaxTier);
		if (Side == EZSWarSide::Reich)
		{
			return Tier >= 4 ? ZSCharacterCatalog::WarReichBody : ZSCharacterCatalog::WarReichMenBody + Tier - 1;
		}
		return ZSCharacterCatalog::WarUSBody + Tier - 1;
	}

	float ToughnessFor(int32 Tier)
	{
		// (Times zs.Raid.EnemyHealth, 64: a grenadier two of your rounds, a converted three, an iron guard four or five, a
		// machine knight ten. Round 4: the knight was 2.4, the same model as the rest.)
		static const float T[] = { 1.f, 1.4f, 2.f, 4.f };
		return T[FMath::Clamp(Tier, 1, MaxTier) - 1];
	}

	float ScaleFor(EZSWarSide Side, int32 Tier)
	{
		// (Each tier is its own model at its own height; the Machine Knight, already the biggest, a little bigger still.)
		return Side == EZSWarSide::Reich && Tier >= MaxTier ? 1.07f : 1.f;
	}

	static TAutoConsoleVariable<FString> CVarZSWarReichMix(TEXT("zs.War.ReichMix"), TEXT("55 30 12 4"),
		TEXT("1947, round 4: the Reich's soldiers by tier, as weights - Grenadier (a man with a machine forearm), Converted (half his face steel), Iron Guard (plate), Machine Knight (the big cyborg). Where they hold weakly, tiers 3 and 4 thin out. Read as each one spawns."));
	static TAutoConsoleVariable<FString> CVarZSWarAllyMix(TEXT("zs.War.AllyMix"), TEXT("50 30 15 5"),
		TEXT("1947, round 4: the US infantry fighting beside you, by tier, as weights - Rifleman, Veteran, Heavy Infantry, Cyber Commando."));
	static TAutoConsoleVariable<int32> CVarZSWarKnightsMax(TEXT("zs.War.KnightsMax"), 4,
		TEXT("1947, round 4: the most Machine Knights (the big cyborg, tier 4) the Reich sends into one mission; past it, an Iron Guard comes instead."));
	static TAutoConsoleVariable<FString> CVarZSWarTierDamage(TEXT("zs.War.TierDamage"), TEXT("1 1.1 1.25 1.6"),
		TEXT("1947, round 4: how hard each tier of theirs hits you, times zs.Raid.EnemyDamage (26)."));
	static TAutoConsoleVariable<float> CVarZSWarMixJitter(TEXT("zs.War.MixJitter"), 0.9f,
		TEXT("1947, round 4: how loosely a mission keeps to the mix. Each soldier is the tier most behind its share so far, plus a random 0..this: 0 = a fixed pattern, 0.9 = each tier within about one man of its share (a garrison of 38 is not 47 % tier 2), larger = looser."));

	static void ReadWeights(const FString& S, float (&W)[MaxTier], const float (&Def)[MaxTier])
	{
		TArray<FString> P;
		S.ParseIntoArray(P, TEXT(" "));
		for (int32 i = 0; i < MaxTier; ++i)
		{
			W[i] = P.IsValidIndex(i) ? FMath::Max(0.f, FCString::Atof(*P[i])) : Def[i];
		}
	}

	static float TierWeights(EZSWarSide Side, float Hold, float (&W)[MaxTier])
	{
		static const float ReichDef[MaxTier] = { 55.f, 30.f, 12.f, 4.f };
		static const float AllyDef[MaxTier] = { 50.f, 30.f, 15.f, 5.f };
		const bool bReich = Side == EZSWarSide::Reich;
		ReadWeights(bReich ? CVarZSWarReichMix.GetValueOnGameThread() : CVarZSWarAllyMix.GetValueOnGameThread(), W, bReich ? ReichDef : AllyDef);
		if (bReich)
		{
			// (Where they hold weakly, fewer of the plated ones: at 0% half as many as at 100%.)
			const float Plate = 0.5f + 0.5f * FMath::Clamp(Hold, 0.f, 1.f);
			W[2] *= Plate;
			W[3] *= Plate;
		}
		const float Sum = W[0] + W[1] + W[2] + W[3];
		return Sum;
	}

	int32 PickTierEven(EZSWarSide Side, FRandomStream& Rng, float Hold, const int32 (&Sent)[MaxTier + 1], int32 TopTier)
	{
		float W[MaxTier];
		TierWeights(Side, Hold, W);
		// (A tier at its cap - the machine knights - is out of the count: its share would only grow and win every pick.)
		TopTier = FMath::Clamp(TopTier, 1, MaxTier);
		float Sum = 0.f;
		int32 N = 0;
		for (int32 i = 0; i < MaxTier; ++i)
		{
			if (i >= TopTier) { W[i] = 0.f; continue; }
			Sum += W[i];
			N += Sent[i + 1];
		}
		if (Sum <= 0.f)
		{
			return 1;
		}
		const float Jitter = FMath::Clamp(CVarZSWarMixJitter.GetValueOnGameThread(), 0.f, 10.f);
		int32 Tier = 1;
		float Best = -1.e9f;
		for (int32 i = 0; i < MaxTier; ++i)
		{
			if (W[i] <= 0.f)
			{
				continue;
			}
			// (How far behind its share this tier is, with the next man counted in; a little luck on top.)
			const float Due = W[i] / Sum * float(N + 1) - float(Sent[i + 1]) + Rng.FRand() * Jitter;
			if (Due > Best)
			{
				Best = Due;
				Tier = i + 1;
			}
		}
		return Tier;
	}

	int32 PickTier(EZSWarSide Side, FRandomStream& Rng, float Hold)
	{
		float W[MaxTier];
		const float Sum = TierWeights(Side, Hold, W);
		if (Sum <= 0.f)
		{
			return 1;
		}
		float R = Rng.FRand() * Sum;
		for (int32 i = 0; i < MaxTier; ++i)
		{
			if (R < W[i]) { return i + 1; }
			R -= W[i];
		}
		return 1;
	}

	int32 PickRole(EZSWarSide Side, int32 Tier, FRandomStream& Rng)
	{
		const float R = Rng.FRand();
		switch (FMath::Clamp(Tier, 1, MaxTier))
		{
		case 1: return R < 0.7f ? 0 : 1;                               // rifle, or the machine pistol
		case 2: return R < 0.5f ? 0 : (R < 0.9f ? 1 : 2);
		case 3: return Side == EZSWarSide::Reich ? (R < 0.6f ? 2 : 1) : (R < 0.5f ? 2 : 0);   // (the plate carries the guns that need a man's back)
		default: return 2;                                               // the machine gun
		}
	}

	float DamageFor(int32 Tier)
	{
		float W[MaxTier];
		static const float Def[MaxTier] = { 1.f, 1.1f, 1.25f, 1.6f };
		ReadWeights(CVarZSWarTierDamage.GetValueOnGameThread(), W, Def);
		return FMath::Max(0.1f, W[FMath::Clamp(Tier, 1, MaxTier) - 1]);
	}

	float HitChanceFor(bool bTheirs, int32 Tier)
	{
		// (At 15 m. Theirs: a grenadier fresh from the line is no marksman, the knight's optics are. Ours: the infantry beside
		// you, steadier than theirs and short of your own squad, 0.5.)
		const int32 T = FMath::Clamp(Tier, 1, MaxTier) - 1;
		return bTheirs ? 0.30f + 0.035f * T : 0.36f + 0.03f * T;
	}

	int32 KnightsMax()
	{
		return FMath::Max(0, CVarZSWarKnightsMax.GetValueOnGameThread());
	}

	FString TierName(EZSWarSide Side, int32 Tier)
	{
		static const TCHAR* US[] = { TEXT("Rifleman"), TEXT("Veteran"), TEXT("Heavy Infantry"), TEXT("Cyber Commando") };
		static const TCHAR* DE[] = { TEXT("Grenadier"), TEXT("Converted"), TEXT("Iron Guard"), TEXT("Machine Knight") };
		const int32 I = FMath::Clamp(Tier, 1, MaxTier) - 1;
		return Side == EZSWarSide::Reich ? DE[I] : US[I];
	}

	int32 TierCost(int32 Tier)
	{
		static const int32 C[] = { 0, 3, 6, 10 };
		return C[FMath::Clamp(Tier, 1, MaxTier) - 1];
	}

	FName GunFor(EZSWarSide Side, int32 Role)
	{
		static const FName US[] = { TEXT("WW_GARAND"), TEXT("WW_THOMPSON"), TEXT("WW_BAR") };
		static const FName DE[] = { TEXT("WW_G41"), TEXT("WW_MP40"), TEXT("WW_MG42") };
		const int32 I = FMath::Clamp(Role, 0, 2);
		return Side == EZSWarSide::Reich ? DE[I] : US[I];
	}

	TArray<FName> GunsOf(EZSWarSide Side)
	{
		return { GunFor(Side, 0), GunFor(Side, 1), GunFor(Side, 2) };
	}

	EZSWarSide GunSide(FName ItemId)
	{
		if (ItemId.IsNone())
		{
			return EZSWarSide::None;
		}
		// (The captured G41 the US refitted with a blue magnifier fires blue.)
		static const FName Blue[] = { TEXT("WW_GARAND"), TEXT("WW_THOMPSON"), TEXT("WW_BAR"), TEXT("WW_G41B") };
		static const FName Red[] = { TEXT("WW_G41"), TEXT("WW_MP40"), TEXT("WW_MG42") };
		for (const FName& N : Blue) { if (N == ItemId) { return EZSWarSide::US; } }
		for (const FName& N : Red) { if (N == ItemId) { return EZSWarSide::Reich; } }
		return EZSWarSide::None;
	}

	FLinearColor GunBolt(FName ItemId, EZSWarSide Fallback)
	{
		const EZSWarSide Make = GunSide(ItemId);
		return BoltColor(Make != EZSWarSide::None ? Make : (Fallback != EZSWarSide::None ? Fallback : EZSWarSide::US));
	}

	FString LeaderName(EZSWarSide Side) { return Side == EZSWarSide::Reich ? TEXT("WOLF ONE") : TEXT("VANGUARD ONE"); }
	FString SquadName(EZSWarSide Side) { return Side == EZSWarSide::Reich ? TEXT("WOLF") : TEXT("VANGUARD"); }
	FString HQName(EZSWarSide Side) { return Side == EZSWarSide::Reich ? TEXT("FORGE") : TEXT("BEACON"); }

	const TCHAR* MateName(EZSWarSide Side, int32 Index)
	{
		static const TCHAR* US[] = { TEXT("Reyes"), TEXT("Kowalski"), TEXT("Doyle") };
		static const TCHAR* DE[] = { TEXT("Brandt"), TEXT("Vogel"), TEXT("Keller") };
		const int32 I = FMath::Clamp(Index, 0, 2);
		return Side == EZSWarSide::Reich ? DE[I] : US[I];
	}

	// ---- The war map ----------------------------------------------------------------------------------------------

	const TArray<FTerritory>& Territories()
	{
		using S = EZSWarSide;
		static const TArray<FTerritory> T = {
			// France: the United States' foothold, and the Reich's first conquests in the east of it.
			{ TEXT("Normandy"), TEXT("Normandy"), TEXT("FRANCE"), 49.18, -0.37, S::US },
			{ TEXT("Paris"), TEXT("Paris"), TEXT("FRANCE"), 48.86, 2.35, S::US },
			{ TEXT("Champagne"), TEXT("Champagne"), TEXT("FRANCE"), 49.25, 4.03, S::US },
			{ TEXT("Burgundy"), TEXT("Burgundy"), TEXT("FRANCE"), 47.32, 4.83, S::US },
			{ TEXT("Lorraine"), TEXT("Lorraine"), TEXT("FRANCE"), 48.95, 6.18, S::Reich },
			{ TEXT("Alsace"), TEXT("Alsace"), TEXT("FRANCE"), 48.35, 7.55, S::Reich },
			// The Low Countries and the north.
			{ TEXT("Flanders"), TEXT("Flanders"), TEXT("BELGIUM"), 51.05, 3.72, S::Reich },
			{ TEXT("Ardennes"), TEXT("Ardennes"), TEXT("BELGIUM"), 50.15, 5.55, S::Reich },
			{ TEXT("Luxembourg"), TEXT("Luxembourg"), TEXT("LUXEMBOURG"), 49.61, 6.13, S::Reich },
			{ TEXT("Holland"), TEXT("Holland"), TEXT("NETHERLANDS"), 52.10, 5.20, S::Reich },
			{ TEXT("Jutland"), TEXT("Jutland"), TEXT("DENMARK"), 56.00, 9.20, S::Reich },
			// Germany.
			{ TEXT("Saarland"), TEXT("Saarland"), TEXT("GERMANY"), 49.35, 6.95, S::Reich },
			{ TEXT("Rhineland"), TEXT("Rhineland"), TEXT("GERMANY"), 50.40, 7.30, S::Reich },
			{ TEXT("Ruhr"), TEXT("Ruhr"), TEXT("GERMANY"), 51.45, 7.25, S::Reich },
			{ TEXT("Baden"), TEXT("Baden"), TEXT("GERMANY"), 48.40, 8.55, S::Reich },
			{ TEXT("Hesse"), TEXT("Hesse"), TEXT("GERMANY"), 50.65, 9.10, S::Reich },
			{ TEXT("LowerSaxony"), TEXT("Lower Saxony"), TEXT("GERMANY"), 52.60, 9.40, S::Reich },
			{ TEXT("Hamburg"), TEXT("Hamburg"), TEXT("GERMANY"), 53.55, 10.00, S::Reich },
			{ TEXT("Thuringia"), TEXT("Thuringia"), TEXT("GERMANY"), 50.90, 11.10, S::Reich },
			{ TEXT("Bavaria"), TEXT("Bavaria"), TEXT("GERMANY"), 48.70, 11.60, S::Reich },
			{ TEXT("Saxony"), TEXT("Saxony"), TEXT("GERMANY"), 51.05, 13.40, S::Reich },
			{ TEXT("Berlin"), TEXT("Berlin"), TEXT("GERMANY"), 52.52, 13.40, S::Reich, true },
			// East and south.
			{ TEXT("Bohemia"), TEXT("Bohemia"), TEXT("CZECHOSLOVAKIA"), 49.85, 14.40, S::Reich },
			{ TEXT("Silesia"), TEXT("Silesia"), TEXT("POLAND"), 51.10, 17.00, S::Reich },
			{ TEXT("Tyrol"), TEXT("Tyrol"), TEXT("AUSTRIA"), 47.27, 11.40, S::Reich },
			{ TEXT("Vienna"), TEXT("Vienna"), TEXT("AUSTRIA"), 48.21, 16.37, S::Reich },
		};
		return T;
	}

	const FTerritory* FindTerritory(FName Id)
	{
		for (const FTerritory& T : Territories())
		{
			if (T.Id == Id) { return &T; }
		}
		return nullptr;
	}

	const TArray<TPair<FName, FName>>& Borders()
	{
		static TArray<TPair<FName, FName>> B;
		if (B.Num() == 0)
		{
			static const TCHAR* Pairs[][2] = {
				{ TEXT("Normandy"), TEXT("Paris") }, { TEXT("Paris"), TEXT("Champagne") }, { TEXT("Paris"), TEXT("Flanders") }, { TEXT("Paris"), TEXT("Burgundy") },
				{ TEXT("Champagne"), TEXT("Lorraine") }, { TEXT("Champagne"), TEXT("Ardennes") }, { TEXT("Champagne"), TEXT("Burgundy") }, { TEXT("Champagne"), TEXT("Flanders") },
				{ TEXT("Burgundy"), TEXT("Alsace") }, { TEXT("Burgundy"), TEXT("Lorraine") }, { TEXT("Lorraine"), TEXT("Alsace") }, { TEXT("Lorraine"), TEXT("Luxembourg") },
				{ TEXT("Lorraine"), TEXT("Saarland") }, { TEXT("Alsace"), TEXT("Baden") }, { TEXT("Alsace"), TEXT("Saarland") }, { TEXT("Ardennes"), TEXT("Luxembourg") },
				{ TEXT("Ardennes"), TEXT("Flanders") }, { TEXT("Ardennes"), TEXT("Rhineland") }, { TEXT("Flanders"), TEXT("Holland") }, { TEXT("Holland"), TEXT("Ruhr") },
				{ TEXT("Holland"), TEXT("LowerSaxony") }, { TEXT("Luxembourg"), TEXT("Rhineland") }, { TEXT("Luxembourg"), TEXT("Saarland") }, { TEXT("Saarland"), TEXT("Rhineland") },
				{ TEXT("Saarland"), TEXT("Baden") }, { TEXT("Rhineland"), TEXT("Ruhr") }, { TEXT("Rhineland"), TEXT("Hesse") }, { TEXT("Ruhr"), TEXT("LowerSaxony") },
				{ TEXT("Ruhr"), TEXT("Hesse") }, { TEXT("Baden"), TEXT("Hesse") }, { TEXT("Baden"), TEXT("Bavaria") }, { TEXT("Hesse"), TEXT("Thuringia") },
				{ TEXT("Hesse"), TEXT("Bavaria") }, { TEXT("Hesse"), TEXT("LowerSaxony") }, { TEXT("LowerSaxony"), TEXT("Hamburg") }, { TEXT("Hamburg"), TEXT("Jutland") },
				{ TEXT("LowerSaxony"), TEXT("Thuringia") }, { TEXT("LowerSaxony"), TEXT("Berlin") }, { TEXT("Hamburg"), TEXT("Berlin") }, { TEXT("Thuringia"), TEXT("Saxony") },
				{ TEXT("Thuringia"), TEXT("Bavaria") }, { TEXT("Saxony"), TEXT("Berlin") }, { TEXT("Saxony"), TEXT("Bohemia") }, { TEXT("Saxony"), TEXT("Silesia") },
				{ TEXT("Berlin"), TEXT("Silesia") }, { TEXT("Bavaria"), TEXT("Bohemia") }, { TEXT("Bavaria"), TEXT("Tyrol") }, { TEXT("Bavaria"), TEXT("Vienna") },
				{ TEXT("Tyrol"), TEXT("Vienna") }, { TEXT("Bohemia"), TEXT("Vienna") }, { TEXT("Bohemia"), TEXT("Silesia") }, { TEXT("Thuringia"), TEXT("Berlin") },
			};
			for (const auto& P : Pairs)
			{
				B.Emplace(FName(P[0]), FName(P[1]));
			}
		}
		return B;
	}

	bool Borders(FName A, FName C)
	{
		for (const TPair<FName, FName>& P : Borders())
		{
			if ((P.Key == A && P.Value == C) || (P.Key == C && P.Value == A)) { return true; }
		}
		return false;
	}

	FZSWarState* State(const UObject* WorldContext)
	{
		UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(WorldContext);
		UZSSaveGame* Save = Profile ? Profile->GetSave() : nullptr;
		if (!Save)
		{
			return nullptr;
		}
		FZSWarState& War = Save->War;
		// The war's opening position, for any territory not on the profile yet (a new profile, or a territory added later).
		for (const FTerritory& T : Territories())
		{
			if (!War.Holder.Contains(T.Id))
			{
				War.Holder.Add(T.Id, static_cast<uint8>(T.Start));
				War.Strength.Add(T.Id, 100.f);
			}
		}
		while (War.Roster.Num() < 3)
		{
			War.Roster.Add(1);
		}
		War.Tier = static_cast<uint8>(FMath::Clamp<int32>(War.Tier, 1, MaxTier));
		// A profile from before levels (20 December): its record turned into experience, once.
		ZSWarProgress::Migrate(War);
#if !UE_BUILD_SHIPPING
		// Tests: -ZSWarLevel=N stands the soldier at level N, in memory only and only with -ZSNoSave.
		ZSWarProgress::TestLevel(War);
		// Tests: -ZSWarSide= plays that side's front end too (in memory only: a test launch never saves).
		FString Forced;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZSWarSide="), Forced) && !Forced.IsEmpty())
		{
			War.Side = static_cast<uint8>(Forced.StartsWith(TEXT("R"), ESearchCase::IgnoreCase) || Forced.StartsWith(TEXT("G"), ESearchCase::IgnoreCase) ? EZSWarSide::Reich : EZSWarSide::US);
		}
		// Tests: -ZSWarFit=HEAD_POT,CHEST_RIG,GUN_BAR wears those pieces (in memory only; no money changes hands).
		FString Fit;
		if (FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")) && FParse::Value(FCommandLine::Get(), TEXT("ZSWarFit="), Fit, false))   // (only where nothing is saved: gear is bought now)
		{
			TArray<FString> Ids;
			Fit.ParseIntoArray(Ids, TEXT(","));
			for (const FString& S : Ids)
			{
				if (const ZSWarGear::FItem* I = ZSWarGear::Find(FName(*S)))
				{
					War.Owned.AddUnique(I->Id);
					if (I->Slot == ZSWarGear::ESlot::Head) { War.FitHead = I->Id; }
					else if (I->Slot == ZSWarGear::ESlot::Chest) { War.FitChest = I->Id; }
					else { War.Primary = FName(I->Asset); }
				}
			}
		}
#endif
		return &War;
	}

	EZSWarSide PlayerSide(const UObject* WorldContext)
	{
#if !UE_BUILD_SHIPPING
		FString Forced;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZSWarSide="), Forced))
		{
			return Forced.StartsWith(TEXT("R"), ESearchCase::IgnoreCase) || Forced.StartsWith(TEXT("G"), ESearchCase::IgnoreCase) ? EZSWarSide::Reich : EZSWarSide::US;
		}
#endif
		const FZSWarState* War = State(WorldContext);
		return War && War->Side == static_cast<uint8>(EZSWarSide::Reich) ? EZSWarSide::Reich : EZSWarSide::US;
	}

	EZSWarSide HolderOf(const FZSWarState& War, FName Territory)
	{
		if (const uint8* H = War.Holder.Find(Territory))
		{
			return static_cast<EZSWarSide>(*H);
		}
		const FTerritory* T = FindTerritory(Territory);
		return T ? T->Start : EZSWarSide::Reich;
	}

	float StrengthOf(const FZSWarState& War, FName Territory)
	{
		const float* S = War.Strength.Find(Territory);
		return S ? *S : 100.f;
	}

	bool CanAttack(const FZSWarState& War, EZSWarSide Side, FName Territory)
	{
		if (HolderOf(War, Territory) == Side)
		{
			return false;
		}
		for (const FTerritory& T : Territories())
		{
			if (HolderOf(War, T.Id) == Side && Borders(T.Id, Territory))
			{
				return true;
			}
		}
		return false;
	}

	FName MissionTerritory(const UObject* WorldContext)
	{
#if !UE_BUILD_SHIPPING
		FString Forced;
		if (FParse::Value(FCommandLine::Get(), TEXT("ZSWarTerritory="), Forced) && FindTerritory(FName(*Forced)))
		{
			return FName(*Forced);
		}
#endif
		const EZSWarSide Side = PlayerSide(WorldContext);
		if (const FZSWarState* War = State(WorldContext))
		{
			// The campaign: with the Reich at his door, the only mission is the one to save the President.
			if (War->bPresidentThreatened && Side == EZSWarSide::US)
			{
				return ZSWarCampaign::PresidentSeat();
			}
			if (!War->Target.IsNone() && CanAttack(*War, Side, War->Target))
			{
				return War->Target;
			}
			for (const FTerritory& T : Territories())
			{
				if (CanAttack(*War, Side, T.Id))
				{
					return T.Id;
				}
			}
		}
		return Side == EZSWarSide::Reich ? FName(TEXT("Champagne")) : FName(TEXT("Lorraine"));
	}

	int32 RosterTier(const FZSWarState& War, int32 Index)
	{
		return War.Roster.IsValidIndex(Index) ? FMath::Clamp<int32>(War.Roster[Index], 1, MaxTier) : 1;
	}

	float WinTake()
	{
		return FMath::Clamp(CVarZSWarWinTake.GetValueOnGameThread(), 0.f, 100.f);
	}

	float LossGive()
	{
		return FMath::Clamp(CVarZSWarLossGive.GetValueOnGameThread(), 0.f, 100.f);
	}

	void ApplyResult(const UObject* WorldContext, FResult& Result)
	{
		FZSWarState* War = State(WorldContext);
		UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(WorldContext);
		if (!War || !Profile)
		{
			return;
		}
		const EZSWarSide Side = PlayerSide(WorldContext);
		const ZSWarCampaign::EKind Kind = ZSWarCampaign::MissionKind(WorldContext);
		Result.Kind = static_cast<uint8>(Kind);
		Result.StrengthBefore = StrengthOf(*War, Result.Territory);
		// (Contracts no longer pay: since 20 December gear is unlocked by the soldier's level. The credits stay as saved.)
		Result.Credits = 0;
		++War->Contracts;
		const bool bTheirs = HolderOf(*War, Result.Territory) != Side;
		Result.bTheirs = bTheirs;
		float After = Result.StrengthBefore;
		bool bStrike = false;
		if (Kind == ZSWarCampaign::EKind::Defend)
		{
			// Defending the President: held, the Reich is thrown back from his door; lost, he is dead and so is the war.
			if (Result.bWon)
			{
				War->bPresidentThreatened = false;
				After = 80.f;
			}
			else
			{
				War->Outcome = 2;
				Result.bWarLost = true;
			}
		}
		else if (bTheirs)
		{
			if (Result.bWon)
			{
				// A win takes a fixed step off them (the Dread Commander dead: his capital falls with him). At nothing the
				// territory is yours, held at full strength.
				After = Kind == ZSWarCampaign::EKind::Final ? 0.f : FMath::Max(0.f, After - WinTake());
				if (After <= 0.f)
				{
					War->Holder.Add(Result.Territory, static_cast<uint8>(Side));
					After = 100.f;
					Result.bTaken = true;
				}
			}
			else if (Result.StrengthBefore >= 99.5f)
			{
				// Lost where they already stood at full strength: nothing more to gain there, so they come for your ground.
				After = 100.f;
				bStrike = true;
			}
			else
			{
				// Lost (gone down, or walked away): they win back a fixed step there.
				After = FMath::Min(100.f, After + LossGive());
			}
		}
		After = FMath::Clamp(After, 0.f, 100.f);
		War->Strength.Add(Result.Territory, After);
		Result.StrengthAfter = After;
		// Orbs come home only with the men who carry them.
		if (Result.bWon)
		{
			War->Orbs += Result.Orbs;
			++War->Won;
		}
		else
		{
			++War->Lost;
		}
		War->Kills += Result.Kills;
		// A man lost out there: his place in the squad is filled by a new man, a tier 1 again.
		for (const int32 I : Result.Lost)
		{
			if (War->Roster.IsValidIndex(I)) { War->Roster[I] = 1; }
		}
		if (Kind == ZSWarCampaign::EKind::Final && Result.bWon)
		{
			War->Outcome = 1;
			Result.bWarWon = true;
		}
		// The Reich strikes back only after a loss where it already stood at 100% (20 December: no more passive strike
		// after every mission, and no more strength creeping back everywhere between missions - the map moves only by what
		// you win and lose). A strike that would take Paris puts the President in danger instead (ZSWarCampaign::StrikeBack).
		War->LastStrike = NAME_None;
		War->LastStrikeHit = 0.f;
		War->bLastStrikeFell = false;
		if (bStrike && War->Outcome == 0)
		{
			const ZSWarCampaign::FStrike S = ZSWarCampaign::StrikeBack(*War, Result.Territory);
			Result.Struck = S.Territory;
			Result.StruckBefore = S.Before;
			Result.StruckAfter = S.After;
			Result.StruckHit = S.Hit;
			Result.bStruckFell = S.bFell;
			Result.bPresidentHit = S.bPresident;
			War->LastStrike = S.Territory;
			War->LastStrikeHit = S.Hit;   // (the blow itself: a territory that fell is at 100% again, the Reich's)
			War->bLastStrikeFell = S.bFell;
		}
		// The soldier's experience, and his guns'.
		ZSWarProgress::Award(*War, Result);
		Profile->Save();   // (a test launch never writes: UZSProfileSubsystem::Save)
		UE_LOG(LogZS, Log, TEXT("War: %s %s in %s%s: %d kills (%d yours), %d orbs; strength there %.0f%% -> %.0f%%%s. Orbs now %d."), *SideName(Side), Result.bWon ? TEXT("won") : TEXT("lost"),
			*Result.Territory.ToString(), Result.bAbandoned ? TEXT(" (walked away)") : TEXT(""), Result.Kills, Result.YourKills, Result.Orbs, Result.StrengthBefore, Result.StrengthAfter,
			Result.bTaken ? TEXT(" - TAKEN") : TEXT(""), War->Orbs);
		if (!Result.Struck.IsNone())
		{
			UE_LOG(LogZS, Log, TEXT("War: they struck back at %s: %.0f%% -> %.0f%%%s%s."), *Result.Struck.ToString(), Result.StruckBefore, Result.StruckAfter,
				Result.bStruckFell ? TEXT(" - LOST") : TEXT(""), Result.bPresidentHit ? TEXT(" - THE PRESIDENT IS IN DANGER") : TEXT(""));
		}
		UE_LOG(LogZS, Log, TEXT("War: %d XP, level %d -> %d%s%s."), Result.XP, Result.LevelBefore, Result.LevelAfter, Result.bWarWon ? TEXT(" - THE WAR IS WON") : TEXT(""),
			Result.bWarLost ? TEXT(" - THE WAR IS LOST") : TEXT(""));
	}

	// ---- The briefing -----------------------------------------------------------------------------------------------

	TArray<FBriefPage> Briefing(EZSWarSide Side, FName Territory, float Strength, int32 Quota, int32 OrbsWanted, int32 Reinforcements)
	{
		const FTerritory* T = FindTerritory(Territory);
		const FString Where = T ? FString(T->Name) : Territory.ToString();
		const FString Country = T ? FString(T->Country) : FString();
		const FString HQ = HQName(Side), Squad = SquadName(Side);
		const FString HQc = HQ.Left(1) + HQ.Mid(1).ToLower(), SquadC = Squad.Left(1) + Squad.Mid(1).ToLower();
		const FString Mates = FString::Printf(TEXT("%s, %s and %s"), MateName(Side, 0), MateName(Side, 1), MateName(Side, 2));
		const int32 Pct = FMath::RoundToInt32(Strength);
		// What winning and losing here does to the war (20 December): a fixed step either way, and at full strength a loss
		// brings them down on the nearest ground of ours.
		const int32 Take = FMath::RoundToInt32(WinTake()), Give = FMath::RoundToInt32(LossGive());
		float StrikeMin = 30.f, StrikeMax = 40.f;
		ZSWarCampaign::StrikeRange(StrikeMin, StrikeMax);
		const FString Stakes = Strength >= 99.5f
			? FString::Printf(TEXT("Win, and their hold drops by %d%%; at nothing, %s is ours. They stand at full strength here: lose, and they will not wait. They will hit the nearest ground we hold, %d to %d%% off it."),
				Take, *Where, FMath::RoundToInt32(StrikeMin), FMath::RoundToInt32(StrikeMax))
			: FString::Printf(TEXT("Win, and their hold drops by %d%%; at nothing, %s is ours. Lose, and they win %d%% back. Lose with them at full strength, and they hit the nearest ground we hold."),
				Take, *Where, Give);
		TArray<FBriefPage> Pages;
		if (Side == EZSWarSide::Reich)
		{
			Pages.Add({ TEXT("SITUATION"), {
				FString::Printf(TEXT("%s, this is %s. Listen."), *SquadC, *HQc),
				TEXT("In 1945 they told the world the Reich was finished. They were wrong. Under the ground, our scientists took the fallen from the battlefields by night and made them whole again: flesh and machine, held together by the codex and the cyan core set against the spine."),
				TEXT("The Second Wave rose this spring and took back Europe in a month. But the Americans knew. They lied to their own people, and in their caves they built machines of their own, from codex they stole from us."),
				FString::Printf(TEXT("Now they hold %s. Their strength there stands at %d%%. Bring it to nothing."), *Where, Pct),
				Stakes }, FString::Printf(TEXT("%s, %s.  AMERICAN STRENGTH %d%%."), *Where.ToUpper(), *Country, Pct) });
		}
		else
		{
			Pages.Add({ TEXT("SITUATION"), {
				FString::Printf(TEXT("%s, this is %s. Listen up."), *SquadC, *HQc),
				TEXT("In 1945 the world was told the war was over. It was not. The Reich's scientists went underground, and for two years they took the dead and the dying off the battlefields at night and rebuilt them as machines, kept alive by the codex - a fused liquid - and a cyan core set against the spine."),
				TEXT("This spring their Second Wave came out of nowhere. From the Rhine to the Vistula, Europe is theirs again. Washington knew, said nothing, and built you."),
				FString::Printf(TEXT("The road into Germany runs through %s. The Reich holds it at %d%% strength."), *Where, Pct),
				Stakes }, FString::Printf(TEXT("%s, %s.  REICH STRENGTH %d%%."), *Where.ToUpper(), *Country, Pct) });
		}
		const FString EnemyWord = Side == EZSWarSide::Reich ? TEXT("American") : TEXT("Reich");
		Pages.Add({ TEXT("MISSION"), {
			FString::Printf(TEXT("The old town at the heart of %s: one long street, burning, held by %s's garrison. You drop into the bombed ground sixty metres south of its gate."), *Where, *ArmyName(Enemy(Side))),
			TEXT("First, the gate. Then up the street to the two flak guns on the market square: while they stand, no ship can come back for you. Walk up to each one and set the charge."),
			FString::Printf(TEXT("Then break the garrison: put down %d of their soldiers, and bring back %d codex orbs. The orbs glow cyan; their converted soldiers carry them, and drop them when they fall."), Quota, OrbsWanted),
			FString::Printf(TEXT("%s will send more men in as you fight. When the work is done, hold the landing zone until the ship is overhead. Orbs only count if you get them out."), *EnemyWord) },
			TEXT("THE GATE.  TWO FLAK GUNS.  THE GARRISON.  THE ORBS.  OUT.") });
		// One life (zs.War.Reinforcements 0, the campaign's rule): going down loses the mission. Tests can raise it.
		Pages.Add({ TEXT("YOUR SQUAD"), {
			FString::Printf(TEXT("You are %s One. %s drop with you. They call what they see: listen to them."), *SquadC, *Mates),
			TEXT("Your orders:  1 follow me.  2 hold here.  3 move up to where I am looking.  4 breach where I am looking.  Q and E lean."),
			Reinforcements > 0
				? FString::Printf(TEXT("If you go down, %s drops you back in beside your squad - %d times. After that, you are on your own."), *HQc, Reinforcements)
				: FString(TEXT("You have one life. If you go down, nobody comes for you: the mission is lost, the orbs with it, and the war counts it as lost. Walking away counts the same.")),
			TEXT("Their converted soldiers take more killing than men. Aim for the head. Your rounds burn blue; theirs burn red - you will see where the fire is coming from."),
			TEXT("Every man you put down, every core you bring out and every job done is experience - for you, and for the gun in your hands. Even a lost mission teaches a little."),
			FString::Printf(TEXT("Good hunting. %s out."), *HQc) },
			Reinforcements > 0 ? FString::Printf(TEXT("FOUR OF YOU.  %d REINFORCEMENTS."), Reinforcements) : FString(TEXT("FOUR OF YOU.  ONE LIFE.")) });
		if (Side == EZSWarSide::Reich)
		{
			Pages[2].Paras[3] = TEXT("Your soldiers take more killing than men, and so do theirs. Aim for the head. Your rounds burn red; theirs burn blue - you will see where the fire is coming from.");
		}
		return Pages;
	}
}
