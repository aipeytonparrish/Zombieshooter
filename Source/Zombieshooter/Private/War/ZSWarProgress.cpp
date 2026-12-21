#include "War/ZSWarProgress.h"
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "Profile/ZSProfileTypes.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Movement/ZSMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "War/ZSWarMarket.h"
#include "Zombieshooter.h"

namespace ZSWarProgress
{
	// ---- The soldier's level ------------------------------------------------------------------------------------------
	// Each level takes 250 more than the one before: 400 for level 2, 650 more for level 3 ... 7,400 for level 30;
	// 113,100 in all. A won contract is worth about 1,000-1,300 (level 3 after the first), so the top is a long war's work.
	static constexpr int32 LevelBase = 400;
	static constexpr int32 LevelStep = 250;

	int32 XPForLevel(int32 InLevel)
	{
		const int32 L = FMath::Clamp(InLevel, 1, MaxLevel) - 1;
		return LevelBase * L + LevelStep * L * (L - 1) / 2;
	}

	int32 LevelOf(int32 XP)
	{
		int32 L = 1;
		while (L < MaxLevel && XP >= XPForLevel(L + 1))
		{
			++L;
		}
		return L;
	}

	int32 Level(const FZSWarState& War)
	{
		return LevelOf(War.XP);
	}

	void LevelProgress(const FZSWarState& War, int32& Into, int32& Need)
	{
		const int32 L = Level(War);
		if (L >= MaxLevel)
		{
			Into = Need = 0;
			return;
		}
		Into = FMath::Max(0, War.XP - XPForLevel(L));
		Need = XPForLevel(L + 1) - XPForLevel(L);
	}

	FString LevelLine(const FZSWarState& War)
	{
		int32 Into = 0, Need = 0;
		LevelProgress(War, Into, Need);
		const int32 L = Level(War);
		return L >= MaxLevel ? FString::Printf(TEXT("LEVEL %d   TOP"), L)
			: FString::Printf(TEXT("LEVEL %d   %s / %s XP"), L, *FText::AsNumber(Into).ToString(), *FText::AsNumber(Need).ToString());
	}

	// ---- Stats --------------------------------------------------------------------------------------------------------
	// What a point does (the numbers StatEffect and the tuning below share).
	static constexpr float AgilitySprintToFire = 0.04f;   // sprint to the first shot, 4% quicker a point
	static constexpr float AgilityDodge = 0.03f;          // the dodge (dash) ready again 3% sooner a point
	static constexpr float SpeedPerPoint = 0.01f;         // 1% faster on his feet a point
	static constexpr float AimPerPoint = 0.02f;           // to the sights 2% quicker a point
	static constexpr float HandlingPerPoint = 0.02f;      // reloads 2% quicker a point
	static constexpr float SteadyPerPoint = 0.015f;       // recoil 1.5% less a point

	const TArray<FStat>& Stats()
	{
		static const TArray<FStat> S = {
			{ TEXT("AGILITY"), TEXT("AGILITY"), TEXT("Quicker from a sprint to the first shot, and the dodge comes back sooner."), TEXT("T_B47_Stat_Stamina") },
			{ TEXT("SPEED"), TEXT("SPEED"), TEXT("Faster on your feet: walking, running, crouched and sliding."), TEXT("T_B47_Stat_Speed") },
			{ TEXT("AIM"), TEXT("AIM"), TEXT("Quicker up to the sights, with every gun."), TEXT("T_B47_Stat_Accuracy") },
			{ TEXT("HANDLING"), TEXT("HANDLING"), TEXT("Quicker reloads, with every gun."), TEXT("T_B47_Stat_Ammo") },
			{ TEXT("STEADINESS"), TEXT("STEADINESS"), TEXT("Less kick: every gun climbs and wanders less as it fires."), TEXT("T_B47_Icon_Crosshair") },
		};
		return S;
	}

	int32 Points(const FZSWarState& War, FName Stat)
	{
		const int32* P = War.StatPoints.Find(Stat);
		return P ? FMath::Clamp(*P, 0, MaxPoints) : 0;
	}

	int32 PointsEarned(const FZSWarState& War)
	{
		return Level(War) - 1;
	}

	int32 PointsFree(const FZSWarState& War)
	{
		int32 Spent = 0;
		for (const FStat& S : Stats())
		{
			Spent += Points(War, S.Id);
		}
		return FMath::Max(0, PointsEarned(War) - Spent);
	}

	bool SpendPoint(FZSWarState& War, FName Stat)
	{
		if (!Stats().ContainsByPredicate([Stat](const FStat& S) { return S.Id == Stat; }) || PointsFree(War) <= 0 || Points(War, Stat) >= MaxPoints)
		{
			return false;
		}
		War.StatPoints.Add(Stat, Points(War, Stat) + 1);
		return true;
	}

	/** A percentage as the menus write it: 8%, 7.5%. */
	static FString Pct(float Fraction)
	{
		const float P = Fraction * 100.f;
		return FMath::IsNearlyEqual(P, FMath::RoundToFloat(P), 0.05f) ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(P)) : FString::Printf(TEXT("%.1f%%"), P);
	}

	FString StatEffect(FName Stat, int32 InPoints)
	{
		const int32 N = FMath::Clamp(InPoints, 0, MaxPoints);
		if (N == 0)
		{
			return TEXT("NO CHANGE YET");
		}
		if (Stat == TEXT("AGILITY")) { return FString::Printf(TEXT("SPRINT TO FIRE %s QUICKER, DODGE BACK %s SOONER"), *Pct(AgilitySprintToFire * N), *Pct(AgilityDodge * N)); }
		if (Stat == TEXT("SPEED")) { return FString::Printf(TEXT("MOVES %s FASTER"), *Pct(SpeedPerPoint * N)); }
		if (Stat == TEXT("AIM")) { return FString::Printf(TEXT("TO THE SIGHTS %s QUICKER"), *Pct(AimPerPoint * N)); }
		if (Stat == TEXT("HANDLING")) { return FString::Printf(TEXT("RELOADS %s QUICKER"), *Pct(HandlingPerPoint * N)); }
		if (Stat == TEXT("STEADINESS")) { return FString::Printf(TEXT("RECOIL %s LESS"), *Pct(SteadyPerPoint * N)); }
		return FString();
	}

	// ---- Guns ---------------------------------------------------------------------------------------------------------
	// 300 for level 2, 200 more each level after: 9,900 to level 10. A kill with the gun is 15; the gun carried in also
	// gets a quarter of the mission's experience. About a dozen missions with one gun to the top of its ladder.
	static constexpr int32 GunBase = 300;
	static constexpr int32 GunStep = 200;
	static constexpr int32 GunKillXP = 15;
	static constexpr float GunShare = 0.25f;

	int32 GunXPForLevel(int32 InLevel)
	{
		const int32 L = FMath::Clamp(InLevel, 1, MaxGunLevel) - 1;
		return GunBase * L + GunStep * L * (L - 1) / 2;
	}

	int32 GunLevelOf(int32 XP)
	{
		int32 L = 1;
		while (L < MaxGunLevel && XP >= GunXPForLevel(L + 1))
		{
			++L;
		}
		return L;
	}

	int32 GunLevel(const FZSWarState& War, FName GunId)
	{
		const int32* XP = War.GunXP.Find(GunId);
		return GunLevelOf(XP ? *XP : 0);
	}

	void GunLevelProgress(const FZSWarState& War, FName GunId, int32& Into, int32& Need)
	{
		const int32 L = GunLevel(War, GunId);
		const int32* XP = War.GunXP.Find(GunId);
		if (L >= MaxGunLevel)
		{
			Into = Need = 0;
			return;
		}
		Into = FMath::Max(0, (XP ? *XP : 0) - GunXPForLevel(L));
		Need = GunXPForLevel(L + 1) - GunXPForLevel(L);
	}

	// The perks' sizes.
	static constexpr float FastReload = 0.08f;      // reloads 8% quicker
	static constexpr float LongMagazine = 20.f;     // the magazine 20% bigger (a ZSLoot bonus, in percent)
	static constexpr float RecoilBuffer = 0.08f;    // recoil 8% less
	static constexpr float LightTrigger = 0.06f;    // 6% more rounds a minute

	const TArray<FGunUnlock>& GunLadder()
	{
		// Every gun climbs the same ladder. (The 1947 guns are single meshes: no parts to bolt on, so a gun's level gives
		// what the game can show or put on it - the sight's reticle, a finish, and small perks.) Add a row to extend it.
		static const TArray<FGunUnlock> L = {
			{ 1, EUnlock::Reticle, 0, NAME_None, EPerk::None, TEXT("RING AND DOT"), TEXT("The standard reticle: a ring to frame the target, a dot to put on him.") },
			{ 1, EUnlock::Finish, 0, TEXT("NONE"), EPerk::None, TEXT("FACTORY"), TEXT("As it left the works: dark steel, the codex lines lit.") },
			{ 2, EUnlock::Reticle, 1, NAME_None, EPerk::None, TEXT("DOT"), TEXT("A single dot. Nothing in the way.") },
			{ 3, EUnlock::Finish, 0, TEXT("WOODLAND"), EPerk::None, TEXT("WOODLAND"), TEXT("Green and brown, for the forests of the Ardennes and the Rhine.") },
			{ 4, EUnlock::Perk, 0, NAME_None, EPerk::FastReload, TEXT("FAST RELOAD"), TEXT("Reloads 8% quicker.") },
			{ 5, EUnlock::Reticle, 2, NAME_None, EPerk::None, TEXT("CHEVRON"), TEXT("A chevron, its point on the point of aim.") },
			{ 6, EUnlock::Finish, 0, TEXT("ARCTIC"), EPerk::None, TEXT("WINTER WHITE"), TEXT("Whitewash over the steel, for the snow.") },
			{ 7, EUnlock::Perk, 0, NAME_None, EPerk::LongMagazine, TEXT("EXTENDED MAGAZINE"), TEXT("A magazine a fifth bigger.") },
			{ 8, EUnlock::Reticle, 3, NAME_None, EPerk::None, TEXT("CROSSHAIR RING"), TEXT("A ring with a cross inside it, for the long shots.") },
			{ 8, EUnlock::Finish, 0, TEXT("RUST"), EPerk::None, TEXT("RUST"), TEXT("Burnt orange and old iron. It has seen the whole war.") },
			{ 9, EUnlock::Perk, 0, NAME_None, EPerk::RecoilBuffer, TEXT("RECOIL BUFFER"), TEXT("A spring in the stock: recoil 8% less.") },
			{ 10, EUnlock::Perk, 0, NAME_None, EPerk::LightTrigger, TEXT("LIGHTER TRIGGER"), TEXT("A lighter pull and a quicker action: 6% more rounds a minute.") },
			{ 10, EUnlock::Finish, 0, TEXT("GOLD"), EPerk::None, TEXT("GOLD"), TEXT("For a gun that has done everything asked of it.") },
		};
		return L;
	}

	bool IsUnlocked(const FZSWarState& War, FName GunId, const FGunUnlock& Step)
	{
		return GunLevel(War, GunId) >= Step.Level;
	}

	FString ReticleName(int32 Style)
	{
		for (const FGunUnlock& U : GunLadder())
		{
			if (U.Kind == EUnlock::Reticle && U.Reticle == Style) { return U.Name; }
		}
		return TEXT("RING AND DOT");
	}

	FString ReticleTexture(int32 Style)
	{
		static const TCHAR* Names[NumReticles] = { TEXT("T_B47_XH_Circle_Dot"), TEXT("T_B47_XH_Dot"), TEXT("T_B47_XH_Chevron"), TEXT("T_B47_XH_Ring_Ticks") };
		const TCHAR* N = Names[FMath::Clamp(Style, 0, NumReticles - 1)];
		return FString::Printf(TEXT("/Game/ZS_Imported/Bionic47/%s.%s"), N, N);
	}

	int32 ReticleLevel(int32 Style)
	{
		for (const FGunUnlock& U : GunLadder())
		{
			if (U.Kind == EUnlock::Reticle && U.Reticle == Style) { return U.Level; }
		}
		return 0;
	}

	int32 FinishLevel(FName InFinish)
	{
		for (const FGunUnlock& U : GunLadder())
		{
			if (U.Kind == EUnlock::Finish && U.Finish == InFinish) { return U.Level; }
		}
		return 0;
	}

	int32 Reticle(const FZSWarState& War, FName GunId)
	{
		const uint8* Picked = War.GunReticle.Find(GunId);
		const int32 Style = Picked ? FMath::Clamp<int32>(*Picked, 0, NumReticles - 1) : 0;
		const int32 Need = ReticleLevel(Style);
		return Need > 0 && GunLevel(War, GunId) >= Need ? Style : 0;
	}

	int32 ReticleFor(const UObject* WorldContext, FName GunId)
	{
		const FZSWarState* War = WorldContext ? ZSWar::State(WorldContext) : nullptr;
		return War ? Reticle(*War, GunId) : 0;
	}

	FName Finish(const FZSWarState& War, FName GunId)
	{
		const FName* Picked = War.GunFinish.Find(GunId);
		if (!Picked || Picked->IsNone())
		{
			return NAME_None;
		}
		const int32 Need = FinishLevel(*Picked);
		return Need > 0 && GunLevel(War, GunId) >= Need ? *Picked : NAME_None;
	}

	FName FinishFor(const UObject* WorldContext, FName GunId)
	{
		const FZSWarState* War = WorldContext ? ZSWar::State(WorldContext) : nullptr;
		return War ? Finish(*War, GunId) : NAME_None;
	}

	bool SetReticle(FZSWarState& War, FName GunId, int32 Style)
	{
		const int32 Need = ReticleLevel(Style);
		if (GunId.IsNone() || Need <= 0 || GunLevel(War, GunId) < Need)
		{
			return false;
		}
		War.GunReticle.Add(GunId, static_cast<uint8>(Style));
		return true;
	}

	bool SetFinish(FZSWarState& War, FName GunId, FName InFinish)
	{
		const int32 Need = FinishLevel(InFinish);
		if (GunId.IsNone() || Need <= 0 || GunLevel(War, GunId) < Need)
		{
			return false;
		}
		War.GunFinish.Add(GunId, InFinish);
		return true;
	}

	bool HasPerk(const FZSWarState& War, FName GunId, EPerk Perk)
	{
		for (const FGunUnlock& U : GunLadder())
		{
			if (U.Kind == EUnlock::Perk && U.Perk == Perk) { return IsUnlocked(War, GunId, U); }
		}
		return false;
	}

	void ApplyPerk(EPerk Perk, FZSWeaponStats& S)
	{
		switch (Perk)
		{
		case EPerk::FastReload: S.TacticalReloadTime *= 1.f - FastReload; S.EmptyReloadTime *= 1.f - FastReload; break;
		case EPerk::RecoilBuffer: for (FVector2D& R : S.RecoilPattern) { R *= 1.f - RecoilBuffer; } S.RecoilRandomYaw *= 1.f - RecoilBuffer; break;
		case EPerk::LightTrigger: S.FireRateRPM *= 1.f + LightTrigger; S.SemiMaxRPM *= 1.f + LightTrigger; break;
		case EPerk::LongMagazine: S.MagSize = FMath::Max(S.MagSize + 1, FMath::RoundToInt32(S.MagSize * (1.f + LongMagazine / 100.f))); break;
		default: break;
		}
	}

	// ---- In the mission -----------------------------------------------------------------------------------------------

	void LoadoutBonuses(const FZSWarState& War, FName GunId, TArray<FZSRolledStat>& Bonuses)
	{
		if (HasPerk(War, GunId, EPerk::LongMagazine))
		{
			// (Through the gun's spawn bonuses: put on before its first magazine is filled.)
			FZSRolledStat B;
			B.Stat = EZSBonusStat::MagSize;
			B.Value = LongMagazine;
			Bonuses.Add(B);
		}
	}

	void TuneWeapon(const FZSWarState& War, AZSWeaponBase* Weapon)
	{
		if (!Weapon)
		{
			return;
		}
		FZSWeaponStats& S = Weapon->Stats;
		const FName Gun = Weapon->ItemId;
		const int32 Agility = Points(War, TEXT("AGILITY"));
		const int32 Aim = Points(War, TEXT("AIM"));
		const int32 Handling = Points(War, TEXT("HANDLING"));
		const int32 Steady = Points(War, TEXT("STEADINESS"));
		// The soldier, with any gun in his hands.
		S.ADSTime *= 1.f - AimPerPoint * Aim;
		S.SprintToFireTime *= 1.f - AgilitySprintToFire * Agility;
		float Reload = 1.f - HandlingPerPoint * Handling;
		float Kick = 1.f - SteadyPerPoint * Steady;
		// The gun's own perks (its level).
		const bool bFastReload = HasPerk(War, Gun, EPerk::FastReload);
		const bool bBuffer = HasPerk(War, Gun, EPerk::RecoilBuffer);
		const bool bTrigger = HasPerk(War, Gun, EPerk::LightTrigger);
		const bool bLongMag = HasPerk(War, Gun, EPerk::LongMagazine);
		if (bFastReload) { Reload *= 1.f - FastReload; }
		if (bBuffer) { Kick *= 1.f - RecoilBuffer; }
		S.TacticalReloadTime *= Reload;
		S.EmptyReloadTime *= Reload;
		for (FVector2D& R : S.RecoilPattern)
		{
			R *= Kick;
		}
		S.RecoilRandomYaw *= Kick;
		if (bTrigger)
		{
			S.FireRateRPM *= 1.f + LightTrigger;
			S.SemiMaxRPM *= 1.f + LightTrigger;
		}
		// (The carried gun had its long magazine as a spawn bonus; one picked up in the field gets it now, on the next
		// magazine.)
		if (bLongMag && !Weapon->Bonuses.ContainsByPredicate([](const FZSRolledStat& B) { return B.Stat == EZSBonusStat::MagSize; }))
		{
			S.MagSize = FMath::Max(S.MagSize + 1, FMath::RoundToInt32(S.MagSize * (1.f + LongMagazine / 100.f)));
		}
		// (The clinic: the TARGETING EYE implant, on every gun in his hands.)
		ZSWarMarket::ApplyToGun(War, S);
		// Its finish (a camo overlay; the factory finish leaves the gun as it is).
		const FName Fin = Finish(War, Gun);
		if (!Fin.IsNone() && Fin != FName(TEXT("NONE")))
		{
			Weapon->ApplyCamo(Fin);
		}
		const FString FinNote = Fin.IsNone() ? FString() : FString::Printf(TEXT(", finish %s"), *Fin.ToString());
		UE_LOG(LogZS, Log, TEXT("War progress: %s at gun level %d - ADS %.3f s, reload %.2f / %.2f s, recoil x%.3f, %.0f rpm, magazine %d%s."), *Gun.ToString(),
			GunLevel(War, Gun), S.ADSTime, S.TacticalReloadTime, S.EmptyReloadTime, Kick, S.FireRateRPM, S.MagSize, *FinNote);
	}

	void TuneMovement(const FZSWarState& War, UZSMovementComponent* Move)
	{
		if (!Move)
		{
			return;
		}
		const int32 Speed = Points(War, TEXT("SPEED"));
		const int32 Agility = Points(War, TEXT("AGILITY"));
		if (Speed > 0)
		{
			// (On top of the mission's pace, which the character set at BeginPlay: ApplyRaidPace multiplies what is there.)
			Move->ApplyRaidPace(1.f + SpeedPerPoint * Speed);
		}
		// (The clinic: SERVO LEGS, on top again.)
		if (const float Servo = ZSWarMarket::PaceScale(War); Servo > 1.001f)
		{
			Move->ApplyRaidPace(Servo);
		}
		Move->DashCooldown *= 1.f - AgilityDodge * Agility;
		UE_LOG(LogZS, Log, TEXT("War progress: the hero's legs - SPEED %d (jog %.0f, sprint %.0f), AGILITY %d (dodge back in %.2f s)."), Speed, Move->JogSpeed, Move->SprintSpeed,
			Agility, Move->DashCooldown);
	}

	// ---- After the mission --------------------------------------------------------------------------------------------
	// A won mission: 10 a kill of yours, 3 a kill by the squad, 30 an orb brought out, 75 an objective done, and the win
	// itself (a contract 300, defending the President 500, the last mission 1,000). A lost one: 4 a kill of yours, 1 a kill
	// by the squad, 25 an objective, and 50 for having gone in (none if walked away from). The orbs are lost with it.

	int32 MissionXP(const ZSWar::FResult& Result)
	{
		const int32 Yours = FMath::Max(0, Result.YourKills);
		const int32 Squad = FMath::Max(0, Result.Kills - Yours);
		const int32 Objectives = FMath::Max(0, Result.Objectives);
		if (Result.bWon)
		{
			const ZSWarCampaign::EKind Kind = static_cast<ZSWarCampaign::EKind>(Result.Kind);
			const int32 Win = Kind == ZSWarCampaign::EKind::Final ? 1000 : Kind == ZSWarCampaign::EKind::Defend ? 500 : 300;
			return 10 * Yours + 3 * Squad + 30 * FMath::Max(0, Result.Orbs) + 75 * Objectives + Win;
		}
		return 4 * Yours + Squad + 25 * Objectives + (Result.bAbandoned ? 0 : 50);
	}

	void Award(FZSWarState& War, ZSWar::FResult& Result)
	{
		Result.LevelBefore = Level(War);
		Result.XP = MissionXP(Result);
		War.XP = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(War.XP) + Result.XP, MAX_int32 / 2));
		Result.LevelAfter = Level(War);
		// The guns: each kill with one is its own, and the gun carried in has a share of the mission.
		Result.GunLevelBefore = Result.Carried.IsNone() ? 1 : GunLevel(War, Result.Carried);
		Result.GunXP = 0;
		for (const TPair<FName, int32>& K : Result.GunKills)
		{
			if (K.Key.IsNone() || K.Value <= 0)
			{
				continue;
			}
			War.GunXP.FindOrAdd(K.Key) += GunKillXP * K.Value;
			if (K.Key == Result.Carried) { Result.GunXP += GunKillXP * K.Value; }
		}
		if (!Result.Carried.IsNone())
		{
			const int32 Share = FMath::RoundToInt32(Result.XP * GunShare);
			War.GunXP.FindOrAdd(Result.Carried) += Share;
			Result.GunXP += Share;
		}
		Result.GunLevelAfter = Result.Carried.IsNone() ? 1 : GunLevel(War, Result.Carried);
		UE_LOG(LogZS, Log, TEXT("War progress: %d XP (level %d -> %d, %d XP in all, %d stat points free); %s +%d XP (gun level %d -> %d)."), Result.XP, Result.LevelBefore,
			Result.LevelAfter, War.XP, PointsFree(War), *Result.Carried.ToString(), Result.GunXP, Result.GunLevelBefore, Result.GunLevelAfter);
	}

	// ---- The save -----------------------------------------------------------------------------------------------------

	static void MigrateToMarket(FZSWarState& War)
	{
		// (20 December, evening: the market is back and gear is bought again. What his level had unlocked stays his: it goes
		// into Owned, once, before Owns stops reading the level.)
		if (War.ProgressVersion >= 2)
		{
			return;
		}
		War.ProgressVersion = 2;
		const int32 Lv = Level(War);
		int32 Kept = 0;
		for (const ZSWarGear::FItem& I : ZSWarGear::Items())
		{
			if (I.Level <= Lv && I.Price > 0 && !War.Owned.Contains(I.Id))
			{
				War.Owned.Add(I.Id);
				++Kept;
			}
		}
		UE_LOG(LogZS, Log, TEXT("War progress: the market is back; %d pieces level %d had unlocked are kept as owned."), Kept, Lv);
	}

	void Migrate(FZSWarState& War)
	{
		if (War.ProgressVersion >= 1)
		{
			MigrateToMarket(War);
			return;
		}
		War.ProgressVersion = 1;
		ON_SCOPE_EXIT { MigrateToMarket(War); };
		if (War.XP != 0 || War.Contracts <= 0)
		{
			return;
		}
		// A soldier from before levels: what he has done, as experience - 6 a kill on the record (his and his squad's
		// together), 400 a mission won, 50 one lost - so he does not start again at level 1. His carried gun gets a
		// quarter of it. Everything he bought stays his (ZSWarGear::Owns), whatever level it unlocks at.
		const int64 Earned = 6ll * FMath::Max(0, War.Kills) + 400ll * FMath::Max(0, War.Won) + 50ll * FMath::Max(0, War.Lost);
		War.XP = static_cast<int32>(FMath::Min<int64>(Earned, MAX_int32 / 2));
		const FName Gun = ZSWarGear::CarriedGun(War);
		if (!Gun.IsNone() && War.XP > 0)
		{
			War.GunXP.FindOrAdd(Gun) += War.XP / 4;
		}
		UE_LOG(LogZS, Log, TEXT("War progress: an older profile (%d contracts, %d won, %d lost, %d kills) starts at %d XP, level %d; %s at gun level %d."), War.Contracts,
			War.Won, War.Lost, War.Kills, War.XP, Level(War), *Gun.ToString(), GunLevel(War, Gun));
	}

	void TestLevel(FZSWarState& War)
	{
#if !UE_BUILD_SHIPPING
		// Tests only, and only where nothing is ever written (-ZSNoSave: UZSProfileSubsystem::Save does nothing). Set once
		// a run, so the experience a test mission earns is not taken away again on the way back to the map.
		static bool bDone = false;
		int32 Forced = 0;
		if (!bDone && FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")) && FParse::Value(FCommandLine::Get(), TEXT("ZSWarLevel="), Forced))
		{
			bDone = true;
			War.XP = XPForLevel(FMath::Clamp(Forced, 1, MaxLevel));
			UE_LOG(LogZS, Log, TEXT("War progress: -ZSWarLevel=%d (in memory only, -ZSNoSave): %d XP, %d stat points free."), Level(War), War.XP, PointsFree(War));
		}
		// Every gun at one level (the gunsmith's tests: perks fitted, finishes open), the same way: in memory, -ZSNoSave only.
		static bool bGunsDone = false;
		int32 GunLv = 0;
		if (!bGunsDone && FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")) && FParse::Value(FCommandLine::Get(), TEXT("ZSGunLevel="), GunLv))
		{
			bGunsDone = true;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				if (I.Slot == ZSWarGear::ESlot::Gun) { War.GunXP.Add(FName(I.Asset), GunXPForLevel(FMath::Clamp(GunLv, 1, MaxGunLevel))); }
			}
			UE_LOG(LogZS, Log, TEXT("War progress: -ZSGunLevel=%d (in memory only, -ZSNoSave): every gun."), GunLv);
		}
		// The market's tests: -ZSWarStash=N puts N pieces of rolled loot in the stash (the fence's page), the same way.
		static bool bStashDone = false;
		int32 StashN = 0;
		if (!bStashDone && FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")) && FParse::Value(FCommandLine::Get(), TEXT("ZSWarStash="), StashN))
		{
			bStashDone = true;
			for (int32 i = 0; i < FMath::Clamp(StashN, 0, 60); ++i) { War.Stash.Add(ZSWarMarket::RollLoot(0.5f)); }
			UE_LOG(LogZS, Log, TEXT("War progress: -ZSWarStash=%d (in memory only, -ZSNoSave): the stash is worth %s."), StashN, *ZSWarMarket::Money(ZSWarMarket::StashValue(War)));
		}
#endif
	}
}
