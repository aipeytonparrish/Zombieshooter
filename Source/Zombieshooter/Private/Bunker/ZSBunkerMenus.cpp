#include "Bunker/ZSBunkerMenus.h"
#include "War/ZSWar.h"
#include "War/ZSWarMenus.h"
#include "UI/ZSIcons.h"
#include "Profile/ZSLoot.h"
#include "Core/ZSGearCatalog.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Core/ZSLevelCatalog.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeapon_Pistol.h"
#include "Weapons/ZSWeapon_TacticalAR.h"
#include "Weapons/ZSWeaponBase.h"
#include "UI/ZSHUD.h"
#include "Kismet/GameplayStatics.h"
#include "Bunker/ZSStation.h"
#include "Core/ZSCharacterCatalog.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Core/ZSValuableCatalog.h"
#include "Camera/CameraActor.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "TimerManager.h"
#include "Core/ZSGameUserSettings.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMenus.h"
#include "Zombieshooter.h"

namespace ZSBunkerMenus
{
	static TAutoConsoleVariable<int32> CVarZSMilitaryFrontEnd(TEXT("zs.MilitaryFrontEnd"), 1,
		TEXT("1 = the Navy SEAL game's front end: the desert staging area, OPERATIONS (Afghanistan, Baghdad, Iraq, Kuwait), OPERATOR, QUARTERMASTER; the zombie game's operations, stash and contracts are out of sight. 0 = the zombie game's front end on the rooftop (read when the front end opens)."));

	bool IsMilitary()
	{
		return CVarZSMilitaryFrontEnd.GetValueOnGameThread() != 0;
	}

	/** The SEAL game's words for a gear piece and a body (the catalogs keep the zombie game's; the armor is the same). */
	struct FMilWords { const TCHAR* Id; FText Name; FText Line; };
	static const FMilWords* MilGearWords(FName Id)
	{
		static const FMilWords Words[] = {
			{ TEXT("FACE_BANDANA_BLK"), FText::GetEmpty(), NSLOCTEXT("ZS", "MilBandanaBlkD", "Keeps the dust out of your mouth.") },
			{ TEXT("FACE_BANDANA_RED"), FText::GetEmpty(), NSLOCTEXT("ZS", "MilBandanaRedD", "Bright, but it keeps the dust out.") },
			{ TEXT("HEAD_FULL_RED"), FText::GetEmpty(), NSLOCTEXT("ZS", "MilFullRedD", "Hard to miss.") },
			{ TEXT("FACE_RESPIRATOR"), NSLOCTEXT("ZS", "MilResp", "Respirator"), NSLOCTEXT("ZS", "MilRespD", "Filters smoke and dust.") },
			{ TEXT("BACK_PACK"), NSLOCTEXT("ZS", "MilPack", "Assault Pack"), NSLOCTEXT("ZS", "MilPackD", "A frame pack with a coil of rope.") },
			{ TEXT("BACK_RIG"), NSLOCTEXT("ZS", "MilRig", "Climbing Rig"), FText::GetEmpty() },
			{ TEXT("BELT_POUCHES"), FText::GetEmpty(), NSLOCTEXT("ZS", "MilPouchD", "Waist pack and a full set of pouches.") },
			{ TEXT("KIT_AXE"), NSLOCTEXT("ZS", "MilAxe", "Breaching Axe"), NSLOCTEXT("ZS", "MilAxeD", "For doors and padlocks.") },
			{ TEXT("KIT_FULL"), FText::GetEmpty(), NSLOCTEXT("ZS", "MilFullKitD", "Breaching axe, entrenching tool, radio and light.") },
		};
		for (const FMilWords& W : Words)
		{
			if (Id == FName(W.Id)) { return &W; }
		}
		return nullptr;
	}

	static FText GearName(const ZSGearCatalog::FGear& G)
	{
		const FMilWords* W = IsMilitary() ? MilGearWords(G.Id) : nullptr;
		return W && !W->Name.IsEmpty() ? W->Name : G.DisplayName;
	}

	/** The piece's line; in the SEAL game the zombie game's words are swapped, the armor kept. */
	static FText GearLine(const ZSGearCatalog::FGear& G)
	{
		const FMilWords* W = IsMilitary() ? MilGearWords(G.Id) : nullptr;
		if (!W || W->Line.IsEmpty())
		{
			return G.Description;
		}
		return FText::Format(NSLOCTEXT("ZS", "MilGearLine", "{0} +{1} max armor."), W->Line, FText::AsNumber(FMath::RoundToInt(G.Armor)));
	}

	static FText BodyName(int32 Index)
	{
		const TArray<ZSCharacterCatalog::FBody>& Bodies = ZSCharacterCatalog::Bodies();
		if (!Bodies.IsValidIndex(Index))
		{
			return FText::GetEmpty();
		}
		if (IsMilitary())
		{
			static const FText Mil[] = { NSLOCTEXT("ZS", "MilBody1", "CBRN Scout"), NSLOCTEXT("ZS", "MilBody2", "Plainclothes"),
				NSLOCTEXT("ZS", "MilBody3", "Contractor"), NSLOCTEXT("ZS", "MilBody4", "CBRN Tech"), NSLOCTEXT("ZS", "MilBody5", "Night Watch"),
				NSLOCTEXT("ZS", "MilBody6", "Modular") };
			if (Index < UE_ARRAY_COUNT(Mil)) { return Mil[Index]; }
		}
		return Bodies[Index].DisplayName;
	}

	static TAutoConsoleVariable<int32> CVarZSTeamIssue(TEXT("zs.Military.TeamIssue"), 1,
		TEXT("SEAL game: 1 = at base the operator is shown in the team's issue (black head wrap, long shemagh, night top, field cargo, pouch belt, radio) ")
		TEXT("until OWN LOOK is picked on the OPERATOR page; 0 = always the saved look. Nothing is saved by wearing it. It is worn in the ")
		TEXT("mission too (no armor comes with it there)."));

	static TAutoConsoleVariable<FString> CVarZSIssueHead(TEXT("zs.Military.IssueHead"), TEXT("HEAD_HOOD_BLK"),
		TEXT("SEAL game: the team issue's head piece (a gear id: HEAD_HOOD_BLK, HEAD_HOOD_OLIVE, HEAD_FULL_NAVY, or none)."));
	static TAutoConsoleVariable<FString> CVarZSIssueFace(TEXT("zs.Military.IssueFace"), TEXT("FACE_SHEMAGH"),
		TEXT("SEAL game: the team issue's face piece (a gear id: FACE_SHEMAGH, FACE_WRAP_SAND, FACE_BANDANA_BLK, or none)."));

	bool WearsTeamIssue(const FZSCharacterLook& Saved)
	{
		return IsMilitary() && !AZSRaidTerrain::IsSealTheatre() && CVarZSTeamIssue.GetValueOnGameThread() != 0 && Saved.LookVersion < 2;
	}

	FZSCharacterLook WornLook(const FZSCharacterLook& Saved)
	{
		if (!WearsTeamIssue(Saved) || !ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody))
		{
			return Saved;
		}
		FZSCharacterLook L = Saved;
		L.Body = ZSCharacterCatalog::ModularBody;
		L.bMatchArms = true;
		L.Tint = 0;
		auto Id = [](const TCHAR* Name) { return ZSGearCatalog::Find(FName(Name)) ? FName(Name) : FName(NAME_None); };
		L.Head = Id(*CVarZSIssueHead.GetValueOnGameThread());
		L.Face = Id(*CVarZSIssueFace.GetValueOnGameThread());
		L.Top = Id(TEXT("TOP_HOODIE_4"));
		L.Legs = Id(TEXT("LEGS_PANTS_3"));
		L.Belt = Id(TEXT("BELT_POUCHES"));
		L.Kit = Id(TEXT("KIT_RADIO"));
		L.Back = NAME_None;
		return L;
	}

	FString RankFor(int32 Level, bool bShort)
	{
		struct FRank { int32 From; const TCHAR* Name; const TCHAR* Short; };
		static const FRank Ranks[] = {
			{ 40, TEXT("MASTER CHIEF PETTY OFFICER"), TEXT("MCPO") }, { 32, TEXT("SENIOR CHIEF PETTY OFFICER"), TEXT("SCPO") },
			{ 25, TEXT("CHIEF PETTY OFFICER"), TEXT("CPO") }, { 18, TEXT("PETTY OFFICER FIRST CLASS"), TEXT("PO1") },
			{ 12, TEXT("PETTY OFFICER SECOND CLASS"), TEXT("PO2") }, { 6, TEXT("PETTY OFFICER THIRD CLASS"), TEXT("PO3") },
			{ 0, TEXT("SEAMAN"), TEXT("SN") } };
		for (const FRank& R : Ranks)
		{
			if (Level >= R.From) { return bShort ? R.Short : R.Name; }
		}
		return TEXT("SEAMAN");
	}

	using FWeakPC = TWeakObjectPtr<AZSPlayerController>;

	static UZSProfileSubsystem* ProfileOf(const FWeakPC& PC)
	{
		return PC.IsValid() ? UZSProfileSubsystem::Get(PC.Get()) : nullptr;
	}

	static void Say(const FWeakPC& PC, const FText& Message)
	{
		if (PC.IsValid())
		{
			AZSHUD::Toast(PC->GetPawn(), Message);
		}
	}

	/** The outcome of a purchase or change: the message, plus the "denied" buzz when it was refused. */
	static void Result(const FWeakPC& PC, bool bOk, const FText& Message)
	{
		if (!Message.IsEmpty())
		{
			Say(PC, Message);
		}
		if (!bOk && PC.IsValid())
		{
			PC->PlayMenuSound(AZSPlayerController::EMenuSound::Denied);
		}
	}

	static FText Money(int64 Amount)
	{
		return FText::Format(NSLOCTEXT("ZS", "Money", "${0}"), FText::AsNumber(Amount));
	}

	static FText CashLine(const UZSProfileSubsystem* /*Profile*/)
	{
		// The survivor card in the menu's corner shows cash, level and prestige on every page now.
		return FText::GetEmpty();
	}

	void RestoreView(AZSPlayerController* PC)
	{
		if (!PC)
		{
			return;
		}
		if (PC->IsFrontEnd() && PC->FrontEndCamera.IsValid())
		{
			PC->SetViewTargetWithBlend(PC->FrontEndCamera.Get(), 0.45f, VTBlend_Cubic);
		}
		else if (PC->GetPawn())
		{
			PC->SetViewTargetWithBlend(PC->GetPawn(), 0.3f, VTBlend_Cubic);
		}
	}

	static FZSMenuItem BackItem(const FWeakPC& PC)
	{
		return FZSMenuItem(NSLOCTEXT("ZS", "Back", "BACK"), [PC]() { if (PC.IsValid()) { PC->PopMenu(); } });
	}

	/** Stat card for a weapon class with the given attachments applied. */
	// ---- Gunsmith bars --------------------------------------------------------------------------

	static FZSWeaponStats BuiltStats(FName ItemId, const TArray<FName>& Attachments, const TArray<FZSRolledStat>* Bonuses)
	{
		const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId);
		const AZSWeaponBase* CDO = (E && E->Class) ? E->Class->GetDefaultObject<AZSWeaponBase>() : nullptr;
		FZSWeaponStats S = CDO ? CDO->Stats : FZSWeaponStats();
		for (const FName A : Attachments)
		{
			if (const ZSWeaponCatalog::FAttachment* Att = ZSWeaponCatalog::FindAttachment(A); Att && Att->Apply) { Att->Apply(S); }
		}
		if (Bonuses) { ZSLoot::ApplyBonuses(*Bonuses, S); }
		ZSApplyGamePace(S);
		return S;
	}

	/** Raw scores, higher = better: damage per shot, fire rate, range, accuracy, handling, capacity. */
	static TArray<float> RawBars(const FZSWeaponStats& S)
	{
		float Recoil = 0.f;
		for (const FVector2D& R : S.RecoilPattern) { Recoil += R.Size(); }
		Recoil = S.RecoilPattern.Num() > 0 ? Recoil / S.RecoilPattern.Num() : 0.5f;
		return {
			S.Damage * FMath::Sqrt(static_cast<float>(FMath::Max(1, S.PelletCount))),
			S.FireRateRPM,
			S.FalloffStart,
			-(S.HipSpread + Recoil * 2.f + S.SpreadPerShot),
			-(S.ADSTime * 4.f + S.TacticalReloadTime * 0.5f + S.EquipTime),
			static_cast<float>(S.MagSize) };
	}

	/** Bars as 0.12..1 of the range across every gun in the catalog (factory builds), so they compare. */
	static TArray<float> NormBars(const FZSWeaponStats& S)
	{
		static TArray<FVector2D> Range = []()
		{
			TArray<FVector2D> R;
			R.Init(FVector2D(TNumericLimits<float>::Max(), -TNumericLimits<float>::Max()), 6);
			for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
			{
				if (!E.Class) { continue; }
				const TArray<float> V = RawBars(BuiltStats(E.ItemId, {}, nullptr));
				for (int32 i = 0; i < 6; ++i) { R[i].X = FMath::Min(R[i].X, V[i]); R[i].Y = FMath::Max(R[i].Y, V[i]); }
			}
			return R;
		}();
		const TArray<float> V = RawBars(S);
		TArray<float> Out;
		for (int32 i = 0; i < 6; ++i)
		{
			const float Span = FMath::Max(Range[i].Y - Range[i].X, KINDA_SMALL_NUMBER);
			// Attachments can push past the catalog's best: let it run to the end of the bar, not past it.
			Out.Add(FMath::Clamp(0.12f + 0.88f * (V[i] - Range[i].X) / Span, 0.04f, 1.f));
		}
		return Out;
	}

	static TArray<FZSMenuItem::FStat> WeaponBars(const FZSWeaponStats& S, const FZSWeaponStats* Before = nullptr)
	{
		static const TCHAR* Names[6] = { TEXT("DAMAGE"), TEXT("FIRE RATE"), TEXT("RANGE"), TEXT("ACCURACY"), TEXT("HANDLING"), TEXT("CAPACITY") };
		const TArray<float> V = NormBars(S);
		const TArray<float> B = Before ? NormBars(*Before) : TArray<float>();
		TArray<FZSMenuItem::FStat> Out;
		for (int32 i = 0; i < 6; ++i)
		{
			FZSMenuItem::FStat& St = Out.AddDefaulted_GetRef();
			St.Label = Names[i];
			St.Value = V[i];
			St.Base = Before ? B[i] : -1.f;
		}
		return Out;
	}

	FZSWeaponStats FactoryStats(FName ItemId)
	{
		return BuiltStats(ItemId, {}, nullptr);
	}

	TArray<FZSMenuItem::FStat> StatBars(const FZSWeaponStats& S, const FZSWeaponStats* Before)
	{
		return WeaponBars(S, Before);
	}

	/** One line under the bars: the numbers behind them. */
	static FText StatNumbers(const FZSWeaponStats& S)
	{
		return FText::FromString(FString::Printf(TEXT("%.0f dmg%s  -  %.0f rpm  -  %d rounds  -  %.0f m  -  reload %.1f s"),
			S.Damage, S.PelletCount > 1 ? *FString::Printf(TEXT(" x%d"), S.PelletCount) : TEXT(""), S.FireRateRPM, S.MagSize, S.FalloffStart / 100.f, S.TacticalReloadTime));
	}

	// ---- Map table ------------------------------------------------------------------------------

	void Open(AZSPlayerController* PC, EZSStationType Type)
	{
		switch (Type)
		{
		case EZSStationType::MapTable:  OpenMapTable(PC); break;
		case EZSStationType::Armory:    OpenArmory(PC); break;
		case EZSStationType::Market:    OpenMarket(PC); break;
		case EZSStationType::Character: OpenCharacter(PC); break;
		case EZSStationType::Missions:  OpenMissions(PC); break;
		}
	}

	static TAutoConsoleVariable<float> CVarDeployHold(TEXT("zs.FrontEnd.DeployHold"), 0.6f,
		TEXT("SEAL front end: seconds the deploying card shows before the mission starts loading."));

	void Deploy(AZSPlayerController* PC, FName LevelId)
	{
		const ZSLevelCatalog::FEntry* L = ZSLevelCatalog::Find(LevelId);
		if (!PC || !L || L->MapURL.IsEmpty())
		{
			return;
		}
		FString Map, Options;
		if (!L->MapURL.Split(TEXT("?"), &Map, &Options))
		{
			Map = L->MapURL;
		}
		// Keep the main menu up while the level loads (and if the travel fails); fade the view out.
		PC->CloseAllMenus();
		if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
		// If the travel never happens (bad map), fade back in on the menu rather than sit on black.
		{
			FTimerHandle Undo;
			TWeakObjectPtr<AZSPlayerController> WeakPC(PC);
			PC->GetWorldTimerManager().SetTimer(Undo, FTimerDelegate::CreateWeakLambda(PC, [WeakPC]()
			{
				if (WeakPC.IsValid() && WeakPC->PlayerCameraManager)
				{
					UE_LOG(LogZS, Warning, TEXT("Deploy: still in the hub after 4 s - travel failed?"));
					WeakPC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.3f, FLinearColor::Black, false, false);
				}
			}), 4.f, false);
		}
		UE_LOG(LogZS, Log, TEXT("Deploying to %s"), *L->MapURL);
		if (IsMilitary() && LevelId == TEXT("EmberTide"))
		{
			// The SEAL game: the operation's title card while it loads (drawn for a moment first, then held on screen
			// by the load).
			if (AZSHUD* Hud = Cast<AZSHUD>(PC->GetHUD()))
			{
				Hud->ShowDeployCard(L->DisplayName.ToString().ToUpper(), TEXT("SOUTHERN AFGHANISTAN"),
					TEXT("Task Unit Kestrel. Four operators, one truck, one target. Dusk."));
			}
			FTimerHandle Go;
			TWeakObjectPtr<AZSPlayerController> WeakGo(PC);
			const FString GoMap = Map, GoOptions = Options;
			PC->GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(PC, [WeakGo, GoMap, GoOptions]()
			{
				if (WeakGo.IsValid()) { UGameplayStatics::OpenLevel(WeakGo.Get(), FName(*GoMap), true, GoOptions); }
			}), FMath::Max(0.05f, CVarDeployHold.GetValueOnGameThread()), false);
			return;
		}
		UGameplayStatics::OpenLevel(PC, FName(*Map), true, Options);
	}

	static FText LoadoutSummary(const UZSProfileSubsystem* Profile, int32 Index = -1)
	{
		FString S;
		for (const FText& N : Profile->GetLoadoutNames(Index))
		{
			S += (S.IsEmpty() ? TEXT("") : TEXT(", ")) + N.ToString();
		}
		return FText::FromString(S.IsEmpty() ? (IsMilitary() ? TEXT("(empty - draw a weapon from the quartermaster)") : TEXT("(empty - buy a weapon at the market)")) : S);
	}

	void OpenMapTable(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		const bool bMil = IsMilitary();
		Page.Title = bMil ? NSLOCTEXT("ZS", "OpsTitle", "OPERATIONS") : NSLOCTEXT("ZS", "MapTitle", "MAP TABLE");
		Page.bTheatreMap = bMil;
		Page.Refresh = [WeakPC, bMil](FZSMenuPage& P)
		{
			const UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Subtitle = bMil ? FText::Format(NSLOCTEXT("ZS", "OpsSub", "Choose a theatre.   Operator level {0}   {1}"), FText::AsNumber(Profile->GetLevel()), FText::FromString(RankFor(Profile->GetLevel())))
				: FText::Format(NSLOCTEXT("ZS", "MapSub", "Choose where to deploy.   Your level: {0}"), FText::AsNumber(Profile->GetLevel()));
			P.Items.Reset();
			// Real maps first; the graybox training yard goes last, as practice. (The SEAL game: its own operations only.)
			TArray<const ZSLevelCatalog::FEntry*> Order;
			for (const ZSLevelCatalog::FEntry& L : ZSLevelCatalog::All()) { if (L.Id != TEXT("TestCourse") && (!bMil || L.Id == TEXT("EmberTide"))) { Order.Add(&L); } }
			for (const ZSLevelCatalog::FEntry& L : ZSLevelCatalog::All()) { if (L.Id == TEXT("TestCourse") && !bMil) { Order.Add(&L); } }
			for (const ZSLevelCatalog::FEntry* LP : Order)
			{
				const ZSLevelCatalog::FEntry& L = *LP;
				const bool bUnlocked = Profile->GetUnlockLevel() >= L.RequiredLevel;
				const bool bBuilt = !L.MapURL.IsEmpty();
				FText Value = !bUnlocked ? FText::Format(NSLOCTEXT("ZS", "LockedLvl", "LOCKED - LEVEL {0}"), FText::AsNumber(L.RequiredLevel))
					: (!bBuilt ? NSLOCTEXT("ZS", "ComingSoon", "COMING SOON")
					: (L.Id == TEXT("TestCourse") ? NSLOCTEXT("ZS", "Practice", "PRACTICE")
					: (bMil && L.Id == TEXT("EmberTide") ? NSLOCTEXT("ZS", "OpsAfghan", "AFGHANISTAN") : NSLOCTEXT("ZS", "Available", "AVAILABLE"))));
				const FName Id = L.Id;
				P.Items.Emplace(L.DisplayName, [WeakPC, Id]()
				{
					const UZSProfileSubsystem* Prof = ProfileOf(WeakPC);
					const ZSLevelCatalog::FEntry* Lvl = ZSLevelCatalog::Find(Id);
					if (!Prof || !Lvl) { return; }
					// Deploy confirmation: what's at stake.
					FZSMenuPage Confirm;
					Confirm.Title = FText::Format(NSLOCTEXT("ZS", "DeployTo", "DEPLOY: {0}"), Lvl->DisplayName);
					Confirm.Refresh = [WeakPC, Id](FZSMenuPage& C)
					{
						const UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
						if (!Pr) { return; }
						if (Id == TEXT("EmberTide"))
						{
							// The SEAL mission reads the loadout and writes nothing: there is nothing to lose.
							// (An empty loadout is no trouble either: the team's own rifle and pistol are handed out.)
							C.Subtitle = Pr->GetLoadoutNames(-1).Num() == 0 ? NSLOCTEXT("ZS", "TakingInIssue", "TAKING IN: the team's rifle and pistol")
								: FText::Format(NSLOCTEXT("ZS", "TakingInLine", "TAKING IN: {0}"), LoadoutSummary(Pr));
							C.Items.Reset();
							C.Items.Emplace(NSLOCTEXT("ZS", "DeployNow", "DEPLOY NOW"), [WeakPC, Id]() { if (WeakPC.IsValid()) { Deploy(WeakPC.Get(), Id); } }, FText::GetEmpty(),
								NSLOCTEXT("ZS", "DeployDetailRaid2", "MISSION DOSSIER\nOBJECTIVE: find the Broker in the compound, confirm him with your own eyes, and get the team out to Mule.\nINTEL: about thirty-five Sarab Network fighters, a sentry in each tower, his guard in the main house.\nINSERTION: Mule drops you 125 m south of the gate, behind the ridge.\nTIME: dusk, 18:40 local. Clear, wind off the dunes.\nORDERS: 1 follow, 2 hold, 3 move up, 4 breach. Q and E lean.\n\nNothing is at risk: the guns you take come home whatever happens. No cash or XP yet."));
							C.Items.Emplace(NSLOCTEXT("ZS", "ChangeLoadout", "CHANGE LOADOUT (ARMORY)"), [WeakPC]() { if (WeakPC.IsValid()) { OpenArmory(WeakPC.Get()); } });
							C.Items.Add(BackItem(WeakPC));
							return;
						}
						FText AtRisk = LoadoutSummary(Pr);
						if (Id == TEXT("DeadCity"))
						{
							for (const FText& G : Pr->GetWornPaidGearNames())
							{
								AtRisk = FText::Format(NSLOCTEXT("ZS", "AtRiskJoin", "{0}, {1}"), AtRisk, G);
							}
						}
						C.Subtitle = FText::Format(NSLOCTEXT("ZS", "AtRiskLine", "AT RISK: {0}"), AtRisk);
						const FText Detail = Id == TEXT("DeadCity")
							? NSLOCTEXT("ZS", "DeployDetailExp2", "If you die or abandon the operation you lose the weapons you take (with their attachments), the bought gear you wear, every valuable you find and everything you earn. The exfil opens once the objective is met: call it at the LZ and hold it for 30 seconds to bring it all home.")
							: NSLOCTEXT("ZS", "DeployDetail", "If you die or abandon the run you lose the weapons you take (with their attachments) and everything you earn during the run. Kill the round-20 boss to bring it all home, plus a win bonus.");
						C.Items.Reset();
						const bool bArmed = Pr->GetWeapons().Num() > 0;
						C.Items.Emplace(NSLOCTEXT("ZS", "DeployNow", "DEPLOY NOW"), [WeakPC, Id]() { if (WeakPC.IsValid()) { Deploy(WeakPC.Get(), Id); } },
							bArmed ? FText::GetEmpty() : NSLOCTEXT("ZS", "LoanerTag", "LOANER P9"),
							bArmed ? Detail : NSLOCTEXT("ZS", "NoWeaponsDetail", "You own no weapons, so the quartermaster will hand you a P9 sidearm. Buy better guns at the MARKET."));
						C.Items.Emplace(NSLOCTEXT("ZS", "ChangeLoadout", "CHANGE LOADOUT (ARMORY)"), [WeakPC]() { if (WeakPC.IsValid()) { OpenArmory(WeakPC.Get()); } });
						C.Items.Add(BackItem(WeakPC));
					};
					WeakPC->PushMenu(Confirm);
				}, Value, L.Description, bUnlocked && bBuilt);
				P.Items.Last().Image = L.Thumbnail;
				if (bMil && L.Id == TEXT("EmberTide")) { P.Items.Last().MapAt = FVector2D(31.4, 64.6); }   // Helmand, southern Afghanistan
			}
			if (bMil)
			{
				// The theatres still in planning: on the board, not yet playable.
				struct FPlanned { const TCHAR* Name; const TCHAR* Where; const TCHAR* Brief; double Lat, Lon; };
				static const FPlanned Planned[] = {
					{ TEXT("Operation Night Lantern"), TEXT("BAGHDAD"), TEXT("CLASSIFIED  -  BAGHDAD, IRAQ\nA city block on the east bank of the Tigris, after curfew. A courier for the Sarab Network sleeps three floors up, over a shop that never opens. In through the roof, out before the call to prayer.\n\nIn development."), 33.31, 44.42 },
					{ TEXT("Operation Stone River"), TEXT("ANBAR, IRAQ"), TEXT("CLASSIFIED  -  ANBAR PROVINCE, IRAQ\nA river town on the Euphrates and a bridge the convoy has to cross. Hold the far bank until the trucks are over.\n\nIn development."), 33.42, 43.30 },
					{ TEXT("Operation Glass Harbor"), TEXT("KUWAIT"), TEXT("CLASSIFIED  -  KUWAIT COAST\nA tanker at anchor off the coast, taken in the night. Board her from the water, clear her deck by deck, and bring the crew home.\n\nIn development."), 29.20, 48.45 },
				};
				for (const FPlanned& Pl : Planned)
				{
					FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(Pl.Name), []() {}, FText::FromString(Pl.Where), FText::FromString(Pl.Brief), false);
					It.bGapBefore = &Pl == &Planned[0];
					It.MapAt = FVector2D(Pl.Lat, Pl.Lon);
				}
			}
			P.Items.Add(BackItem(WeakPC));
		};
		PC->PushMenu(Page);
	}

	// ---- Armory ---------------------------------------------------------------------------------

	static void OpenWeaponPage(const FWeakPC& WeakPC, FGuid WeaponId, bool bAmmoOnly = false);

	static AZSStation* FindStation(const FWeakPC& WeakPC, EZSStationType Type)
	{
		if (!WeakPC.IsValid()) { return nullptr; }
		for (TActorIterator<AZSStation> It(WeakPC->GetWorld()); It; ++It)
		{
			if (It->Type == Type) { return *It; }
		}
		return nullptr;
	}

	/** Pick which owned weapon goes in a preset's primary / sidearm slot. */
	static void OpenSlotPicker(const FWeakPC& WeakPC, int32 Loadout, bool bPrimary)
	{
		FZSMenuPage Page;
		Page.Title = FText::Format(bPrimary ? NSLOCTEXT("ZS", "PickPrimary", "LOADOUT {0}: PRIMARY") : NSLOCTEXT("ZS", "PickSidearm", "LOADOUT {0}: SIDEARM"), FText::AsNumber(Loadout + 1));
		Page.GridCols = 4;
		Page.Refresh = [WeakPC, Loadout, bPrimary](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FZSLoadout L = Profile->GetLoadout(Loadout);
			const FGuid Current = bPrimary ? L.Primary : L.Secondary;
			P.Items.Reset();
			for (const FZSInventoryWeapon& W : Profile->GetWeapons())
			{
				const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId);
				if (!E || E->bPrimary != bPrimary) { continue; }
				const FGuid Id = W.InstanceId;
				P.Items.Emplace(Profile->DescribeWeapon(Id), [WeakPC, Loadout, Id]()
				{
					if (UZSProfileSubsystem* Pr = ProfileOf(WeakPC)) { Pr->AssignToLoadout(Loadout, Id); }
					if (WeakPC.IsValid()) { WeakPC->PopMenu(); }
				}, FText::Format(NSLOCTEXT("ZS", "PickGS", "GS {0}"), FText::AsNumber(ZSLoot::GearScore(W))), StatNumbers(BuiltStats(W.ItemId, W.Attachments, &W.Bonuses)));
				P.Items.Last().Stats = WeaponBars(BuiltStats(W.ItemId, W.Attachments, &W.Bonuses));
				P.Items.Last().Image = ZSIcons::Weapon(W.ItemId);
				P.Items.Last().Accent = W.Rarity != EZSRarity::Common ? ZSLoot::RarityColor(W.Rarity) : FLinearColor::Transparent;
				if (Id == Current) { P.Items.Last().Tag = NSLOCTEXT("ZS", "Equipped", "EQUIPPED"); }
			}
			P.Items.Emplace(NSLOCTEXT("ZS", "EmptyTheSlot", "(EMPTY SLOT)"), [WeakPC, Loadout, bPrimary]()
			{
				if (UZSProfileSubsystem* Pr = ProfileOf(WeakPC)) { Pr->ClearLoadoutSlot(Loadout, bPrimary); }
				if (WeakPC.IsValid()) { WeakPC->PopMenu(); }
			});
		};
		WeakPC->PushMenu(Page);
	}

	static void OpenLoadoutPage(const FWeakPC& WeakPC, int32 Loadout)
	{
		FZSMenuPage Page;
		Page.Title = FText::Format(NSLOCTEXT("ZS", "LoadoutN", "LOADOUT {0}"), FText::AsNumber(Loadout + 1));
		// The two guns as pictures (select one to swap it), and the button that makes this the loadout you deploy with.
		Page.GridCols = 2;
		Page.TileAspect = 2.f;
		Page.Refresh = [WeakPC, Loadout](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FZSLoadout L = Profile->GetLoadout(Loadout);
			const bool bActive = Profile->GetActiveLoadoutIndex() == Loadout;
			P.Subtitle = bActive ? NSLOCTEXT("ZS", "LoadoutActive", "This is the loadout you deploy with.") : NSLOCTEXT("ZS", "LoadoutInactive2", "Not the one you deploy with yet.");
			P.Items.Reset();
			const FZSInventoryWeapon* Pri = Profile->FindWeapon(L.Primary);
			const FZSInventoryWeapon* Sec = Profile->FindWeapon(L.Secondary);
			auto Slot = [&P, &Profile, &WeakPC, Loadout](const FZSInventoryWeapon* W, const FGuid& Id, bool bPrimary)
			{
				P.Items.Emplace(W ? Profile->DescribeWeapon(Id) : NSLOCTEXT("ZS", "EmptySlotTile", "EMPTY"), [WeakPC, Loadout, bPrimary]() { OpenSlotPicker(WeakPC, Loadout, bPrimary); },
					W ? FText::Format(NSLOCTEXT("ZS", "PickGS", "GS {0}"), FText::AsNumber(ZSLoot::GearScore(*W))) : NSLOCTEXT("ZS", "PickOne", "CHOOSE"),
					W ? StatNumbers(BuiltStats(W->ItemId, W->Attachments, &W->Bonuses)) : NSLOCTEXT("ZS", "EmptySlotD", "Select to choose a gun for this slot."));
				FZSMenuItem& It = P.Items.Last();
				It.Tag = bPrimary ? NSLOCTEXT("ZS", "PrimarySlot", "PRIMARY") : NSLOCTEXT("ZS", "SidearmSlot", "SIDEARM");
				if (W)
				{
					It.Stats = WeaponBars(BuiltStats(W->ItemId, W->Attachments, &W->Bonuses));
					It.Image = ZSIcons::Weapon(W->ItemId);
					It.Accent = W->Rarity != EZSRarity::Common ? ZSLoot::RarityColor(W->Rarity) : FLinearColor::Transparent;
				}
			};
			Slot(Pri, L.Primary, true);
			Slot(Sec, L.Secondary, false);
			P.Items.Emplace(bActive ? NSLOCTEXT("ZS", "LoadoutIsActive", "DEPLOYING WITH THIS") : NSLOCTEXT("ZS", "SetActive", "DEPLOY WITH THIS LOADOUT"), [WeakPC, Loadout]()
			{
				if (UZSProfileSubsystem* Pr = ProfileOf(WeakPC)) { Pr->SetActiveLoadout(Loadout); }
			}, bActive ? NSLOCTEXT("ZS", "Active", "ACTIVE") : FText::GetEmpty(), NSLOCTEXT("ZS", "SetActiveD", "The loadout you take into the next operation."), !bActive);
		};
		WeakPC->PushMenu(Page);
	}

	static FText WeaponLevelLine(const UZSProfileSubsystem* Profile, FName ItemId)
	{
		int32 XP = 0, Needed = 0;
		Profile->GetWeaponLevelProgress(ItemId, XP, Needed);
		const int32 Level = Profile->GetWeaponLevel(ItemId);
		return Needed > 0
			? FText::Format(NSLOCTEXT("ZS", "WLvlLine", "LV {0}  ({1}/{2} XP)"), FText::AsNumber(Level), FText::AsNumber(XP), FText::AsNumber(Needed))
			: FText::Format(NSLOCTEXT("ZS", "WLvlMax", "LV {0}  (MAX)"), FText::AsNumber(Level));
	}

	/** A YES / BACK page before money is spent on a cosmetic (the highlight previews it; the press buys it). */
	static void ConfirmPurchase(const FWeakPC& WeakPC, const FText& Question, TFunction<void()> OnYes)
	{
		if (!WeakPC.IsValid()) { return; }
		FZSMenuPage Confirm;
		Confirm.Title = Question;
		Confirm.bShowcase = true;
		Confirm.Items.Emplace(NSLOCTEXT("ZS", "BuyYes", "YES, BUY IT"), [WeakPC, OnYes]()
		{
			if (WeakPC.IsValid()) { WeakPC->PopMenu(); }
			OnYes();
		});
		Confirm.Items.Add(BackItem(WeakPC));
		WeakPC->PushMenu(Confirm);
	}

	static void OpenCamoPage(const FWeakPC& WeakPC, FName ItemId)
	{
		FZSMenuPage Page;
		Page.bShowcase = true;
		Page.GridCols = 3;
		Page.Refresh = [WeakPC, ItemId](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Title = FText::Format(NSLOCTEXT("ZS", "CamoTitle", "{0} CAMOS"), FText::FromString(ZSWeaponCatalog::DisplayName(ItemId).ToString().ToUpper()));
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "CamoSub2", "{0}   Camos unlock as the gun levels up (kills with it)"), WeaponLevelLine(Profile, ItemId));
			P.Items.Reset();
			const int32 Level = Profile->GetWeaponLevel(ItemId);
			const FName Current = Profile->GetWeaponCamo(ItemId);
			// Earned camos by level, then the premium ones by price.
			TArray<ZSWeaponCatalog::FCamo> Sorted = ZSWeaponCatalog::Camos();
			Sorted.StableSort([](const ZSWeaponCatalog::FCamo& A, const ZSWeaponCatalog::FCamo& B)
			{
				if ((A.Price > 0) != (B.Price > 0)) { return B.Price > 0; }
				return A.Price > 0 ? A.Price < B.Price : A.RequiredLevel < B.RequiredLevel;
			});
			for (const ZSWeaponCatalog::FCamo& C : Sorted)
			{
				const bool bOn = Current == C.Id || (Current.IsNone() && C.Id == TEXT("NONE"));
				const bool bPremium = C.Price > 0;
				const bool bOwned = Profile->OwnsCamo(C.Id);
				const bool bLocked = bPremium ? (!bOwned && Profile->GetCash() < C.Price) : Level < C.RequiredLevel;
				const FName Id = C.Id;
				P.Items.Emplace(C.DisplayName, [WeakPC, ItemId, Id]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					const ZSWeaponCatalog::FCamo* Cm = ZSWeaponCatalog::FindCamo(Id);
					if (!Pr || !Cm) { return; }
					if (Cm->Price > 0 && !Pr->OwnsCamo(Id))
					{
						ConfirmPurchase(WeakPC, FText::Format(NSLOCTEXT("ZS", "BuyCamoQ", "BUY {0} CAMO FOR ${1}?"), FText::FromString(Cm->DisplayName.ToString().ToUpper()),
							FText::AsNumber(Cm->Price)), [WeakPC, ItemId, Id]()
						{
							FText Msg2;
							if (UZSProfileSubsystem* Pr2 = ProfileOf(WeakPC)) { Result(WeakPC, Pr2->SetWeaponCamo(ItemId, Id, Msg2), Msg2); }
						});
						return;
					}
					FText Msg;
					Result(WeakPC, Pr->SetWeaponCamo(ItemId, Id, Msg), Msg);
				}, bOn ? FText::GetEmpty()
					: (bPremium ? (bOwned ? NSLOCTEXT("ZS", "CamoOwned", "OWNED") : FText::Format(NSLOCTEXT("ZS", "CamoPrice", "${0}"), FText::AsNumber(C.Price)))
						: (bLocked ? FText::Format(NSLOCTEXT("ZS", "CamoLvl", "WEAPON LV {0}"), FText::AsNumber(C.RequiredLevel)) : FText::GetEmpty())),
					bPremium ? (bOwned ? NSLOCTEXT("ZS", "CamoPremOwned", "PREMIUM. Yours: wear it on any gun.")
						: FText::Format(NSLOCTEXT("ZS", "CamoPremBuy", "PREMIUM - ${0}. Buy once, wear it on every gun you own. Never lost."), FText::AsNumber(C.Price)))
					: (C.Id == TEXT("NONE") ? NSLOCTEXT("ZS", "CamoFactoryD", "The gun as it left the factory.")
						: FText::Format(NSLOCTEXT("ZS", "CamoEarnD2", "Earned at weapon level {0}: kills with this gun level it up. Painted over the whole gun - body, rails, magazine and attachments.{1}"),
							FText::AsNumber(C.RequiredLevel),
							C.Metal > 0.5f ? NSLOCTEXT("ZS", "CamoGoldD", "\n\nA mastery camo: polished gold.")
							: (C.Emissive > 0.5f ? NSLOCTEXT("ZS", "CamoAbyssD", "\n\nThe top mastery camo: it glows in the dark.") : FText::GetEmpty()))), !bLocked);
				// The camo on a rifle (the icon studio's picture); the bare pattern if that picture is missing.
				P.Items.Last().Image = C.Texture ? ZSIcons::Camo(C.Id) + TEXT("|") + ZSWeaponCatalog::CamoTexturePath(C) : ZSIcons::Camo(C.Id);
				if (bOn) { P.Items.Last().Tag = NSLOCTEXT("ZS", "CamoOn", "EQUIPPED"); }
				if (C.Tracer.A > 0.f)
				{
					P.Items.Last().Detail = FText::Format(NSLOCTEXT("ZS", "CamoTracerD", "{0}\n\nTRACERS: this camo fires {1} tracers."), P.Items.Last().Detail, C.TracerName);
					P.Items.Last().Accent = FLinearColor(C.Tracer.R, C.Tracer.G, C.Tracer.B, 1.f);
				}
				// Try it on the gun on the bench as the highlight passes (locked ones too: what you're working towards).
				P.Items.Last().OnFocus = [WeakPC, Id]()
				{
					if (AZSStation* Bench = FindStation(WeakPC, EZSStationType::Armory)) { Bench->PreviewCamo(Id); }
				};
			}
		};
		WeakPC->PushMenu(Page);
	}

	static void OpenCharmPage(const FWeakPC& WeakPC, FName ItemId)
	{
		FZSMenuPage Page;
		Page.bShowcase = true;
		Page.GridCols = 3;
		Page.TileAspect = 1.f;
		Page.Refresh = [WeakPC, ItemId](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Title = FText::Format(NSLOCTEXT("ZS", "CharmTitle", "{0} CHARM"), FText::FromString(ZSWeaponCatalog::DisplayName(ItemId).ToString().ToUpper()));
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "CharmSub", "{0}   Buy a charm once, hang it on any gun. Never lost."), CashLine(Profile));
			P.Items.Reset();
			const FName Current = Profile->GetWeaponCharm(ItemId);
			for (const ZSWeaponCatalog::FCharm& C : ZSWeaponCatalog::Charms())
			{
				const bool bOn = Current == C.Id || (Current.IsNone() && C.Id == TEXT("NONE"));
				const bool bOwned = Profile->OwnsCharm(C.Id);
				const FName Id = C.Id;
				P.Items.Emplace(C.DisplayName, [WeakPC, ItemId, Id]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					const ZSWeaponCatalog::FCharm* Ch = ZSWeaponCatalog::FindCharm(Id);
					if (!Pr || !Ch) { return; }
					if (!Pr->OwnsCharm(Id))
					{
						ConfirmPurchase(WeakPC, FText::Format(NSLOCTEXT("ZS", "BuyCharmQ", "BUY {0} FOR ${1}?"), FText::FromString(Ch->DisplayName.ToString().ToUpper()),
							FText::AsNumber(Ch->Price)), [WeakPC, ItemId, Id]()
						{
							FText Msg2;
							if (UZSProfileSubsystem* Pr2 = ProfileOf(WeakPC)) { Result(WeakPC, Pr2->SetWeaponCharm(ItemId, Id, Msg2), Msg2); }
						});
						return;
					}
					FText Msg;
					Result(WeakPC, Pr->SetWeaponCharm(ItemId, Id, Msg), Msg);
				}, bOn ? FText::GetEmpty() : (bOwned ? (C.Price > 0 ? NSLOCTEXT("ZS", "CharmOwned", "OWNED") : FText::GetEmpty())
					: FText::Format(NSLOCTEXT("ZS", "CharmPrice", "${0}"), FText::AsNumber(C.Price))),
					C.Blurb, bOwned || Profile->GetCash() >= C.Price);
				if (C.Mesh) { P.Items.Last().Image = ZSIcons::Charm(C.Id); }
				if (bOn) { P.Items.Last().Tag = NSLOCTEXT("ZS", "CharmOn", "EQUIPPED"); }
				P.Items.Last().OnFocus = [WeakPC, Id]()
				{
					if (AZSStation* Bench = FindStation(WeakPC, EZSStationType::Armory)) { Bench->PreviewCharm(Id); }
				};
			}
		};
		WeakPC->PushMenu(Page);
	}

	static void OpenLevelsPage(const FWeakPC& WeakPC)
	{
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "LevelsTitle", "WEAPON LEVELS");
		Page.GridCols = 4;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Subtitle = NSLOCTEXT("ZS", "LevelsSub", "Every gun starts at level 1. Kills with it level it up and unlock its attachments and camos.");
			P.Items.Reset();
			for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
			{
				const FName Id = E.ItemId;
				FString Next;
				const int32 Level = Profile->GetWeaponLevel(Id);
				for (const FName AttId : E.Attachments)
				{
					const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttId);
					if (A && A->RequiredLevel > Level) { Next += FString::Printf(TEXT("LV %d  %s\n"), A->RequiredLevel, *A->DisplayName.ToString()); }
				}
				for (const ZSWeaponCatalog::FCamo& C : ZSWeaponCatalog::Camos())
				{
					if (C.Price <= 0 && C.RequiredLevel > Level) { Next += FString::Printf(TEXT("LV %d  %s camo\n"), C.RequiredLevel, *C.DisplayName.ToString()); }
				}
				P.Items.Emplace(E.DisplayName, [WeakPC, Id]() { OpenCamoPage(WeakPC, Id); }, FText::Format(NSLOCTEXT("ZS", "LvShort", "LV {0}"), FText::AsNumber(Level)),
					FText::Format(NSLOCTEXT("ZS", "LevelsDetail2", "{0}\n\nComing up:\n{1}\nSelect to pick a camo."), WeaponLevelLine(Profile, Id), FText::FromString(Next.IsEmpty() ? TEXT("Everything unlocked.") : Next)));
				P.Items.Last().Image = ZSIcons::Weapon(Id);
			}
		};
		WeakPC->PushMenu(Page);
	}

	static void OpenWeaponPage(const FWeakPC& WeakPC, FGuid WeaponId, bool bAmmoOnly)
	{
		// bAmmoOnly: the gun's AMMO tile opens this same page with only the three loads on it.
		FZSMenuPage Page;
		Page.bShowcase = true;
		Page.GridCols = 3;
		Page.TileAspect = 1.f;   // each part on its own tile, beside the gun
		Page.Refresh = [WeakPC, WeaponId, bAmmoOnly](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			const FZSInventoryWeapon* W = Profile ? Profile->FindWeapon(WeaponId) : nullptr;
			const ZSWeaponCatalog::FEntry* E = W ? ZSWeaponCatalog::Find(W->ItemId) : nullptr;
			P.Items.Reset();
			if (!W || !E)
			{
				P.Title = NSLOCTEXT("ZS", "WeaponGone", "WEAPON");
				P.Items.Add(BackItem(WeakPC));
				return;
			}
			P.Title = FText::FromString(Profile->DescribeWeapon(WeaponId).ToString().ToUpper());
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "WeaponSub2", "{0}   {1}   Attachments {2}/{3}   (removing an attachment scraps it)"),
				CashLine(Profile), WeaponLevelLine(Profile, W->ItemId), FText::AsNumber(W->Attachments.Num()), FText::AsNumber(ZSWeaponCatalog::MaxAttachments));
			if (bAmmoOnly)
			{
				P.Title = FText::Format(NSLOCTEXT("ZS", "AmmoPageTitle", "{0}  AMMO"), P.Title);
				P.Subtitle = FText::Format(NSLOCTEXT("ZS", "AmmoPageSub", "{0}   {1}   One load per gun"), CashLine(Profile), WeaponLevelLine(Profile, W->ItemId));
			}
			if (!bAmmoOnly)
			{
				// Loot: rarity, gear score and rolled bonuses.
				FString Lines = FString::Printf(TEXT("%s gun, gear score %d."), *ZSLoot::RarityName(W->Rarity).ToString(), ZSLoot::GearScore(*W));
				for (const FZSRolledStat& B : W->Bonuses) { Lines += TEXT("\n") + ZSLoot::BonusText(B).ToString(); }
				if (W->Bonuses.Num() == 0) { Lines += IsMilitary() ? TEXT("\nNo bonus stats.") : TEXT("\nNo bonus stats. Rarer guns drop from zombies in a run - survive it to keep them."); }
				P.Items.Emplace(FText::Format(NSLOCTEXT("ZS", "GearScoreItem3", "GS {0}"), FText::AsNumber(ZSLoot::GearScore(*W))), []() {},
					FText::GetEmpty(), FText::FromString(Lines), false);
				P.Items.Last().Tag = ZSLoot::RarityName(W->Rarity);
				P.Items.Last().Accent = W->Rarity != EZSRarity::Common ? ZSLoot::RarityColor(W->Rarity) : FLinearColor::Transparent;
			}
			for (const FName AttId : E->Attachments)
			{
				const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttId);
				if (!A) { continue; }
				if ((A->Slot == EZSAttachmentSlot::Ammo) != bAmmoOnly) { continue; }   // the loads have their own page
				const bool bFitted = W->Attachments.Contains(AttId);
				const FText Why = Profile->CanFitAttachment(WeaponId, AttId);
				const FText Label = A->DisplayName;
				FText Value = bFitted ? NSLOCTEXT("ZS", "RemoveTag", "REMOVE")
					: (Profile->GetWeaponLevel(W->ItemId) < A->RequiredLevel ? FText::Format(NSLOCTEXT("ZS", "WLvlTag", "WEAPON LV {0}"), FText::AsNumber(A->RequiredLevel)) : Money(A->Price));
				FText Detail = FText::Format(NSLOCTEXT("ZS", "AttSlotLine", "{0}.  {1}"), ZSWeaponCatalog::SlotName(A->Slot), A->Description);
				if (bFitted)
				{
					Detail = FText::Format(NSLOCTEXT("ZS", "AttFittedLine", "{0}\n\nFitted. Select to remove it (removing scraps it)."), Detail);
				}
				else if (!Why.IsEmpty())
				{
					Detail = FText::Format(NSLOCTEXT("ZS", "AttWhy", "{0}\n\n{1}"), Detail, Why);
				}
				if (E->Class && (E->Class->IsChildOf(AZSWeapon_Pistol::StaticClass()) || E->Class->IsChildOf(AZSWeapon_TacticalAR::StaticClass())))
				{
					// The animated pack guns are one fixed model: the part won't show on the bench or in hand.
					Detail = FText::Format(NSLOCTEXT("ZS", "AttNoModel", "{0}\n\nThis gun's model doesn't show attachments - the stats still change."), Detail);
				}
				P.Items.Emplace(Label, [WeakPC, WeaponId, AttId, bFitted]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					if (!Pr) { return; }
					if (bFitted)
					{
						Pr->RemoveAttachment(WeaponId, AttId);
						Say(WeakPC, NSLOCTEXT("ZS", "AttRemoved", "Attachment removed."));
					}
					else
					{
						FText Msg;
						Result(WeakPC, Pr->BuyAttachment(WeaponId, AttId, Msg), Msg);
					}
				}, Value, Detail, bFitted || Why.IsEmpty());
				P.Items.Last().Image = ZSIcons::Attachment(AttId);
				P.Items.Last().Tag = bFitted ? NSLOCTEXT("ZS", "FittedBadge", "FITTED") : FText::FromString(ZSWeaponCatalog::SlotName(A->Slot).ToString().ToUpper());
				// The bars show what this attachment does to the gun as it is built now (green gains, red costs).
				TArray<FName> After = W->Attachments;
				if (bFitted)
				{
					After.Remove(AttId);
				}
				else
				{
					After.RemoveAll([A](FName X) { const ZSWeaponCatalog::FAttachment* F = ZSWeaponCatalog::FindAttachment(X); return F && F->Slot == A->Slot; });
					After.Add(AttId);
				}
				const FZSWeaponStats Now = BuiltStats(W->ItemId, W->Attachments, &W->Bonuses);
				P.Items.Last().Stats = WeaponBars(BuiltStats(W->ItemId, After, &W->Bonuses), &Now);
				// Highlighted: the gun on the bench shows the build with this attachment on (or off).
				P.Items.Last().OnFocus = [WeakPC, ItemId = W->ItemId, After, Slot = (int32)A->Slot]()
				{
					if (AZSStation* Bench = FindStation(WeakPC, EZSStationType::Armory))
					{
						Bench->ShowWeaponPreview(ItemId, After);
						Bench->SetPreviewFocus(Slot);   // the camera closes in on that part
					}
				};
			}
			if (!bAmmoOnly)
			{
				// One row for the three loads.
				FText Load = NSLOCTEXT("ZS", "AmmoStandard", "Standard");
				FName LoadId = TEXT("AMMO_HP");
				for (const FName AttId : W->Attachments)
				{
					const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttId);
					if (A && A->Slot == EZSAttachmentSlot::Ammo) { Load = A->DisplayName; LoadId = AttId; }
				}
				P.Items.Emplace(NSLOCTEXT("ZS", "AmmoItem", "AMMO"), [WeakPC, WeaponId]() { OpenWeaponPage(WeakPC, WeaponId, true); }, Load,
					NSLOCTEXT("ZS", "AmmoItemDetail", "Hollow-point for soft targets, armour-piercing for plated targets, incendiary to set them alight."));
				P.Items.Last().Image = ZSIcons::Attachment(LoadId);
			}
			if (!bAmmoOnly)
			{
				const FName ItemId = W->ItemId;
				const ZSWeaponCatalog::FCamo* Camo = ZSWeaponCatalog::FindCamo(Profile->GetWeaponCamo(ItemId));
				P.Items.Emplace(NSLOCTEXT("ZS", "CamoItem", "CAMO"), [WeakPC, ItemId]() { OpenCamoPage(WeakPC, ItemId); },
					Camo ? Camo->DisplayName : NSLOCTEXT("ZS", "CamoFactory", "Factory"), NSLOCTEXT("ZS", "CamoItemDetail", "Pattern for every gun of this type."));
				if (Camo) { P.Items.Last().Image = Camo->Texture ? ZSIcons::Camo(Camo->Id) + TEXT("|") + ZSWeaponCatalog::CamoTexturePath(*Camo) : ZSIcons::Camo(Camo->Id); }
				const ZSWeaponCatalog::FCharm* Charm = ZSWeaponCatalog::FindCharm(Profile->GetWeaponCharm(ItemId));
				P.Items.Emplace(NSLOCTEXT("ZS", "CharmItem", "CHARM"), [WeakPC, ItemId]() { OpenCharmPage(WeakPC, ItemId); },
					Charm ? Charm->DisplayName : NSLOCTEXT("ZS", "CharmNoneShort", "None"), NSLOCTEXT("ZS", "CharmItemDetail", "A trinket on a chain, hung off the gun. It swings as you move."));
				if (Charm && Charm->Mesh) { P.Items.Last().Image = ZSIcons::Charm(Charm->Id); }
			}
			if (!bAmmoOnly)
			{
			const int32 SellPrice = Profile->GetSellPrice(WeaponId);
			P.Items.Emplace(NSLOCTEXT("ZS", "SellWeapon", "SELL"), [WeakPC, WeaponId]()
			{
				FZSMenuPage Confirm;
				Confirm.Title = NSLOCTEXT("ZS", "SellConfirm", "SELL THIS WEAPON?");
				Confirm.Items.Emplace(NSLOCTEXT("ZS", "SellYes", "YES, SELL IT"), [WeakPC, WeaponId]()
				{
					FText Msg;
					if (UZSProfileSubsystem* Pr = ProfileOf(WeakPC); Pr && Pr->SellWeapon(WeaponId, Msg)) { Say(WeakPC, Msg); }
					if (WeakPC.IsValid()) { WeakPC->PopMenu(); WeakPC->PopMenu(); }
				});
				Confirm.Items.Add(BackItem(WeakPC));
				WeakPC->PushMenu(Confirm);
			}, Money(SellPrice), NSLOCTEXT("ZS", "SellDetail", "Sells the gun and its attachments for 40% of what they cost."));
			}
			const FZSWeaponStats Built = BuiltStats(W->ItemId, W->Attachments, &W->Bonuses);
			const FText Numbers = StatNumbers(Built);
			const TArray<FZSMenuItem::FStat> Bars = WeaponBars(Built);
			for (FZSMenuItem& I : P.Items)
			{
				I.Detail = I.Detail.IsEmpty() ? Numbers : FText::Format(NSLOCTEXT("ZS", "DetailWithCard", "{0}\n\n{1}"), I.Detail, Numbers);
				if (I.Stats.Num() == 0) { I.Stats = Bars; }
				if (!I.OnFocus)
				{
					// Any other row: the gun as it is built now.
					I.OnFocus = [WeakPC, ItemId = W->ItemId, Fitted = W->Attachments]()
					{
						if (AZSStation* Bench = FindStation(WeakPC, EZSStationType::Armory))
						{
							Bench->ShowWeaponPreview(ItemId, Fitted);
							Bench->SetPreviewFocus(-1);   // the whole gun
						}
					};
				}
			}
			// Gunsmith: the gun on the armory bench shows what is fitted right now.
			if (AZSStation* Bench = FindStation(WeakPC, EZSStationType::Armory))
			{
				Bench->ShowWeaponPreview(W->ItemId, W->Attachments);
			}
		};
		if (AZSStation* Bench = bAmmoOnly ? nullptr : FindStation(WeakPC, EZSStationType::Armory))   // the ammo page sits on the gun's page
		{
			Bench->GetPreviewCamera()->SetActive(true);
			WeakPC->SetViewTargetWithBlend(Bench, 0.35f, VTBlend_Cubic);
			TWeakObjectPtr<AZSStation> WeakBench(Bench);
			Page.OnClosed = [WeakPC, WeakBench]()
			{
				RestoreView(WeakPC.Get());
				if (WeakBench.IsValid()) { WeakBench->HideWeaponPreview(); WeakBench->GetPreviewCamera()->SetActive(false); }
			};
		}
		WeakPC->PushMenu(Page);
	}

	void OpenArmory(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "ArmoryTitle", "LOADOUT");
		Page.GridCols = 3;
		Page.TileAspect = 2.f;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "ArmorySub", "{0}   Weapons {1}/{2}"), CashLine(Profile),
				FText::AsNumber(Profile->GetWeapons().Num()), FText::AsNumber(UZSProfileSubsystem::MaxWeapons));
			P.Items.Reset();
			// Each loadout as a picture of its main gun (the sidearm when it has none).
			for (int32 i = 0; i < UZSProfileSubsystem::NumLoadouts; ++i)
			{
				const bool bActive = Profile->GetActiveLoadoutIndex() == i;
				const FZSLoadout L = Profile->GetLoadout(i);
				const FZSInventoryWeapon* Pri = Profile->FindWeapon(L.Primary);
				const FZSInventoryWeapon* Sec = Profile->FindWeapon(L.Secondary);
				P.Items.Emplace(FText::Format(NSLOCTEXT("ZS", "LoadoutN", "LOADOUT {0}"), FText::AsNumber(i + 1)),
					[WeakPC, i]() { OpenLoadoutPage(WeakPC, i); },
					Pri ? Profile->DescribeWeapon(L.Primary) : (Sec ? Profile->DescribeWeapon(L.Secondary) : NSLOCTEXT("ZS", "EmptyLoadout", "EMPTY")), LoadoutSummary(Profile, i));
				FZSMenuItem& It = P.Items.Last();
				if (const FZSInventoryWeapon* Main = Pri ? Pri : Sec) { It.Image = ZSIcons::Weapon(Main->ItemId); }
				if (bActive) { It.Tag = NSLOCTEXT("ZS", "Active", "ACTIVE"); }
			}
			P.Items.Emplace(NSLOCTEXT("ZS", "WeaponLevels", "WEAPON LEVELS & CAMOS"), [WeakPC]() { OpenLevelsPage(WeakPC); },
				FText::GetEmpty(), NSLOCTEXT("ZS", "WeaponLevelsDetail", "Every gun type's level, what it unlocks next, and its camo."));
			P.Items.Last().Image = ZSIcons::Camo(TEXT("FLECKTARN"));
			P.Items.Emplace(NSLOCTEXT("ZS", "LoadoutGunsmith", "GUNSMITH"), [WeakPC]() { if (AZSPlayerController* C = WeakPC.Get()) { OpenGunsmith(C); } },
				FText::Format(NSLOCTEXT("ZS", "GunCountTag", "{0} GUNS"), FText::AsNumber(Profile->GetWeapons().Num())),
				IsMilitary() ? NSLOCTEXT("ZS", "LoadoutGunsmithDetailMil", "Attachments, camos and charms for the guns you own. A gun goes into the field as you built it.")
					: NSLOCTEXT("ZS", "LoadoutGunsmithDetail", "Attachments, camos and charms for the guns you own. A gun goes into the run as you built it."));
			P.Items.Last().Image = ZSIcons::Attachment(TEXT("OPT_HOLO"));
		};
		PC->PushMenu(Page);
	}

	// ---- Market ---------------------------------------------------------------------------------

	// The camp buys what you brought out of the city: by kind (all of a kind at once) or the lot. Or keep it.
	static void OpenStashPage(const FWeakPC& WeakPC)
	{
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "StashTitle", "SELL VALUABLES");
		Page.GridCols = 4;   // each kind of valuable as a picture
		Page.TileAspect = 1.f;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "StashSub", "{0}   The camp pays full value. Keep what you like - it waits in your stash."), CashLine(Profile));
			P.Items.Reset();
			// Group by kind, most valuable groups first.
			struct FGroup { FName Id; FString Name; uint8 Tier = 0; int32 Count = 0; int32 Value = 0; };
			TArray<FGroup> Groups;
			for (const FZSValuable& V : Profile->GetStash())
			{
				FGroup* G = Groups.FindByPredicate([&V](const FGroup& X) { return X.Id == V.Id; });
				if (!G) { G = &Groups.AddDefaulted_GetRef(); G->Id = V.Id; G->Name = V.Name; G->Tier = V.Tier; }
				++G->Count;
				G->Value += V.Value;
			}
			Groups.Sort([](const FGroup& A, const FGroup& B) { return A.Value > B.Value; });
			const int32 Total = Profile->GetStashValue();
			for (const FGroup& G : Groups)
			{
				const FName Id = G.Id;
				P.Items.Emplace(FText::FromString(G.Name), [WeakPC, Id]()
				{
					FText Msg;
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					const bool bOk = Pr && Pr->SellStash(Id, Msg) > 0;
					Result(WeakPC, bOk, Msg);
				}, Money(G.Value), FText::Format(NSLOCTEXT("ZS", "StashGroupDetail", "{0}. Sell all {1} to the camp for {2}."),
					ZSValuableCatalog::TierName(G.Tier), FText::AsNumber(G.Count), Money(G.Value)));
				FZSMenuItem& It = P.Items.Last();
				It.Image = ZSIcons::Valuable(G.Id);
				It.Tag = FText::Format(NSLOCTEXT("ZS", "StashCount", "x{0}"), FText::AsNumber(G.Count));
				It.Accent = G.Tier > 0 ? ZSValuableCatalog::TierColor(G.Tier) : FLinearColor::Transparent;
			}
			// Sell everything: last, and only after a YES (the camp would take the lot on one stray press).
			const int32 Count = Profile->GetStash().Num();
			P.Items.Emplace(FText::Format(NSLOCTEXT("ZS", "SellAll2", "SELL EVERYTHING ({0} {0}|plural(one=ITEM,other=ITEMS))"), Count), [WeakPC, Count, Total]()
			{
				if (!WeakPC.IsValid()) { return; }
				FZSMenuPage Confirm;
				Confirm.Title = NSLOCTEXT("ZS", "SellAllConfirmTitle", "SELL EVERYTHING?");
				Confirm.Subtitle = FText::Format(NSLOCTEXT("ZS", "SellAllConfirmSub", "All {0} {0}|plural(one=item,other=items) in your stash go to the camp for {1}."), Count, Money(Total));
				Confirm.Items.Emplace(NSLOCTEXT("ZS", "SellAllYes", "YES, SELL IT ALL"), [WeakPC]()
				{
					FText Msg;
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					const bool bOk = Pr && Pr->SellStash(NAME_None, Msg) > 0;
					if (WeakPC.IsValid()) { WeakPC->PopMenu(); }
					Result(WeakPC, bOk, Msg);
				}, Money(Total));
				Confirm.Items.Add(BackItem(WeakPC));
				WeakPC->PushMenu(Confirm);
			}, Money(Total), NSLOCTEXT("ZS", "SellAllDetail", "Sell the whole stash to the camp at full value. You'll be asked to confirm."), Total > 0);
			P.Items.Last().Image = Groups.Num() ? ZSIcons::Valuable(Groups[0].Id) : ZSIcons::Misc(TEXT("Valuables"));   // the most valuable thing stands for the lot
			P.Items.Last().Tag = NSLOCTEXT("ZS", "SellAllTag", "ALL");
			if (Groups.Num() == 0)
			{
				P.Items.Last().Detail = NSLOCTEXT("ZS", "StashEmpty", "Nothing in your stash yet. Valuables you bring out of an operation wait here.");
			}
		};
		WeakPC->PushMenu(Page);
	}

	void OpenCharacter(AZSPlayerController* PC);

	void OpenMarket(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		Page.Title = IsMilitary() ? NSLOCTEXT("ZS", "QmTitle", "QUARTERMASTER") : NSLOCTEXT("ZS", "MarketTitle", "MARKET");
		Page.GridCols = 4;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FTimespan Left = UZSProfileSubsystem::TimeToMarketRefresh();
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "MarketSub", "{0}   New stock in {1}h {2}m"), CashLine(Profile),
				FText::AsNumber(Left.GetHours()), FText::AsNumber(Left.GetMinutes()));
			P.Items.Reset();
			// What you brought back from the city, first: the camp buys it. (Not in the SEAL game: nothing is looted.)
			if (!IsMilitary())
			{
				const int32 N = Profile->GetStash().Num();
				P.Items.Emplace(FText::Format(NSLOCTEXT("ZS", "SellValuables", "SELL VALUABLES ({0})"), FText::AsNumber(N)),
					[WeakPC]() { OpenStashPage(WeakPC); }, N > 0 ? Money(Profile->GetStashValue()) : NSLOCTEXT("ZS", "StashNone", "STASH EMPTY"),
					NSLOCTEXT("ZS", "SellValuablesDetail", "Valuables you extracted from the city. The camp buys them at full value, or keep them in your stash."), N > 0);
				P.Items.Last().Image = ZSIcons::Misc(TEXT("Valuables"));
			}
			// The other counters: outfits and gear (the locker), attachments and camos (the armory).
			P.Items.Emplace(NSLOCTEXT("ZS", "MarketGear", "OUTFITS & GEAR"), [WeakPC]() { if (AZSPlayerController* C = WeakPC.Get()) { OpenCharacter(C); } },
				IsMilitary() ? NSLOCTEXT("ZS", "MarketGearTagMil", "OPERATOR") : NSLOCTEXT("ZS", "MarketGearTag", "SURVIVOR"),
				IsMilitary() ? NSLOCTEXT("ZS", "MarketGearDetailMil", "Head wraps, face wraps, tops, trousers, packs, belts and kit for your operator.")
					: NSLOCTEXT("ZS", "MarketGearDetail", "Masks, head gear, tops, trousers, packs, belts and kit. Each piece adds armor in a run.\n\nBought gear you wear on an expedition is lost if you die out there."), true);
			P.Items.Last().Image = ZSIcons::Misc(TEXT("Gear"));
			P.Items.Emplace(NSLOCTEXT("ZS", "MarketMods", "ATTACHMENTS & CAMOS"), [WeakPC]() { if (AZSPlayerController* C = WeakPC.Get()) { OpenGunsmith(C); } },
				NSLOCTEXT("ZS", "MarketModsTag", "GUNSMITH"),
				IsMilitary() ? NSLOCTEXT("ZS", "MarketModsDetailMil", "Fit optics, grips, muzzles and magazines to the guns you own, and paint them. The gun goes into the field as you built it.")
					: NSLOCTEXT("ZS", "MarketModsDetail", "Fit optics, grips, muzzles and magazines to the guns you own, and paint them. The gun goes into the run as you built it."), true);
			P.Items.Last().Image = ZSIcons::Attachment(TEXT("OPT_HOLO"));
			for (const FZSMarketOffer& O : Profile->GetMarketOffers())
			{
				const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(O.ItemId);
				if (!E) { continue; }
				const bool bLocked = Profile->GetUnlockLevel() < E->RequiredLevel;
				FText Value = bLocked ? FText::Format(NSLOCTEXT("ZS", "LvlTag", "LEVEL {0}"), FText::AsNumber(E->RequiredLevel)) : Money(O.Price);
				FText Label = E->DisplayName;
				FString Note;
				if (O.bDeal) { Note += FText::Format(NSLOCTEXT("ZS", "DealNote", "Today's deal: {0} (usually {1}).\n"), Money(O.Price), Money(O.FullPrice)).ToString(); }
				if (O.bStarter) { Note += NSLOCTEXT("ZS", "StarterNote", "Always in stock.\n").ToString(); }
				FText Detail = FText::Format(NSLOCTEXT("ZS", "OfferDetail2", "{3}{0}\n\n{1}\n\nSlot: {2}"), E->Description, StatNumbers(BuiltStats(E->ItemId, {}, nullptr)),
					E->bPrimary ? NSLOCTEXT("ZS", "Primary", "Primary") : NSLOCTEXT("ZS", "Sidearm", "Sidearm"), FText::FromString(Note.IsEmpty() ? Note : Note + TEXT("\n")));
				const FName Id = O.ItemId;
				P.Items.Emplace(Label, [WeakPC, Id]()
				{
					FText Msg;
					const bool bOk = [&]() { UZSProfileSubsystem* Pr = ProfileOf(WeakPC); return Pr && Pr->BuyWeapon(Id, Msg); }();
					Result(WeakPC, bOk, Msg);
				}, Value, Detail, !bLocked && Profile->GetCash() >= O.Price);
				P.Items.Last().Stats = WeaponBars(BuiltStats(Id, {}, nullptr));
				P.Items.Last().Image = ZSIcons::Weapon(Id);
				if (O.bDeal && !bLocked) { P.Items.Last().Tag = NSLOCTEXT("ZS", "DealBadge", "DEAL"); }
			}
		};
		PC->PushMenu(Page);
	}

	// ---- Placeholders (filled in by later milestones) --------------------------------------------

	static void PlaceholderPage(AZSPlayerController* PC, const FText& Title, const FText& Detail)
	{
		FZSMenuPage Page;
		Page.Title = Title;
		FWeakPC WeakPC(PC);
		FZSMenuItem Back = BackItem(WeakPC);
		Back.Detail = Detail;
		Page.Items.Add(Back);
		PC->PushMenu(Page);
	}

	// Wearable gear for one slot: buy (and wear) or wear / take off owned pieces.
	static void OpenGearPage(const FWeakPC& WeakPC, ZSGearCatalog::ESlot Slot)
	{
		FZSMenuPage Page;
		Page.Title = FText::Format(NSLOCTEXT("ZS", "GearTitle", "{0} GEAR"), ZSGearCatalog::SlotName(Slot));
		Page.bShowcase = true;   // the description goes to the right column, off the survivor
		Page.GridCols = 3;
		Page.TileAspect = 1.f;
		// Highlight a piece and the survivor wears it (before you pay); leaving the page puts their own gear back.
		TWeakObjectPtr<AZSStation> WeakLocker(FindStation(WeakPC, EZSStationType::Character));
		Page.bTurnSurvivor = WeakLocker.IsValid();   // see the back of a pack or vest before buying it
		auto TryOn = [WeakPC, WeakLocker, Slot](FName Id)
		{
			UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
			if (!Pr || !WeakLocker.IsValid()) { return; }
			FZSCharacterLook L = Pr->GetLook();
			ZSGearCatalog::WornIn(L, Slot) = Id;
			WeakLocker->PreviewLook(L);
		};
		Page.OnClosed = [WeakLocker]() { if (WeakLocker.IsValid()) { WeakLocker->ClearPreviewLook(); } };
		Page.Refresh = [WeakPC, Slot, TryOn](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FZSCharacterLook Look = Profile->GetLook();
			const FName Worn = ZSGearCatalog::WornIn(Look, Slot);
			const bool bModularLook = Look.Body == ZSCharacterCatalog::ModularBody;
			P.Subtitle = IsMilitary() ? FText::Format(NSLOCTEXT("ZS", "GearSubMil", "{0}   Uniform and kit for your operator."), CashLine(Profile))
				: FText::Format(NSLOCTEXT("ZS", "GearSub", "{0}   Each piece adds armor in a run. Bought gear worn on an expedition is lost if you die."), CashLine(Profile));
			P.Items.Reset();
			P.Items.Emplace(NSLOCTEXT("ZS", "GearNone", "NOTHING"), [WeakPC, Slot]()
			{
				if (UZSProfileSubsystem* Pr = ProfileOf(WeakPC)) { Pr->ClearGear((int32)Slot); }
			}, FText::GetEmpty(),
				Slot == ZSGearCatalog::ESlot::Top || Slot == ZSGearCatalog::ESlot::Legs ? NSLOCTEXT("ZS", "GearIssue", "Standard issue colours.") : FText::GetEmpty(), !Worn.IsNone());
			P.Items.Last().OnFocus = [TryOn]() { TryOn(NAME_None); };
			if (Worn.IsNone()) { P.Items.Last().Tag = NSLOCTEXT("ZS", "GearWorn", "WORN"); }
			for (const ZSGearCatalog::FGear& G : ZSGearCatalog::All())
			{
				if (G.Slot != Slot || (G.bModularOnly && !bModularLook)) { continue; }
				const bool bOwned = Profile->OwnsGear(G.Id);
				const bool bLocked = Profile->GetUnlockLevel() < G.RequiredLevel;
				const FText Value = G.Id == Worn ? FText::GetEmpty()
					: bOwned ? NSLOCTEXT("ZS", "GearWear", "WEAR")
					: bLocked ? FText::Format(NSLOCTEXT("ZS", "LvlTag", "LEVEL {0}"), FText::AsNumber(G.RequiredLevel))
					: Money(G.Price);
				const FName Id = G.Id;
				P.Items.Emplace(GearName(G), [WeakPC, Id]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					const ZSGearCatalog::FGear* Gear = ZSGearCatalog::Find(Id);
					if (!Pr || !Gear) { return; }
					auto Buy = [WeakPC, Id]()
					{
						FText Msg;
						const bool bOk = [&]() { UZSProfileSubsystem* P2 = ProfileOf(WeakPC); return P2 && P2->BuyGear(Id, Msg); }();
						Result(WeakPC, bOk, Msg);
					};
					if (!Pr->OwnsGear(Id) && Gear->Price > 0)
					{
						ConfirmPurchase(WeakPC, FText::Format(NSLOCTEXT("ZS", "BuyGearQ2", "BUY {0} (+{1} ARMOR) FOR ${2}?"), FText::FromString(GearName(*Gear).ToString().ToUpper()),
							FText::AsNumber(FMath::RoundToInt(Gear->Armor)), FText::AsNumber(Gear->Price)), Buy);
						return;
					}
					Buy();
				}, Value, IsMilitary() ? GearLine(G) : FText::Format(NSLOCTEXT("ZS", "GearDetail2", "+{0} max armor in a run.\n\n{1}"), FText::AsNumber(FMath::RoundToInt(G.Armor)), G.Description),
					G.Id != Worn && (bOwned || (!bLocked && Profile->GetCash() >= G.Price)));
				P.Items.Last().OnFocus = [TryOn, Id]() { TryOn(Id); };
				P.Items.Last().Image = ZSIcons::Gear(G.Id);
				if (G.Id == Worn) { P.Items.Last().Tag = NSLOCTEXT("ZS", "GearWorn", "WORN"); }
				else if (bOwned) { P.Items.Last().Tag = NSLOCTEXT("ZS", "GearOwnedTag", "OWNED"); }
			}
		};
		if (WeakPC.IsValid()) { WeakPC->PushMenu(Page); }
	}

	// ---- The survivor's collections: bodies, glove sets and glove tints, as pictures ----------------------------------

	/** One of the three: Kind 0 bodies, 1 glove sets, 2 glove tints. Highlight one and the survivor at the locker
	 *  shows it; choosing a glove set or a tint turns "match gloves" off. */
	static void OpenLookPage(const FWeakPC& WeakPC, int32 Kind)
	{
		FZSMenuPage Page;
		Page.Title = Kind == 0 ? (IsMilitary() ? NSLOCTEXT("ZS", "BodiesTitleMil", "BODIES") : NSLOCTEXT("ZS", "BodiesTitle", "SURVIVORS")) : Kind == 1 ? NSLOCTEXT("ZS", "GlovesTitle", "GLOVES") : NSLOCTEXT("ZS", "TintsTitle", "GLOVE TINT");
		Page.bShowcase = true;
		Page.GridCols = 3;
		Page.TileAspect = 1.f;
		TWeakObjectPtr<AZSStation> WeakLocker(FindStation(WeakPC, EZSStationType::Character));
		Page.bTurnSurvivor = WeakLocker.IsValid();
		auto With = [Kind](FZSCharacterLook L, int32 I)
		{
			if (Kind == 0) { L.Body = I; return L; }
			if (L.bMatchArms)
			{
				L.Arms = ZSCharacterCatalog::ResolveArms(L);
				L.Tint = ZSCharacterCatalog::ResolveTint(L);
				L.bMatchArms = false;
			}
			if (Kind == 1) { L.Arms = I; } else { L.Tint = I; }
			return L;
		};
		auto TryOn = [WeakPC, WeakLocker, With](int32 I)
		{
			UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
			if (Pr && WeakLocker.IsValid()) { WeakLocker->PreviewLook(With(Pr->GetLook(), I)); }
		};
		Page.OnClosed = [WeakLocker]() { if (WeakLocker.IsValid()) { WeakLocker->ClearPreviewLook(); } };
		Page.Refresh = [WeakPC, Kind, TryOn, With](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FZSCharacterLook Look = Profile->GetLook();
			const int32 Level = Profile->GetUnlockLevel(), Rank = Profile->GetPrestige();
			const int32 Current = Kind == 0 ? Look.Body : Kind == 1 ? ZSCharacterCatalog::ResolveArms(Look) : ZSCharacterCatalog::ResolveTint(Look);
			const int32 ArmsShown = ZSCharacterCatalog::ResolveArms(Look);
			P.Subtitle = Kind == 0 ? NSLOCTEXT("ZS", "BodiesSub", "Who goes in. Outfits you own are never lost.")
				: Look.bMatchArms ? NSLOCTEXT("ZS", "GlovesSubMatch", "Match gloves is on: picking one here turns it off.")
				: IsMilitary() ? NSLOCTEXT("ZS", "GlovesSubMil", "What your hands wear, on the gun and on your operator.")
				: NSLOCTEXT("ZS", "GlovesSub", "What your hands wear, on the gun and on your survivor.");
			P.Items.Reset();
			const int32 Count = Kind == 0 ? ZSCharacterCatalog::Bodies().Num() : Kind == 1 ? ZSCharacterCatalog::Arms().Num() : ZSCharacterCatalog::Tints().Num();
			for (int32 I = 0; I < Count; ++I)
			{
				FText Name, Lock;
				if (Kind == 0)
				{
					const ZSCharacterCatalog::FBody& B = ZSCharacterCatalog::Bodies()[I];
					Name = BodyName(I);
					if (Level < B.RequiredLevel) { Lock = FText::Format(NSLOCTEXT("ZS", "LvlTag", "LEVEL {0}"), FText::AsNumber(B.RequiredLevel)); }
				}
				else if (Kind == 1)
				{
					const ZSCharacterCatalog::FArms& A = ZSCharacterCatalog::Arms()[I];
					Name = A.DisplayName;
					if (Level < A.RequiredLevel) { Lock = FText::Format(NSLOCTEXT("ZS", "LvlTag", "LEVEL {0}"), FText::AsNumber(A.RequiredLevel)); }
				}
				else
				{
					const ZSCharacterCatalog::FTint& T = ZSCharacterCatalog::Tints()[I];
					Name = T.DisplayName;
					if (Rank < T.RequiredPrestige) { Lock = FText::Format(NSLOCTEXT("ZS", "PrestigeTag", "PRESTIGE {0}"), FText::AsNumber(T.RequiredPrestige)); }
				}
				const bool bWorn = I == Current && !(Kind > 0 && Look.bMatchArms);
				const bool bLocked = !Lock.IsEmpty();
				const FText Detail = Kind == 0
					? (I == ZSCharacterCatalog::ModularBody
						? (IsMilitary() ? NSLOCTEXT("ZS", "BodyModDMil", "The modular body: tops, trousers, packs, belts and kit from the quartermaster go on this one.")
							: NSLOCTEXT("ZS", "BodyModD", "The modular survivor: tops, trousers, packs, belts and kit from the market go on this one."))
						: (IsMilitary() ? NSLOCTEXT("ZS", "BodyDMil", "A body in its own clothes. Face and head gear go on any body.")
							: NSLOCTEXT("ZS", "BodyD", "A survivor in their own clothes. Face and head gear go on any survivor.")))
					: Kind == 1 ? (IsMilitary() ? NSLOCTEXT("ZS", "ArmsDMil", "On your hands in first person, and on your operator.") : NSLOCTEXT("ZS", "ArmsD", "On your hands in first person, and on your survivor."))
					: NSLOCTEXT("ZS", "TintD", "A colour over the gloves you wear.");
				P.Items.Emplace(Name, [WeakPC, I, Kind, With, bLocked, Lock]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					if (!Pr) { return; }
					if (bLocked)
					{
						Result(WeakPC, false, FText::Format(NSLOCTEXT("ZS", "LookLocked", "UNLOCKS AT {0}"), Lock));
						return;
					}
					Pr->SetLook(With(Pr->GetLook(), I));
				}, bWorn ? FText::GetEmpty() : bLocked ? Lock : NSLOCTEXT("ZS", "GearWear", "WEAR"), Detail, !bWorn && !bLocked);
				FZSMenuItem& It = P.Items.Last();
				It.OnFocus = [TryOn, I]() { TryOn(I); };   // locked ones too: see it before you earn it (nothing is saved)
				if (bWorn) { It.Tag = NSLOCTEXT("ZS", "GearWorn", "WORN"); }
				if (Kind == 0) { It.Image = ZSIcons::Body(I); }
				else if (Kind == 1) { It.Image = ZSIcons::Gloves(I); }
				else
				{
					const FLinearColor C = ZSCharacterCatalog::Tints()[I].Color;
					if (C.A > 0.f) { It.Swatch = FLinearColor(C.R, C.G, C.B, 1.f); }
					else { It.Image = ZSIcons::Gloves(ArmsShown); }   // factory: the gloves in their own colours
				}
			}
		};
		if (WeakPC.IsValid()) { WeakPC->PushMenu(Page); }
	}

	void OpenCharacter(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);

		// Look through the locker's preview camera while the menu is open.
		AZSStation* Locker = nullptr;
		for (TActorIterator<AZSStation> It(PC->GetWorld()); It; ++It)
		{
			if (It->Type == EZSStationType::Character) { Locker = *It; break; }
		}

		FZSMenuPage Page;
		Page.Title = IsMilitary() ? NSLOCTEXT("ZS", "OperatorTitle", "OPERATOR") : NSLOCTEXT("ZS", "LockerTitle", "SURVIVOR");
		Page.bHideDetail = true;
		Page.bTurnSurvivor = Locker != nullptr;
		Page.GridCols = 3;
		Page.TileAspect = 1.f;   // what they wear, as pictures: one tile a slot
		if (Locker)
		{
			Locker->GetPreviewCamera()->SetActive(true);
			PC->SetViewTargetWithBlend(Locker, 0.4f, VTBlend_Cubic);
			TWeakObjectPtr<AZSStation> WeakLocker(Locker);
			Page.OnClosed = [WeakPC, WeakLocker]()
			{
				RestoreView(WeakPC.Get());
				if (WeakLocker.IsValid())
				{
					WeakLocker->GetPreviewCamera()->SetActive(false);
					WeakLocker->ResetSurvivorTurn();   // the main menu shows them facing the camera
				}
			};
		}

		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			const FZSCharacterLook Look = Profile->GetLook();
			const auto& Bodies = ZSCharacterCatalog::Bodies();
			const auto& Arms = ZSCharacterCatalog::Arms();
			const auto& Tints = ZSCharacterCatalog::Tints();
			P.Subtitle = NSLOCTEXT("ZS", "LockerSub2", "Select to change. Outfits you own are never lost.");
			P.Items.Reset();

			if (IsMilitary())
			{
				// The SEAL game: the team's issue, or your own look (saved as LookVersion 2).
				const bool bIssue = WearsTeamIssue(Look);
				P.Items.Emplace(bIssue ? NSLOCTEXT("ZS", "LkIssueOn", "TEAM ISSUE") : NSLOCTEXT("ZS", "LkIssueOwn", "OWN LOOK"), [WeakPC]()
				{
					UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
					if (!Pr) { return; }
					FZSCharacterLook L = Pr->GetLook();
					const bool bWasIssue = WearsTeamIssue(L);
					L.LookVersion = bWasIssue ? 2 : 1;
					Pr->SetLook(L);
					UE_LOG(LogZS, Log, TEXT("Operator: %s."), bWasIssue ? TEXT("own look") : TEXT("team issue"));
				}, bIssue ? NSLOCTEXT("ZS", "LkIssueSwitchOwn", "SWITCH TO OWN") : NSLOCTEXT("ZS", "LkIssueSwitchIssue", "SWITCH TO ISSUE"),
					bIssue ? NSLOCTEXT("ZS", "LkIssueOnD", "UNIFORM\n\nTask Unit Kestrel's issue: a black head wrap, a long shemagh, a dark top, field cargo, a pouch belt and a radio. Select to wear your own look instead and change it piece by piece.")
						: NSLOCTEXT("ZS", "LkIssueOwnD", "UNIFORM\n\nYour own look, piece by piece below. Select to go back to the team's issue (your own look is kept)."));
				P.Items.Last().Tag = NSLOCTEXT("ZS", "LkIssueTag", "UNIFORM");
				P.Items.Last().Image = ZSIcons::Body(ZSCharacterCatalog::ModularBody);
				if (bIssue)
				{
					// What the issue is made of, as pictures (worn, not owned: nothing to buy or change here).
					const FZSCharacterLook Issue = WornLook(Look);
					for (int32 SlotI = 0; SlotI < (int32)ZSGearCatalog::ESlot::Count; ++SlotI)
					{
						const ZSGearCatalog::ESlot Slot = (ZSGearCatalog::ESlot)SlotI;
						const ZSGearCatalog::FGear* Worn = ZSGearCatalog::Find(ZSGearCatalog::WornIn(Issue, Slot));
						if (!Worn) { continue; }
						P.Items.Emplace(GearName(*Worn), []() {}, FText::GetEmpty(),
							FText::Format(NSLOCTEXT("ZS", "LkIssuePieceD", "{0}\n\nPart of the team's issue. Switch to your own look to change it."), ZSGearCatalog::SlotName(Slot)), false);
						P.Items.Last().Tag = ZSGearCatalog::SlotName(Slot);
						P.Items.Last().Image = ZSIcons::Gear(Worn->Id);
					}
					return;
				}
			}
			const int32 ArmsShown = ZSCharacterCatalog::ResolveArms(Look);
			const int32 TintShown = ZSCharacterCatalog::ResolveTint(Look);
			P.Items.Emplace(Bodies.IsValidIndex(Look.Body) ? BodyName(Look.Body) : NSLOCTEXT("ZS", "LkBody", "SURVIVOR"), [WeakPC]() { OpenLookPage(WeakPC, 0); },
				FText::GetEmpty(), IsMilitary() ? NSLOCTEXT("ZS", "LkBodyDMil", "WHO GOES IN\n\nSelect to see every body. The modular body takes the uniform pieces: tops, trousers, belts and kit.")
					: NSLOCTEXT("ZS", "LkBodyD", "WHO GOES IN\n\nSelect to see every survivor."));
			P.Items.Last().Tag = IsMilitary() ? NSLOCTEXT("ZS", "LkBodyTagMil", "BODY") : NSLOCTEXT("ZS", "LkBodyTag", "SURVIVOR");
			P.Items.Last().Image = ZSIcons::Body(Look.Body);
			P.Items.Emplace(NSLOCTEXT("ZS", "LkMatch2", "MATCH GLOVES"), [WeakPC]()
			{
				UZSProfileSubsystem* Pr = ProfileOf(WeakPC);
				if (!Pr) { return; }
				FZSCharacterLook L = Pr->GetLook();
				if (L.bMatchArms)
				{
					// Start custom from what the outfit was showing.
					L.Arms = ZSCharacterCatalog::ResolveArms(L);
					L.Tint = ZSCharacterCatalog::ResolveTint(L);
				}
				L.bMatchArms = !L.bMatchArms;
				Pr->SetLook(L);
			}, Look.bMatchArms ? NSLOCTEXT("ZS", "On", "ON") : NSLOCTEXT("ZS", "Off", "OFF"), NSLOCTEXT("ZS", "LkMatchD", "On: the gloves take the outfit's own colours. Off: pick the gloves and their tint yourself."));
			P.Items.Last().Image = ZSIcons::Gloves(ArmsShown);
			P.Items.Emplace(Arms[ArmsShown].DisplayName, [WeakPC]() { OpenLookPage(WeakPC, 1); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "LkArmsD", "GLOVES\n\nSelect to see every glove set."));
			P.Items.Last().Tag = NSLOCTEXT("ZS", "LkArms", "GLOVES");
			P.Items.Last().Image = ZSIcons::Gloves(ArmsShown);
			P.Items.Emplace(Tints[TintShown].DisplayName, [WeakPC]() { OpenLookPage(WeakPC, 2); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "LkTintD", "GLOVE TINT\n\nSelect to see every tint."));
			P.Items.Last().Tag = NSLOCTEXT("ZS", "LkTint", "GLOVE TINT");
			if (Tints[TintShown].Color.A > 0.f) { P.Items.Last().Swatch = FLinearColor(Tints[TintShown].Color.R, Tints[TintShown].Color.G, Tints[TintShown].Color.B, 1.f); }
			else { P.Items.Last().Image = ZSIcons::Gloves(ArmsShown); }
			for (int32 SlotI = 0; SlotI < (int32)ZSGearCatalog::ESlot::Count; ++SlotI)
			{
				const ZSGearCatalog::ESlot Slot = (ZSGearCatalog::ESlot)SlotI;
				if (Slot >= ZSGearCatalog::ESlot::Top && Look.Body != ZSCharacterCatalog::ModularBody) { continue; }   // only the modular survivor has these parts
				const ZSGearCatalog::FGear* Worn = ZSGearCatalog::Find(ZSGearCatalog::WornIn(Look, Slot));
				P.Items.Emplace(Worn ? GearName(*Worn) : FText::Format(NSLOCTEXT("ZS", "LkGearEmpty", "NO {0} GEAR"), ZSGearCatalog::SlotName(Slot)), [WeakPC, Slot]() { OpenGearPage(WeakPC, Slot); },
					FText::GetEmpty(), IsMilitary() ? FText::Format(NSLOCTEXT("ZS", "LkGearDetailMil", "{0} GEAR\n\nSelect to see every piece for this slot."), ZSGearCatalog::SlotName(Slot))
						: FText::Format(NSLOCTEXT("ZS", "LkGearDetail", "{0} GEAR\n\nSelect to see every piece for this slot. Each adds armor in a run."), ZSGearCatalog::SlotName(Slot)));
				P.Items.Last().Tag = ZSGearCatalog::SlotName(Slot);
				if (Worn) { P.Items.Last().Image = ZSIcons::Gear(Worn->Id); }
			}
		};
		PC->PushMenu(Page);
	}

	void OpenMissions(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "MissionsTitle", "CONTRACTS");
		Page.GridCols = 3;   // each contract as a picture of what it's about
		Page.TileAspect = 1.5f;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			const UZSMissionSubsystem* Missions = WeakPC.IsValid() ? UZSMissionSubsystem::Get(WeakPC.Get()) : nullptr;
			if (!Missions) { return; }
			const FTimespan D = UZSMissionSubsystem::TimeToDailyReset();
			const FTimespan W = UZSMissionSubsystem::TimeToWeeklyReset();
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "MissionsSub", "Dailies reset in {0}h {1}m   Weeklies in {2}d {3}h   Story chapter {4}/{5}"),
				FText::AsNumber(D.GetHours()), FText::AsNumber(D.GetMinutes()), FText::AsNumber(W.GetDays()), FText::AsNumber(W.GetHours()),
				FText::AsNumber(FMath::Min(Missions->GetStoryChapter() + 1, Missions->GetStoryChapterCount())), FText::AsNumber(Missions->GetStoryChapterCount()));
			P.Items.Reset();
			if (const UZSProfileSubsystem* Pr = ProfileOf(WeakPC))
			{
				const int32 Rank = Pr->GetPrestige();
				if (Rank >= UZSProfileSubsystem::MaxPrestige)
				{
					P.Items.Emplace(NSLOCTEXT("ZS", "PrMasterLabel", "PRESTIGE   Master"), []() {}, NSLOCTEXT("ZS", "PrMaxTag", "MAXED"),
						NSLOCTEXT("ZS", "PrMasterDetail", "You have reached the final prestige rank. Every bonus and cosmetic is yours."));
					P.Items.Last().Image = ZSIcons::Body(ZSCharacterCatalog::ModularBody);
				}
				else
				{
					FString Rewards;
					for (const FText& T : UZSProfileSubsystem::PrestigeRewards(Rank + 1)) { Rewards += TEXT("- ") + T.ToString() + TEXT("\n"); }
					const FText Detail = FText::Format(NSLOCTEXT("ZS", "PrDetail", "Prestige to rank {0} ({1}) once you reach level {2}.\n\nYour level goes back to 1 and climbs again at {3}% of the usual XP. You KEEP every weapon, attachment, outfit, unlock and all your cash.\n\nRewards:\n{4}"),
						FText::AsNumber(Rank + 1), UZSProfileSubsystem::PrestigeTier(Rank + 1), FText::AsNumber(UZSProfileSubsystem::MaxLevel),
						FText::AsNumber(FMath::RoundToInt(UZSProfileSubsystem::PrestigeXPScale * 100.f)), FText::FromString(Rewards));
					const bool bCan = Pr->CanPrestige();
					const FText Value = bCan ? NSLOCTEXT("ZS", "PrReady", "READY")
						: FText::Format(NSLOCTEXT("ZS", "PrLevelTag", "LEVEL {0}/{1}"), FText::AsNumber(Pr->GetLevel()), FText::AsNumber(UZSProfileSubsystem::MaxLevel));
					const FText Label = Rank > 0
						? FText::Format(NSLOCTEXT("ZS", "PrLabelRank", "PRESTIGE   Rank {0} ({1})  >  {2}"), FText::AsNumber(Rank), UZSProfileSubsystem::PrestigeTier(Rank), FText::AsNumber(Rank + 1))
						: NSLOCTEXT("ZS", "PrLabel", "PRESTIGE");
					P.Items.Emplace(Label, [WeakPC]()
					{
						UZSProfileSubsystem* Prof = ProfileOf(WeakPC);
						if (!Prof || !WeakPC.IsValid()) { return; }
						if (!Prof->CanPrestige())
						{
							FText Msg;
							Prof->DoPrestige(Msg);   // only builds the "reach level" message
							Result(WeakPC, false, Msg);
							return;
						}
						FZSMenuPage Confirm;
						Confirm.Title = NSLOCTEXT("ZS", "PrConfirmTitle", "PRESTIGE?");
						Confirm.Refresh = [WeakPC](FZSMenuPage& C)
						{
							const UZSProfileSubsystem* Q = ProfileOf(WeakPC);
							if (!Q) { return; }
							C.Subtitle = FText::Format(NSLOCTEXT("ZS", "PrConfirmSub", "Rank {0} ({1}). Level resets to 1. Weapons, cash, outfits and unlocks are kept."),
								FText::AsNumber(Q->GetPrestige() + 1), UZSProfileSubsystem::PrestigeTier(Q->GetPrestige() + 1));
							C.Items.Reset();
							C.Items.Emplace(NSLOCTEXT("ZS", "PrConfirm", "CONFIRM PRESTIGE"), [WeakPC]()
							{
								UZSProfileSubsystem* Z = ProfileOf(WeakPC);
								if (!Z || !WeakPC.IsValid()) { return; }
								FText Msg;
								Z->DoPrestige(Msg);
								WeakPC->PopMenu();
								Say(WeakPC, Msg);
							});
							C.Items.Add(BackItem(WeakPC));
						};
						WeakPC->PushMenu(Confirm);
					}, Value, Detail);
					P.Items.Last().Image = ZSIcons::Body(ZSCharacterCatalog::ModularBody);
					P.Items.Last().Tag = NSLOCTEXT("ZS", "PrTag", "PRESTIGE");
				}
			}
			// What each contract is about, as a picture.
			auto Picture = [](const FZSMission& M) -> FString
			{
				const bool bAlt = (FCrc::StrCrc32(*M.Id.ToString()) & 1) != 0;   // the same picture for a contract every session
				switch (M.Stat)
				{
				case EZSMissionStat::AlphaKills: return ZSIcons::Zombie(TEXT("DOCTOR_HEAD"));
				case EZSMissionStat::Headshots:
				case EZSMissionStat::Kills:
				case EZSMissionStat::RunnerKills:
				case EZSMissionStat::MultiKills: return ZSIcons::Zombie(bAlt ? TEXT("DOCTOR_HEAD") : TEXT("CITY_HEAD"));
				case EZSMissionStat::PlatesBroken: return ZSIcons::Gear(TEXT("BACK_RIG"));
				case EZSMissionStat::CratesUsed:
				case EZSMissionStat::CratesSearched: return ZSIcons::Valuable(TEXT("ArmsCrate"));
				case EZSMissionStat::PickupsCollected: return ZSIcons::Valuable(TEXT("GoBag"));
				case EZSMissionStat::ValueExtracted: return ZSIcons::Valuable(TEXT("Gold"));
				default: return ZSIcons::Valuable(TEXT("Radio"));   // getting out alive: the exfil radio
				}
			};
			const FText RuleText = NSLOCTEXT("ZS", "MissionRule2", "Progress made in a run counts once you get out alive (extract). Die out there and that run's progress is lost. Rewards are paid automatically.");
			for (const FZSMissionStatus& St : Missions->GetActive())
			{
				const TCHAR* Kind = St.Mission.Kind == EZSMissionKind::Daily ? TEXT("DAILY") : (St.Mission.Kind == EZSMissionKind::Weekly ? TEXT("WEEKLY") : TEXT("STORY"));
				// A story chapter's title is "CHAPTER 3 - NAME: what to do": the row shows the chapter, the card the task.
				FString Title = St.Mission.Title.ToString(), Task;
				FString Head;
				if (Title.Split(TEXT(": "), &Head, &Task))
				{
					Title = Head;
					if (Task.Len() > 0) { Task[0] = FChar::ToUpper(Task[0]); Task += TEXT("."); }
				}
				const FText Label = FText::FromString(Title);
				const FText Value = St.bComplete ? NSLOCTEXT("ZS", "MissionDoneTag", "COMPLETE")
					: FText::Format(NSLOCTEXT("ZS", "MissionProgress", "{0} / {1}"), FText::AsNumber(St.Saved), FText::AsNumber(St.Mission.Target));
				const FText Detail = FText::Format(NSLOCTEXT("ZS", "MissionDetail2", "{3}Reward: {0} XP and ${1}\n\n{2}"),
					FText::AsNumber(St.Mission.RewardXP), FText::AsNumber(St.Mission.RewardCash), RuleText,
					FText::FromString(Task.IsEmpty() ? FString() : Task + TEXT("\n\n")));
				P.Items.Emplace(Label, []() {}, Value, Detail);
				FZSMenuItem& It = P.Items.Last();
				It.Image = Picture(St.Mission);
				It.Tag = FText::FromString(Kind);
				It.Accent = St.bComplete ? FLinearColor(0.35f, 0.85f, 0.4f) : FLinearColor::Transparent;
			}
			if (Missions->GetStoryChapter() >= Missions->GetStoryChapterCount())
			{
				P.Items.Emplace(NSLOCTEXT("ZS", "StoryDone", "STORY   All chapters complete"), []() {}, NSLOCTEXT("ZS", "MissionDoneTag", "COMPLETE"));
			}
		};
		PC->PushMenu(Page);
	}

	// ---- Front-end (main menu) ------------------------------------------------------------------

	void OpenGunsmith(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "GunsmithTitle", "GUNSMITH");
		Page.GridCols = 4;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			P.Subtitle = NSLOCTEXT("ZS", "GunsmithSub", "Pick a gun to fit attachments and camos. What you build here is the gun you carry in.");
			P.Items.Reset();
			for (const FZSInventoryWeapon& W : Profile->GetWeapons())
			{
				const FGuid Id = W.InstanceId;
				// Two of the same gun tell apart by rarity and gear score (its level is the gun type's, shared).
				P.Items.Emplace(Profile->DescribeWeapon(Id), [WeakPC, Id]() { OpenWeaponPage(WeakPC, Id); },
					FText::Format(NSLOCTEXT("ZS", "GunRowTagGS", "GS {0}"), FText::AsNumber(ZSLoot::GearScore(W))),
					FText::Format(NSLOCTEXT("ZS", "GunRowDetail2", "{0} gun.  {1}\n\n{2}"), ZSLoot::RarityName(W.Rarity), WeaponLevelLine(Profile, W.ItemId),
						StatNumbers(BuiltStats(W.ItemId, W.Attachments, &W.Bonuses))));
				P.Items.Last().Stats = WeaponBars(BuiltStats(W.ItemId, W.Attachments, &W.Bonuses));
				P.Items.Last().Accent = W.Rarity != EZSRarity::Common ? ZSLoot::RarityColor(W.Rarity) : FLinearColor::Transparent;
				P.Items.Last().Image = ZSIcons::Weapon(W.ItemId);
				const FZSLoadout Active = Profile->GetLoadout(Profile->GetActiveLoadoutIndex());
				if (Active.Primary == Id || Active.Secondary == Id) { P.Items.Last().Tag = NSLOCTEXT("ZS", "InLoadout", "EQUIPPED"); }
			}
			if (Profile->GetWeapons().Num() == 0)
			{
				P.Items.Emplace((IsMilitary() ? NSLOCTEXT("ZS", "GunsmithEmptyQm", "NO GUNS YET - SEE THE QUARTERMASTER") : NSLOCTEXT("ZS", "GunsmithEmpty", "NO GUNS YET - VISIT THE MARKET")), [WeakPC]() { if (WeakPC.IsValid()) { WeakPC->PopMenu(); OpenMarket(WeakPC.Get()); } });
			}
		};
		PC->PushMenu(Page);
	}

	void OpenOptions(AZSPlayerController* PC)
	{
		if (!PC) { return; }
		FWeakPC WeakPC(PC);
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "OptionsTitle", "OPTIONS");
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSGameUserSettings* S = UZSGameUserSettings::Get();
			if (!S || !WeakPC.IsValid()) { return; }
			P.Subtitle = NSLOCTEXT("ZS", "OptionsSub", "Select a setting to change it. Saved straight away.");
			P.Items.Reset();
			auto OnOff = [](bool b) { return b ? NSLOCTEXT("ZS", "On", "ON") : NSLOCTEXT("ZS", "Off", "OFF"); };
			auto Cycle = [](float Current, std::initializer_list<float> Steps)
			{
				const TArray<float> V(Steps);
				for (float X : V) { if (X > Current + 0.01f) { return X; } }
				return V[0];
			};
			P.Items.Emplace(NSLOCTEXT("ZS", "OptFov", "FIELD OF VIEW"), [WeakPC, Cycle]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSFov(Cycle(UZSGameUserSettings::Get()->FieldOfView, { 80.f, 85.f, 90.f, 95.f, 100.f, 105.f, 110.f })); }
			}, FText::AsNumber(FMath::RoundToInt(S->FieldOfView)), NSLOCTEXT("ZS", "OptFovD", "How wide you see. 90 is the default."));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptPadSens", "CONTROLLER LOOK SPEED"), [WeakPC, Cycle]()
			{
				UZSGameUserSettings* X = UZSGameUserSettings::Get();
				if (WeakPC.IsValid()) { WeakPC->ZSSens(Cycle(X->GamepadLookSensitivity, { 0.6f, 0.8f, 1.f, 1.2f, 1.4f, 1.6f, 1.8f }), X->MouseSensitivity); }
			}, FText::FromString(FString::Printf(TEXT("%.1f"), S->GamepadLookSensitivity)));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptMouseSens", "MOUSE SENSITIVITY"), [WeakPC, Cycle]()
			{
				UZSGameUserSettings* X = UZSGameUserSettings::Get();
				if (WeakPC.IsValid()) { WeakPC->ZSSens(X->GamepadLookSensitivity, Cycle(X->MouseSensitivity, { 0.4f, 0.6f, 0.8f, 1.f, 1.2f, 1.5f, 2.f })); }
			}, FText::FromString(FString::Printf(TEXT("%.1f"), S->MouseSensitivity)));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptInvert", "INVERT LOOK"), [WeakPC]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSInvertY(!UZSGameUserSettings::Get()->bInvertGamepadY); }
			}, OnOff(S->bInvertGamepadY));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptAssist", "AIM ASSIST (CONTROLLER)"), [WeakPC]()
			{
				const UZSGameUserSettings* X = UZSGameUserSettings::Get();
				const float Next = !X->bAimAssist ? 1.f : (X->AimAssistStrength < 1.2f ? 1.5f : 0.f);
				if (WeakPC.IsValid()) { WeakPC->ZSAimAssist(Next); }
			}, !S->bAimAssist ? NSLOCTEXT("ZS", "Off", "OFF") : (S->AimAssistStrength >= 1.2f ? NSLOCTEXT("ZS", "Strong", "STRONG") : NSLOCTEXT("ZS", "Default", "DEFAULT")));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptNumbers", "DAMAGE NUMBERS"), [WeakPC]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSDamageNumbers(!UZSGameUserSettings::Get()->bShowDamageNumbers); }
			}, OnOff(S->bShowDamageNumbers));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptBob", "HEAD BOB"), [WeakPC]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSHeadBob(!UZSGameUserSettings::Get()->bHeadBob); }
			}, OnOff(S->bHeadBob));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptFlashes", "REDUCE FLASHES"), [WeakPC]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSReduceFlashes(!UZSGameUserSettings::Get()->bReduceFlashes); }
			}, OnOff(S->bReduceFlashes), NSLOCTEXT("ZS", "OptFlashesD", "On: flickering lights become a smooth dim."));
			P.Items.Emplace(NSLOCTEXT("ZS", "OptGore", "GORE"), [WeakPC]()
			{
				if (WeakPC.IsValid()) { WeakPC->ZSGore((UZSGameUserSettings::Get()->GoreLevel + 2) % 3); }
			}, S->GoreLevel >= 2 ? NSLOCTEXT("ZS", "GoreFull", "FULL") : (S->GoreLevel == 1 ? NSLOCTEXT("ZS", "GoreReduced", "REDUCED") : NSLOCTEXT("ZS", "Off", "OFF")),
				NSLOCTEXT("ZS", "OptGoreD", "Full: blood and limbs come off. Reduced: blood only. Off: neither."));
			P.Items.Add(BackItem(WeakPC));
		};
		PC->PushMenu(Page);
	}

	static TAutoConsoleVariable<float> CVarZSMenuCamY(TEXT("zs.MenuCamY"), 0.f,
		TEXT("Main menu camera: sideways offset (cm) from the locker camera; larger moves the survivor left in the frame."));

	/** The menu look on a camera: darker, less saturated, heavy vignette, a little grain. */
	static void GradeMenuCamera(UCameraComponent* C)
	{
		if (!C) { return; }
		FPostProcessSettings& PP = C->PostProcessSettings;
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = 0.85f;
		PP.bOverride_ColorSaturation = true;
		PP.ColorSaturation = FVector4(0.82f, 0.82f, 0.82f, 1.f);
		PP.bOverride_AutoExposureBias = true;
		PP.AutoExposureBias = -0.45f;
		if (AZSRaidTerrain::IsSealTheatre())
		{
			// (First light over the valley: the shot itself, not a dark backing for the words.)
			PP.VignetteIntensity = 0.35f;
			PP.ColorSaturation = FVector4(0.96f, 0.96f, 0.96f, 1.f);
			PP.AutoExposureBias = 0.4f;
			PP.bOverride_BloomIntensity = true;
			PP.BloomIntensity = 0.28f;
			PP.bOverride_WhiteTemp = true;
			PP.WhiteTemp = 6100.f;      // (first light is gold; he was orange)
		}
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = 0.25f;
		C->PostProcessBlendWeight = 1.f;
	}

	void OpenFrontEnd(AZSPlayerController* PC)
	{
		if (!PC || PC->IsFrontEnd()) { return; }
		PC->CloseAllMenus(true);   // the main menu is always the bottom page
		FWeakPC WeakPC(PC);
		UWorld* World = PC->GetWorld();

		// The camera: back and a little right of the locker's, so the survivor stands in the clear middle of the frame,
		// between the menu on the left and the survivor card on the right; graded darker and moodier than the game.
		if (AZSStation* Locker = FindStation(WeakPC, EZSStationType::Character))
		{
			const FTransform Cam = Locker->GetPreviewCamera()->GetComponentTransform();
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ACameraActor* CamActor = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Cam.TransformPosition(FVector(-110.f, CVarZSMenuCamY.GetValueOnGameThread(), 10.f)), Cam.Rotator(), SP))
			{
				UCameraComponent* C = CamActor->GetCameraComponent();
				C->SetFieldOfView(62.f);
				C->SetConstraintAspectRatio(false);
				GradeMenuCamera(C);
				if (AZSRaidTerrain::IsSealTheatre()) { CamActor->SetActorRotation(CamActor->GetActorRotation() + FRotator(6.5f, 0.f, 0.f)); }   // (the ranges behind the helicopter, in the frame)
				PC->FrontEndCamera = CamActor;
				PC->SetViewTargetWithBlend(CamActor, 0.f);
			}
		}
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorHiddenInGame(true);
		}
		// The stations are scenery here: no floating names in the shot.
		for (TActorIterator<AZSStation> It(World); It; ++It)
		{
			It->SetSignHidden(true);
			GradeMenuCamera(It->GetPreviewCamera());   // the gunsmith and survivor shots get the same look
		}

		FZSMenuPage Page;
		Page.Title = IsMilitary() ? NSLOCTEXT("ZS", "MainTitleMil", "KESTREL") : NSLOCTEXT("ZS", "MainTitle", "DEAD CITY");
		Page.bRoot = true;
		Page.Refresh = [WeakPC](FZSMenuPage& P)
		{
			UZSProfileSubsystem* Profile = ProfileOf(WeakPC);
			if (!Profile) { return; }
			if (IsMilitary() && ZSWar::IsOn())
			{
				// 1947: your side, the war map, the squad, the armoury.
				ZSWarMenus::FillRoot(P, WeakPC);
			}
			else if (IsMilitary() && AZSRaidTerrain::IsSealTheatre())
			{
				ZSSealMenus::FillRoot(P, WeakPC);
			}
			else if (IsMilitary())
			{
				// The SEAL game: operations, what you carry, your guns, your operator, the quartermaster.
				P.Items.Reset();
				const ZSLevelCatalog::FEntry* Ember = ZSLevelCatalog::Find(TEXT("EmberTide"));
				FZSMenuItem& Ops = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "MmOps", "OPERATIONS"), [WeakPC]() { OpenMapTable(WeakPC.Get()); }, NSLOCTEXT("ZS", "MmOpsV", "EMBER TIDE"),
					NSLOCTEXT("ZS", "MmOpsD", "OPERATION EMBER TIDE\nSouthern Afghanistan, dusk. Lead Kestrel, a four-man SEAL team, against a desert compound: thirty-five guards, one target, one truck out.\nBaghdad, Anbar and the Kuwait coast are in planning."));
				Ops.Image = Ember ? Ember->Thumbnail : FString();
				P.Items.Emplace(NSLOCTEXT("ZS", "MmLoadout", "LOADOUT"), [WeakPC]() { OpenArmory(WeakPC.Get()); }, FText::Format(NSLOCTEXT("ZS", "MmLoadoutV", "LOADOUT {0}"), FText::AsNumber(Profile->GetActiveLoadoutIndex() + 1)),
					FText::Format(NSLOCTEXT("ZS", "MmLoadoutDMil", "WHAT YOU CARRY IN\n{0}\nChoose the primary and the sidearm for each of your loadouts."), LoadoutSummary(Profile)));
				P.Items.Emplace(NSLOCTEXT("ZS", "MmGunsmith", "GUNSMITH"), [WeakPC]() { OpenGunsmith(WeakPC.Get()); }, FText::Format(NSLOCTEXT("ZS", "MmGunsV", "{0} GUNS"), FText::AsNumber(Profile->GetWeapons().Num())),
					NSLOCTEXT("ZS", "MmGunsmithDMil", "BUILD YOUR WEAPONS\nOptics, barrels, suppressors, grips, magazines and finishes. The rifle you build here is the rifle you carry through the gate."));
				P.Items.Emplace(NSLOCTEXT("ZS", "MmOperator", "OPERATOR"), [WeakPC]() { OpenCharacter(WeakPC.Get()); }, FText::FromString(RankFor(Profile->GetLevel(), true)),
					NSLOCTEXT("ZS", "MmOperatorD", "YOUR OPERATOR\nBody, uniform, headgear and kit. Kestrel One leads the team: Mako, Brick and Doc go where you go."));
				P.Items.Emplace(NSLOCTEXT("ZS", "MmQm", "QUARTERMASTER"), [WeakPC]() { OpenMarket(WeakPC.Get()); }, Money(Profile->GetCash()),
					NSLOCTEXT("ZS", "MmQmD", "REQUISITION\nRifles, sidearms, attachments, uniforms and kit, paid for from the team's funds."));
				FZSMenuItem& OptM = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "MmOptions", "OPTIONS"), [WeakPC]() { OpenOptions(WeakPC.Get()); }, FText::GetEmpty(),
					NSLOCTEXT("ZS", "MmOptionsDMil", "SETTINGS\nField of view, look speed, aim assist and the rest."));
				OptM.bGapBefore = true;
			}
			else
			{
			const ZSLevelCatalog::FEntry* Op = ZSLevelCatalog::Find(TEXT("DeadCity"));
			P.Items.Reset();
			// The numbers come from the operation itself, so the card can't drift from the game.
			const AZSGameMode_Expedition* OpCDO = GetDefault<AZSGameMode_Expedition>();
			FZSMenuItem& Play = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "MmPlay", "PLAY"), [WeakPC]() { OpenMapTable(WeakPC.Get()); }, FText::GetEmpty(),
				FText::Format(NSLOCTEXT("ZS", "MmPlayD3", "OPERATION EMBER TIDE\nLead Kestrel, a four-man SEAL team, against a desert compound at dusk: thirty-five guards, one target, one truck out.\nAlso on the table: Operation Dead City (kill {0} infected or recover {1}, then hold the exfil for {2} seconds)."),
					FText::AsNumber(OpCDO->KillTarget), Money(OpCDO->ValueTarget), FText::AsNumber(FMath::RoundToInt(OpCDO->ExfilHold))));
			const ZSLevelCatalog::FEntry* First = ZSLevelCatalog::Find(TEXT("EmberTide"));   // what PLAY offers first
			Play.Image = First ? First->Thumbnail : (Op ? Op->Thumbnail : FString());
			P.Items.Emplace(NSLOCTEXT("ZS", "MmLoadout", "LOADOUT"), [WeakPC]() { OpenArmory(WeakPC.Get()); }, FText::Format(NSLOCTEXT("ZS", "MmLoadoutV", "LOADOUT {0}"), FText::AsNumber(Profile->GetActiveLoadoutIndex() + 1)),
				FText::Format(NSLOCTEXT("ZS", "MmLoadoutD", "WHAT YOU TAKE IN\n{0}\nChoose the guns for each of your loadouts."), LoadoutSummary(Profile)));
			P.Items.Emplace(NSLOCTEXT("ZS", "MmGunsmith", "GUNSMITH"), [WeakPC]() { OpenGunsmith(WeakPC.Get()); }, FText::Format(NSLOCTEXT("ZS", "MmGunsV", "{0} GUNS"), FText::AsNumber(Profile->GetWeapons().Num())),
				NSLOCTEXT("ZS", "MmGunsmithD", "BUILD YOUR GUNS\nSights, barrels, grips, magazines and camos. The gun you build here is the gun you pull out there."));
			P.Items.Emplace(NSLOCTEXT("ZS", "MmSurvivor", "SURVIVOR"), [WeakPC]() { OpenCharacter(WeakPC.Get()); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "MmSurvivorD", "YOUR SURVIVOR\nBody, outfit, headwear, masks and kit. Gear adds armour; outfits are never lost."));
			P.Items.Emplace(NSLOCTEXT("ZS", "MmMarket", "MARKET"), [WeakPC]() { OpenMarket(WeakPC.Get()); }, Money(Profile->GetCash()),
				NSLOCTEXT("ZS", "MmMarketD", "BUY AND SELL\nGuns, attachments, outfits and gear. The camp buys the valuables you bring out of the city."));
			P.Items.Emplace(NSLOCTEXT("ZS", "MmStash", "STASH"), [WeakPC]() { OpenStashPage(WeakPC); },
				Profile->GetStash().Num() > 0 ? Money(Profile->GetStashValue()) : FText::GetEmpty(),
				FText::Format(NSLOCTEXT("ZS", "MmStashD", "WHAT YOU BROUGHT BACK\n{0} valuables worth {1}. Sell them to the camp, or keep them."),
					FText::AsNumber(Profile->GetStash().Num()), Money(Profile->GetStashValue())));
			P.Items.Emplace(NSLOCTEXT("ZS", "MmContracts", "CONTRACTS"), [WeakPC]() { OpenMissions(WeakPC.Get()); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "MmContractsD", "DAILY AND WEEKLY CONTRACTS\nBonus cash and XP for jobs done out in the city. Prestige is here too."));
			FZSMenuItem& Opt = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "MmOptions", "OPTIONS"), [WeakPC]() { OpenOptions(WeakPC.Get()); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "MmOptionsD", "SETTINGS\nField of view, look speed, aim assist, damage numbers, gore."));
			Opt.bGapBefore = true;
			}
			P.Items.Emplace(NSLOCTEXT("ZS", "MmQuit", "QUIT"), [WeakPC]()
			{
				if (!WeakPC.IsValid()) { return; }
				FZSMenuPage Confirm;
				Confirm.Title = NSLOCTEXT("ZS", "QuitTitle", "QUIT TO DESKTOP?");
				Confirm.Items.Emplace(NSLOCTEXT("ZS", "QuitYes", "QUIT"), [WeakPC]() { if (WeakPC.IsValid()) { WeakPC->ConsoleCommand(TEXT("quit")); } });
				Confirm.Items.Add(BackItem(WeakPC));
				Confirm.Index = 1;
				WeakPC->PushMenu(Confirm);
			}, FText::GetEmpty(), NSLOCTEXT("ZS", "MmQuitD", "QUIT\nBack to the desktop. Everything is saved."));
			P.Items.Last().Icon = TEXT("/Game/ZS_Imported/Bionic47/T_B47_Icon_Quit.T_B47_Icon_Quit");   // (drawn only in 1947's Bionic 47 look)
		};
		PC->PushMenu(Page);
		UE_LOG(LogZS, Log, TEXT("Front-end: main menu up"));
	}
}
