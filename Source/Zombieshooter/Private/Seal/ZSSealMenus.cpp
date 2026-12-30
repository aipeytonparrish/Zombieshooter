#include "Seal/ZSSealMenus.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSLevelCatalog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "Profile/ZSSaveGame.h"
#include "Raid/ZSRaidTerrain.h"
#include "TimerManager.h"
#include "UI/ZSHUD.h"
#include "UI/ZSMenu.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Zombieshooter.h"

namespace ZSSealMenus
{
	using FWeakPC = TWeakObjectPtr<AZSPlayerController>;

	const TArray<FOutfit>& Outfits()
	{
		static const TArray<FOutfit> O = {
			{ TEXT("Assaulter"), TEXT("High-cut helmet, plate carrier, rifle magazines across the chest. First through the door."), 0 },
			{ TEXT("Breacher"), TEXT("Heavier plate and a breaching load. Doors are a suggestion."), 0 },
			{ TEXT("Recon"), TEXT("Boonie hat, beard, light chest rig. Sees them first."), 0 },
			{ TEXT("Corpsman"), TEXT("The team's medic: trauma kit on the belt, the same rifle as everyone else."), 6000 },
			{ TEXT("Night Raider"), TEXT("Dark kit for the hours nobody is awake."), 9000 },
			{ TEXT("Desert Patrol"), TEXT("Sun-bleached desert pattern and a scarf against the dust."), 12000 },
			{ TEXT("Mountain Team"), TEXT("Cold-weather layers for the high passes."), 15000 } };
		return O;
	}

	const TArray<FIssue>& Guns()
	{
		static const TArray<FIssue> G = {
			{ TEXT("SF_CQB"), TEXT("Short, quick to the shoulder, thirty rounds. The issue rifle, and the right one for rooms."), 0 },
			{ TEXT("SF_SCAR"), TEXT("Twenty rounds of 7.62. Slower, heavier, and one or two is enough."), 5000 },
			{ TEXT("SF_DMR"), TEXT("Glass and a long barrel. Take the towers before they know you are in the valley."), 8000 },
			{ TEXT("SF_SHOT"), TEXT("Settles anything inside a room. Outside, stay close to the man with the rifle."), 6000 },
			{ TEXT("SF_LMG"), TEXT("Belt-fed. Nobody puts his head up while it talks. You will be slow."), 12000 } };
		return G;
	}

	FZSSealState* State(const UObject* W)
	{
		UZSProfileSubsystem* P = W ? UZSProfileSubsystem::Get(W) : nullptr;
		UZSSaveGame* Save = P ? P->GetSave() : nullptr;
		return Save ? &Save->Seal : nullptr;
	}

	bool OwnsOutfit(const FZSSealState& St, int32 I) { return Outfits().IsValidIndex(I) && (Outfits()[I].Price == 0 || St.OwnedOutfits.Contains(static_cast<uint8>(I))); }
	bool OwnsGun(const FZSSealState& St, FName Gun)
	{
		const FIssue* G = Guns().FindByPredicate([Gun](const FIssue& X) { return Gun == FName(X.Gun); });
		return G && (G->Price == 0 || St.OwnedGuns.Contains(Gun));
	}
	int32 Outfit(const UObject* W)
	{
		const FZSSealState* St = State(W);
		return St && OwnsOutfit(*St, St->Outfit) ? St->Outfit : 0;
	}
	FName Primary(const UObject* W)
	{
		const FZSSealState* St = State(W);
		return St && OwnsGun(*St, St->Primary) ? St->Primary : FName(Guns()[0].Gun);
	}

	static FText Money(int64 V) { return FText::FromString(TEXT("$") + FText::AsNumber(V).ToString()); }
	static FText Clock(float S) { return FText::FromString(FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt32(S) / 60, FMath::FloorToInt32(S) % 60)); }
	static FText GunName(FName Id) { const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Id); return E ? E->DisplayName : FText::FromName(Id); }
	static UZSProfileSubsystem* Prof(const FWeakPC& PC) { return PC.IsValid() ? UZSProfileSubsystem::Get(PC.Get()) : nullptr; }
	static FZSMenuItem Back(const FWeakPC& PC) { return FZSMenuItem(NSLOCTEXT("ZS", "Back", "BACK"), [PC]() { if (PC.IsValid()) { PC->PopMenu(); } }); }

	/** The man in the middle of the shot, in that outfit with that gun (-1 / none: what he has on). */
	static void Show(const FWeakPC& PC, int32 Body = -1, FName Gun = NAME_None)
	{
		AZSFrontEndGameMode* GM = PC.IsValid() && PC->GetWorld() ? PC->GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr;
		if (GM) { GM->ShowSealOperator(Body >= 0 ? Body : Outfit(PC.Get()), Gun.IsNone() ? Primary(PC.Get()) : Gun); }
	}

	/** Pays for it, or says what is short. */
	static bool Buy(const FWeakPC& PC, int32 Price, const FString& What)
	{
		UZSProfileSubsystem* P = Prof(PC);
		if (!P) { return false; }
		AZSHUD* Hud = Cast<AZSHUD>(PC->GetHUD());
		if (P->GetCash() < Price)
		{
			if (Hud) { Hud->AddToast(FText::FromString(FString::Printf(TEXT("%s SHORT"), *Money(Price - P->GetCash()).ToString()))); }
			return false;
		}
		P->GiveCash(-Price);
		if (Hud) { Hud->AddToast(FText::FromString(What.ToUpper() + TEXT(" SIGNED OUT TO YOU"))); }
		return true;
	}

	static void OpenOperator(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealOperator", "OPERATOR");
		Page.OnClosed = [PC]() { Show(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			UZSProfileSubsystem* Pr = Prof(PC);
			if (!St || !Pr) { return; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "SealOperatorSub", "What Kestrel One wears. {0} in the account."), Money(Pr->GetCash()));
			const int32 Now = Outfit(PC.Get());
			for (int32 i = 0; i < Outfits().Num(); ++i)
			{
				const FOutfit& O = Outfits()[i];
				const bool bHave = OwnsOutfit(*St, i);
				const int32 Price = O.Price;
				const FString Name = O.Name;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(Name.ToUpper()), [PC, i, Price, Name]()
				{
					FZSSealState* S = State(PC.Get());
					if (!S) { return; }
					if (!OwnsOutfit(*S, i))
					{
						if (!Buy(PC, Price, Name)) { return; }
						S->OwnedOutfits.Add(static_cast<uint8>(i));
					}
					S->Outfit = static_cast<uint8>(i);
					if (UZSProfileSubsystem* Pr2 = Prof(PC)) { Pr2->Save(); }
					Show(PC);
				}, i == Now ? NSLOCTEXT("ZS", "SealWorn", "WORN") : bHave ? NSLOCTEXT("ZS", "SealOwned", "YOURS") : Money(Price),
					FText::FromString(Name.ToUpper() + TEXT("\n") + O.Line + (bHave ? TEXT("") : TEXT("\n\nYours for good once bought. It changes how you look, nothing else."))));
				It.OnFocus = [PC, i]() { Show(PC, i); };
			}
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		Page.Index = Outfit(PC.Get());
		PC->PushMenu(Page);
	}

	static void OpenLoadout(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealLoadout", "LOADOUT");
		Page.OnClosed = [PC]() { Show(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			UZSProfileSubsystem* Pr = Prof(PC);
			if (!St || !Pr) { return; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "SealLoadoutSub", "One rifle and a sidearm. {0} in the account."), Money(Pr->GetCash()));
			const FName Now = Primary(PC.Get());
			const FZSWeaponStats Base = ZSBunkerMenus::FactoryStats(Now);
			for (const FIssue& G : Guns())
			{
				const FName Id(G.Gun);
				const bool bHave = OwnsGun(*St, Id);
				const int32 Price = G.Price;
				const FZSWeaponStats S = ZSBunkerMenus::FactoryStats(Id);
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(GunName(Id).ToString().ToUpper()), [PC, Id, Price]()
				{
					FZSSealState* S2 = State(PC.Get());
					if (!S2) { return; }
					if (!OwnsGun(*S2, Id))
					{
						if (!Buy(PC, Price, GunName(Id).ToString())) { return; }
						S2->OwnedGuns.Add(Id);
					}
					S2->Primary = Id;
					if (UZSProfileSubsystem* Pr2 = Prof(PC)) { Pr2->Save(); }
					Show(PC);
				}, Id == Now ? NSLOCTEXT("ZS", "SealCarried", "CARRIED") : bHave ? NSLOCTEXT("ZS", "SealOwned", "YOURS") : Money(Price),
					FText::FromString(GunName(Id).ToString().ToUpper() + TEXT("\n") + G.Line));
				It.Stats = ZSBunkerMenus::StatBars(S, Id == Now ? nullptr : &Base);
				It.OnFocus = [PC, Id]() { Show(PC, -1, Id); };
			}
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		Page.Index = FMath::Max(0, Guns().IndexOfByPredicate([Now = Primary(PC.Get())](const FIssue& G) { return Now == FName(G.Gun); }));
		PC->PushMenu(Page);
	}

	/** Off to a level on the raid's map, behind the operation's card. */
	static void Travel(const FWeakPC& PC, const TCHAR* Options, bool bCard)
	{
		if (!PC.IsValid()) { return; }
		PC->CloseAllMenus();
		if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.25f, FLinearColor::Black, false, true); }
		if (AZSHUD* Hud = bCard ? Cast<AZSHUD>(PC->GetHUD()) : nullptr)
		{
			Hud->ShowDeployCard(TEXT("OPERATION COLD LANTERN"), AZSRaidTerrain::GetSealHour() == 1 ? TEXT("EASTERN AFGHANISTAN  -  17:26") : TEXT("EASTERN AFGHANISTAN  -  05:54"), TEXT("Kestrel. Four men, one helicopter. The Quartermaster's records are in the big house. Bring them out."));
		}
		FTimerHandle Go;
		const FString Opt = Options;
		PC->GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(PC.Get(), [PC, Opt]()
		{
			if (PC.IsValid()) { UGameplayStatics::OpenLevel(PC.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, Opt); }
		}), 0.6f, false);
	}

	static void OpenBrief(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealBrief", "COLD LANTERN");
		Page.Subtitle = NSLOCTEXT("ZS", "SealBriefSub", "Eastern Afghanistan.");
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			P.Items.Emplace(NSLOCTEXT("ZS", "SealGo", "BOARD THE HELICOPTER"), [PC]() { Travel(PC, TEXT("game=Seal"), true); }, FText::GetEmpty(),
				NSLOCTEXT("ZS", "SealGoD", "THE JOB\nA man they call the Quartermaster arms every cell in this valley. His records are in the main house of the walled compound above the village.\n\n1  Land south of the fields and move up.\n2  Through the village to the compound gate.\n3  Take the records off his desk.\n4  Out by the east gate to the pickup. They will come after you.\n\nABOUT FIFTY FIGHTERS. Families live here: harm one and the mission is over.\nONE LIFE. Two or three hits will kill you. Lose, and nothing you picked up comes home."));
			const bool bLate = AZSRaidTerrain::GetSealHour() == 1;
			P.Items.Emplace(NSLOCTEXT("ZS", "SealHour", "HOUR"), [bLate]() { AZSRaidTerrain::SetSealHour(bLate ? 0 : 1); },
				bLate ? NSLOCTEXT("ZS", "SealHour1", "END OF THE DAY") : NSLOCTEXT("ZS", "SealHour0", "FIRST LIGHT"),
				bLate ? NSLOCTEXT("ZS", "SealHour1D", "17:26\nThe sun is going down behind you. Gold light, long shadows, and the dust of the day still hanging over the valley.")
				: NSLOCTEXT("ZS", "SealHour0D", "05:54\nThe sun is just over the ridge to the east. Long shadows, cold air, half the valley still at breakfast."));
			P.Items.Emplace(NSLOCTEXT("ZS", "SealLoadout", "LOADOUT"), [PC]() { OpenLoadout(PC); }, FText::FromString(GunName(Primary(PC.Get())).ToString().ToUpper()), NSLOCTEXT("ZS", "SealLoadD", "WHAT YOU CARRY\nChange your rifle before you go."));
			P.Items.Emplace(NSLOCTEXT("ZS", "SealOperator", "OPERATOR"), [PC]() { OpenOperator(PC); }, FText::FromString(FString(Outfits()[Outfit(PC.Get())].Name).ToUpper()), NSLOCTEXT("ZS", "SealOperD", "WHAT YOU WEAR\nSeven outfits, one man."));
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	static void OpenArchive(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealArchive", "OTHER CAMPAIGNS");
		Page.Items.Emplace(NSLOCTEXT("ZS", "Seal1947", "1947"), [PC]()
		{
			if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.War"))) { V->Set(1, ECVF_SetByConsole); }
			Travel(PC, TEXT("game=FrontEnd"), false);
		}, NSLOCTEXT("ZS", "Seal1947V", "CAMPAIGN"), NSLOCTEXT("ZS", "Seal1947D", "THE SECOND WAR FOR EUROPE\nThe war map, the market, the squad and everything you earned there, exactly as you left it."));
		Page.Items.Emplace(NSLOCTEXT("ZS", "SealOld", "EARLIER OPERATIONS"), [PC]() { ZSBunkerMenus::OpenMapTable(PC.Get()); }, FText::GetEmpty(),
			NSLOCTEXT("ZS", "SealOldD", "EMBER TIDE AND THE REST\nThe first desert raid and the operations before it."));
		Page.Items.Add(Back(PC));
		PC->PushMenu(Page);
	}

	void FillRoot(FZSMenuPage& P, FWeakPC PC)
	{
		P.Items.Reset();
		const FZSSealState* St = State(PC.Get());
		if (!St) { return; }
		P.Items.Emplace(NSLOCTEXT("ZS", "SealDeploy", "DEPLOY"), [PC]() { OpenBrief(PC); }, NSLOCTEXT("ZS", "SealBrief", "COLD LANTERN"),
			NSLOCTEXT("ZS", "SealDeployD", "OPERATION COLD LANTERN\nEastern Afghanistan. Fly in, fight up through the village, take the Quartermaster's records out of his own house, and get to the helicopter.\n\nOne life. Everything you pick up is yours only if you bring it home."));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealLoadout", "LOADOUT"), [PC]() { OpenLoadout(PC); }, FText::FromString(GunName(Primary(PC.Get())).ToString().ToUpper()), NSLOCTEXT("ZS", "SealLoadD2", "WHAT YOU CARRY\nFive long guns, from the short carbine to the belt-fed."));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealOperator", "OPERATOR"), [PC]() { OpenOperator(PC); }, FText::FromString(FString(Outfits()[Outfit(PC.Get())].Name).ToUpper()), NSLOCTEXT("ZS", "SealOperD", "WHAT YOU WEAR\nSeven outfits, one man."));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealRecord", "SERVICE RECORD"), []() {}, St->Runs == 0 ? NSLOCTEXT("ZS", "SealRecordNew", "NEW") : FText::Format(NSLOCTEXT("ZS", "SealRecordV", "{0} OF {1}"), FText::AsNumber(St->Won), FText::AsNumber(St->Runs)),
			St->Runs == 0 ? NSLOCTEXT("ZS", "SealRecordNone", "SERVICE RECORD\nNo raids flown yet.")
			: FText::Format(NSLOCTEXT("ZS", "SealRecordD", "SERVICE RECORD\nRaids flown  {0}\nBrought home  {1}\nWith everyone alive  {2}\nEnemies down  {3}\nIntel recovered  {4}\nBest pay  {5}\nFastest  {6}"),
				FText::AsNumber(St->Runs), FText::AsNumber(St->Won), FText::AsNumber(St->AllHome), FText::AsNumber(St->Kills), FText::AsNumber(St->Intel), Money(St->BestPay), St->Fastest > 0.f ? Clock(St->Fastest) : FText::FromString(TEXT("-"))));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealArchive", "OTHER CAMPAIGNS"), [PC]() { OpenArchive(PC); }, NSLOCTEXT("ZS", "SealArchiveV", "1947"), NSLOCTEXT("ZS", "SealArchiveD", "THE WAR OF 1947\nThe earlier campaign, with your progress in it."));
		FZSMenuItem& Opt = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "MmOptions", "OPTIONS"), [PC]() { ZSBunkerMenus::OpenOptions(PC.Get()); }, FText::GetEmpty(), NSLOCTEXT("ZS", "MmOptionsDMil", "SETTINGS\nField of view, look speed, aim assist and the rest."));
		Opt.bGapBefore = true;
	}

	int32 RaidXP(bool bWon, int32 Kills) { return Kills * 40 + (bWon ? 2500 : 0); }

	bool NextUnlock(const UObject* W, FString& Name, int32& Price)
	{
		const FZSSealState* St = State(W);
		const UZSProfileSubsystem* P = St ? UZSProfileSubsystem::Get(W) : nullptr;
		if (!P) { return false; }
		Price = 0;
		const int32 Cash = int32(FMath::Min<int64>(P->GetCash(), MAX_int32));
		auto Look = [&](const FString& N, int32 Cost)
		{
			const bool bCan = Cost <= Cash, bHad = Price > 0 && Price <= Cash;
			if (Price == 0 || (bCan && (!bHad || Cost > Price)) || (!bCan && !bHad && Cost < Price)) { Name = N; Price = Cost; }
		};
		for (int32 i = 0; i < Outfits().Num(); ++i) { if (!OwnsOutfit(*St, i)) { Look(FString(Outfits()[i].Name).ToUpper() + TEXT(" KIT"), Outfits()[i].Price); } }
		for (const FIssue& G : Guns())
		{
			if (!OwnsGun(*St, G.Gun)) { Look(GunName(G.Gun).ToString().ToUpper(), G.Price); }
		}
		return Price > 0;
	}

	void Bank(const UObject* W, bool bWon, int32 Pay, int32 Kills, int32 Loot, float Seconds, bool bAllHome)
	{
		FZSSealState* St = State(W);
		UZSProfileSubsystem* P = St ? UZSProfileSubsystem::Get(W) : nullptr;
		if (!P) { return; }
		++St->Runs;
		St->Kills += Kills;
		if (bWon)
		{
			++St->Won;
			St->AllHome += bAllHome ? 1 : 0;
			St->Intel += 1 + Loot;
			St->BestPay = FMath::Max(St->BestPay, Pay);
			St->Fastest = St->Fastest > 0.f ? FMath::Min(St->Fastest, Seconds) : Seconds;
			P->GiveCash(Pay);
		}
		// (What a man learns he keeps, win or lose; the money is for bringing it home.)
		P->GiveXP(RaidXP(bWon, Kills));
		P->Save();
		UE_LOG(LogZS, Log, TEXT("Seal: banked %d, %d XP (raid %d, %d won)."), bWon ? Pay : 0, RaidXP(bWon, Kills), St->Runs, St->Won);
	}
}
