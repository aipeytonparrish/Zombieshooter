#include "War/ZSWarMenus.h"
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarProgress.h"
#include "War/ZSWarMarket.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "Profile/ZSSaveGame.h"
#include "UI/ZSHUD.h"
#include "UI/ZSMenu.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Bunker/ZSStation.h"
#include "Weapons/ZSWeapon_Collection.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSWeaponBase.h"
#include "UI/ZSIcons.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSWarMenus"

namespace ZSWarMenus
{
	using FWeakPC = TWeakObjectPtr<AZSPlayerController>;

	static FZSWarState* WarOf(const FWeakPC& PC)
	{
		return PC.IsValid() ? ZSWar::State(PC.Get()) : nullptr;
	}

	// (A buy, a sale or a tier-up gets its moment: a gold banner over the soldier - "FITTED: IRON HEART, RANK 2 - +30 MAX
	// HEALTH" - instead of only a number changing in a corner. The owner asked for upgrading that is more fun. 20 Dec.)
	static void Cheer(const FWeakPC& PC, const FString& Head, const FString& Sub)
	{
		if (AZSHUD* HUD = PC.IsValid() ? Cast<AZSHUD>(PC->GetHUD()) : nullptr)
		{
			HUD->AddToast(FText::FromString(Sub.IsEmpty() ? Head : Head + TEXT(" - ") + Sub));
		}
	}

	static void SaveWar(const FWeakPC& PC)
	{
		if (UZSProfileSubsystem* Profile = PC.IsValid() ? UZSProfileSubsystem::Get(PC.Get()) : nullptr)
		{
			Profile->Save();   // (a test launch never writes: UZSProfileSubsystem::Save)
		}
	}

	static FZSMenuItem Back(const FWeakPC& PC)
	{
		return FZSMenuItem(LOCTEXT("Back", "BACK"), [PC]() { if (PC.IsValid()) { PC->PopMenu(); } });
	}

	static EZSWarSide SideOf(const FZSWarState* War)
	{
		return War ? static_cast<EZSWarSide>(War->Side) : EZSWarSide::None;
	}

	static FText GunName(FName Id)
	{
		const FText N = ZSWeaponCatalog::DisplayName(Id);
		return N.IsEmpty() ? FText::FromName(Id) : N;
	}

	/** The front end's operator: Who -1 is you (your tier, your gun), 0..2 one of your men; Gun none = their own. */
	static void ShowOperator(const FWeakPC& PC, int32 Who = -1, FName Gun = NAME_None, FName Head = NAME_None, FName Chest = NAME_None)
	{
		const FZSWarState* War = WarOf(PC);
		AZSFrontEndGameMode* Front = PC.IsValid() && PC->GetWorld() ? PC->GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr;
		if (!War || !Front)
		{
			return;
		}
		const EZSWarSide Side = War->Side != 0 ? SideOf(War) : EZSWarSide::US;
		const int32 Tier = Who < 0 ? War->Tier : ZSWar::RosterTier(*War, Who);
		if (Gun.IsNone())
		{
			Gun = Who >= 0 ? ZSWar::GunFor(Side, Who) : ZSWarGear::CarriedGun(*War);
		}
		// You are the Vanguard's hero in what you have fitted (Head and Chest: an unlocks row's preview); your men are themselves.
		Front->ShowWarOperator(static_cast<uint8>(Side), Tier, Gun, Who < 0, Head, Chest);
	}

	static int32 HeldBy(const FZSWarState& War, EZSWarSide Side)
	{
		int32 N = 0;
		for (const ZSWar::FTerritory& T : ZSWar::Territories()) { N += ZSWar::HolderOf(War, T.Id) == Side ? 1 : 0; }
		return N;
	}

	/** A percentage as the war map writes it. */
	static FText PctText(float Value)
	{
		return FText::Format(LOCTEXT("PctV", "{0}%"), FText::AsNumber(FMath::RoundToInt32(Value)));
	}

	// ---- The main menu -------------------------------------------------------------------------------------------

	// A Bionic 47 icon for a row (drawn at the row plate's right end in the Bionic 47 look).
	static FString B47Icon(const TCHAR* Name)
	{
		return FString::Printf(TEXT("/Game/ZS_Imported/Bionic47/%s.%s"), Name, Name);
	}

	/** The amber of a thing waiting for you (stat points to spend). */
	static const FLinearColor GWaiting(1.f, 0.69f, 0.24f);

	/** The next piece the hero's level will unlock (null: he has them all). */
	static const ZSWarGear::FItem* NextUnlock(const FZSWarState& War)
	{
		const ZSWarGear::FItem* Next = nullptr;
		for (const ZSWarGear::FItem& I : ZSWarGear::Items())
		{
			if (!ZSWarGear::Owns(War, I.Id) && (!Next || I.Level < Next->Level)) { Next = &I; }
		}
		return Next;
	}

	static void OpenDrop(const FWeakPC& PC, FName Id);

	void FillRoot(FZSMenuPage& P, FWeakPC PC)
	{
		P.Items.Reset();
		FZSWarState* War = WarOf(PC);
		if (War && War->Side == 0)
		{
			// The campaign: everyone fights as the Vanguard's hero (the Reich's side is kept for tests: -ZSWarSide=Reich).
			War->Side = static_cast<uint8>(EZSWarSide::US);
		}
		const EZSWarSide Side = SideOf(War);
		if (!War)
		{
			P.Items.Emplace(LOCTEXT("MmNoProfile", "NO PROFILE"), []() {}, FText::GetEmpty(), FText::GetEmpty(), false);
		}
		else if (War->Outcome != 0)
		{
			const bool bWon = War->Outcome == 1;
			P.Items.Emplace(bWon ? LOCTEXT("MmWon", "THE WAR IS WON") : LOCTEXT("MmLost", "THE WAR IS LOST"), [PC]() { OpenWarOver(PC.Get()); }, FText::GetEmpty(),
				bWon ? LOCTEXT("MmWonD2", "VICTORY\nKonrad Vael, the Dread Commander, is dead in the ruins of Berlin, and the Second Wave dies with him.\n\nFight a new war with the soldier you are - his level, his stats, his guns - or start over.")
					: FText::Format(LOCTEXT("MmLostD2", "DEFEAT\nThe Reich came through you, and {0} is dead.\n\nFight a new war with the soldier you are - his level, his stats, his guns - or start over."), FText::FromString(ZSWarCampaign::PresidentName())));
			P.Items.Last().Icon = B47Icon(TEXT("T_B47_Icon_Medal"));
		}
		else
		{
			const int32 Targets = [&]() { int32 N = 0; for (const ZSWar::FTerritory& T : ZSWar::Territories()) { N += ZSWar::CanAttack(*War, Side, T.Id) ? 1 : 0; } return N; }();
			const bool bDanger = War->bPresidentThreatened && Side == EZSWarSide::US;
			// (20 Dec, evening - simpler: one row straight to the next contract, the drop page, before the map.)
			if (!bDanger)
			{
				const FName Next = ZSWar::MissionTerritory(PC.Get());
				if (const ZSWar::FTerritory* NT = ZSWar::FindTerritory(Next))
				{
					FZSMenuItem& Go = P.Items.Emplace_GetRef(LOCTEXT("MmDeploy", "DEPLOY"), [PC, Next]() { OpenDrop(PC, Next); }, FText::FromString(FString(NT->Name).ToUpper()),
						FText::Format(LOCTEXT("MmDeployD", "THE NEXT CONTRACT\n{0}, {1}. Drop in, fight, pick up what the fallen drop, and get out on the lift. Loot you carry out is yours to sell at the market; go down and it is lost.\n\nOr choose another territory on the war map: CONTRACTS."),
							FText::FromString(NT->Name), FText::FromString(NT->Country)));
					Go.Icon = B47Icon(TEXT("T_B47_Icon_Play"));
					Go.Accent = ZSWar::SideColor(Side);
				}
			}
			FZSMenuItem& Map = P.Items.Emplace_GetRef(bDanger ? LOCTEXT("MmDefend", "DEFEND THE PRESIDENT") : LOCTEXT("MmContracts", "CONTRACTS"), [PC]() { OpenWarMap(PC.Get()); },
				bDanger ? LOCTEXT("MmDefendV", "PARIS") : FText::Format(LOCTEXT("MmContractsV", "{0} ON THE MAP"), FText::AsNumber(Targets)),
				bDanger ? FText::Format(LOCTEXT("MmDefendD2", "THE REICH IS AT THE DOOR\nIts armies have bled Paris white, and {0} will not leave his men. They are coming for him.\n\nHold the old town until the Reich breaks. One life: if he dies, or you go down, the war is lost."), FText::FromString(ZSWarCampaign::PresidentName()))
					: FText::Format(LOCTEXT("MmContractsD2", "THE WAR MAP\n{0} holds {1} of the {2} territories from Normandy to Vienna. Win a contract and their hold there drops by {3}%. Lose one - go down, or walk away - and they win {4}% back.\n\nThe Dread Commander waits in Berlin. Kill him and the war is won."),
						FText::FromString(ZSWar::SideName(Side)), FText::AsNumber(HeldBy(*War, Side)), FText::AsNumber(ZSWar::Territories().Num()),
						FText::AsNumber(FMath::RoundToInt32(ZSWar::WinTake())), FText::AsNumber(FMath::RoundToInt32(ZSWar::LossGive()))));
			if (bDanger) { Map.Accent = ZSWar::SideColor(EZSWarSide::Reich); }
			Map.Icon = B47Icon(bDanger ? TEXT("T_B47_Icon_Radio") : TEXT("T_B47_Icon_CampaignMap"));
			// The market (20 Dec, evening): sell the loot you brought out, buy guns, gear and implants.
			FZSMenuItem& Mkt = P.Items.Emplace_GetRef(LOCTEXT("MmMarket", "MARKET"), [PC]() { OpenMarket(PC.Get()); }, FText::FromString(ZSWarMarket::Money(War->Credits)),
				FText::Format(LOCTEXT("MmMarketD", "THE MARKET\nMagpie buys the loot you carried out. Rusty sells guns, the quartermaster helmets and plate, and Doc Voss fits implants.\n\nCREDITS {0}.   STASH {1} {1}|plural(one=PIECE,other=PIECES), WORTH {2}."),
					FText::FromString(ZSWarMarket::Money(War->Credits)), War->Stash.Num(), FText::FromString(ZSWarMarket::Money(ZSWarMarket::StashValue(*War)))));
			Mkt.Icon = B47Icon(TEXT("T_B47_Stat_Weight"));
			if (War->Stash.Num() > 0) { Mkt.Accent = GWaiting; }
			// The soldier: "LEVEL 7  +2" (the points waiting to be spent) and "1,240 / 1,800 XP" across the row (the root's
			// rows are narrow: the whole line as the value would crush the label).
			const int32 Free = ZSWarProgress::PointsFree(*War);
			const int32 Lv = ZSWarProgress::Level(*War);
			int32 Into = 0, Need = 0;
			ZSWarProgress::LevelProgress(*War, Into, Need);
			FZSMenuItem& Me = P.Items.Emplace_GetRef(Free > 0 ? FText::Format(LOCTEXT("MmLevelPts", "LEVEL {0}  +{1}"), FText::AsNumber(Lv), FText::AsNumber(Free))
					: FText::Format(LOCTEXT("MmLevel", "LEVEL {0}"), FText::AsNumber(Lv)),
				[PC]() { OpenSoldier(PC.Get()); },
				Lv >= ZSWarProgress::MaxLevel ? LOCTEXT("MmLevelTop", "TOP") : FText::Format(LOCTEXT("MmLevelV", "{0} / {1} XP"), FText::AsNumber(Into), FText::AsNumber(Need)),
				FText::Format(LOCTEXT("MmSoldierD", "YOUR SOLDIER\nLevel {0} of {1}. Every mission is experience: your kills, the jobs done, the orbs, and the win. Each level is a stat point, and the merchants sell you more.\n\n{2}"),
					FText::AsNumber(Lv), FText::AsNumber(ZSWarProgress::MaxLevel),
					Free > 0 ? FText::Format(LOCTEXT("MmSoldierFree", "+{0}: stat points to spend. Select to spend them."), FText::AsNumber(Free)) : LOCTEXT("MmSoldierNone", "No stat points to spend: the next level brings one.")));
			Me.Icon = B47Icon(TEXT("T_B47_Stat_XP"));
			if (Free > 0) { Me.Accent = GWaiting; }
			P.Items.Emplace(LOCTEXT("MmOutfit", "OUTFITTER"), [PC]() { OpenOutfitter(PC.Get()); }, FText::Format(LOCTEXT("MmOutfitV", "ARMOUR {0}"), FText::AsNumber(ZSWarMarket::TotalArmour(*War))),
				LOCTEXT("MmOutfitD", "YOUR SOLDIER\nWhat you wear and carry into the next contract: a helmet, a chest rig, a gun. Every piece of plate is armour over your own skin."));
			P.Items.Last().Icon = B47Icon(TEXT("T_B47_Icon_Armour"));
			// The quartermaster: gear given out as you rise (it was the market).
			int32 Have = 0;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items()) { Have += ZSWarGear::Owns(*War, I.Id) ? 1 : 0; }
			int32 GunsHave = 0, Guns = 0;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items()) { if (I.Slot == ZSWarGear::ESlot::Gun) { ++Guns; GunsHave += ZSWarGear::CanCarry(*War, FName(I.Asset)) ? 1 : 0; } }
			P.Items.Emplace(LOCTEXT("MmGunsmith", "GUNSMITH"), [PC]() { OpenGunsmith(PC.Get()); },
				FText::Format(LOCTEXT("MmGunsmithV", "{0} OF {1} GUNS"), FText::AsNumber(GunsHave), FText::AsNumber(Guns)),
				FText::Format(LOCTEXT("MmGunsmithD", "THE GUNSMITH\nEvery gun of the war - captured Reich guns among them - on the bench: turn it round, pick its reticle and finish, see its perks. Buy guns at RUSTY'S GUNS in the market; each gun levels up as you use it.\n\nCREDITS {0}."),
					FText::FromString(ZSWarMarket::Money(War->Credits))));
			P.Items.Last().Icon = B47Icon(TEXT("T_B47_Icon_Rifle"));
			P.Items.Emplace(LOCTEXT("MmSquad", "SQUAD"), [PC]() { OpenSquad(PC.Get()); }, FText::Format(LOCTEXT("MmSquadV", "{0} ORBS"), FText::AsNumber(War->Orbs)),
				FText::Format(LOCTEXT("MmSquadD", "WHO DROPS WITH YOU\nThree men go in with you. The codex orbs you bring home make them stronger: more machine, harder to kill.\n\n{0} contracts run, war {1}."),
					FText::AsNumber(War->Contracts), FText::AsNumber(War->Wars)));
			P.Items.Last().Icon = B47Icon(TEXT("T_B47_Icon_CyborgHelmet"));
		}
		FZSMenuItem& Opt = P.Items.Emplace_GetRef(LOCTEXT("MmOptions", "OPTIONS"), [PC]() { ZSBunkerMenus::OpenOptions(PC.Get()); }, FText::GetEmpty(),
			LOCTEXT("MmOptionsD", "SETTINGS\nField of view, look speed, aim assist and the rest."));
		Opt.Icon = B47Icon(TEXT("T_B47_Icon_Settings"));
		Opt.bGapBefore = true;
		P.Items.Emplace(LOCTEXT("MmToSeal", "AFGHANISTAN"), [PC]()
		{
			if (!PC.IsValid()) { return; }
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.War"))) { V->Set(0, ECVF_SetByConsole); }
			UGameplayStatics::OpenLevel(PC.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, TEXT("game=FrontEnd"));
		}, FText::GetEmpty(), LOCTEXT("MmToSealD", "BACK TO KESTREL\nThe SEAL team's raids. The war waits here as you leave it."));
	}

	// ---- Choosing a side -----------------------------------------------------------------------------------------

	static void TakeSide(const FWeakPC& PC, EZSWarSide Side)
	{
		FZSWarState* War = WarOf(PC);
		if (!War)
		{
			return;
		}
		if (SideOf(War) != Side)
		{
			*War = FZSWarState();   // (a new war: the map as it stood in the spring, a fresh squad, no orbs)
			War->Side = static_cast<uint8>(Side);
			ZSWar::State(PC.Get());   // (fills the opening map and the squad)
			SaveWar(PC);
			UE_LOG(LogZS, Log, TEXT("War: the player takes the side of %s (a new war)."), *ZSWar::SideName(Side));
		}
		// The front end again, with this side's soldiers in it.
		if (PC.IsValid())
		{
			PC->CloseAllMenus(true);
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
			UGameplayStatics::OpenLevel(PC.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, TEXT("game=FrontEnd"));
		}
	}

	void OpenSides(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		// The front end's operator: each side's soldier as its row is highlighted, your own again on the way out.
		TWeakObjectPtr<AZSFrontEndGameMode> Front(InPC->GetWorld() ? InPC->GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("SidesTitle", "CHOOSE YOUR SIDE");
		Page.OnClosed = [Front, PC]()
		{
			const FZSWarState* War = WarOf(PC);
			if (!Front.IsValid() || !War) { return; }
			const EZSWarSide Side = War->Side != 0 ? SideOf(War) : EZSWarSide::US;
			Front->ShowWarOperator(static_cast<uint8>(Side), War->Side != 0 ? War->Tier : 1, ZSWarGear::CarriedGun(*War), true);
		};
		Page.Subtitle = LOCTEXT("SidesSub", "Europe, October 1947.");
		Page.Refresh = [PC, Front](FZSMenuPage& P)
		{
			P.Items.Reset();
			const EZSWarSide Now = SideOf(WarOf(PC));
			auto Show = [Front](EZSWarSide Side)
			{
				return [Front, Side]()
				{
					if (Front.IsValid()) { Front->ShowWarOperator(static_cast<uint8>(Side), Side == EZSWarSide::Reich ? 2 : 3, ZSWar::GunFor(Side, 0)); }
				};
			};
			auto Pick = [PC, Now](EZSWarSide Side)
			{
				return [PC, Now, Side]()
				{
					if (!PC.IsValid()) { return; }
					if (Now == EZSWarSide::None || Now == Side)
					{
						TakeSide(PC, Side);
						return;
					}
					FZSMenuPage Confirm;
					Confirm.Title = FText::Format(LOCTEXT("SwitchTitle", "FIGHT FOR {0}?"), FText::FromString(ZSWar::SideName(Side)));
					Confirm.Items.Emplace(LOCTEXT("SwitchYes", "START A NEW WAR"), [PC, Side]() { TakeSide(PC, Side); }, FText::GetEmpty(),
						LOCTEXT("SwitchYesD2", "A NEW WAR\nThe map goes back to how it stood in the spring. Your orbs, your squad's tiers, your soldier's level and your record are left behind."));
					Confirm.Items.Add(Back(PC));
					Confirm.Index = 1;
					PC->PushMenu(Confirm);
				};
			};
			FZSMenuItem& US = P.Items.Emplace_GetRef(LOCTEXT("SideUS", "THE UNITED STATES"), Pick(EZSWarSide::US), Now == EZSWarSide::US ? LOCTEXT("Yours", "YOUR SIDE") : LOCTEXT("Blue2", "BLUE"),
				LOCTEXT("SideUSD", "THE US VANGUARD\nWashington told the world the war was over and built you in secret, from codex its spies stole out of the Reich's laboratories. You hold France west of the Meuse.\n\nYour fire burns blue. Push east through Lorraine, over the Rhine, and on to Berlin."));
			US.Accent = ZSWar::SideColor(EZSWarSide::US);
			US.OnFocus = Show(EZSWarSide::US);
			FZSMenuItem& DE = P.Items.Emplace_GetRef(LOCTEXT("SideDE", "THE REICH"), Pick(EZSWarSide::Reich), Now == EZSWarSide::Reich ? LOCTEXT("Yours2", "YOUR SIDE") : LOCTEXT("Red2", "RED"),
				LOCTEXT("SideDED", "THE SECOND WAVE\nThe fallen of the last war, taken from the battlefields by night and rebuilt as machines: flesh held to steel by the codex and the cyan core at the spine. Europe is yours again.\n\nYour fire burns red. Drive the Americans out of France and into the sea."));
			DE.Accent = ZSWar::SideColor(EZSWarSide::Reich);
			DE.OnFocus = Show(EZSWarSide::Reich);
			if (Now != EZSWarSide::None)
			{
				P.Items.Add(Back(PC));
			}
		};
		InPC->PushMenu(Page);
	}

	// ---- The war map ---------------------------------------------------------------------------------------------

	/** What a mission against a territory is, from the menus (the game mode asks ZSWarCampaign::MissionKind). */
	static ZSWarCampaign::EKind KindOf(const FZSWarState& War, FName Territory)
	{
		if (War.bPresidentThreatened && War.Side == static_cast<uint8>(EZSWarSide::US)) { return ZSWarCampaign::EKind::Defend; }
		return Territory == ZSWarCampaign::FinalTerritory() ? ZSWarCampaign::EKind::Final : ZSWarCampaign::EKind::Contract;
	}

	/** "30-40" (the strike's range, as the menus write it). */
	static FText StrikeRangeText()
	{
		float Min = 30.f, Max = 40.f;
		ZSWarCampaign::StrikeRange(Min, Max);
		const int32 A = FMath::RoundToInt32(Min), B = FMath::RoundToInt32(Max);
		return A == B ? FText::AsNumber(A) : FText::Format(LOCTEXT("RangeV", "{0}-{1}"), FText::AsNumber(A), FText::AsNumber(B));
	}

	void Attack(AZSPlayerController* PC, FName Territory)
	{
		const ZSWar::FTerritory* T = ZSWar::FindTerritory(Territory);
		FZSWarState* War = PC ? ZSWar::State(PC) : nullptr;
		if (!PC || !T || !War)
		{
			return;
		}
		War->Target = Territory;
		SaveWar(FWeakPC(PC));
		PC->CloseAllMenus();
		if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
		const EZSWarSide Side = SideOf(War);
		const ZSWarCampaign::EKind Kind = KindOf(*War, Territory);
		if (AZSHUD* Hud = Cast<AZSHUD>(PC->GetHUD()))
		{
			const FString Squad = ZSWar::SquadName(Side).Left(1) + ZSWar::SquadName(Side).Mid(1).ToLower();
			const FString Line = Kind == ZSWarCampaign::EKind::Defend
				? FString::Printf(TEXT("The Reich is coming for %s. Hold the old town until it breaks. One life."), *ZSWarCampaign::PresidentName())
				: Kind == ZSWarCampaign::EKind::Final
				? FString::Printf(TEXT("The last mission: %s. Kill him and the war is over. One life."), *ZSWarCampaign::CommanderName())
				: FString::Printf(TEXT("%s drops on the old town. Their strength there: %d%%. One life."), *Squad, FMath::RoundToInt32(ZSWar::StrengthOf(*War, Territory)));
			Hud->ShowDeployCard(Kind == ZSWarCampaign::EKind::Defend ? TEXT("DEFEND THE PRESIDENT") : FString(T->Name).ToUpper(), FString::Printf(TEXT("%s, 1947"), T->Country), Line);
		}
		UE_LOG(LogZS, Log, TEXT("War: attacking %s (%s)."), *Territory.ToString(),
			Kind == ZSWarCampaign::EKind::Defend ? TEXT("defend the President") : Kind == ZSWarCampaign::EKind::Final ? TEXT("the last mission") : TEXT("a contract"));
		FTimerHandle Go;
		TWeakObjectPtr<AZSPlayerController> WeakGo(PC);
		PC->GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(PC, [WeakGo]()
		{
			if (WeakGo.IsValid()) { UGameplayStatics::OpenLevel(WeakGo.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, TEXT("game=War")); }
		}), 0.6f, false);
	}

	/** The confirm page before a drop: what the mission is, and what winning and losing it do. */
	static void OpenDrop(const FWeakPC& PC, FName Id)
	{
		const ZSWar::FTerritory* TT = ZSWar::FindTerritory(Id);
		FZSWarState* W2 = WarOf(PC);
		if (!PC.IsValid() || !TT || !W2) { return; }
		const ZSWarCampaign::EKind Kind = KindOf(*W2, Id);
		const float Str = ZSWar::StrengthOf(*W2, Id);
		const float Take = ZSWar::WinTake(), Give = ZSWar::LossGive();
		FZSMenuPage Confirm;
		Confirm.Title = Kind == ZSWarCampaign::EKind::Defend ? LOCTEXT("DefendTitle", "DEFEND THE PRESIDENT")
			: FText::Format(LOCTEXT("AttackTitle", "ATTACK {0}"), FText::FromString(FString(TT->Name).ToUpper()));
		// What a loss does here: they win some back - or, already at full strength, they come for the nearest of yours.
		const FText IfLost = Str >= 99.5f
			? FText::Format(LOCTEXT("DropLoseFull", "Lose - go down, or walk away: they already stand at 100% here, so they strike the nearest ground you hold, {0}% off it."), StrikeRangeText())
			: FText::Format(LOCTEXT("DropLose", "Lose - go down, or walk away: they win {0}% back ({1} > {2})."), FText::AsNumber(FMath::RoundToInt32(Give)), PctText(Str), PctText(FMath::Min(100.f, Str + Give)));
		const FText What = Kind == ZSWarCampaign::EKind::Defend
			? FText::Format(LOCTEXT("DropDefendD2", "THE LAST STAND\n{0} is in the old town of Paris with his staff, and the Reich is coming through the streets for him. Keep him alive: put down every wave, kill their armour, and hold until they break.\n\nOne life. If he dies, or you go down, the war is lost."),
				FText::FromString(ZSWarCampaign::PresidentName()))
			: Kind == ZSWarCampaign::EKind::Final
			? FText::Format(LOCTEXT("DropFinalD2", "THE LAST MISSION\nDrop into the heart of Berlin. Put down thirty to forty of his men and he comes out himself: {0}, in his black coat with the red blade. He does not die easily. Take his war plans off the body and get out.\nSix to twelve minutes. One life.\n\nGet out with them and the war is won. Double pay.\n{1}"),
				FText::FromString(ZSWarCampaign::CommanderName()), IfLost)
			: FText::Format(LOCTEXT("DropNowD3", "THE CONTRACT\nDrop into the old town at the heart of {0}. Put down thirty to forty of them, kill their commander when he comes out, take his intel, and get to the ship.\nSix to twelve minutes. One life.\n\nTHE PAY: $2,000 for the job, $1,000 for the commander, $1,500 for the intel, $75 a kill, and his loot on top.\n\nWin: their hold drops by {1}% ({2} > {3}). At nothing it is yours.\n{4}\n\nLOOT: the fallen drop it, under a pillar of light. Carry it out on the lift and it is yours to sell, with the contract's pay; go down and it is lost with you."),
				FText::FromString(TT->Name), FText::AsNumber(FMath::RoundToInt32(Take)), PctText(Str), PctText(FMath::Max(0.f, Str - Take)), IfLost);
		// (Rows in Refresh: back from OUTFITTER FIRST, its ARMOUR figure is the new one, not the one before the fitting.)
		Confirm.Refresh = [PC, Id, What](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* W3 = WarOf(PC);
			if (!PC.IsValid() || !W3) { return; }
			P.Items.Emplace(LOCTEXT("DropNow", "DROP NOW"), [PC, Id]() { if (PC.IsValid()) { Attack(PC.Get(), Id); } }, FText::GetEmpty(), What);
			P.Items.Emplace(LOCTEXT("DropOutfit", "OUTFITTER FIRST"), [PC]() { if (PC.IsValid()) { OpenOutfitter(PC.Get()); } }, FText::Format(LOCTEXT("DropOutfitV", "ARMOUR {0}"),
				FText::AsNumber(ZSWarMarket::TotalArmour(*W3))), LOCTEXT("DropOutfitD", "YOUR SOLDIER\nCheck what you wear and carry before you go."));
			P.Items.Add(Back(PC));
		};
		Confirm.Refresh(Confirm);
		PC->PushMenu(Confirm);
	}

	void OpenWarMap(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("MapTitle", "WAR MAP");
		Page.bWarMap = true;
		Page.bHideDetail = true;
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			const EZSWarSide Side = SideOf(War);
			if (!War || Side == EZSWarSide::None || War->Outcome != 0)
			{
				P.Items.Add(Back(PC));
				return;
			}
			const EZSWarSide Them = ZSWar::Enemy(Side);
			if (War->bPresidentThreatened && Side == EZSWarSide::US)
			{
				// With the Reich at the President's door there is one contract on the map.
				P.Subtitle = LOCTEXT("MapSubDefend2", "The Reich is at the door of Paris.   One life.");
				const FName Seat = ZSWarCampaign::PresidentSeat();
				FZSMenuItem& It = P.Items.Emplace_GetRef(LOCTEXT("MapDefend", "PARIS: DEFEND THE PRESIDENT"), [PC, Seat]() { OpenDrop(PC, Seat); },
					PctText(ZSWar::StrengthOf(*War, Seat)));
				It.MapId = Seat;
				It.Accent = ZSWar::SideColor(Them);
				FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
				BackRow.bGapBefore = true;
				return;
			}
			// The report: their last strike on your ground, if the last mission brought one.
			FText Report = FText::GetEmpty();
			if (const ZSWar::FTerritory* Hit = War->LastStrike.IsNone() ? nullptr : ZSWar::FindTerritory(War->LastStrike))
			{
				Report = War->bLastStrikeFell
					? FText::Format(LOCTEXT("MapReportFell", "   {0} FELL TO THEM."), FText::FromString(FString(Hit->Name).ToUpper()))
					: FText::Format(LOCTEXT("MapReportHit", "   THEY HIT {0}: -{1}%."), FText::FromString(FString(Hit->Name).ToUpper()), FText::AsNumber(FMath::RoundToInt32(War->LastStrikeHit)));
			}
			P.Subtitle = FText::Format(LOCTEXT("MapSub2", "Pick a contract on the front.   ORBS {0}.{1}"), FText::AsNumber(War->Orbs), Report);
			// The targets (what you can hit from what you hold), weakest-held first.
			TArray<const ZSWar::FTerritory*> Targets;
			for (const ZSWar::FTerritory& T : ZSWar::Territories())
			{
				if (ZSWar::CanAttack(*War, Side, T.Id)) { Targets.Add(&T); }
			}
			Targets.Sort([War](const ZSWar::FTerritory& A, const ZSWar::FTerritory& B) { return ZSWar::StrengthOf(*War, A.Id) < ZSWar::StrengthOf(*War, B.Id); });
			const int32 Take = FMath::RoundToInt32(ZSWar::WinTake()), Give = FMath::RoundToInt32(ZSWar::LossGive());
			for (const ZSWar::FTerritory* T : Targets)
			{
				const float Str = ZSWar::StrengthOf(*War, T->Id);
				const FName Id = T->Id;
				const ZSWarCampaign::EKind Kind = KindOf(*War, Id);
				const int32 WinsLeft = Take > 0 ? FMath::DivideAndRoundUp(FMath::Max(1, FMath::RoundToInt32(Str)), Take) : 0;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(FString(T->Name).ToUpper()), [PC, Id]() { OpenDrop(PC, Id); },
					PctText(Str),
					FText::Format(Kind == ZSWarCampaign::EKind::Final
						? LOCTEXT("TargetD2Final", "{0}\nHeld by {1} at {2}% strength.\nOne mission won here ends the war.\nA mission lost gives them {5}% back{6}.{7}")   // (not "{4} more wins": the last mission is won once. QA, 20 Dec)
						: LOCTEXT("TargetD2", "{0}\nHeld by {1} at {2}% strength.\nA mission won here takes {3}% off them: {4} more wins and it is yours, and the territories beyond it open up.\nA mission lost gives them {5}% back{6}.{7}"),
						FText::FromString(T->Country), FText::FromString(ZSWar::ArmyName(Them)), FText::AsNumber(FMath::RoundToInt32(Str)), FText::AsNumber(Take), FText::AsNumber(WinsLeft),
						FText::AsNumber(Give),
						Str >= 99.5f ? FText::Format(LOCTEXT("TargetFull", " - at full strength already, they would strike the nearest ground you hold instead, {0}%"), StrikeRangeText()) : FText::GetEmpty(),
						Kind == ZSWarCampaign::EKind::Final ? FText::Format(LOCTEXT("Capital", "\n\nTHE LAST MISSION. {0} is here. Kill him and the war is won."), FText::FromString(ZSWarCampaign::CommanderName()))
							: FText::GetEmpty()));
				It.MapId = Id;
				It.Accent = ZSWar::SideColor(Them);
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	// ---- The squad -----------------------------------------------------------------------------------------------

	void OpenSquad(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("SquadTitle", "SQUAD");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			const EZSWarSide Side = SideOf(War);
			if (!War || Side == EZSWarSide::None)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = FText::Format(LOCTEXT("SquadSub", "{0} codex orbs.   Orbs make stronger soldiers."), FText::AsNumber(War->Orbs));
			// Who: -1 is you, 0..2 your three men.
			auto Row = [&P, PC, War, Side](int32 Who)
			{
				const int32 Tier = Who < 0 ? War->Tier : ZSWar::RosterTier(*War, Who);
				const bool bTop = Tier >= ZSWar::MaxTier;
				const int32 Cost = bTop ? 0 : ZSWar::TierCost(Tier + 1);
				const bool bAfford = !bTop && War->Orbs >= Cost;
				const FString Name = Who < 0 ? ZSWar::LeaderName(Side) : FString(ZSWar::MateName(Side, Who)).ToUpper();
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(Name), [PC, Who, Name]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (!W2) { return; }
					const int32 T0 = Who < 0 ? W2->Tier : ZSWar::RosterTier(*W2, Who);
					if (T0 >= ZSWar::MaxTier) { return; }
					const int32 C = ZSWar::TierCost(T0 + 1);
					if (W2->Orbs < C) { return; }
					W2->Orbs -= C;
					if (Who < 0) { W2->Tier = static_cast<uint8>(T0 + 1); }
					else if (W2->Roster.IsValidIndex(Who)) { W2->Roster[Who] = static_cast<uint8>(T0 + 1); }
					SaveWar(PC);
					ShowOperator(PC, Who);
					if (AZSFrontEndGameMode* FE = PC.IsValid() && PC->GetWorld() ? PC->GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr) { FE->RefreshWarSquad(); }
					Cheer(PC, FString::Printf(TEXT("%s: TIER %d, %s"), *Name, T0 + 1, *ZSWar::TierName(SideOf(W2), T0 + 1).ToUpper()),
						Who < 0 ? FString::Printf(TEXT("+%d%% health"), 15 * T0) : FString());
					UE_LOG(LogZS, Log, TEXT("War: squad member %d up to tier %d (%d orbs)."), Who, T0 + 1, C);
				}, bTop ? LOCTEXT("TopTier", "TOP TIER") : FText::Format(LOCTEXT("UpV", "TIER {0}   UP: {1} ORBS"), FText::AsNumber(Tier), FText::AsNumber(Cost)),
					FText::Format(LOCTEXT("SquadD", "{0}\nTier {1} of {2}. {3}{5}{4}"), FText::FromString(ZSWar::TierName(Side, Tier).ToUpper()), FText::AsNumber(Tier), FText::AsNumber(ZSWar::MaxTier),
						Tier == 1 ? LOCTEXT("T1", "A man, fresh from the line.") : Tier == 2 ? LOCTEXT("T2", "The first plates and the first core: harder to put down.")
							: Tier == 3 ? LOCTEXT("T3", "More machine than man, armoured head to foot.") : LOCTEXT("T4", "Barely a man left: steel, codex and the core."),
						bTop ? FText::GetEmpty() : FText::Format(LOCTEXT("UpD", "\n\nSelect to raise to tier {0} ({1}) for {2} orbs.{3}"), FText::AsNumber(Tier + 1),
							FText::FromString(ZSWar::TierName(Side, Tier + 1)), FText::AsNumber(Cost), bAfford ? FText::GetEmpty() : LOCTEXT("Short", " Not enough orbs yet.")),
						Who < 0 ? FText::Format(LOCTEXT("SquadYouD", " You: +15% HEALTH a tier above the first (now +{0}%)."), FText::AsNumber(15 * FMath::Max(0, Tier - 1))) : FText::GetEmpty()),
					bTop || bAfford);
				It.Accent = ZSWar::SideColor(Side);
				It.OnFocus = [PC, Who]() { ShowOperator(PC, Who); };
			};
			Row(-1);
			for (int32 i = 0; i < 3; ++i) { Row(i); }
			P.Items.Add(Back(PC));
		};
		InPC->PushMenu(Page);
	}

	// ---- The armoury ---------------------------------------------------------------------------------------------

	void OpenArmoury(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("ArmouryTitle", "ARMOURY");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			const EZSWarSide Side = SideOf(War);
			if (!War || Side == EZSWarSide::None)
			{
				P.Items.Add(Back(PC));
				return;
			}
			const FName Now = !War->Primary.IsNone() && ZSWar::GunsOf(Side).Contains(War->Primary) ? War->Primary : ZSWar::GunFor(Side, 0);
			static const TCHAR* Roles[] = { TEXT("RIFLE\nLong reach, hard hitting, one aimed shot at a time."), TEXT("CLOSE QUARTERS\nA fast-firing gun for the streets and the rooms."),
				TEXT("SUPPORT\nHeavy, slow to bring round, and it does not stop.") };
			const TArray<FName> Guns = ZSWar::GunsOf(Side);
			for (int32 i = 0; i < Guns.Num(); ++i)
			{
				const FName Id = Guns[i];
				FZSMenuItem& It = P.Items.Emplace_GetRef(GunName(Id), [PC, Id]()
				{
					if (FZSWarState* W2 = WarOf(PC)) { W2->Primary = Id; SaveWar(PC); }
				}, Id == Now ? LOCTEXT("Carried", "CARRIED") : FText::GetEmpty(),
					FText::Format(LOCTEXT("GunD", "{0}\n\n{1}"), FText::FromString(Roles[FMath::Clamp(i, 0, 2)]),
						Side == EZSWarSide::Reich ? LOCTEXT("RedFire", "Burns red: the Reich's codex rounds.") : LOCTEXT("BlueFire", "Burns blue: the Vanguard's codex rounds.")));
				It.Accent = ZSWar::SideColor(Side);
				It.OnFocus = [PC, Id]() { ShowOperator(PC, -1, Id); };
			}
			P.Items.Add(Back(PC));
		};
		InPC->PushMenu(Page);
	}

	// ---- The soldier: his level and his stats ----------------------------------------------------------------------

	void OpenSoldier(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("SoldierTitle", "SOLDIER");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			const EZSWarSide Side = SideOf(War);
			if (!War || Side == EZSWarSide::None)
			{
				P.Items.Add(Back(PC));
				return;
			}
			const int32 Free = ZSWarProgress::PointsFree(*War);
			P.Subtitle = FText::Format(LOCTEXT("SoldierSub", "{0}.   {1}"), FText::FromString(ZSWarProgress::LevelLine(*War)),
				Free > 0 ? FText::Format(LOCTEXT("SoldierSubFree", "{0} {0}|plural(one=POINT,other=POINTS) TO SPEND."), Free) : LOCTEXT("SoldierSubNone", "A POINT EVERY LEVEL."));
			// A row a stat: select to put a point in it (one a level, ten at most in each).
			for (const ZSWarProgress::FStat& S : ZSWarProgress::Stats())
			{
				const FName Id = S.Id;
				const int32 Pts = ZSWarProgress::Points(*War, Id);
				const bool bFull = Pts >= ZSWarProgress::MaxPoints;
				const FText Now = FText::FromString(ZSWarProgress::StatEffect(Id, Pts));
				const FText Next = bFull ? LOCTEXT("StatFull", "FULL: ten points.")
					: FText::Format(LOCTEXT("StatNext", "NEXT POINT: {0}."), FText::FromString(ZSWarProgress::StatEffect(Id, Pts + 1)));
				const FText Hint = bFull ? FText::GetEmpty() : Free > 0 ? LOCTEXT("StatSpend", "\n\nSelect to put a point in.")
					: LOCTEXT("StatWait", "\n\nNo points to spend: the next level brings one.");
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(S.Name), [PC, Id]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (W2 && ZSWarProgress::SpendPoint(*W2, Id))
					{
						SaveWar(PC);
						UE_LOG(LogZS, Log, TEXT("War: a point into %s (%d now, %d left)."), *Id.ToString(), ZSWarProgress::Points(*W2, Id), ZSWarProgress::PointsFree(*W2));
					}
				}, FText::Format(LOCTEXT("StatV", "{0} / {1}"), FText::AsNumber(Pts), FText::AsNumber(ZSWarProgress::MaxPoints)),
					FText::Format(LOCTEXT("StatD", "{0}\n{1}\n\nNOW: {2}.\n{3}{4}"), FText::FromString(S.Name), FText::FromString(S.Desc), Now, Next, Hint),
					Free > 0 && !bFull);
				It.Accent = ZSWar::SideColor(Side);
				It.Icon = B47Icon(S.Icon);
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	// ---- The campaign: the unlocks, the outfitter, the guns' records, the end of a war --------------------------------

	static const TCHAR* SlotName(ZSWarGear::ESlot Slot)
	{
		return Slot == ZSWarGear::ESlot::Head ? TEXT("HELMET") : Slot == ZSWarGear::ESlot::Chest ? TEXT("CHEST") : TEXT("GUN");
	}

	static bool IsFitted(const FZSWarState& War, const ZSWarGear::FItem& I)
	{
		return I.Slot == ZSWarGear::ESlot::Head ? War.FitHead == I.Id : I.Slot == ZSWarGear::ESlot::Chest ? War.FitChest == I.Id
			: ZSWarGear::CarriedGun(War) == FName(I.Asset);
	}

	static void Fit(FZSWarState& War, const ZSWarGear::FItem& I, bool bOn)
	{
		switch (I.Slot)
		{
		case ZSWarGear::ESlot::Head: War.FitHead = bOn ? I.Id : NAME_None; break;
		case ZSWarGear::ESlot::Chest: War.FitChest = bOn ? I.Id : NAME_None; break;
		default: War.Primary = bOn ? FName(I.Asset) : ZSWar::GunFor(EZSWarSide::US, 0); break;
		}
	}

	/** An unlocks row's preview on the operator: the piece on him (a helmet or rig), or the gun in his hands. */
	static void Preview(const FWeakPC& PC, const ZSWarGear::FItem& I)
	{
		if (I.Slot == ZSWarGear::ESlot::Gun) { ShowOperator(PC, -1, FName(I.Asset)); }
		else if (I.Slot == ZSWarGear::ESlot::Head) { ShowOperator(PC, -1, NAME_None, I.Id); }
		else { ShowOperator(PC, -1, NAME_None, NAME_None, I.Id); }
	}

	static FText ItemDetail(const ZSWarGear::FItem& I)
	{
		const FText Head = FText::Format(LOCTEXT("ItemHead", "{0}: {1}\n{2}"), FText::FromString(SlotName(I.Slot)), FText::FromString(FString(I.Name).ToUpper()), FText::FromString(I.Desc));
		return I.Armour > 0.f ? FText::Format(LOCTEXT("ItemArmour", "{0}\n\nARMOUR +{1}"), Head, FText::AsNumber(FMath::RoundToInt32(I.Armour))) : Head;
	}

	/** "GUN LEVEL 3   420 / 550 XP" (or "GUN LEVEL 10   TOP"). */
	static FText GunLevelText(const FZSWarState& War, FName Gun)
	{
		int32 Into = 0, Need = 0;
		ZSWarProgress::GunLevelProgress(War, Gun, Into, Need);
		const int32 L = ZSWarProgress::GunLevel(War, Gun);
		return L >= ZSWarProgress::MaxGunLevel ? FText::Format(LOCTEXT("GunLvTop", "GUN LEVEL {0}   TOP"), FText::AsNumber(L))
			: FText::Format(LOCTEXT("GunLv", "GUN LEVEL {0}   {1} / {2} XP"), FText::AsNumber(L), FText::AsNumber(Into), FText::AsNumber(Need));
	}

	/** The gun's ladder, a line a step: what each level gives, and what it has given already. */
	static FText LadderText(const FZSWarState& War, FName Gun)
	{
		FString S;
		for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder())
		{
			const TCHAR* What = U.Kind == ZSWarProgress::EUnlock::Reticle ? TEXT("RETICLE") : U.Kind == ZSWarProgress::EUnlock::Finish ? TEXT("FINISH") : TEXT("PERK");
			S += FString::Printf(TEXT("LV %d  %s: %s%s\n"), U.Level, What, U.Name, ZSWarProgress::IsUnlocked(War, Gun, U) ? TEXT("  - YOURS") : TEXT(""));
		}
		return FText::FromString(S.TrimEnd());
	}

	void OpenUnlocks(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("UnlocksTitle", "UNLOCKS");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			const int32 Level = ZSWarProgress::Level(*War);
			const ZSWarGear::FItem* Next = NextUnlock(*War);
			P.Subtitle = Next ? FText::Format(LOCTEXT("UnlocksSub", "LEVEL {0}.   Next: {1} at level {2}."), FText::AsNumber(Level), FText::FromString(FString(Next->Name)), FText::AsNumber(Next->Level))
				: FText::Format(LOCTEXT("UnlocksSubAll", "LEVEL {0}.   Every piece is yours."), FText::AsNumber(Level));
			// Every piece in the order the levels give them out; select one you have to fit it (a fitted helmet or rig comes
			// off; the gun you carry opens its record).
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				const FName Id = I.Id;
				const bool bHave = ZSWarGear::Owns(*War, Id);
				const bool bFitted = bHave && IsFitted(*War, I);
				const bool bBought = bHave && Level < I.Level;   // (bought at the old market before he reached its level)
				const FText Note = bFitted ? (I.Slot == ZSWarGear::ESlot::Gun ? LOCTEXT("UnlFittedGunD", "\n\nIn his hands. Select for its record: level, reticle, finish.")
						: LOCTEXT("UnlFittedD", "\n\nOn him now. Select to take it off."))
					: bBought ? LOCTEXT("UnlBoughtD", "\n\nBought before levels came in: yours whatever your level. Select to fit it.")
					: bHave ? LOCTEXT("UnlHaveD", "\n\nYours. Select to fit it.")
					: FText::Format(LOCTEXT("UnlLockedD", "\n\nUnlocks at level {0}. You are level {1}."), FText::AsNumber(I.Level), FText::AsNumber(Level));
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(FString(I.Name).ToUpper()), [PC, Id]()
				{
					FZSWarState* W2 = WarOf(PC);
					const ZSWarGear::FItem* Item = ZSWarGear::Find(Id);
					if (!W2 || !Item || !ZSWarGear::Owns(*W2, Id)) { return; }
					if (Item->Slot == ZSWarGear::ESlot::Gun && IsFitted(*W2, *Item))
					{
						OpenGun(PC.Get(), FName(Item->Asset));   // (his gun already: its record)
						return;
					}
					Fit(*W2, *Item, !IsFitted(*W2, *Item));
					SaveWar(PC);
					ShowOperator(PC);
					UE_LOG(LogZS, Log, TEXT("War: %s %s."), *Id.ToString(), IsFitted(*W2, *Item) ? TEXT("fitted") : TEXT("taken off"));
				}, bFitted ? LOCTEXT("Fitted", "FITTED") : bHave ? LOCTEXT("Unlocked", "UNLOCKED") : FText::Format(LOCTEXT("LevelV", "LEVEL {0}"), FText::AsNumber(I.Level)),
					FText::Format(LOCTEXT("UnlD", "{0}{1}"), ItemDetail(I), Note),
					bHave);
				It.Accent = bHave ? ZSWar::SideColor(EZSWarSide::US) : FLinearColor::Transparent;
				It.Icon = B47Icon(!bHave ? TEXT("T_B47_Icon_Lock") : I.Slot == ZSWarGear::ESlot::Gun ? TEXT("T_B47_Icon_Rifle") : TEXT("T_B47_Icon_Armour"));
				It.OnFocus = [PC, Id]() { if (const ZSWarGear::FItem* Item = ZSWarGear::Find(Id)) { Preview(PC, *Item); } };
			}
			FZSMenuItem& Rec = P.Items.Emplace_GetRef(LOCTEXT("UnlGuns", "GUN RECORDS"), [PC]() { if (PC.IsValid()) { OpenGunRecords(PC.Get()); } }, FText::GetEmpty(),
				LOCTEXT("UnlGunsD", "THE GUNS' RECORDS\nEvery gun earns its own experience - its kills, and a share of every mission it goes in on - and its level gives it reticles, finishes and perks."));
			Rec.bGapBefore = true;
			Rec.Icon = B47Icon(TEXT("T_B47_Icon_Crosshair"));
			P.Items.Add(Back(PC));
		};
		InPC->PushMenu(Page);
	}

	// ---- The market (20 December, evening): four merchants, credits, loot sold ----------------------------------------

	static const FLinearColor GGold(1.f, 0.72f, 0.2f);

	static FText CreditsSub(const FZSWarState& War, const FString& Who)
	{
		return FText::Format(LOCTEXT("MktSub", "{0}.   CREDITS {1}.   STASH {2} {2}|plural(one=PIECE,other=PIECES), WORTH {3}."), FText::FromString(Who), FText::FromString(ZSWarMarket::Money(War.Credits)),
			War.Stash.Num(), FText::FromString(ZSWarMarket::Money(ZSWarMarket::StashValue(War))));
	}

	/** Magpie's: the loot in the stash, dearest first; select a piece to sell it, or sell the lot. */
	static void OpenFence(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = FText::FromString(ZSWarMarket::MerchantName(ZSWarMarket::EMerchant::Fence));
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = CreditsSub(*War, TEXT("THE FENCE BUYS YOUR LOOT"));
			const int32 All = ZSWarMarket::StashValue(*War);
			FZSMenuItem& Lot = P.Items.Emplace_GetRef(LOCTEXT("FenceAll", "SELL EVERYTHING"), [PC]()
			{
				if (FZSWarState* W2 = WarOf(PC); W2 && W2->Stash.Num() > 0)
				{
					const int32 Pieces = W2->Stash.Num();
					const int32 Got = ZSWarMarket::SellAll(*W2);
					SaveWar(PC);
					Cheer(PC, FString::Printf(TEXT("SOLD %d %s TO MAGPIE"), Pieces, Pieces == 1 ? TEXT("PIECE") : TEXT("PIECES")), FString::Printf(TEXT("+%s, you have %s"), *ZSWarMarket::Money(Got), *ZSWarMarket::Money(W2->Credits)));
				}
			}, FText::FromString(ZSWarMarket::Money(All)),
				FText::Format(LOCTEXT("FenceAllD", "MAGPIE'S PAWN\n{0}\n\n{1}"), FText::FromString(ZSWarMarket::MerchantLine(ZSWarMarket::EMerchant::Fence)),
					War->Stash.Num() > 0 ? FText::Format(LOCTEXT("FenceAllD2", "Sell all {0} {0}|plural(one=piece,other=pieces) for {1}."), War->Stash.Num(), FText::FromString(ZSWarMarket::Money(All)))
						: LOCTEXT("FenceEmpty", "Your stash is empty. Bring something out of the next contract: the fallen drop loot, and a pillar of light marks it. Walk over it to carry it - it is yours only if you get out.")),
				War->Stash.Num() > 0);
			Lot.Accent = GGold;
			Lot.Icon = B47Icon(TEXT("T_B47_Stat_Weight"));
			// The pieces, dearest first (an index list: selling takes the piece out of the stash by its place).
			TArray<int32> Order;
			for (int32 i = 0; i < War->Stash.Num(); ++i) { Order.Add(i); }
			Order.Sort([War](int32 A, int32 B) { return War->Stash[A].Value > War->Stash[B].Value; });
			for (int32 k = 0; k < FMath::Min(Order.Num(), 40); ++k)
			{
				const int32 Index = Order[k];
				const FZSValuable& V = War->Stash[Index];
				const int32 Rarity = FMath::Clamp<int32>(V.Tier, 0, ZSWarMarket::NumRarities - 1);
				const FName Id = V.Id;
				const int32 Value = V.Value;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(V.Name.ToUpper()), [PC, Index, Id, Value]()
				{
					// (Sell the piece at this place if it is still the same one; else the first of its kind and value.)
					FZSWarState* W2 = WarOf(PC);
					if (!W2) { return; }
					int32 At = W2->Stash.IsValidIndex(Index) && W2->Stash[Index].Id == Id && W2->Stash[Index].Value == Value ? Index
						: W2->Stash.IndexOfByPredicate([Id, Value](const FZSValuable& S) { return S.Id == Id && S.Value == Value; });
					if (At != INDEX_NONE)
					{
						const FString Sold = W2->Stash[At].Name.ToUpper();
						const int32 Got = ZSWarMarket::SellOne(*W2, At);
						SaveWar(PC);
						Cheer(PC, FString::Printf(TEXT("SOLD: %s"), *Sold), FString::Printf(TEXT("+%s"), *ZSWarMarket::Money(Got)));
					}
				}, FText::FromString(ZSWarMarket::Money(ZSWarMarket::SellPrice(*War, V))),
					FText::Format(LOCTEXT("FenceItemD", "{0}: {1}\nMagpie pays {2} for it.\n\nSelect to sell it."), FText::FromString(ZSWarMarket::RarityName(Rarity)),
						FText::FromString(V.Name.ToUpper()), FText::FromString(ZSWarMarket::Money(ZSWarMarket::SellPrice(*War, V)))));
				It.Accent = ZSWarMarket::RarityColor(Rarity);
				It.Icon = B47Icon(TEXT("T_B47_Stat_Weight"));
				It.bGapBefore = k == 0;
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	/** Rusty's (guns) or the quartermaster's (helmets and rigs): what he sells, at what level, at what price. */
	static void OpenShop(AZSPlayerController* InPC, bool bGuns)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		const ZSWarMarket::EMerchant Who = bGuns ? ZSWarMarket::EMerchant::Gunrunner : ZSWarMarket::EMerchant::Quartermaster;
		Page.Title = FText::FromString(ZSWarMarket::MerchantName(Who));
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC, bGuns, Who](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = CreditsSub(*War, bGuns ? TEXT("GUNS, OURS AND THEIRS") : TEXT("HELMETS AND PLATE"));
			const int32 Level = ZSWarProgress::Level(*War);
			const FName Deal = ZSWarMarket::DealOfTheDay(*War);
			bool bFirst = true;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				if ((I.Slot == ZSWarGear::ESlot::Gun) != bGuns || I.Price <= 0) { continue; }
				const FName Id = I.Id;
				const bool bHave = ZSWarGear::Owns(*War, Id);
				const int32 Need = ZSWarMarket::MarketLevel(I);
				const int32 Price = ZSWarMarket::GearPrice(*War, Id);
				const bool bDeal = Id == Deal;
				const bool bCan = !bHave && Level >= Need && War->Credits >= Price;
				const FText Value = bHave ? (IsFitted(*War, I) ? LOCTEXT("MktFitted", "FITTED") : LOCTEXT("MktOwned", "OWNED"))
					: Level < Need ? FText::Format(LOCTEXT("MktLevel", "LEVEL {0}"), FText::AsNumber(Need))
					: bDeal ? FText::Format(LOCTEXT("MktDealV", "{0}  DEAL"), FText::FromString(ZSWarMarket::Money(Price)))
					: FText::FromString(ZSWarMarket::Money(Price));
				const FText Note = bHave ? LOCTEXT("MktHaveD", "\n\nYours. Select to fit it.")
					: Level < Need ? FText::Format(LOCTEXT("MktLockedD", "\n\n{0} sells it from level {1}. You are level {2}."), FText::FromString(ZSWarMarket::MerchantName(Who)), FText::AsNumber(Need), FText::AsNumber(Level))
					: War->Credits < Price ? FText::Format(LOCTEXT("MktPoorD", "\n\n{0}. You have {1}: sell some loot at Magpie's."), FText::FromString(ZSWarMarket::Money(Price)), FText::FromString(ZSWarMarket::Money(War->Credits)))
					: FText::Format(LOCTEXT("MktBuyD", "\n\n{0}{1}. Select to buy it (it is fitted at once)."), FText::FromString(ZSWarMarket::Money(Price)),
						bDeal ? LOCTEXT("MktDealD", ", the deal of the day: a quarter off") : FText::GetEmpty());
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(FString(I.Name).ToUpper()), [PC, Id]()
				{
					FZSWarState* W2 = WarOf(PC);
					const ZSWarGear::FItem* Item = ZSWarGear::Find(Id);
					if (!W2 || !Item) { return; }
					const bool bNew = !ZSWarGear::Owns(*W2, Id);
					if (!ZSWarGear::Owns(*W2, Id) && !ZSWarMarket::BuyGear(*W2, Id, ZSWarProgress::Level(*W2)))
					{
						return;
					}
					Fit(*W2, *Item, true);
					SaveWar(PC);
					ShowOperator(PC);
					Cheer(PC, FString::Printf(TEXT("%s: %s"), bNew ? TEXT("BOUGHT") : TEXT("FITTED"), *FString(Item->Name).ToUpper()), bNew ? FString::Printf(TEXT("%s left"), *ZSWarMarket::Money(W2->Credits)) : FString());
				}, Value, FText::Format(LOCTEXT("MktItemD", "{0}{1}"), ItemDetail(I), Note), bHave || bCan);
				It.Accent = bHave ? ZSWar::SideColor(EZSWarSide::US) : bDeal ? GWaiting : bCan ? GGold : FLinearColor::Transparent;
				It.Icon = B47Icon(Level < Need ? TEXT("T_B47_Icon_Lock") : bGuns ? TEXT("T_B47_Icon_Rifle") : TEXT("T_B47_Icon_Armour"));
				It.OnFocus = [PC, Id]() { if (const ZSWarGear::FItem* Item = ZSWarGear::Find(Id)) { Preview(PC, *Item); } };
				It.bGapBefore = bFirst;
				bFirst = false;
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	/** Doc Voss's: the implants, three ranks each, bought with credits. */
	static void OpenClinic(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = FText::FromString(ZSWarMarket::MerchantName(ZSWarMarket::EMerchant::Clinic));
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = CreditsSub(*War, TEXT("IMPLANTS, UP TO THREE RANKS EACH"));
			const int32 Level = ZSWarProgress::Level(*War);
			for (const ZSWarMarket::FImplant& I : ZSWarMarket::Implants())
			{
				const FName Id = I.Id;
				const int32 R = ZSWarMarket::Rank(*War, Id);
				const int32 Price = ZSWarMarket::NextPrice(*War, Id);
				const bool bFull = R >= I.Ranks;
				const bool bLocked = Level < I.Level;
				const bool bCan = !bFull && !bLocked && War->Credits >= Price;
				const FText Value = bFull ? (I.Ranks > 1 ? LOCTEXT("ClinicFull", "FULL") : LOCTEXT("ClinicFitted", "FITTED"))
					: bLocked ? FText::Format(LOCTEXT("ClinicLevel", "LEVEL {0}"), FText::AsNumber(I.Level))
					: FText::Format(LOCTEXT("ClinicPrice", "{0}  {1}/{2}"), FText::FromString(ZSWarMarket::Money(Price)), FText::AsNumber(R), FText::AsNumber(I.Ranks));
				const FText Next = bFull ? LOCTEXT("ClinicNextFull", "Every rank fitted.")
					: FText::Format(LOCTEXT("ClinicNext", "RANK {0}: {1}, for {2}."), FText::AsNumber(R + 1), FText::FromString(ZSWarMarket::ImplantEffect(Id, R + 1)), FText::FromString(ZSWarMarket::Money(Price)));
				const FText Hint = bFull ? FText::GetEmpty() : bLocked ? FText::Format(LOCTEXT("ClinicLockedD", "\n\nDoc Voss fits it from level {0}. You are level {1}."), FText::AsNumber(I.Level), FText::AsNumber(Level))
					: War->Credits < Price ? FText::Format(LOCTEXT("ClinicPoorD", "\n\nYou have {0}: sell some loot at Magpie's."), FText::FromString(ZSWarMarket::Money(War->Credits)))
					: LOCTEXT("ClinicBuyD", "\n\nSelect to have it fitted.");
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(I.Name), [PC, Id]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (W2 && ZSWarMarket::BuyImplant(*W2, Id, ZSWarProgress::Level(*W2)))
					{
						SaveWar(PC);
						const ZSWarMarket::FImplant* Imp = ZSWarMarket::FindImplant(Id);
						const int32 NewRank = ZSWarMarket::Rank(*W2, Id);
						Cheer(PC, FString::Printf(TEXT("DOC VOSS FITTED %s, RANK %d"), Imp ? *FString(Imp->Name).ToUpper() : *Id.ToString(), NewRank), ZSWarMarket::ImplantEffect(Id, NewRank));
					}
				}, Value, FText::Format(LOCTEXT("ClinicD", "{0}\n{1}\n\nNOW: {2}.\n{3}{4}"), FText::FromString(I.Name), FText::FromString(I.Desc),
					FText::FromString(ZSWarMarket::ImplantEffect(Id, R)), Next, Hint), bCan);
				It.Accent = bFull ? ZSWar::SideColor(EZSWarSide::US) : bCan ? GGold : FLinearColor::Transparent;
				It.Icon = B47Icon(bLocked ? TEXT("T_B47_Icon_Lock") : I.Icon);
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	void OpenMarket(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("MarketTitle", "THE MARKET");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = CreditsSub(*War, TEXT("SELL WHAT YOU BROUGHT OUT; BUY WHAT KEEPS YOU ALIVE"));
			// Today's deal first, gold: one gun or piece of gear a quarter off (it changes after every contract).
			const FName DealId = ZSWarMarket::DealOfTheDay(*War);
			if (const ZSWarGear::FItem* Deal = ZSWarGear::Find(DealId))
			{
				const bool bGun = Deal->Slot == ZSWarGear::ESlot::Gun;
				const int32 Need = ZSWarMarket::MarketLevel(*Deal);
				FZSMenuItem& D = P.Items.Emplace_GetRef(FText::Format(LOCTEXT("MktDeal", "DEAL: {0}"), FText::FromString(FString(Deal->Name).ToUpper().Replace(TEXT(" (CAPTURED, REFITTED)"), TEXT("")).Replace(TEXT(" (CAPTURED)"), TEXT("")))),
					[PC, bGun]() { if (PC.IsValid()) { OpenShop(PC.Get(), bGun); } },
					FText::FromString(ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, DealId))),
					FText::Format(LOCTEXT("MktDealRowD", "THE DEAL OF THE DAY\n{0}\n\n{3} instead of {4}: a quarter off at {1} until your next contract.{2}"), ItemDetail(*Deal),
						FText::FromString(ZSWarMarket::MerchantName(bGun ? ZSWarMarket::EMerchant::Gunrunner : ZSWarMarket::EMerchant::Quartermaster)),
						ZSWarProgress::Level(*War) < Need ? FText::Format(LOCTEXT("MktDealLv", " Sold from level {0}."), FText::AsNumber(Need)) : FText::GetEmpty(),
						FText::FromString(ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, DealId))), FText::FromString(ZSWarMarket::Money(Deal->Price))));
				D.Accent = GWaiting;
				D.Icon = B47Icon(TEXT("T_B47_Icon_Medal"));
				D.OnFocus = [PC, DealId]() { if (const ZSWarGear::FItem* Item = ZSWarGear::Find(DealId)) { Preview(PC, *Item); } };
			}
			struct FRow { ZSWarMarket::EMerchant Who; const TCHAR* Icon; FText Value; };
			int32 GunsLeft = 0, GearLeft = 0, ImplantsLeft = 0;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				if (I.Price > 0 && !ZSWarGear::Owns(*War, I.Id)) { (I.Slot == ZSWarGear::ESlot::Gun ? GunsLeft : GearLeft) += 1; }
			}
			for (const ZSWarMarket::FImplant& I : ZSWarMarket::Implants()) { ImplantsLeft += I.Ranks - ZSWarMarket::Rank(*War, I.Id); }
			const FRow Rows[] = {
				{ ZSWarMarket::EMerchant::Fence, TEXT("T_B47_Stat_Weight"), FText::Format(LOCTEXT("MktFenceV", "SELL {0}"), FText::FromString(ZSWarMarket::Money(ZSWarMarket::StashValue(*War)))) },
				{ ZSWarMarket::EMerchant::Gunrunner, TEXT("T_B47_Icon_Rifle"), FText::Format(LOCTEXT("MktGunsV", "{0} GUNS"), FText::AsNumber(GunsLeft)) },
				{ ZSWarMarket::EMerchant::Quartermaster, TEXT("T_B47_Icon_Armour"), FText::Format(LOCTEXT("MktGearV", "{0} PIECES"), FText::AsNumber(GearLeft)) },
				{ ZSWarMarket::EMerchant::Clinic, TEXT("T_B47_Stat_CyberEnergy"), FText::Format(LOCTEXT("MktClinicV", "{0} RANKS"), FText::AsNumber(ImplantsLeft)) },
			};
			bool bFirst = true;
			for (const FRow& R : Rows)
			{
				const ZSWarMarket::EMerchant Who = R.Who;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(ZSWarMarket::MerchantName(Who)), [PC, Who]()
				{
					if (!PC.IsValid()) { return; }
					switch (Who)
					{
					case ZSWarMarket::EMerchant::Fence: OpenFence(PC.Get()); break;
					case ZSWarMarket::EMerchant::Gunrunner: OpenShop(PC.Get(), true); break;
					case ZSWarMarket::EMerchant::Quartermaster: OpenShop(PC.Get(), false); break;
					default: OpenClinic(PC.Get()); break;
					}
				}, R.Value, FText::Format(LOCTEXT("MktMerchD", "{0}\n{1}"), FText::FromString(ZSWarMarket::MerchantName(Who)), FText::FromString(ZSWarMarket::MerchantLine(Who))));
				It.Icon = B47Icon(R.Icon);
				It.Accent = Who == ZSWarMarket::EMerchant::Fence && War->Stash.Num() > 0 ? GGold : ZSWar::SideColor(EZSWarSide::US);
				It.bGapBefore = bFirst;
				bFirst = false;
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	void OpenOutfitter(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("OutfitTitle", "OUTFITTER");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = FText::Format(LOCTEXT("OutfitSub", "What he wears into the next contract.   ARMOUR {0}."), FText::AsNumber(ZSWarMarket::TotalArmour(*War)));
			// One row per slot: select to step through what he has (and nothing, for a helmet or rig).
			for (const ZSWarGear::ESlot Slot : { ZSWarGear::ESlot::Head, ZSWarGear::ESlot::Chest, ZSWarGear::ESlot::Gun })
			{
				TArray<FName> Choices;   // (helmets and rigs: none first; guns: the rifle first, as its gun id)
				Choices.Add(Slot == ZSWarGear::ESlot::Gun ? ZSWar::GunFor(EZSWarSide::US, 0) : NAME_None);
				for (const ZSWarGear::FItem& I : ZSWarGear::Items())
				{
					if (I.Slot == Slot && ZSWarGear::Owns(*War, I.Id)) { Choices.AddUnique(Slot == ZSWarGear::ESlot::Gun ? FName(I.Asset) : I.Id); }
				}
				const FName Now = Slot == ZSWarGear::ESlot::Head ? War->FitHead : Slot == ZSWarGear::ESlot::Chest ? War->FitChest : ZSWarGear::CarriedGun(*War);
				const ZSWarGear::FItem* NowItem = Slot == ZSWarGear::ESlot::Gun ? ZSWarGear::FindGun(Now) : ZSWarGear::Find(Now);
				const FText NowName = Slot == ZSWarGear::ESlot::Gun ? GunName(Now).ToUpper() : NowItem ? FText::FromString(FString(NowItem->Name).ToUpper()) : LOCTEXT("NoneV", "NONE");
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(SlotName(Slot)), [PC, Slot, Choices, Now]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (!W2 || Choices.Num() < 2) { return; }
					const FName Next = Choices[(Choices.IndexOfByKey(Now) + 1) % Choices.Num()];
					if (Slot == ZSWarGear::ESlot::Head) { W2->FitHead = Next; }
					else if (Slot == ZSWarGear::ESlot::Chest) { W2->FitChest = Next; }
					else { W2->Primary = Next; }
					SaveWar(PC);
					ShowOperator(PC);
				}, NowName,
					Choices.Num() < 2 ? FText::Format(LOCTEXT("OutfitNoneD2", "{0}\nNothing else to fit yet. Buy more in the MARKET."), FText::FromString(SlotName(Slot)))
						: NowItem ? FText::Format(LOCTEXT("OutfitItemD2", "{0}\n\nSelect for the next you have."), ItemDetail(*NowItem))
						: FText::Format(LOCTEXT("OutfitPlainD2", "{0}: {1}\n\nSelect for the next you have."), FText::FromString(SlotName(Slot)), NowName));
				It.Accent = ZSWar::SideColor(EZSWarSide::US);
				It.OnFocus = [PC]() { ShowOperator(PC); };
			}
			// The carried gun's record (its level, reticle and finish).
			const FName Carried = ZSWarGear::CarriedGun(*War);
			FZSMenuItem& Rec = P.Items.Emplace_GetRef(LOCTEXT("OutfitGunRec", "GUN RECORD"), [PC, Carried]() { if (PC.IsValid()) { OpenGun(PC.Get(), Carried); } },
				FText::Format(LOCTEXT("OutfitGunRecV", "LEVEL {0}"), FText::AsNumber(ZSWarProgress::GunLevel(*War, Carried))),
				FText::Format(LOCTEXT("OutfitGunRecD", "{0}\n{1}\n\nIts reticle, its finish, and what its next levels bring."), GunName(Carried).ToUpper(), GunLevelText(*War, Carried)));
			Rec.bGapBefore = true;
			Rec.Icon = B47Icon(TEXT("T_B47_Icon_Crosshair"));
			Rec.OnFocus = [PC]() { ShowOperator(PC); };
			FZSMenuItem& Unl = P.Items.Emplace_GetRef(LOCTEXT("OutfitMarket", "MARKET"), [PC]() { if (PC.IsValid()) { OpenMarket(PC.Get()); } },
				FText::FromString(ZSWarMarket::Money(War->Credits)),
				LOCTEXT("OutfitMarketD", "THE MARKET\nGuns, helmets, rigs and implants, for credits. Sell your loot at Magpie's first."));
			Unl.Icon = B47Icon(TEXT("T_B47_Icon_Rifle"));
			P.Items.Add(Back(PC));
		};
		InPC->PushMenu(Page);
	}

	/** The gun's record as a list (before the gunsmith's bench, 20 December): kept for tests. */
	void OpenGunList(AZSPlayerController* InPC, FName GunId)
	{
		if (!InPC || GunId.IsNone()) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = GunName(GunId).ToUpper();
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC, GunId](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = GunLevelText(*War, GunId);
			const int32 GunLv = ZSWarProgress::GunLevel(*War, GunId);
			const FText Ladder = LadderText(*War, GunId);
			// Carry it (if he has it and does not already).
			const bool bCarried = ZSWarGear::CarriedGun(*War) == GunId;
			const bool bMayCarry = ZSWarGear::CanCarry(*War, GunId);
			FZSMenuItem& Carry = P.Items.Emplace_GetRef(LOCTEXT("GunCarry", "CARRY IT"), [PC, GunId]()
			{
				FZSWarState* W2 = WarOf(PC);
				if (!W2 || !ZSWarGear::CanCarry(*W2, GunId)) { return; }
				W2->Primary = GunId;
				SaveWar(PC);
				ShowOperator(PC);
			}, bCarried ? LOCTEXT("GunCarried", "CARRIED") : bMayCarry ? FText::GetEmpty() : LOCTEXT("GunLocked", "LOCKED"),
				FText::Format(LOCTEXT("GunCarryD", "{0}\n{1}\n\n{2}"), GunName(GunId).ToUpper(), GunLevelText(*War, GunId), Ladder),
				bMayCarry && !bCarried);
			Carry.OnFocus = [PC, GunId]() { ShowOperator(PC, -1, GunId); };
			// The sight's reticle.
			const int32 Ret = ZSWarProgress::Reticle(*War, GunId);
			for (int32 Style = 0; Style < ZSWarProgress::NumReticles; ++Style)
			{
				const int32 Need = ZSWarProgress::ReticleLevel(Style);
				const bool bOpen = Need > 0 && GunLv >= Need;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::Format(LOCTEXT("GunRet", "RETICLE  {0}"), FText::FromString(ZSWarProgress::ReticleName(Style))), [PC, GunId, Style]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (W2 && ZSWarProgress::SetReticle(*W2, GunId, Style)) { SaveWar(PC); }
				}, Style == Ret ? LOCTEXT("InUse", "IN USE") : bOpen ? LOCTEXT("Unlocked2", "UNLOCKED") : FText::Format(LOCTEXT("GunLvV", "GUN LEVEL {0}"), FText::AsNumber(Need)),
					FText::Format(LOCTEXT("GunRetD", "RETICLE: {0}\nWhat you see over the sight when you aim.\n\n{1}"), FText::FromString(ZSWarProgress::ReticleName(Style)),
						bOpen ? (Style == Ret ? LOCTEXT("GunRetOn", "On this gun now.") : LOCTEXT("GunRetPick", "Select to use it on this gun."))
							: FText::Format(LOCTEXT("GunRetLocked", "This gun gives it at level {0}."), FText::AsNumber(Need))),
					bOpen && Style != Ret);
				It.Icon = ZSWarProgress::ReticleTexture(Style);
				It.bGapBefore = Style == 0;
				if (Style == Ret) { It.Accent = ZSWar::SideColor(EZSWarSide::US); }
			}
			// Its finish (a camo over the steel).
			const FName Fin = ZSWarProgress::Finish(*War, GunId);
			const bool bFinFactory = Fin.IsNone() || Fin == FName(TEXT("NONE"));
			bool bFirstFinish = true;
			for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder())
			{
				if (U.Kind != ZSWarProgress::EUnlock::Finish)
				{
					continue;
				}
				const FName F = U.Finish;
				const bool bFactory = F.IsNone() || F == FName(TEXT("NONE"));
				const bool bOn = bFactory ? bFinFactory : Fin == F;
				const bool bOpen = GunLv >= U.Level;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::Format(LOCTEXT("GunFin", "FINISH  {0}"), FText::FromString(U.Name)), [PC, GunId, F, bFactory]()
				{
					FZSWarState* W2 = WarOf(PC);
					if (!W2) { return; }
					if (bFactory)
					{
						W2->GunFinish.Remove(GunId);   // (as it left the works)
						SaveWar(PC);
					}
					else if (ZSWarProgress::SetFinish(*W2, GunId, F))
					{
						SaveWar(PC);
					}
				}, bOn ? LOCTEXT("InUse2", "IN USE") : bOpen ? LOCTEXT("Unlocked3", "UNLOCKED") : FText::Format(LOCTEXT("GunLvV2", "GUN LEVEL {0}"), FText::AsNumber(U.Level)),
					FText::Format(LOCTEXT("GunFinD", "FINISH: {0}\n{1}\n\n{2}"), FText::FromString(U.Name), FText::FromString(U.Desc),
						bOpen ? (bOn ? LOCTEXT("GunFinOn", "On this gun now.") : LOCTEXT("GunFinPick", "Select to put it on this gun."))
							: FText::Format(LOCTEXT("GunFinLocked", "This gun gives it at level {0}."), FText::AsNumber(U.Level))),
					bOpen && !bOn);
				It.bGapBefore = bFirstFinish;
				bFirstFinish = false;
				if (bOn) { It.Accent = ZSWar::SideColor(EZSWarSide::US); }
			}
			// Its perks: on by themselves once its level gives them.
			bool bFirstPerk = true;
			for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder())
			{
				if (U.Kind != ZSWarProgress::EUnlock::Perk)
				{
					continue;
				}
				const bool bOpen = GunLv >= U.Level;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(U.Name), []() {},
					bOpen ? LOCTEXT("PerkOn", "ON") : FText::Format(LOCTEXT("GunLvV3", "GUN LEVEL {0}"), FText::AsNumber(U.Level)),
					FText::Format(LOCTEXT("PerkD", "PERK: {0}\n{1}\n\n{2}"), FText::FromString(U.Name), FText::FromString(U.Desc),
						bOpen ? LOCTEXT("PerkOnD", "On this gun: put on it whenever you take it in.") : FText::Format(LOCTEXT("PerkLocked", "This gun gives it at level {0}."), FText::AsNumber(U.Level))),
					false);
				It.bGapBefore = bFirstPerk;
				bFirstPerk = false;
				if (bOpen) { It.Accent = ZSWar::SideColor(EZSWarSide::US); }
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	// ---- The gunsmith (1947): every gun as a picture, then a gun on the bench in the studio, its parts called out -----

	/** The front end's armory bench (the gunsmith's studio). */
	static AZSStation* BenchOf(const FWeakPC& PC)
	{
		if (!PC.IsValid() || !PC->GetWorld()) { return nullptr; }
		for (TActorIterator<AZSStation> It(PC->GetWorld()); It; ++It)
		{
			if (It->Type == EZSStationType::Armory) { return *It; }
		}
		return nullptr;
	}

	/** A picture of the gun in a finish, shot live in the level (UI/ZSHUD: "live:"). */
	static FString LivePic(FName Gun, FName Finish)
	{
		return FString::Printf(TEXT("live:%s:%s"), *Gun.ToString(), Finish.IsNone() ? TEXT("NONE") : *Finish.ToString());
	}

	static bool IsFactory(FName Finish) { return Finish.IsNone() || Finish == FName(TEXT("NONE")); }

	/** The gun's bars with the perks its level has given it, against the gun as it left the works; with Extra, the bars
	 *  with that perk too, against the gun now (what it would add). */
	static TArray<FZSMenuItem::FStat> PerkBars(const FZSWarState& War, FName Gun, ZSWarProgress::EPerk Extra = ZSWarProgress::EPerk::None)
	{
		const FZSWeaponStats Base = ZSBunkerMenus::FactoryStats(Gun);
		FZSWeaponStats Now = Base;
		for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder())
		{
			if (U.Kind == ZSWarProgress::EUnlock::Perk && ZSWarProgress::HasPerk(War, Gun, U.Perk)) { ZSWarProgress::ApplyPerk(U.Perk, Now); }
		}
		if (Extra != ZSWarProgress::EPerk::None && !ZSWarProgress::HasPerk(War, Gun, Extra))
		{
			FZSWeaponStats With = Now;
			ZSWarProgress::ApplyPerk(Extra, With);
			return ZSBunkerMenus::StatBars(With, &Now);
		}
		return ZSBunkerMenus::StatBars(Now, &Base);
	}

	static FString ClassName(FName Gun)
	{
		const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Gun);
		const AZSWeaponBase* CDO = E && E->Class ? E->Class->GetDefaultObject<AZSWeaponBase>() : nullptr;
		if (!CDO) { return TEXT("GUN"); }
		switch (CDO->Stats.WeaponClass)
		{
		case EZSWeaponClass::SMG: return TEXT("SUBMACHINE GUN");
		case EZSWeaponClass::AssaultRifle: return TEXT("AUTOMATIC RIFLE");
		case EZSWeaponClass::Marksman: return TEXT("RIFLE");
		case EZSWeaponClass::LMG: return TEXT("MACHINE GUN");
		default: return TEXT("GUN");
		}
	}

	/** Puts the gun on the bench in the studio, in its finish (or Try, a finish being looked at), the whole gun framed
	 *  (or one part: an EZSAttachmentSlot). */
	static void BenchShow(const FWeakPC& PC, FName Gun, FName Try = NAME_None, int32 Focus = -1)
	{
		AZSStation* B = BenchOf(PC);
		const FZSWarState* War = WarOf(PC);
		if (!B || !War) { return; }
		B->SetStudio(true);
		B->ShowWeaponPreview(Gun, {});
		const FName Fin = Try.IsNone() ? ZSWarProgress::Finish(*War, Gun) : Try;
		B->PreviewCamo(IsFactory(Fin) ? FName(TEXT("NONE")) : Fin);
		B->SetPreviewFocus(Focus);
	}

	static void BenchOn(AZSPlayerController* InPC, FZSMenuPage& Page)
	{
		FWeakPC PC(InPC);
		AZSStation* B = BenchOf(PC);
		if (!B) { return; }
		B->GetPreviewCamera()->SetActive(true);
		InPC->SetViewTargetWithBlend(B, 0.35f, VTBlend_Cubic);
		TWeakObjectPtr<AZSStation> WeakB(B);
		Page.OnClosed = [PC, WeakB]()
		{
			ZSBunkerMenus::RestoreView(PC.Get());
			if (WeakB.IsValid())
			{
				WeakB->HideWeaponPreview();
				WeakB->SetStudio(false);
				WeakB->GetPreviewCamera()->SetActive(false);
			}
		};
	}

	void OpenGunPart(AZSPlayerController* InPC, FName Gun, int32 Kind);

	/** A gun on the bench: the gun big in the middle (the right stick or the mouse turns it), its parts called out round
	 *  it - the optic's reticle, the finish, and the four perks its level gives - and CARRY IT. */
	void OpenGunBench(AZSPlayerController* InPC, FName Gun)
	{
		if (!InPC || Gun.IsNone()) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = GunName(Gun).ToUpper();
		Page.bShowcase = true;
		Page.bGunBench = true;
		Page.Refresh = [PC, Gun](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War)
			{
				P.Items.Add(Back(PC));
				return;
			}
			BenchShow(PC, Gun);
			const bool bHave = ZSWarGear::CanCarry(*War, Gun);
			const int32 GunLv = ZSWarProgress::GunLevel(*War, Gun);
			const ZSWarGear::FItem* GunItem = ZSWarGear::FindGun(Gun);
			P.Subtitle = FText::Format(LOCTEXT("BenchSub", "{0}   {1}"), FText::FromString(ClassName(Gun)), GunLevelText(*War, Gun));
			auto Point = [&Gun](EZSGunPartRole Role, const FVector& Else)
			{
				FVector V;
				return AZSWeapon_Collection::PartPoint(Gun.ToString(), Role, V) ? V : Else;
			};
			const FVector Grip = Point(EZSGunPartRole::Grip, FVector(-20.f, 0.f, 0.f));
			const FVector Mag = Point(EZSGunPartRole::Magazine, Grip + FVector(18.f, 0.f, -2.f));   // (the Garand's clip is inside it)
			const FVector Guard = Point(EZSGunPartRole::Handguard, Grip + FVector(40.f, 0.f, 4.f));
			const FVector Optic = Point(EZSGunPartRole::Optic, Grip + FVector(14.f, 0.f, 12.f));
			const FVector Stock = Point(EZSGunPartRole::Stock, Grip - FVector(25.f, 0.f, 0.f));
			const FVector Action = FMath::Lerp(Mag, Optic, 0.45f);
			const FText LockedV = LOCTEXT("BenchLockedV", "LOCKED");
			// Top: the stock, the optic, the finish (left to right, as the gun lies, muzzle right).
			auto PerkCallout = [&](const TCHAR* Slot, ZSWarProgress::EPerk Perk, int32 Row, const FVector& At, const TCHAR* Icon)
			{
				const ZSWarProgress::FGunUnlock* Step = nullptr;
				for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder()) { if (U.Kind == ZSWarProgress::EUnlock::Perk && U.Perk == Perk) { Step = &U; break; } }
				if (!Step) { return; }
				const bool bOn = ZSWarProgress::HasPerk(*War, Gun, Perk);
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(Slot), []() {},
					bOn ? FText::FromString(Step->Name) : FText::Format(LOCTEXT("BenchPerkLv", "GUN LEVEL {0}"), FText::AsNumber(Step->Level)),
					FText::Format(LOCTEXT("BenchPerkD", "{0}: {1}\n{2}\n\n{3}"), FText::FromString(Slot), FText::FromString(Step->Name), FText::FromString(Step->Desc),
						bOn ? LOCTEXT("BenchPerkOnD", "On this gun. It goes in with it every time.")
							: FText::Format(LOCTEXT("BenchPerkOffD", "This gun fits it at gun level {0} (it is level {1}): kills with it, and a share of every mission it goes in on. The bars show what it adds."), FText::AsNumber(Step->Level), FText::AsNumber(GunLv))),
					false);
				It.Callout = Row;
				It.GunPoint = At;
				It.Tag = bOn ? LOCTEXT("BenchOn", "FITTED") : LockedV;
				It.Icon = B47Icon(bOn ? Icon : TEXT("T_B47_Icon_Lock"));
				It.Stats = PerkBars(*War, Gun, Perk);
				if (bOn) { It.Accent = ZSWar::SideColor(EZSWarSide::US); }
			};
			PerkCallout(TEXT("STOCK"), ZSWarProgress::EPerk::RecoilBuffer, 1, Stock, TEXT("T_B47_Stat_Accuracy"));
			{
				const int32 Ret = ZSWarProgress::Reticle(*War, Gun);
				FZSMenuItem& It = P.Items.Emplace_GetRef(LOCTEXT("BenchOptic", "OPTIC"), [PC, Gun]() { if (PC.IsValid()) { OpenGunPart(PC.Get(), Gun, 0); } },
					FText::FromString(ZSWarProgress::ReticleName(Ret)),
					FText::Format(LOCTEXT("BenchOpticD", "OPTIC: {0}\nThe codex sight on top of the gun, and what you see in it when you aim. Its level gives it more reticles.\n\nSelect to pick the reticle."), FText::FromString(ZSWarProgress::ReticleName(Ret))));
				It.Callout = 1;
				It.GunPoint = Optic;
				It.Icon = ZSWarProgress::ReticleTexture(Ret);
				It.Stats = PerkBars(*War, Gun);
			}
			{
				const FName Fin = ZSWarProgress::Finish(*War, Gun);
				FString FinName = TEXT("FACTORY");
				for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder()) { if (U.Kind == ZSWarProgress::EUnlock::Finish && (IsFactory(U.Finish) ? IsFactory(Fin) : U.Finish == Fin)) { FinName = U.Name; } }
				FZSMenuItem& It = P.Items.Emplace_GetRef(LOCTEXT("BenchFinish", "FINISH"), [PC, Gun]() { if (PC.IsValid()) { OpenGunPart(PC.Get(), Gun, 1); } },
					FText::FromString(FinName),
					FText::Format(LOCTEXT("BenchFinishD", "FINISH: {0}\nThe paint over the steel and the wood. Its level gives it more.\n\nSelect to see them on the gun."), FText::FromString(FinName)));
				It.Callout = 1;
				It.GunPoint = Guard;
				It.Icon = (IsFactory(Fin) || Fin == FName(TEXT("ARCTIC")) || Fin == FName(TEXT("RUST")) || Fin == FName(TEXT("GOLD"))) ? ZSIcons::Camo(IsFactory(Fin) ? FName(TEXT("NONE")) : Fin) : LivePic(Gun, Fin);
				It.Stats = PerkBars(*War, Gun);
			}
			// Below: the action, the magazine, the trigger (right to left: the highlight goes round the gun).
			PerkCallout(TEXT("ACTION"), ZSWarProgress::EPerk::FastReload, 2, Action, TEXT("T_B47_Stat_Time"));
			PerkCallout(TEXT("MAGAZINE"), ZSWarProgress::EPerk::LongMagazine, 2, Mag, TEXT("T_B47_Stat_Ammo"));
			PerkCallout(TEXT("TRIGGER"), ZSWarProgress::EPerk::LightTrigger, 2, Grip, TEXT("T_B47_Stat_Damage"));
			// Carry it.
			const bool bCarried = ZSWarGear::CarriedGun(*War) == Gun;
			FZSMenuItem& Carry = P.Items.Emplace_GetRef(bCarried ? LOCTEXT("BenchCarried", "CARRIED") : LOCTEXT("BenchCarry", "CARRY IT"), [PC, Gun]()
			{
				FZSWarState* W2 = WarOf(PC);
				if (!W2 || !ZSWarGear::CanCarry(*W2, Gun)) { return; }
				W2->Primary = Gun;
				SaveWar(PC);
				UE_LOG(LogZS, Log, TEXT("War: carrying %s."), *Gun.ToString());
			}, bHave ? FText::GetEmpty() : FText::FromString(GunItem ? ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, GunItem->Id)) : FString(TEXT("-"))),
				bHave ? FText::Format(LOCTEXT("BenchCarryD", "{0}\n{1}\n\n{2}"), GunName(Gun).ToUpper(), bCarried ? LOCTEXT("BenchCarriedD", "In your hands for the next contract.") : LOCTEXT("BenchCarryD2", "Select to take it into the next contract."), LadderText(*War, Gun))
					: FText::Format(LOCTEXT("BenchCarryLockedD", "{0}\nNot yours yet: RUSTY'S GUNS in the market sells it for {4}, from level {1}. You are level {2}.\n\n{3}"), GunName(Gun).ToUpper(), FText::AsNumber(GunItem ? ZSWarMarket::MarketLevel(*GunItem) : 1), FText::AsNumber(ZSWarProgress::Level(*War)), LadderText(*War, Gun), FText::FromString(GunItem ? ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, GunItem->Id)) : FString(TEXT("-")))),
				bHave && !bCarried);
			Carry.Stats = PerkBars(*War, Gun);
			Carry.Tag = bHave ? FText::GetEmpty() : LockedV;
			if (bCarried) { Carry.Accent = ZSWar::SideColor(EZSWarSide::US); }
		};
		BenchOn(InPC, Page);
		Page.Index = 1;   // (the optic)
		InPC->PushMenu(Page);
	}

	/** The choices for one part of a gun on the bench, as tiles beside it: Kind 0 the optic's reticles (the camera closes
	 *  in on the sight), 1 the finishes (each tried on the gun as it is highlighted, each tile the gun in it). */
	void OpenGunPart(AZSPlayerController* InPC, FName Gun, int32 Kind)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = FText::Format(LOCTEXT("PartTitle", "{0}  -  {1}"), GunName(Gun).ToUpper(), Kind == 0 ? LOCTEXT("PartOptic", "OPTIC") : LOCTEXT("PartFinish", "FINISH"));
		Page.bShowcase = true;
		Page.GridCols = 2;
		Page.TileAspect = Kind == 0 ? 1.f : 2.f;
		// The gun a size smaller here: it stands between the words on the left and the tiles on the right.
		if (AZSStation* B = BenchOf(PC)) { B->SetStudioScale(1.85f); }
		Page.OnClosed = [PC, Gun]() { if (AZSStation* B = BenchOf(PC)) { B->SetStudioScale(1.f); } BenchShow(PC, Gun); };
		Page.Refresh = [PC, Gun, Kind](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War) { return; }
			const int32 GunLv = ZSWarProgress::GunLevel(*War, Gun);
			P.Subtitle = GunLevelText(*War, Gun);
			if (Kind == 0)
			{
				const int32 Ret = ZSWarProgress::Reticle(*War, Gun);
				BenchShow(PC, Gun, NAME_None, static_cast<int32>(EZSAttachmentSlot::Optic));
				for (int32 Style = 0; Style < ZSWarProgress::NumReticles; ++Style)
				{
					const int32 Need = ZSWarProgress::ReticleLevel(Style);
					const bool bOpen = GunLv >= Need;
					FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(ZSWarProgress::ReticleName(Style)), [PC, Gun, Style]()
					{
						FZSWarState* W2 = WarOf(PC);
						if (W2 && ZSWarProgress::SetReticle(*W2, Gun, Style)) { SaveWar(PC); }
					}, Style == Ret ? LOCTEXT("PartInUse", "IN USE") : bOpen ? FText::GetEmpty() : FText::Format(LOCTEXT("PartLv", "GUN LV {0}"), FText::AsNumber(Need)),
						FText::Format(LOCTEXT("PartRetD", "RETICLE\nWhat you see over the sight when you aim.\n\n{0}"),
							bOpen ? (Style == Ret ? LOCTEXT("PartRetOn", "On this gun now.") : LOCTEXT("PartRetPick", "Select to use it on this gun."))
								: FText::Format(LOCTEXT("PartRetLocked", "This gun gives it at level {0}. It is level {1}."), FText::AsNumber(Need), FText::AsNumber(GunLv))),
						bOpen && Style != Ret);
					It.Image = ZSWarProgress::ReticleTexture(Style);
					It.Tag = Style == Ret ? LOCTEXT("PartEquipped", "EQUIPPED") : bOpen ? FText::GetEmpty() : LOCTEXT("PartLocked", "LOCKED");
					if (Style == Ret) { P.Index = P.Items.Num() - 1; }
				}
			}
			else
			{
				const FName Fin = ZSWarProgress::Finish(*War, Gun);
				for (const ZSWarProgress::FGunUnlock& U : ZSWarProgress::GunLadder())
				{
					if (U.Kind != ZSWarProgress::EUnlock::Finish) { continue; }
					const FName F = IsFactory(U.Finish) ? FName(TEXT("NONE")) : U.Finish;
					const bool bOn = IsFactory(F) ? IsFactory(Fin) : Fin == F;
					const bool bOpen = GunLv >= U.Level;
					FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(U.Name), [PC, Gun, F]()
					{
						FZSWarState* W2 = WarOf(PC);
						if (!W2) { return; }
						if (IsFactory(F)) { W2->GunFinish.Remove(Gun); SaveWar(PC); }
						else if (ZSWarProgress::SetFinish(*W2, Gun, F)) { SaveWar(PC); }
					}, bOn ? LOCTEXT("PartInUse2", "IN USE") : bOpen ? FText::GetEmpty() : FText::Format(LOCTEXT("PartLv2", "GUN LV {0}"), FText::AsNumber(U.Level)),
						FText::Format(LOCTEXT("PartFinD", "FINISH\n{0}\n\n{1}"), FText::FromString(U.Desc),
							bOpen ? (bOn ? LOCTEXT("PartFinOn", "On this gun now.") : LOCTEXT("PartFinPick", "Select to put it on this gun."))
								: FText::Format(LOCTEXT("PartFinLocked", "This gun gives it at level {0}. It is level {1}. (Highlighted, the gun on the bench wears it.)"), FText::AsNumber(U.Level), FText::AsNumber(GunLv))),
						bOpen && !bOn);
					It.Image = LivePic(Gun, F);
					It.Tag = bOn ? LOCTEXT("PartEquipped2", "EQUIPPED") : bOpen ? FText::GetEmpty() : LOCTEXT("PartLocked2", "LOCKED");
					It.OnFocus = [PC, Gun, F]() { BenchShow(PC, Gun, F); };
					if (bOn) { P.Index = P.Items.Num() - 1; }
				}
				if (P.Items.IsValidIndex(P.Index)) { const FName F = IsFactory(Fin) ? FName(TEXT("NONE")) : Fin; BenchShow(PC, Gun, F); }
			}
		};
		InPC->PushMenu(Page);
	}

	/** GUNSMITH: every gun of the war, four to a row - each a picture of the gun in its finish, its level, locked or not -
	 *  with the highlighted one's bars and record on the left; select one to put it on the bench. */
	void OpenGunsmith(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("SmithTitle", "GUNSMITH");
		Page.GridCols = 4;
		Page.TileAspect = 2.f;
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War) { return; }
			const int32 Level = ZSWarProgress::Level(*War);
			const FName Carried = ZSWarGear::CarriedGun(*War);
			int32 Have = 0, All = 0;
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				if (I.Slot != ZSWarGear::ESlot::Gun) { continue; }
				const FName Gun(I.Asset);
				const bool bHave = ZSWarGear::CanCarry(*War, Gun);
				++All;
				Have += bHave ? 1 : 0;
				const int32 GunLv = ZSWarProgress::GunLevel(*War, Gun);
				FZSMenuItem& It = P.Items.Emplace_GetRef(GunName(Gun).ToUpper(), [PC, Gun]() { if (PC.IsValid()) { OpenGunBench(PC.Get(), Gun); } },
					bHave ? FText::Format(LOCTEXT("SmithLv", "LV {0}"), FText::AsNumber(GunLv)) : FText::FromString(ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, I.Id))),
					FText::Format(LOCTEXT("SmithD", "{0}\n{1}\n{2}\n\n{3}"), FText::FromString(ClassName(Gun)), bHave ? GunLevelText(*War, Gun) : FText::Format(LOCTEXT("SmithLockedD", "Not yours yet: RUSTY'S GUNS sells it for {0}, from level {1}. You are level {2}."), FText::FromString(ZSWarMarket::Money(ZSWarMarket::GearPrice(*War, I.Id))), FText::AsNumber(ZSWarMarket::MarketLevel(I)), FText::AsNumber(Level)),
						FText::FromString(I.Desc), bHave ? LOCTEXT("SmithOpenD", "Select to put it on the bench: turn it round, and see its optic, finish and perks.") : LOCTEXT("SmithLookD", "Select to look it over on the bench.")));
				It.Image = LivePic(Gun, ZSWarProgress::Finish(*War, Gun));
				It.Tag = Gun == Carried ? LOCTEXT("SmithCarried", "EQUIPPED") : bHave ? FText::GetEmpty() : LOCTEXT("SmithLockedTag", "LOCKED");
				It.Stats = PerkBars(*War, Gun);
				if (Gun == Carried) { It.Accent = ZSWar::SideColor(EZSWarSide::US); }
				It.OnFocus = [PC, Gun, bHave]() { if (bHave) { ShowOperator(PC, -1, Gun); } };
			}
			P.Subtitle = FText::Format(LOCTEXT("SmithSub", "LEVEL {0}.   {1} OF {2} GUNS.   CREDITS {3}.   Select a gun to put it on the bench."), FText::AsNumber(Level), FText::AsNumber(Have), FText::AsNumber(All), FText::FromString(ZSWarMarket::Money(War->Credits)));
		};
		InPC->PushMenu(Page);
	}

	void OpenGun(AZSPlayerController* InPC, FName GunId)
	{
		OpenGunBench(InPC, GunId);   // (the gunsmith's bench since 20 December)
	}

	void OpenGunRecords(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		FZSMenuPage Page;
		Page.Title = LOCTEXT("GunsTitle", "GUN RECORDS");
		Page.OnClosed = [PC]() { ShowOperator(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FZSWarState* War = WarOf(PC);
			if (!War || SideOf(War) != EZSWarSide::US)
			{
				P.Items.Add(Back(PC));
				return;
			}
			P.Subtitle = LOCTEXT("GunsSub", "Each gun's own level.   Kills with it, and a share of every mission.");
			const FName Carried = ZSWarGear::CarriedGun(*War);
			for (const ZSWarGear::FItem& I : ZSWarGear::Items())
			{
				const FName Gun(I.Asset);
				if (I.Slot != ZSWarGear::ESlot::Gun || !ZSWarGear::CanCarry(*War, Gun))
				{
					continue;
				}
				FZSMenuItem& It = P.Items.Emplace_GetRef(GunName(Gun).ToUpper(), [PC, Gun]() { if (PC.IsValid()) { OpenGun(PC.Get(), Gun); } },
					FText::Format(LOCTEXT("GunsV", "LEVEL {0}"), FText::AsNumber(ZSWarProgress::GunLevel(*War, Gun))),
					FText::Format(LOCTEXT("GunsD", "{0}\n{1}{2}\n\n{3}"), GunName(Gun).ToUpper(), GunLevelText(*War, Gun),
						Gun == Carried ? LOCTEXT("GunsCarried", "\nCARRIED") : FText::GetEmpty(), LadderText(*War, Gun)));
				It.Accent = Gun == Carried ? ZSWar::SideColor(EZSWarSide::US) : FLinearColor::Transparent;
				It.Icon = B47Icon(TEXT("T_B47_Icon_Rifle"));
				It.OnFocus = [PC, Gun]() { ShowOperator(PC, -1, Gun); };
			}
			FZSMenuItem& BackRow = P.Items.Add_GetRef(Back(PC));
			BackRow.bGapBefore = true;
		};
		InPC->PushMenu(Page);
	}

	static void StartNewWar(const FWeakPC& PC, bool bKeep)
	{
		FZSWarState* War = WarOf(PC);
		if (!War) { return; }
		ZSWarCampaign::NewWar(*War, bKeep);
		ZSWar::State(PC.Get());   // (fills the opening map and the squad)
		SaveWar(PC);
		if (PC.IsValid())
		{
			PC->CloseAllMenus(true);
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
			UGameplayStatics::OpenLevel(PC.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, TEXT("game=FrontEnd"));
		}
	}

	void OpenWarOver(AZSPlayerController* InPC)
	{
		if (!InPC) { return; }
		FWeakPC PC(InPC);
		const FZSWarState* War = WarOf(PC);
		if (!War) { return; }
		const bool bWon = War->Outcome == 1;
		FZSMenuPage Page;
		Page.Title = bWon ? LOCTEXT("OverWon", "VICTORY") : LOCTEXT("OverLost", "DEFEAT");
		Page.Subtitle = bWon ? LOCTEXT("OverWonSub", "Konrad Vael is dead. The war is over.")
			: FText::Format(LOCTEXT("OverLostSub", "{0} is dead. The Reich has won."), FText::FromString(ZSWarCampaign::PresidentName()));
		Page.Items.Emplace(LOCTEXT("OverKeep", "NEW WAR, SAME SOLDIER"), [PC]() { StartNewWar(PC, true); },
			FText::Format(LOCTEXT("OverKeepV", "LEVEL {0}"), FText::AsNumber(ZSWarProgress::Level(*War))),
			LOCTEXT("OverKeepD2", "ANOTHER WAR\nThe map goes back to how it stood in the spring. You keep your soldier: his level and stats, every gun's level, reticle and finish, every gun and piece of gear he bought, his implants, his credits and the loot in his stash."));
		// (Asked once more, with BACK under the cursor: one press used to wipe the soldier. A QA review, 20 Dec.)
		Page.Items.Emplace(LOCTEXT("OverFresh", "START OVER"), [PC]()
		{
			if (!PC.IsValid()) { return; }
			FZSMenuPage Sure;
			Sure.Title = LOCTEXT("OverFreshSure", "START OVER?");
			Sure.Subtitle = LOCTEXT("OverFreshSureSub", "Everything he has goes: level, stats, guns, gear, implants, credits and stash.");
			Sure.Items.Emplace(LOCTEXT("OverFreshYes", "YES, FROM NOTHING"), [PC]() { StartNewWar(PC, false); }, FText::GetEmpty(),
				LOCTEXT("OverFreshYesD", "FROM NOTHING\nThis cannot be undone."));
			Sure.Items.Add(Back(PC));
			Sure.Index = 1;
			PC->PushMenu(Sure);
		}, FText::GetEmpty(),
			LOCTEXT("OverFreshD2", "FROM NOTHING\nA new war and a new soldier: level 1, no gear, the rifle and the jumpsuit."));
		Page.Items.Add(Back(PC));
		InPC->PushMenu(Page);
	}
}

#undef LOCTEXT_NAMESPACE
