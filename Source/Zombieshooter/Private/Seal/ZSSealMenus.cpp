#include "Seal/ZSSealMenus.h"
#include "Input/ZSInputSet.h"
#include "Seal/ZSGameMode_Seal.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGameUserSettings.h"
#include "Core/ZSLevelCatalog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "Profile/ZSSaveGame.h"
#include "Misc/Paths.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealKit.h"
#include "Seal/ZSSealProgress.h"
#include "TimerManager.h"
#include "UI/ZSHUD.h"
#include "UI/ZSMenu.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponTypes.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Engine/LocalPlayer.h"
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

	FZSSealState* State(const UObject* W)
	{
		UZSProfileSubsystem* P = W ? UZSProfileSubsystem::Get(W) : nullptr;
		UZSSaveGame* Save = P ? P->GetSave() : nullptr;
		return Save ? &Save->Seal : nullptr;
	}

	bool OwnsOutfit(const FZSSealState& St, int32 I) { return Outfits().IsValidIndex(I) && (Outfits()[I].Price == 0 || St.OwnedOutfits.Contains(static_cast<uint8>(I))); }
	bool OwnsGun(const FZSSealState& St, FName Gun) { return ZSSealGuns::OwnsGun(St, Gun); }
	int32 Outfit(const UObject* W)
	{
		const FZSSealState* St = State(W);
		return St && OwnsOutfit(*St, St->Outfit) ? St->Outfit : 0;
	}
	FName Primary(const UObject* W) { return ZSSealGuns::Primary(W); }

	static FText Money(int64 V) { return FText::FromString(TEXT("$") + FText::AsNumber(V).ToString()); }
	static FText Clock(float S) { return FText::FromString(FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt32(S) / 60, FMath::FloorToInt32(S) % 60)); }
	static FText GunName(FName Id) { const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Id); return E ? E->DisplayName : FText::FromName(Id); }
	static UZSProfileSubsystem* Prof(const FWeakPC& PC) { return PC.IsValid() ? UZSProfileSubsystem::Get(PC.Get()) : nullptr; }
	static FZSMenuItem Back(const FWeakPC& PC) { return FZSMenuItem(NSLOCTEXT("ZS", "Back", "BACK"), [PC]() { if (PC.IsValid()) { PC->PopMenu(); } }); }

	static AZSFrontEndGameMode* Front(const FWeakPC& PC) { return PC.IsValid() && PC->GetWorld() ? PC->GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr; }

	/** The man in the shot: in these clothes (none: his own) with that gun (none: the one he carries), and what the lens is on. */
	static void Show(const FWeakPC& PC, const FString& Wears = FString(), FName Gun = NAME_None, FName Shot = TEXT("MAIN"), const TArray<FName>* Parts = nullptr)
	{
		if (AZSFrontEndGameMode* GM = Front(PC))
		{
			const FName G = Gun.IsNone() ? Primary(PC.Get()) : Gun;
			const TArray<FName> On = Parts ? *Parts : ZSSealGuns::Fitted(PC.Get(), G);
			if (Shot == TEXT("GUN")) { GM->ShowBenchGun(G, On); }
			else { GM->ShowSealOperator(Wears, G, On); }
			GM->SetShot(Shot, false);
		}
	}
	static FString UiPic(const TCHAR* Name) { return FString::Printf(TEXT("/Game/ZS_Imported/Seal/UI/T_SealUI_%s.T_SealUI_%s"), Name, Name); }
	static FString Thumb(const FString& Name) { return FString::Printf(TEXT("/Game/ZS_Imported/Seal/UI/T_SealTh_%s.T_SealTh_%s"), *Name, *Name); }
	static FString Thumb(const ZSSealKit::FItem& I)
	{
		FString M = I.Mesh;
		if (I.Slot == ZSSealKit::ESlot::Face) { M = M.Replace(TEXT("OpX"), *FString::Printf(TEXT("Op%c"), I.Id[5])); }
		return Thumb(M);
	}
	/** Issue, specialist, veteran, tier one. */
	static FLinearColor Tier(uint8 T)
	{
		static const FLinearColor C[] = { FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.10f, 0.22f, 0.36f), FLinearColor(0.27f, 0.13f, 0.40f), FLinearColor(0.80f, 0.42f, 0.06f) };
		return C[FMath::Min<uint8>(T, 3)];
	}
	static const TCHAR* TierName(uint8 T) { static const TCHAR* N[] = { TEXT("Issue"), TEXT("Specialist"), TEXT("Veteran"), TEXT("Tier one") }; return N[FMath::Min<uint8>(T, 3)]; }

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

	using namespace ZSSealKit;

	/** His level, for what is open to him (everything stays open once he has been round). */
	static int32 Lv(const FWeakPC& PC) { const UZSProfileSubsystem* P = Prof(PC); return P ? P->GetUnlockLevel() : 1; }
	static void Say(const FWeakPC& PC, const FString& T) { if (AZSHUD* Hud = PC.IsValid() ? Cast<AZSHUD>(PC->GetHUD()) : nullptr) { Hud->AddToast(FText::FromString(T.ToUpper())); } }
	static bool KitShut(const FWeakPC& PC, const FZSSealState& St, const FItem& I) { return !Owns(St, I) && !ZSSealProgress::Knows(St, I.Id) && Lv(PC) < ZSSealProgress::KitLevel(I); }
	static bool DyeShut(const FWeakPC& PC, const FZSSealState& St, EDye Kind, const FDye& D) { return !OwnsDye(St, Kind, D) && Lv(PC) < ZSSealProgress::DyeLevel(D); }
	static bool GunShut(const FWeakPC& PC, const FZSSealState& St, const ZSSealGuns::FGun& G) { return !ZSSealGuns::OwnsGun(St, G.Id) && !ZSSealProgress::Knows(St, G.Id) && Lv(PC) < ZSSealProgress::GunLevel(G.Id); }
	static int32 GunLv(const FWeakPC& PC, FName Gun) { const UZSProfileSubsystem* P = Prof(PC); return P ? P->GetWeaponLevel(Gun) : 1; }
	static bool PartShut(const FWeakPC& PC, const FZSSealState& St, FName Gun, const ZSSealGuns::FPart& X)
	{
		if (X.Place == ZSSealGuns::EPlace::Finish) { return !ZSSealGuns::OwnsFinish(St, Gun, X) && GunLv(PC, Gun) < X.Level; }
		return X.Price > 0 && !ZSSealGuns::CameWith(Gun, X.Place, X.Id) && !ZSSealProgress::Knows(St, X.Id) && GunLv(PC, Gun) < ZSSealProgress::PartLevel(X.Id);
	}
	static FText LevelTag(int32 L, bool bGun = false) { return FText::FromString(FString(bGun ? TEXT("GUN ") : TEXT("")) + FString::Printf(TEXT("LEVEL %d"), L)); }
	static FText StockText(const FZSSealState& St, FName Id, int32 Price) { const int32 N = ZSSealProgress::Stock(St, Id); return Price > 0 && N > 0 ? FText::FromString(FString::Printf(TEXT("%d in store"), N)) : FText::GetEmpty(); }

	/** More of something he already has: what he has with him is lost with a mission he fails. */
	static void OpenMore(const FWeakPC& PC, FName Id, const FString& Name, int32 Price, TFunction<void()> Colours = nullptr)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = FText::FromString(Name.ToUpper());
		Page.Refresh = [PC, Id, Name, Price, Colours](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			UZSProfileSubsystem* Pr = Prof(PC);
			if (!St || !Pr) { return; }
			const int32 N = ZSSealProgress::Stock(*St, Id);
			P.Subtitle = FText::FromString(FString::Printf(TEXT("%d in the store room. %s in the account."), N, *Money(Pr->GetCash()).ToString()));
			if (Colours) { P.Items.Emplace(NSLOCTEXT("ZS", "SealMoreDye", "PATTERN AND COLOR"), [Colours]() { Colours(); }, FText::GetEmpty(), NSLOCTEXT("ZS", "SealMoreDyeD", "PATTERN AND COLOR\nColors are bought once and never lost.")); }
			for (const int32 Many : { 1, 3 })
			{
				P.Items.Emplace(FText::FromString(Many == 1 ? TEXT("BUY ONE MORE") : TEXT("BUY THREE MORE")), [PC, Id, Name, Price, Many]()
				{
					FZSSealState* S2 = State(PC.Get());
					if (!S2 || !Buy(PC, Price * Many, Many == 1 ? Name : FString::Printf(TEXT("%d x %s"), Many, *Name))) { return; }
					ZSSealProgress::Add(*S2, Id, Many);
					if (UZSProfileSubsystem* P2 = Prof(PC)) { P2->Save(); }
				}, Money(Price * Many), FText::FromString(Name.ToUpper() + TEXT("\nA mission lost costs you one of everything you paid for and had with you. Keep a few in the store room and you go out again the same way.")));
			}
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	/** On the pad or on the keys: the briefing names the button under his own thumb. */
	static bool OnPad(const FWeakPC& PC)
	{
		const ULocalPlayer* LP = PC.IsValid() ? PC->GetLocalPlayer() : nullptr;
		const UCommonInputSubsystem* In = LP ? LP->GetSubsystem<UCommonInputSubsystem>() : nullptr;
		return In && In->GetCurrentInputType() == ECommonInputType::Gamepad;
	}

	/** Why this piece cannot go on over what he wears now (empty: it can). It used to be sold to him and quietly taken off again. */
	static FString Clash(const FKit& Kit, const FItem& I)
	{
		const int32 n = static_cast<int32>(I.Slot);
		const auto Stays = [&I, n](FKit K)
		{
			K.Item[n] = I.Id;
			const FItem* Got = Find(Sane(K).Item[n]);
			return Got && (Got == &I || I.Slot == ESlot::Ears);      // (a headband becomes the same headset on the helmet's rails)
		};
		if (Stays(Kit)) { return FString(); }
		for (const ESlot By : { ESlot::Head, ESlot::Neck })
		{
			FKit K = Kit;
			K.Item[static_cast<int32>(By)] = By == ESlot::Head ? FName(TEXT("HELM_HIGHCUT")) : NAME_None;
			const FItem* Worn = Find(Kit.Item[static_cast<int32>(By)]);
			if (Stays(K)) { return Worn ? FString::Printf(TEXT("Does not go with the %s."), *FString(Worn->Name).ToLower()) : FString(TEXT("Needs a helmet with a mount at the front.")); }
		}
		return TEXT("Does not go with what he has on.");
	}

	/** One cloth on every piece that is printed in it; how many pieces that is. */
	static int32 Match(FKit& K, FName Now)
	{
		int32 Num = 0;
		for (int32 i = 0; i < Slots; ++i)
		{
			const FItem* X = Find(K.Item[i]);
			if (!X || (X->Dye != EDye::Cloth && X->Dye != EDye::Shirt)) { continue; }
			const FDye* D = FindDye(X->Dye, Now);
			if (D && D->Id == Now) { K.Dye[i] = Now; ++Num; }
		}
		return Num;
	}

	/** What he has put together, written down. */
	static void Keep(const FWeakPC& PC, const FKit& Kit)
	{
		if (FZSSealState* St = State(PC.Get())) { ToSave(Kit, *St, AtNight(PC.Get())); }
		if (UZSProfileSubsystem* P = Prof(PC)) { P->Save(); }
	}

	static void OpenDye(const FWeakPC& PC, ESlot S)
	{
		if (!PC.IsValid()) { return; }
		const FName Shot(Slot(S).Id);
		FZSMenuPage Page;
		Page.GridCols = 5;
		Page.TileAspect = 1.3f;
		Page.bTurnSurvivor = true;
		Page.Title = NSLOCTEXT("ZS", "SealDye", "PATTERN AND COLOR");
		Page.OnClosed = [PC, Shot]() { Show(PC, FString(), NAME_None, Shot); };
		Page.Refresh = [PC, S, Shot](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			const FKit Kit = Current(PC.Get());
			const int32 n = static_cast<int32>(S);
			const FItem* It = Find(Kit.Item[n]);
			if (!St || !It) { return; }
			P.Subtitle = FText::FromString(FString(It->Name) + TEXT(". ") + (It->Dye == EDye::Cloth || It->Dye == EDye::Shirt ? TEXT("Every cloth is printed to the same scale on every piece.") : TEXT("")));
			const EDye Kind = It->Dye;
			const FDye* On = FindDye(Kind, Kit.Dye[n]);
			for (const FDye& D : Dyes(Kind))
			{
				const FDye* Dp = &D;
				const bool bDark = AtNight(PC.Get());
				if (bDark && !ForNight(Kind, D)) { continue; }
				const bool bHave = OwnsDye(*St, Kind, D) || (bDark && FString(D.Id) == TEXT("BLACK")), bOn = On == Dp, bShut = !bHave && DyeShut(PC, *St, Kind, D);
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(FString(D.Name).ToUpper()), [PC, n, Kind, Dp, bHave, bShut]()
				{
					FZSSealState* St2 = State(PC.Get());
					if (!St2) { return; }
					if (bShut) { Say(PC, FString::Printf(TEXT("%s opens at level %d"), Dp->Name, ZSSealProgress::DyeLevel(*Dp))); return; }
					if (!bHave && !OwnsDye(*St2, Kind, *Dp))
					{
						if (!Buy(PC, Dp->Price, Dp->Name)) { return; }
						St2->OwnedKit.AddUnique(DyeKey(Kind, *Dp));
					}
					FKit K = Current(PC.Get());
					K.Dye[n] = Dp->Id;
					Keep(PC, K);
				}, FText::GetEmpty(), FText::FromString(FString(D.Name).ToUpper() + TEXT("\n") + (bHave ? FString(TEXT("Yours, for every piece that takes it. Colors are never lost.")) : bShut ? FString::Printf(TEXT("Opens at level %d. %s."), ZSSealProgress::DyeLevel(D), *Money(D.Price).ToString()) : FString(TEXT("Buy it once and it is yours for every piece that takes it, and never lost.")))));
				T.Tag = bOn ? NSLOCTEXT("ZS", "SealWorn", "WORN") : bHave ? FText::GetEmpty() : bShut ? LevelTag(ZSSealProgress::DyeLevel(D)) : Money(D.Price);
				T.bLocked = bShut;
				T.Accent = Tier(D.Tier);
				if (D.Texture)
				{
					FString Name = FPaths::GetBaseFilename(FString(D.Texture));
					T.Image = Thumb(Name.Replace(TEXT("T_ZS_"), TEXT("")));
					T.bFillImage = true;
				}
				else if (D.Colour.A > 0.f) { T.Swatch = D.Colour; }
				else { T.Image = Thumb(*It); }
				T.OnFocus = [PC, n, Dp, Shot]() { FKit K = Current(PC.Get()); K.Dye[n] = Dp->Id; Show(PC, Text(K), NAME_None, Shot); };
			}
			FKit Try = Kit;
			if ((Kind == EDye::Cloth || Kind == EDye::Shirt) && Match(Try, Kit.Dye[n]) > 1)      // (the plaid is a shirt's alone: nothing to match)
			{
				// The whole man in one cloth, at a press.
				const FName Now = Kit.Dye[n];
				FZSMenuItem& T = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "SealDyeAll", "MATCH EVERYTHING"), [PC, Now]()
				{
					FKit K = Current(PC.Get());
					Match(K, Now);
					Keep(PC, K);
					Show(PC, FString(), NAME_None, TEXT("KIT"));
				}, FText::GetEmpty(), NSLOCTEXT("ZS", "SealDyeAllD", "MATCH EVERYTHING\nPuts this pattern on every piece of cloth he is wearing, helmet to trousers."));
				T.Icon = UiPic(TEXT("Finish"));
				T.OnFocus = [PC, Now]() { FKit K = Current(PC.Get()); Match(K, Now); Show(PC, Text(K), NAME_None, TEXT("KIT")); };
			}
		};
		Page.Refresh(Page);
		if (Page.Items.Num() == 0) { return; }
		Page.Index = FMath::Max(0, Page.Items.IndexOfByPredicate([](const FZSMenuItem& I) { return I.Tag.ToString() == TEXT("WORN"); }));
		PC->PushMenu(Page);
	}

	static void OpenSlot(const FWeakPC& PC, ESlot S)
	{
		if (!PC.IsValid()) { return; }
		const FName Shot(Slot(S).Id);
		FZSMenuPage Page;
		Page.GridCols = 5;      // (three rows of five at a time: the racks have up to twenty things on them)
		Page.TileAspect = 1.15f;
		Page.bTurnSurvivor = true;
		Page.Title = FText::FromString(Slot(S).Name);
		Page.Subtitle = FText::FromString(Slot(S).Line);
		Page.OnClosed = [PC]() { Show(PC, FString(), NAME_None, TEXT("KIT")); };
		Page.Refresh = [PC, S, Shot](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			const FKit Kit = Current(PC.Get());
			const int32 n = static_cast<int32>(S);
			const FItem* On = Find(Kit.Item[n]);
			if (On && Dyes(On->Dye).Num() > 1)
			{
				const FDye* D = FindDye(On->Dye, Kit.Dye[n]);
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(D ? FString(D->Name).ToUpper() : FString()), [PC, S]() { OpenDye(PC, S); }, NSLOCTEXT("ZS", "SealPattern", "COLOR"),
					FText::FromString(FString::Printf(TEXT("PATTERN AND COLOR\n%d to choose from for the %s."), Dyes(On->Dye).Num(), *FString(On->Name).ToLower())));
				if (D && D->Texture) { T.Image = Thumb(FPaths::GetBaseFilename(FString(D->Texture)).Replace(TEXT("T_ZS_"), TEXT(""))); T.bFillImage = true; }
				else if (D && D->Colour.A > 0.f) { T.Swatch = D->Colour; }
				else { T.Icon = UiPic(TEXT("Finish")); }
				T.OnFocus = [PC, Shot]() { Show(PC, FString(), NAME_None, Shot); };
			}
			if (!Needed(S))
			{
				FZSMenuItem& T = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "SealNone", "NONE"), [PC, n]() { FKit K = Current(PC.Get()); K.Item[n] = NAME_None; Keep(PC, K); }, FText::GetEmpty(), NSLOCTEXT("ZS", "SealNoneD", "NONE\nLeave it on the bench."));
				T.Icon = UiPic(*FString(Slot(S).Id).ToLower().Left(1).ToUpper().Append(FString(Slot(S).Id).ToLower().RightChop(1)));
				if (!On) { T.Tag = NSLOCTEXT("ZS", "SealWorn", "WORN"); }
				T.OnFocus = [PC, n, Shot]() { FKit K = Current(PC.Get()); K.Item[n] = NAME_None; Show(PC, Text(K), NAME_None, Shot); };
			}
			for (const FItem* I : Of(S))
			{
				if (AtNight(PC.Get()) ? !ForNight(*I) : FString(I->Id).Contains(TEXT("_NIGHT_"))) { continue; }
				const bool bHave = Owns(*St, *I), bShut = KitShut(PC, *St, *I);
				FString Line = I->Line;
				const FString Not = Clash(Kit, *I);
				if (!Not.IsEmpty()) { Line += TEXT(" ") + Not; }
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(FString(I->Name).ToUpper()), [PC, n, I, Not, bShut]()
				{
					FZSSealState* St2 = State(PC.Get());
					if (!St2) { return; }
					if (bShut) { Say(PC, FString::Printf(TEXT("%s opens at level %d"), I->Name, ZSSealProgress::KitLevel(*I))); return; }
					if (!Not.IsEmpty())
					{
						if (AZSHUD* Hud = Cast<AZSHUD>(PC->GetHUD())) { Hud->AddToast(FText::FromString(Not.LeftChop(1).ToUpper())); }
						return;
					}
					if (!Owns(*St2, *I))
					{
						if (!Buy(PC, I->Price, I->Name)) { return; }
						ZSSealProgress::Add(*St2, FName(I->Id));
					}
					FKit K = Current(PC.Get());
					const bool bWas = K.Item[n] == FName(I->Id);
					K.Item[n] = I->Id;
					Keep(PC, K);
					// (Pressed again: another for the store room, or what colour?)
					TFunction<void()> Colours;
					if (Dyes(I->Dye).Num() > 1) { Colours = [PC, I]() { OpenDye(PC, I->Slot); }; }
					if (bWas && I->Price > 0) { OpenMore(PC, I->Id, I->Name, I->Price, Colours); }
					else if (bWas && Colours) { Colours(); }
				}, StockText(*St, I->Id, I->Price), FText::FromString(FString(I->Name).ToUpper() + TEXT("\n") + Line + (bShut ? FString::Printf(TEXT("\nOpens at level %d. %s."), ZSSealProgress::KitLevel(*I), *Money(I->Price).ToString())
					: On == I && I->Price > 0 ? FString(TEXT("\nPress again to buy another or change its color.")) : I->Tier > 0 ? FString(TEXT("\n")) + TierName(I->Tier) + TEXT(" kit. It changes how he looks, nothing else.") : FString())));
				T.Tag = On == I ? NSLOCTEXT("ZS", "SealWorn", "WORN") : bHave ? FText::GetEmpty() : bShut ? LevelTag(ZSSealProgress::KitLevel(*I)) : Money(I->Price);
				T.bLocked = bShut;
				T.Accent = Tier(I->Tier);
				T.Image = Thumb(*I);
				T.OnFocus = [PC, n, I, Shot]() { FKit K = Current(PC.Get()); K.Item[n] = I->Id; Show(PC, Text(K), NAME_None, Shot); };
			}
		};
		Page.Refresh(Page);
		Page.Index = FMath::Max(0, Page.Items.IndexOfByPredicate([](const FZSMenuItem& I) { return I.Tag.ToString() == TEXT("WORN"); }));
		PC->PushMenu(Page);
	}

	/** What is still to be bought before this ready-made kit can be worn. */
	static int32 Missing(const FZSSealState& St, const FKit& K, TArray<FName>& Keys, int32* OutLevel = nullptr)
	{
		int32 Cost = 0;
		if (OutLevel) { *OutLevel = 1; }
		Keys.Reset();
		for (int32 i = 1; i < Slots; ++i)
		{
			const FItem* I = Find(K.Item[i]);
			if (!I) { continue; }
			if (!Owns(St, *I)) { Cost += I->Price; Keys.Add(I->Id); if (OutLevel && !ZSSealProgress::Knows(St, I->Id)) { *OutLevel = FMath::Max(*OutLevel, ZSSealProgress::KitLevel(*I)); } }
			const FDye* D = FindDye(I->Dye, K.Dye[i]);
			if (D && NightRoom() && FString(D->Id) == TEXT("BLACK")) { continue; }      // (issued for that mission)
			if (D && !OwnsDye(St, I->Dye, *D) && !Keys.Contains(DyeKey(I->Dye, *D))) { Cost += D->Price; Keys.Add(DyeKey(I->Dye, *D)); if (OutLevel) { *OutLevel = FMath::Max(*OutLevel, ZSSealProgress::DyeLevel(*D)); } }
		}
		return Cost;
	}

	static void OpenPresets(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealPresets", "READY-MADE KITS");
		Page.bTurnSurvivor = true;
		Page.OnClosed = [PC]() { Show(PC, FString(), NAME_None, TEXT("KIT")); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			P.Subtitle = NSLOCTEXT("ZS", "SealPresetsSub", "Take one, then change what you like.");
			const FKit Now = Current(PC.Get());
			for (const FPreset& Pre : Presets())
			{
				if (Pre.bNight != AtNight(PC.Get())) { continue; }
				FKit K = Parse(Pre.Kit, Pre.bNight ? NightIssue() : Issue());
				K.Item[0] = Now.Item[0];      // (the kit changes, the man does not)
				TArray<FName> Keys;
				int32 Need1 = 1;
				const int32 Cost = Missing(*St, K, Keys, &Need1);
				const bool bShut = Need1 > Lv(PC);
				const FString Name = Pre.Name;
				FZSMenuItem& It = P.Items.Emplace_GetRef(FText::FromString(Name.ToUpper()), [PC, K, Name, bShut, Need1]()
				{
					FZSSealState* St2 = State(PC.Get());
					if (!St2) { return; }
					if (bShut) { Say(PC, FString::Printf(TEXT("All of %s is open at level %d"), *Name, Need1)); return; }
					TArray<FName> Need;
					const int32 C = Missing(*St2, K, Need);
					if (Need.Num() > 0 && !Buy(PC, C, Name + TEXT(" kit"))) { return; }
					for (const FName X : Need) { if (Find(X)) { ZSSealProgress::Add(*St2, X); } else { St2->OwnedKit.AddUnique(X); } }
					Keep(PC, K);
				}, Now.Key() == K.Key() ? NSLOCTEXT("ZS", "SealWorn", "WORN") : bShut ? LevelTag(Need1) : Cost > 0 ? Money(Cost) : FText::GetEmpty(),
					FText::FromString(Name.ToUpper() + TEXT("\n") + Pre.Line + (Keys.Num() > 0 ? FString::Printf(TEXT("\nThe price is for the %d pieces and colors you do not have yet."), Keys.Num()) : FString())));
				It.OnFocus = [PC, K]() { Show(PC, Text(K), NAME_None, TEXT("KIT")); };
			}
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	static void OpenOperator(const FWeakPC& PC, bool bNight = false)
	{
		if (!PC.IsValid()) { return; }
		NightRoom() = bNight;
		if (bNight) { Show(PC, FString(), NAME_None, TEXT("KIT")); }
		FZSMenuPage Page;
		Page.Title = bNight ? NSLOCTEXT("ZS", "SealNight", "BLACK SUIT") : NSLOCTEXT("ZS", "SealOperator", "OPERATOR");
		Page.GridCols = 5;
		Page.TileAspect = 1.05f;
		Page.bTurnSurvivor = true;
		Page.OnClosed = [PC]() { NightRoom() = false; Show(PC); };
		Page.Refresh = [PC, bNight](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			int32 All = 0, Looks = 0, Mine = 0;
			Count(All, Looks, Mine, St);
			if (bNight) { for (const FItem& I : Items()) { if (I.Slot != ESlot::Face && !ForNight(I)) { --All; Mine -= Owns(*St, I) ? 1 : 0; } } }
			P.Subtitle = bNight ? FText::Format(NSLOCTEXT("ZS", "SealNightSub", "What he wears for STILL WATER, film and all. {0} pieces come in black. You own {1}."), FText::AsNumber(All), FText::AsNumber(Mine)) : FText::Format(NSLOCTEXT("ZS", "SealOperatorSub2", "{0} pieces of kit, {1} ways to color them. You own {2}."), FText::AsNumber(All), FText::AsNumber(Looks), FText::AsNumber(Mine));
			const FKit Kit = Current(PC.Get());
			FZSMenuItem& Pre = P.Items.Emplace_GetRef(NSLOCTEXT("ZS", "SealPresetsT", "READY-MADE KITS"), [PC]() { OpenPresets(PC); }, FText::GetEmpty(), bNight ? NSLOCTEXT("ZS", "SealPresetsDN", "READY-MADE SUITS\nWhole black suits, mask to boots.") : NSLOCTEXT("ZS", "SealPresetsD", "READY-MADE KITS\nSixteen whole kits, helmet to boots, for sixteen different jobs."));
			Pre.Icon = UiPic(TEXT("Brief"));
			Pre.OnFocus = [PC]() { Show(PC, FString(), NAME_None, TEXT("KIT")); };
			for (int32 i = 0; i < Slots; ++i)
			{
				const ESlot S = static_cast<ESlot>(i);
				const FItem* I = Find(Kit.Item[i]);
				const FDye* D = I ? FindDye(I->Dye, Kit.Dye[i]) : nullptr;
				FString Id = FString(Slot(S).Id).ToLower();
				Id[0] = FChar::ToUpper(Id[0]);
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(I ? FString(I->Name).ToUpper() : FString(TEXT("NONE"))), [PC, S]() { OpenSlot(PC, S); }, FText::FromString(Slot(S).Name),
					FText::FromString(FString(Slot(S).Name) + TEXT("\n") + (I ? FString(I->Name) + (D && I->Dye != EDye::None ? FString(TEXT(", ")) + FString(D->Name).ToLower() : FString()) + TEXT(". ") + I->Line : FString(Slot(S).Line)) + FString::Printf(TEXT("\n%d to choose from."), Of(S).Num())));
				if (I) { T.Image = Thumb(*I); }
				T.Icon = UiPic(*Id);
				T.Accent = I ? Tier(I->Tier) : FLinearColor::Transparent;
				const FName Shot = I ? FName(Slot(S).Id) : FName(TEXT("KIT"));
				T.OnFocus = [PC, Shot]() { Show(PC, FString(), NAME_None, Shot); };
			}
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	/** What a gun does with these parts on it, as bars. */
	static FZSWeaponStats StatsOf(FName Gun, const TArray<FName>& Parts)
	{
		FZSWeaponStats S = ZSBunkerMenus::FactoryStats(Gun);
		for (const FName P : Parts) { if (const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(P); A && A->Apply) { A->Apply(S); } }
		return S;
	}

	/** Every part that goes in one place on this gun: optics, muzzles, grips, lasers, paint. */
	static void OpenPart(const FWeakPC& PC, FName Gun, ZSSealGuns::EPlace Place)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.GridCols = 5;
		Page.TileAspect = 1.25f;
		Page.bTurnSurvivor = Page.bGunPage = true;
		Page.Title = FText::FromString(ZSSealGuns::PlaceName(Place));
		Page.OnClosed = [PC, Gun]() { Show(PC, FString(), Gun, TEXT("GUN")); };
		Page.Refresh = [PC, Gun, Place](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			const bool bPaint = Place == ZSSealGuns::EPlace::Finish;
			{
				FString NextName;
				const int32 G = GunLv(PC, Gun), NextAt = bPaint ? 0 : ZSSealProgress::NextPart(Gun, G, NextName);
				P.Subtitle = FText::FromString(FString::Printf(TEXT("%s, level %d of %d. %s"), *GunName(Gun).ToString(), G, UZSProfileSubsystem::MaxWeaponLevel, bPaint ? TEXT("Paint is bought for one gun at a time, and never lost.") : NextAt > 0 ? *FString::Printf(TEXT("Level %d opens the %s."), NextAt, *NextName.ToLower()) : TEXT("Everything that fits it is open.")));
			}
			const FName Now = ZSSealGuns::On(St, Gun, Place);
			const FZSWeaponStats Base = StatsOf(Gun, ZSSealGuns::Fitted(PC.Get(), Gun));
			for (const ZSSealGuns::FPart* X : ZSSealGuns::PartsFor(Gun, Place))
			{
				const FName Id(X->Id);
				// (What the armourer put on this gun came with it: taken off, it was sold back to him.)
				const bool bCame = ZSSealGuns::CameWith(Gun, Place, Id);
				const bool bHave = bCame || (bPaint ? ZSSealGuns::OwnsFinish(*St, Gun, *X) : ZSSealGuns::OwnsPart(*St, *X)), bOn = Id == Now, bShut = PartShut(PC, *St, Gun, *X);
				const int32 OpensAt = bPaint ? X->Level : ZSSealProgress::PartLevel(Id);
				const TArray<FName> With = ZSSealGuns::FittedWith(PC.Get(), Gun, Place, Id);
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(FString(X->Name).ToUpper()), [PC, Gun, Place, X, bCame, bPaint, bShut, bOn, OpensAt]()
				{
					FZSSealState* St2 = State(PC.Get());
					if (!St2) { return; }
					if (bShut) { Say(PC, FString::Printf(TEXT("%s: %s level %d"), X->Name, *GunName(Gun).ToString(), OpensAt)); return; }
					if (bOn && !bPaint && !bCame && X->Price > 0) { OpenMore(PC, X->Id, X->Name, X->Price); return; }
					if (!bCame && !(bPaint ? ZSSealGuns::OwnsFinish(*St2, Gun, *X) : ZSSealGuns::OwnsPart(*St2, *X)))
					{
						if (!Buy(PC, X->Price, X->Name)) { return; }
						if (bPaint) { St2->GunSkins.AddUnique(ZSSealGuns::FinishKey(Gun, X->Id)); } else { ZSSealProgress::Add(*St2, X->Id); }
					}
					ZSSealGuns::Put(*St2, Gun, Place, FName(X->Id));
					if (UZSProfileSubsystem* Pr = Prof(PC)) { Pr->Save(); }
				}, bPaint || bCame ? FText::GetEmpty() : StockText(*St, Id, X->Price), FText::FromString(FString(X->Name).ToUpper() + TEXT("\n") + X->Line + (bShut ? FString::Printf(TEXT(" Opens when this gun is level %d. %s."), OpensAt, *Money(X->Price).ToString()) : bCame && X->Price > 0 ? FString(TEXT(" It came with the gun.")) : bOn && !bPaint && X->Price > 0 ? FString(TEXT(" Press again to buy another.")) : FString())));
				T.Tag = bOn ? NSLOCTEXT("ZS", "SealFitted", "FITTED") : bShut ? LevelTag(OpensAt, true) : bHave ? FText::GetEmpty() : Money(X->Price);
				T.bLocked = bShut;
				T.Accent = Tier(X->Tier);
				if (Place == ZSSealGuns::EPlace::Finish)
				{
					if (X->Texture) { T.Image = Thumb(FString(X->Texture).Replace(TEXT("T_ZS_"), TEXT(""))); T.bFillImage = true; }
					else if (X->Colour.A > 0.f) { T.Swatch = X->Colour; }
					else { T.Icon = UiPic(TEXT("Finish")); }
				}
				else if (Id.ToString().EndsWith(TEXT("_NONE"))) { T.Icon = UiPic(TEXT("Gun")); }
				else { T.Image = Thumb(Id.ToString()); }
				if (Place != ZSSealGuns::EPlace::Finish) { T.Stats = ZSBunkerMenus::StatBars(StatsOf(Gun, With), bOn ? nullptr : &Base); }
				T.OnFocus = [PC, Gun, With]() { Show(PC, FString(), Gun, TEXT("GUN"), &With); };
			}
		};
		Page.Refresh(Page);
		if (Page.Items.Num() == 0) { return; }
		Page.Index = FMath::Max(0, Page.Items.IndexOfByPredicate([](const FZSMenuItem& I) { return I.Tag.ToString() == TEXT("FITTED"); }));
		PC->PushMenu(Page);
	}

	/** The rack: every rifle (or sidearm) he can sign out. */
	static void OpenRack(const FWeakPC& PC, bool bSidearm, bool bSnipers = false)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.GridCols = 4;
		Page.TileAspect = 1.7f;
		Page.bTurnSurvivor = Page.bGunPage = true;
		Page.Title = bSnipers ? NSLOCTEXT("ZS", "SealSnipers", "SNIPER RIFLES") : bSidearm ? NSLOCTEXT("ZS", "SealSidearm", "SIDEARM") : NSLOCTEXT("ZS", "SealPrimary", "PRIMARY WEAPON");
		Page.OnClosed = [PC]() { Show(PC, FString(), NAME_None, TEXT("GUN")); };
		Page.Refresh = [PC, bSidearm, bSnipers](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			UZSProfileSubsystem* Pr = Prof(PC);
			if (!St || !Pr) { return; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "SealRackSub2", "{0} in the account. A gun you take on a mission and lose is gone: buy more than one."), Money(Pr->GetCash()));
			const FName Now = bSidearm ? ZSSealGuns::Sidearm(PC.Get()) : Primary(PC.Get());
			const FZSWeaponStats Base = StatsOf(Now, ZSSealGuns::Fitted(PC.Get(), Now));
			for (const ZSSealGuns::FGun& G : ZSSealGuns::Guns())
			{
				if (G.bSidearm != bSidearm || (bSnipers && !ZSSealGuns::IsSniper(G.Id))) { continue; }
				const FName Id(G.Id);
				const bool bHave = OwnsGun(*St, Id), bShut = GunShut(PC, *St, G), bNow = Id == Now;
				const int32 Price = G.Price, OpensAt = ZSSealProgress::GunLevel(Id);
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(GunName(Id).ToString().ToUpper()), [PC, Id, Price, bSidearm, bShut, bNow, OpensAt]()
				{
					FZSSealState* S2 = State(PC.Get());
					if (!S2) { return; }
					if (bShut) { Say(PC, FString::Printf(TEXT("%s opens at level %d"), *GunName(Id).ToString(), OpensAt)); return; }
					if (bNow && Price > 0) { OpenMore(PC, Id, GunName(Id).ToString(), Price); return; }
					if (!OwnsGun(*S2, Id))
					{
						if (!Buy(PC, Price, GunName(Id).ToString())) { return; }
						ZSSealProgress::Add(*S2, Id);
					}
					(bSidearm ? S2->Sidearm : S2->Primary) = Id;
					if (UZSProfileSubsystem* Pr2 = Prof(PC)) { Pr2->Save(); }
				}, Price > 0 ? StockText(*St, Id, Price) : FText::GetEmpty(), FText::FromString(GunName(Id).ToString().ToUpper() + TEXT("\n") + G.Line + (bShut ? FString::Printf(TEXT("\nOpens at level %d. %s."), OpensAt, *Money(Price).ToString())
					: FString::Printf(TEXT("\nGun level %d.%s"), GunLv(PC, Id), Price == 0 ? TEXT(" Issued: it costs nothing and is never short.") : bNow ? TEXT(" Press again to buy another.") : TEXT("")))));
				T.Tag = Id == Now ? NSLOCTEXT("ZS", "SealCarried", "CARRIED") : bHave ? FText::GetEmpty() : bShut ? LevelTag(OpensAt) : Money(Price);
				T.bLocked = bShut;
				T.Accent = Tier(G.Tier);
				T.Image = Thumb(Id.ToString());
				T.Stats = ZSBunkerMenus::StatBars(StatsOf(Id, ZSSealGuns::Fitted(PC.Get(), Id)), Id == Now ? nullptr : &Base);
				{ T.OnFocus = [PC, Id]() { Show(PC, FString(), Id, TEXT("GUN")); }; }
			}
		};
		Page.Refresh(Page);
		Page.Index = FMath::Max(0, Page.Items.IndexOfByPredicate([](const FZSMenuItem& I) { return I.Tag.ToString() == TEXT("CARRIED"); }));
		PC->PushMenu(Page);
	}

	/** The bench: the rifle he carries and everything on it, and the pistol. */
	static void OpenLoadout(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealWeapons", "WEAPONS");
		Page.GridCols = 3;
		Page.TileAspect = 1.7f;
		Page.bTurnSurvivor = Page.bGunPage = true;
		Page.OnClosed = [PC]() { Show(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			const FName Gun = Primary(PC.Get()), Side = ZSSealGuns::Sidearm(PC.Get());
			int32 Rifles = 0, Fin = 0, Bits = 0;
			for (const ZSSealGuns::FGun& G : ZSSealGuns::Guns()) { Rifles += G.bSidearm ? 0 : 1; }
			for (const ZSSealGuns::FPart& X : ZSSealGuns::Parts()) { (X.Place == ZSSealGuns::EPlace::Finish ? Fin : Bits) += FString(X.Id).EndsWith(TEXT("_NONE")) ? 0 : 1; }
			P.Subtitle = FText::Format(NSLOCTEXT("ZS", "SealBenchSub", "{0} rifles and machine guns, {1} attachments, {2} finishes."), FText::AsNumber(Rifles), FText::AsNumber(Bits), FText::AsNumber(Fin));
			auto Tile = [&P, PC](const FText& Name, const TCHAR* Over, const FString& Line, TFunction<void()> Do) -> FZSMenuItem&
			{
				FZSMenuItem& T = P.Items.Emplace_GetRef(FText::FromString(Name.ToString().ToUpper()), MoveTemp(Do), FText::FromString(Over), FText::FromString(FString(Over) + TEXT("\n") + Line));
				T.OnFocus = [PC]() { Show(PC, FString(), NAME_None, TEXT("GUN")); };
				return T;
			};
			const ZSSealGuns::FGun* G = ZSSealGuns::FindGun(Gun);
			int32 Into = 0, Need = 0;
			if (const UZSProfileSubsystem* Pr = Prof(PC)) { Pr->GetWeaponLevelProgress(Gun, Into, Need); }
			FZSMenuItem& A = Tile(GunName(Gun), TEXT("PRIMARY WEAPON"), (G ? FString(G->Line) : FString()) + FString::Printf(TEXT("\nGun level %d of %d.%s"), GunLv(PC, Gun), UZSProfileSubsystem::MaxWeaponLevel, Need > 0 ? *FString::Printf(TEXT(" %s of %s to the next. Every man it drops counts."), *FText::AsNumber(Into).ToString(), *FText::AsNumber(Need).ToString()) : TEXT("")), [PC]() { OpenRack(PC, false); });
			A.Image = Thumb(Gun.ToString());
			A.Accent = G ? Tier(G->Tier) : FLinearColor::Transparent;
			A.Stats = ZSBunkerMenus::StatBars(StatsOf(Gun, ZSSealGuns::Fitted(PC.Get(), Gun)), nullptr);
			for (int32 i = 0; i < int32(ZSSealGuns::EPlace::Num); ++i)
			{
				const ZSSealGuns::EPlace Pl = static_cast<ZSSealGuns::EPlace>(i);
				const TArray<const ZSSealGuns::FPart*> Can = ZSSealGuns::PartsFor(Gun, Pl);
				if (Can.Num() == 0) { continue; }
				const FName Is = ZSSealGuns::On(St, Gun, Pl);
				const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(Is);
				FZSMenuItem& T = Tile(FText::FromString(X ? X->Name : TEXT("NONE")), ZSSealGuns::PlaceName(Pl), (X ? FString(X->Line) : FString()) + FString::Printf(TEXT("\n%d to choose from."), Can.Num()), [PC, Gun, Pl]() { OpenPart(PC, Gun, Pl); });
				static const TCHAR* Icons[] = { TEXT("Holo"), TEXT("Supp"), TEXT("Grip"), TEXT("Laser"), TEXT("Finish") };
				T.Icon = UiPic(Icons[i]);
				T.Accent = X ? Tier(X->Tier) : FLinearColor::Transparent;
				if (X && Pl == ZSSealGuns::EPlace::Finish)
				{
					if (X->Texture) { T.Image = Thumb(FString(X->Texture).Replace(TEXT("T_ZS_"), TEXT(""))); T.bFillImage = true; }
					else if (X->Colour.A > 0.f) { T.Swatch = X->Colour; }
				}
				else if (X && !FString(X->Id).EndsWith(TEXT("_NONE"))) { T.Image = Thumb(X->Id); }
			}
			const ZSSealGuns::FGun* H = ZSSealGuns::FindGun(Side);
			FZSMenuItem& B = Tile(GunName(Side), TEXT("SIDEARM"), H ? FString(H->Line) : FString(), [PC]() { OpenRack(PC, true); });
			B.OnFocus = [PC, Side]() { Show(PC, FString(), Side, TEXT("GUN")); };
			B.Image = Thumb(Side.ToString());
			B.Accent = H ? Tier(H->Tier) : FLinearColor::Transparent;
			FZSMenuItem& C = Tile(FText::FromString([St, Side]() { const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(ZSSealGuns::On(St, Side, ZSSealGuns::EPlace::Finish)); return X ? FString(X->Name) : FString(TEXT("As issued")); }()), TEXT("SIDEARM FINISH"), TEXT("Paint for the pistol."), [PC, Side]() { OpenPart(PC, Side, ZSSealGuns::EPlace::Finish); });
			C.OnFocus = [PC, Side]() { Show(PC, FString(), Side, TEXT("GUN")); };
			C.Icon = UiPic(TEXT("Finish"));
			if (const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(ZSSealGuns::On(St, Side, ZSSealGuns::EPlace::Finish)))
			{
				if (X->Texture) { C.Image = Thumb(FString(X->Texture).Replace(TEXT("T_ZS_"), TEXT(""))); C.bFillImage = true; }
				else if (X->Colour.A > 0.f) { C.Swatch = X->Colour; }
			}
		};
		Page.Refresh(Page);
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
			Hud->ShowDeployCard(FString(TEXT("OPERATION ")) + AZSGameMode_Seal::OperationTitle(), FString(AZSGameMode_Seal::OperationPlace()) + TEXT("  -  ") + AZSGameMode_Seal::OperationClock(),
				AZSGameMode_Seal::GetOperation() == 5 ? TEXT("Kestrel. A hospital full of people, and a bomb with a clock on it. Get up that avenue.") : AZSGameMode_Seal::GetOperation() == 4 ? TEXT("Kestrel. Fifty men by a black lake, and the one who commands them. In and out, and nobody wakes.") : AZSGameMode_Seal::GetOperation() == 3 ? TEXT("Kestrel. One roof, one rifle. Two men out there mean to kill our team at the bomb. Find them first.") : AZSGameMode_Seal::GetOperation() == 2 ? TEXT("Kestrel. Four men in a crowd of hundreds. One of them has the trigger. Find him.") : AZSGameMode_Seal::IsRescue() ? TEXT("Kestrel. Four men, one helicopter. The valley's doctor is held in the compound. Bring him out alive.") : TEXT("Kestrel. Four men, one helicopter. The Quartermaster's records are in the compound. Bring them out."));
		}
		FTimerHandle Go;
		const FString Opt = Options;
		PC->GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(PC.Get(), [PC, Opt]()
		{
			if (PC.IsValid()) { UGameplayStatics::OpenLevel(PC.Get(), FName(TEXT("/Game/ZS/Maps/L_Raid")), true, Opt); }
		}), 0.6f, false);
	}

	static FText Word(const TCHAR* T) { return FText::FromString(T); }
	static FText OnOff(bool b) { return Word(b ? TEXT("ON") : TEXT("OFF")); }
	static void KeepSettings(const FWeakPC& PC)
	{
		UZSGameUserSettings* S = UZSGameUserSettings::Get();
		S->ApplySound(PC.Get());
		S->SaveSettings();
	}

	/** The row that buys back what the last failed mission cost him, when there is anything. */
	static void AddShort(const FWeakPC& PC, FZSMenuPage& P)
	{
		const FZSSealState* St = State(PC.Get());
		TArray<FName> Ids;
		const int32 Cost = St ? ZSSealProgress::Short(*St, Ids) : 0;
		if (Ids.Num() == 0) { return; }
		FString What;
		for (const FName Id : Ids)
		{
			const FItem* I = Find(Id);
			const ZSSealGuns::FPart* X = ZSSealGuns::FindPart(Id);
			What += (What.IsEmpty() ? TEXT("") : TEXT(", ")) + (I ? FString(I->Name) : X ? FString(X->Name) : GunName(Id).ToString());
		}
		P.Items.Emplace(NSLOCTEXT("ZS", "SealShort", "REPLACE WHAT YOU LOST"), [PC]()
		{
			FZSSealState* S2 = State(PC.Get());
			TArray<FName> Need;
			const int32 C = S2 ? ZSSealProgress::Short(*S2, Need) : 0;
			if (Need.Num() == 0 || !Buy(PC, C, TEXT("The same kit again"))) { return; }
			for (const FName Id : Need) { ZSSealProgress::Add(*S2, Id); }
			if (UZSProfileSubsystem* P2 = Prof(PC)) { P2->Save(); }
			Show(PC);
		}, Money(Cost), FText::FromString(TEXT("THE SAME AGAIN\n") + What + TEXT(".\nUntil then you go with what you are issued.")));
	}

	/** Off he goes, if he has what the job asks for. */
	static void Deploy(const FWeakPC& PC)
	{
		if (AZSGameMode_Seal::GetOperation() == 3 && ZSSealGuns::Sniper(PC.Get()).IsNone())
		{
			Say(PC, TEXT("This one needs a sniper rifle of your own"));
			OpenRack(PC, false, true);
			return;
		}
		Travel(PC, AZSGameMode_Seal::OperationLevel(), true);
	}

	static void OpenBrief(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealBrief", "COLD LANTERN");
		Page.Subtitle = NSLOCTEXT("ZS", "SealBriefSub2", "Eastern Afghanistan. Raid and recovery. Four men, one helicopter, one life.");
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			FillMap(P);
			const int32 Op = AZSGameMode_Seal::GetOperation();
			const bool bRescue = AZSGameMode_Seal::IsRescue();
			P.Subtitle = Op == 5 ? NSLOCTEXT("ZS", "HospBriefSub", "Kuwait, 1991. The wells are burning. Four men, one avenue, one clock.") : Op == 4 ? NSLOCTEXT("ZS", "LakeBriefSub", "Northern Russia, the small hours. Four men out of the water, one life.") : Op == 3 ? NSLOCTEXT("ZS", "RoofBriefSub", "The Gulf coast, at dusk. One roof, one rifle, one life.") : Op == 2 ? NSLOCTEXT("ZS", "CityBriefSub", "Northern Afghanistan, a cold gray morning. Four men on foot, one life.") : NSLOCTEXT("ZS", "SealBriefSub2", "Eastern Afghanistan. Raid and recovery. Four men, one helicopter, one life.");
			P.Title = Word(AZSGameMode_Seal::OperationTitle());
			P.Items.Emplace(Op == 5 ? NSLOCTEXT("ZS", "HospGo", "DRIVE INTO THE CITY") : Op == 4 ? NSLOCTEXT("ZS", "LakeGo", "GO INTO THE WATER") : Op == 3 ? NSLOCTEXT("ZS", "RoofGo", "TAKE THE ROOF") : Op == 2 ? NSLOCTEXT("ZS", "CityGo", "GET IN THE TAXI") : NSLOCTEXT("ZS", "SealGo", "BOARD THE HELICOPTER"), [PC]() { Deploy(PC); }, Op == 3 && ZSSealGuns::Sniper(PC.Get()).IsNone() ? Word(TEXT("NEEDS A SNIPER RIFLE")) : FText::GetEmpty(),
				Op == 5 ? NSLOCTEXT("ZS", "HospGoD", "THE JOB\nThe men who held this city are leaving it, and they have left a bomb in the hospital. Another room every time. The patients are still in their beds.\n\nFight up the avenue and in at the front doors. The clock starts when you are inside. Find the case, and the pages its maker wrote: together they say in what order the wires come out. A wrong wire costs time, and the third is the last. Then out at the back, to the helicopter.")
				: Op == 4 ? FText::Format(NSLOCTEXT("ZS", "LakeGoD2", "THE JOB\nA garrison on a lake in the northern forest, and a colonel who sells what is stored there. He sleeps in another building every night. Swim in, find him, kill him, and be gone.\n\nLamps show you to them: shoot them out, or cut the power. Take a man from behind and he makes no sound. Mark men ({0}) and the team shoots when you shoot. Whoever sees you needs a few seconds to call it in. Do not let him."), OnPad(PC) ? Word(TEXT("aim and tap VIEW")) : FText::FromString(UZSInputSet::KeyWord(TEXT("Mark"))))
				: Op == 3 ? NSLOCTEXT("ZS", "RoofGoD", "THE JOB\nA bomb in the middle of a city street, and our men taking it apart. Two rifles somewhere in the buildings mean to stop them. You have a roof, a good glass and three minutes.\n\nRounds fall and the wind moves them. Miss three times and they will come looking for you. They are somewhere else every time.")
				: Op == 2 ? NSLOCTEXT("ZS", "CityGoD", "THE JOB\nSomewhere in this crowd a man is carrying the trigger to a bomb. Anchor hears his telephone each time he uses it. Find him, stop him, take the telephone, and it will lead you to the man who planned it.\n\nHundreds of people are out. Harm one and it is over. He is somewhere else every time.")
				: bRescue ? NSLOCTEXT("ZS", "SealGoD3", "THE JOB\nThis valley had one doctor. Nineteen days ago the Quartermaster took him out of his clinic to patch up wounded fighters. He keeps him close, in whichever house he sleeps in. Find them. Deal with the one and bring the other home alive.\n\nThe doctor will follow you out, and he cannot shoot back. Some seventy fighters: rifles, machine guns, a marksman, rockets. Families live here. Harm one and the mission is over.\n\nYou have one life.")
				: NSLOCTEXT("ZS", "SealGoD2", "THE JOB\nA man they call the Quartermaster arms every cell in this valley. He keeps his records beside him in a walled compound above the village, and sleeps in another house every night. Find him. Bring them out.\n\nSome seventy fighters: rifles, machine guns, a marksman, rockets. They are not in uniform. Families live here. Harm one and the mission is over.\n\nYou have one life. Lose, and nothing you picked up comes home."));
			const int32 Hour = AZSRaidTerrain::GetSealHour();
			static const TCHAR* HourName[] = { TEXT("FIRST LIGHT"), TEXT("END OF THE DAY"), TEXT("BEFORE DAWN"), TEXT("DUST WIND") };
			const TCHAR* const HourLine[] = { TEXT("05:54\nThe sun is just over the ridge to the east. Long shadows, cold air, half the valley still at breakfast."),
				TEXT("17:26\nThe sun is going down behind you. Gold light, long shadows, and the dust of the day still hanging over the valley."),
				OnPad(PC) ? TEXT("04:20\nA half moon and the odd lamp. Goggles down (hold D-PAD DOWN), lights off. They will not see you far away in this, until you give them a reason to look.") : TEXT("04:20\nA half moon and the odd lamp. Goggles down (N), lights off. They will not see you far away in this, until you give them a reason to look."),
				TEXT("15:08\nThe afternoon wind has the valley in the air. The sun is a pale coin and a man is a shadow at a hundred meters. You will not see them far away. They will not see you.") };
			if (Op < 2)
			{
				P.Items.Emplace(NSLOCTEXT("ZS", "SealHour", "HOUR"), [Hour]() { AZSRaidTerrain::SetSealHour((Hour + 1) % 4); }, Word(HourName[Hour]), FText::FromString(FString(HourLine[Hour]).Replace(TEXT("down (N)"), *(TEXT("down (") + UZSInputSet::KeyWord(TEXT("Night")) + TEXT(")")))));
				P.Items.Last().OnTurn = [Hour](int32 Way) { AZSRaidTerrain::SetSealHour((Hour + (Way < 0 ? 3 : 1)) % 4); };
			}
			const bool bHard = UZSGameUserSettings::Get()->bHardcoreRaid;
			P.Items.Emplace(NSLOCTEXT("ZS", "SealOppo", "OPPOSITION"), [PC, bHard]() { UZSGameUserSettings::Get()->bHardcoreRaid = !bHard; KeepSettings(PC); }, Word(bHard ? TEXT("HARDCORE") : TEXT("STANDARD")),
				bHard ? NSLOCTEXT("ZS", "SealOppo1", "HARDCORE\nThey see well, shoot straight and come round the side. Four hits and you are finished, fewer from a marksman. Pays $2,000 more.")
				: NSLOCTEXT("ZS", "SealOppo0", "STANDARD\nAs many men with the same guns, but slower to find you in the sights. You can take a hit or two more."));
			P.Items.Last().OnTurn = [PC, bHard](int32) { UZSGameUserSettings::Get()->bHardcoreRaid = !bHard; KeepSettings(PC); };
			P.Items.Emplace(NSLOCTEXT("ZS", "SealWeapons", "WEAPONS"), [PC]() { OpenLoadout(PC); }, FText::FromString(GunName(Primary(PC.Get())).ToString().ToUpper()), NSLOCTEXT("ZS", "SealLoadD", "WHAT YOU CARRY\nChange your rifle before you go."));
			if (Op == 4) { P.Items.Emplace(NSLOCTEXT("ZS", "SealNight", "BLACK SUIT"), [PC]() { OpenOperator(PC, true); }, FText::GetEmpty(), NSLOCTEXT("ZS", "SealNightD", "WHAT YOU WEAR IN THE WATER\nThis one is done in black, from the boat to the way out. The first suit is issued. The rest you earn.")); }
			else { P.Items.Emplace(NSLOCTEXT("ZS", "SealOperator", "OPERATOR"), [PC]() { OpenOperator(PC); }, FText::GetEmpty(), NSLOCTEXT("ZS", "SealOperD2", "WHAT YOU WEAR\nChange your kit before you go.")); }
			AddShort(PC, P);
			P.Items.Add(Back(PC));
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	// ---- Settings ------------------------------------------------------------------------------------------------

	/** Which way a setting is being changed: 0 a press (on to the next, round at the end), -1 left, 1 right (and stop at the end). */
	static int32 GTurn = 0;

	static float NextOf(float Now, std::initializer_list<float> Steps)
	{
		if (GTurn < 0)
		{
			float Below = *Steps.begin();
			for (float X : Steps) { if (X < Now - 0.01f) { Below = X; } }
			return Below;
		}
		if (GTurn > 0)
		{
			for (float X : Steps) { if (X > Now + 0.01f) { return X; } }
			return Now;
		}
		for (float X : Steps) { if (X > Now + 0.01f) { return X; } }
		return *Steps.begin();
	}
	/** A loudness, a tenth up or down. */
	static float StepOf(float Now)
	{
		const float Next = FMath::RoundToFloat(Now * 10.f + (GTurn < 0 ? -1.f : 1.f)) * 0.1f;
		return GTurn != 0 ? FMath::Clamp(Next, 0.f, 1.f) : Next > 1.01f ? 0.f : Next;
	}
	/** Every button of the pad and what it does. */
	static void OpenButtons(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		static const TCHAR* Pad[][3] = {
			{ TEXT("AIM / FIRE"), TEXT("LT / RT"), TEXT("Down the sights he steadies. Squeeze.") },
			{ TEXT("LEAN LEFT"), TEXT("D-PAD LEFT"), TEXT("Click once and he stays leaned out. Click again and he stands straight.") },
			{ TEXT("LEAN RIGHT"), TEXT("D-PAD RIGHT"), TEXT("Click once and he stays leaned out. Click again and he stands straight.") },
			{ TEXT("FIRE SELECTOR"), TEXT("D-PAD UP"), TEXT("Automatic or single shots, on the guns that have both.") },
			{ TEXT("LIGHT"), TEXT("D-PAD DOWN"), TEXT("Tap for the light on the gun.") },
			{ TEXT("NIGHT VISION"), TEXT("HOLD D-PAD DOWN"), TEXT("Night raids: the goggles down or up.") },
			{ TEXT("RELOAD / TAKE"), TEXT("X"), TEXT("Tap to reload. Hold it over something to pick it up.") },
			{ TEXT("CHANGE GUN"), TEXT("Y"), TEXT("Rifle to pistol and back.") },
			{ TEXT("CROUCH / LIE DOWN"), TEXT("B"), TEXT("Press to crouch, hold to lie down.") },
			{ TEXT("CLIMB / JUMP"), TEXT("A"), TEXT("Over a wall, or up onto it.") },
			{ TEXT("SPRINT"), TEXT("LEFT STICK CLICK"), TEXT("Gun across the chest and go.") },
			{ TEXT("GRENADE"), TEXT("RB"), TEXT("Mind the families.") },
			{ TEXT("STRIKE"), TEXT("RIGHT STICK CLICK"), TEXT("The butt of the gun.") },
			{ TEXT("TEAM: WITH ME / WAIT"), TEXT("VIEW"), TEXT("Tap it. They follow you, or they hold where they are.") },
			{ TEXT("TEAM: MOVE UP"), TEXT("HOLD VIEW"), TEXT("To the place you are looking at.") },
			{ TEXT("TEAM: MARK HIM"), TEXT("LT AND VIEW"), TEXT("By the lake, before the alarm: aim at a man and tap. They shoot when you shoot.") },
			{ TEXT("TEAM: BREACH"), TEXT("LT AND HOLD VIEW"), TEXT("Aim at a door. They stack up and go in.") } };
		FZSMenuPage Page;
		Page.Title = Word(TEXT("CONTROLLER BUTTONS"));
		Page.bPausesGame = !PC->IsFrontEnd();
		for (const auto& R : Pad) { Page.Items.Emplace(Word(R[0]), []() {}, Word(R[1]), Word(R[2])); }
		Page.Items.Add(Back(PC));
		PC->PushMenu(Page);
	}

	/** Every key, and another for it if he wants: press the row, then the key. */
	static void OpenKeys(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		static int32 Asked = -1, Moved = -1;
		static FString Told;
		Asked = Moved = -1;
		FZSMenuPage Page;
		Page.Title = Word(TEXT("KEYBOARD AND MOUSE"));
		Page.bPausesGame = !PC->IsFrontEnd();
		Page.ConfirmWord = TEXT("CHANGE THE KEY");
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			if (PC.IsValid() && !PC->IsAskingForKey()) { Asked = -1; }
			const TArray<UZSInputSet::FBind>& All = UZSInputSet::Binds();
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const FString Line = Asked == i ? FString(TEXT("Press the key you want for it. Escape leaves it as it is.")) : Moved == i && !Told.IsEmpty() ? Told : FString(All[i].Line);
				P.Items.Emplace(Word(All[i].Name), [PC, i]()
				{
					if (!PC.IsValid()) { return; }
					Asked = i;
					PC->AskForKey([PC, i](const FKey& Key)
					{
						Asked = -1;
						if (!PC.IsValid()) { return; }
						if (Key.IsValid())
						{
							const TArray<UZSInputSet::FBind>& Each = UZSInputSet::Binds();
							const int32 Other = UZSInputSet::Rebind(Each[i].Id, Key);
							Moved = i;
							Told = Other < 0 ? FString(Each[i].Line) : FString::Printf(TEXT("%s was on that key. It is on %s now."), Each[Other].Name, *UZSInputSet::KeyWord(Each[Other].Id));
							PC->GetInputSet()->Remap(PC.Get());
							KeepSettings(PC);
							UE_LOG(LogZS, Log, TEXT("Keys: %s is on %s now.%s"), Each[i].Name, *UZSInputSet::KeyWord(Each[i].Id), Other < 0 ? TEXT("") : *(TEXT(" ") + Told));
						}
						PC->RefreshMenu();
					});
					PC->RefreshMenu();
				}, Asked == i ? Word(TEXT("PRESS A KEY")) : FText::FromString(UZSInputSet::KeyWord(All[i].Id)), FText::FromString(Line));
			}
			P.Items.Emplace(Word(TEXT("PUT THEM ALL BACK")), [PC]()
			{
				UZSInputSet::AllBack();
				Moved = -1;
				if (PC.IsValid()) { PC->GetInputSet()->Remap(PC.Get()); KeepSettings(PC); PC->RefreshMenu(); }
			}, FText::GetEmpty(), Word(TEXT("Every key as it was when you first started the game.")));
			P.Items.Last().bGapBefore = true;
			P.Items.Add(Back(PC));
		};
		PC->PushMenu(Page);
	}

	static void OpenSettingsPage(const FWeakPC& PC, int32 Which)
	{
		if (!PC.IsValid()) { return; }
		static const TCHAR* Titles[] = { TEXT("DISPLAY"), TEXT("SOUND"), TEXT("CONTROLS"), TEXT("GAMEPLAY") };
		FZSMenuPage Page;
		Page.Title = Word(Titles[Which]);
		Page.bPausesGame = !PC->IsFrontEnd();
		Page.Refresh = [PC, Which](FZSMenuPage& P)
		{
			UZSGameUserSettings* S = UZSGameUserSettings::Get();
			P.Items.Reset();
			auto Row = [&P, PC](const TCHAR* Name, const FText& Value, const TCHAR* Line, TFunction<void(UZSGameUserSettings*)> Do)
			{
				FZSMenuItem& It = P.Items.Emplace_GetRef(Word(Name), [PC, Do]() { Do(UZSGameUserSettings::Get()); KeepSettings(PC); }, Value, Word(Line));
				It.OnTurn = [PC, Do](int32 Way) { GTurn = Way; Do(UZSGameUserSettings::Get()); GTurn = 0; KeepSettings(PC); };
			};
			if (Which == 0)
			{
				const EWindowMode::Type Mode = S->GetFullscreenMode();
				Row(TEXT("SCREEN"), Word(Mode == EWindowMode::Windowed ? TEXT("WINDOW") : TEXT("FULL SCREEN")), TEXT("Full screen runs at your monitor's own size."), [](UZSGameUserSettings* X)
				{
					const bool bToFull = X->GetFullscreenMode() == EWindowMode::Windowed;
					X->SetFullscreenMode(bToFull ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
					X->SetScreenResolution(bToFull ? X->GetDesktopResolution() : FIntPoint(X->GetDesktopResolution().X * 3 / 4, X->GetDesktopResolution().Y * 3 / 4));
					if (!FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave"))) { X->ApplyResolutionSettings(false); }
				});
				static const TCHAR* Levels[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("ULTRA") };
				const int32 Level = S->GetOverallScalabilityLevel();
				Row(TEXT("PICTURE QUALITY"), Word(Level >= 0 && Level < 4 ? Levels[Level] : TEXT("CUSTOM")), TEXT("Light, shadow, effects and foliage. Ultra is what the valley was built for."), [](UZSGameUserSettings* X)
				{
					const int32 Was = X->GetOverallScalabilityLevel();
					X->SetPictureQuality(GTurn != 0 && Was >= 0 && Was <= 3 ? FMath::Clamp(Was + GTurn, 0, 3) : Was <= 0 || Was > 3 ? 3 : Was - 1);
				});
				const float Limit = S->GetFrameRateLimit();
				Row(TEXT("FRAME RATE LIMIT"), Limit <= 1.f ? OnOff(false) : FText::AsNumber(FMath::RoundToInt(Limit)), TEXT("A steady lower number can feel smoother than a high one that jumps about."), [](UZSGameUserSettings* X)
				{
					X->SetFrameRateLimit(NextOf(X->GetFrameRateLimit(), { 0.f, 60.f, 75.f, 90.f, 120.f, 144.f }));
					X->ApplyNonResolutionSettings();
				});
				Row(TEXT("VERTICAL SYNC"), OnOff(S->IsVSyncEnabled()), TEXT("Stops the picture tearing. Costs a little delay."), [](UZSGameUserSettings* X) { X->SetVSyncEnabled(!X->IsVSyncEnabled()); X->ApplyNonResolutionSettings(); });
				Row(TEXT("FIELD OF VIEW"), FText::AsNumber(FMath::RoundToInt(S->FieldOfView)), TEXT("How wide you see. 90 is the default."), [](UZSGameUserSettings* X) { X->SetFieldOfView(NextOf(X->FieldOfView, { 80.f, 85.f, 90.f, 95.f, 100.f, 105.f, 110.f })); });
			}
			else if (Which == 1)
			{
				Row(TEXT("MASTER VOLUME"), FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(S->MasterVolume * 100.f))), TEXT("Gunfire is loud on purpose: a suppressor is worth having."), [](UZSGameUserSettings* X)
				{
					X->MasterVolume = StepOf(X->MasterVolume);
				});
				auto Part = [&Row](const TCHAR* Name, float UZSGameUserSettings::* Which, float Is, const TCHAR* Tip)
				{
					Row(Name, FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(Is * 100.f))), Tip, [Which](UZSGameUserSettings* X) { X->*Which = StepOf(X->*Which); });
				};
				Part(TEXT("VOICES"), &UZSGameUserSettings::VoiceVolume, S->VoiceVolume, TEXT("Your team, the radio and the other side. They always have subtitles."));
				Row(TEXT("SUBTITLE SIZE"), Word(S->SubtitleSize > 1.4f ? TEXT("LARGEST") : S->SubtitleSize > 1.1f ? TEXT("LARGE") : TEXT("NORMAL")), TEXT("The words spoken, at the foot of the screen. Bigger ones take two lines."), [](UZSGameUserSettings* X) { X->SubtitleSize = NextOf(X->SubtitleSize, { 1.f, 1.25f, 1.5f }); });
				Part(TEXT("EFFECTS"), &UZSGameUserSettings::EffectsVolume, S->EffectsVolume, TEXT("Guns, blasts, feet and engines. They drop a little by themselves while the radio is speaking."));
				Part(TEXT("SURROUNDINGS"), &UZSGameUserSettings::AmbienceVolume, S->AmbienceVolume, TEXT("Wind, birds, crowds and traffic."));
				Part(TEXT("MUSIC"), &UZSGameUserSettings::MusicVolume, S->MusicVolume, TEXT("In the menus. There is none in a mission."));
			}
			else if (Which == 2)
			{
				auto One = [](float V) { return FText::FromString(FString::Printf(TEXT("%.1f"), V)); };
				P.Items.Emplace(Word(TEXT("CONTROLLER BUTTONS")), [PC]() { OpenButtons(PC); }, FText::GetEmpty(), Word(TEXT("What every button does.")));
				P.Items.Emplace(Word(TEXT("KEYBOARD AND MOUSE")), [PC]() { OpenKeys(PC); }, FText::GetEmpty(), Word(TEXT("What every key does, and another key for it if you like.")));
				Row(TEXT("MOUSE SENSITIVITY"), One(S->MouseSensitivity), TEXT("From the hip."), [](UZSGameUserSettings* X) { X->SetMouseSensitivity(NextOf(X->MouseSensitivity, { 0.4f, 0.6f, 0.8f, 1.f, 1.2f, 1.5f, 2.f })); });
				Row(TEXT("MOUSE ON THE SIGHTS"), One(S->MouseADSSensitivity), TEXT("A share of the speed above."), [](UZSGameUserSettings* X) { X->MouseADSSensitivity = NextOf(X->MouseADSSensitivity, { 0.4f, 0.55f, 0.7f, 0.85f, 1.f }); });
				Row(TEXT("INVERT MOUSE"), OnOff(S->bInvertMouseY), TEXT("Up is down."), [](UZSGameUserSettings* X) { X->bInvertMouseY = !X->bInvertMouseY; });
				Row(TEXT("CONTROLLER LOOK SPEED"), One(S->GamepadLookSensitivity), TEXT("The right stick."), [](UZSGameUserSettings* X) { X->SetGamepadLookSensitivity(NextOf(X->GamepadLookSensitivity, { 0.6f, 0.8f, 1.f, 1.2f, 1.4f, 1.6f, 1.8f })); });
				Row(TEXT("INVERT CONTROLLER"), OnOff(S->bInvertGamepadY), TEXT("Up is down."), [](UZSGameUserSettings* X) { X->bInvertGamepadY = !X->bInvertGamepadY; });
				Row(TEXT("CONTROLLER AIM ASSIST"), !S->bAimAssist ? OnOff(false) : Word(S->AimAssistStrength >= 1.2f ? TEXT("STRONG") : TEXT("DEFAULT")), TEXT("Never touches the mouse."), [](UZSGameUserSettings* X)
				{
					const bool bWas = X->bAimAssist, bStrong = X->AimAssistStrength >= 1.2f;
					X->bAimAssist = !bWas || !bStrong;
					X->AimAssistStrength = bWas && !bStrong ? 1.5f : 1.f;
				});
				Row(TEXT("CROUCH"), Word(S->bToggleCrouch ? TEXT("PRESS") : TEXT("HOLD")), TEXT("The key: press once, or hold it down. On a controller B is always a press: held, he lies down."), [](UZSGameUserSettings* X) { X->bToggleCrouch = !X->bToggleCrouch; });
			}
			else
			{
				Row(TEXT("AMMUNITION"), Word(S->bCombatLoad ? TEXT("COMBAT LOAD") : TEXT("UNLIMITED")), TEXT("Combat load: the magazines he carries and no more. The team can spare you some. From your next raid."), [](UZSGameUserSettings* X) { X->bCombatLoad = !X->bCombatLoad; });
				Row(TEXT("HEAD MOVEMENT"), OnOff(S->bHeadBob), TEXT("The view's own small movement as he walks."), [](UZSGameUserSettings* X) { X->bHeadBob = !X->bHeadBob; });
				Row(TEXT("REDUCE FLASHES"), OnOff(S->bReduceFlashes), TEXT("On: muzzle flashes, stun grenades and red flashes are much softer."), [](UZSGameUserSettings* X) { X->bReduceFlashes = !X->bReduceFlashes; });
				Row(TEXT("BLOOD"), Word(S->GoreLevel >= 1 ? TEXT("ON") : TEXT("OFF")), TEXT("Off: hits kick up dust and nothing else."), [](UZSGameUserSettings* X) { X->GoreLevel = X->GoreLevel >= 1 ? 0 : 2; });
			}
			P.Items.Add(Back(PC));
		};
		PC->PushMenu(Page);
	}

	void OpenSettings(FWeakPC PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "MmSettings", "SETTINGS");
		Page.bPausesGame = !PC->IsFrontEnd();
		static const TCHAR* Rows[][2] = { { TEXT("DISPLAY"), TEXT("Screen, picture quality, frame rate and field of view.") }, { TEXT("SOUND"), TEXT("How loud the valley is.") },
			{ TEXT("CONTROLS"), TEXT("Mouse and controller.") }, { TEXT("GAMEPLAY"), TEXT("Ammunition, head movement, flashes and blood.") } };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Rows); ++i) { Page.Items.Emplace(Word(Rows[i][0]), [PC, i]() { OpenSettingsPage(PC, i); }, FText::GetEmpty(), Word(Rows[i][1])); }
		Page.Items.Add(Back(PC));
		PC->PushMenu(Page);
	}

	static void OpenRecord(const FWeakPC& PC)
	{
		const FZSSealState* St = State(PC.Get());
		if (!St) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealRecord", "SERVICE RECORD");
		Page.Subtitle = St->Runs == 0 ? NSLOCTEXT("ZS", "SealRecordNone2", "Nothing flown yet.") : NSLOCTEXT("ZS", "SealRecordSub", "Kept whether you come home or not.");
		Page.bHideDetail = true;
		auto Row = [&Page](const TCHAR* L, const FText& V) { Page.Items.Emplace(FText::FromString(L), TFunction<void()>(), V, FText::GetEmpty(), false); };
		Row(TEXT("RAIDS FLOWN"), FText::AsNumber(St->Runs));
		Row(TEXT("BROUGHT HOME"), FText::AsNumber(St->Won));
		Row(TEXT("EVERY MAN ALIVE"), FText::AsNumber(St->AllHome));
		Row(TEXT("ENEMIES DOWN"), FText::AsNumber(St->Kills));
		Row(TEXT("INTELLIGENCE RECOVERED"), FText::AsNumber(St->Intel));
		Row(TEXT("BEST PAY"), FText::FromString(TEXT("$") + FText::AsNumber(St->BestPay).ToString()));
		// (One time for five jobs said nothing: three minutes on a roof beat every valley ever flown.)
		const float* Best = St->FastestBy.Find(AZSGameMode_Seal::GetOperation());
		Row(*(FString(TEXT("FASTEST, ")) + AZSGameMode_Seal::OperationTitle()), Best ? Clock(*Best) : FText::FromString(TEXT("NONE YET")));
		Row(TEXT("FASTEST, ANY MISSION"), St->Fastest > 0.f ? Clock(St->Fastest) : FText::FromString(TEXT("NONE YET")));
		Page.Items.Add(Back(PC));
		Page.Index = Page.Items.Num() - 1;
		PC->PushMenu(Page);
	}

	/** The seven whole outfits of the first rounds are kits of pieces now: whoever had one has its pieces. */
	static void Carry(const FWeakPC& PC)
	{
		FZSSealState* St = State(PC.Get());
		if (!St || St->OwnedKit.Contains(TEXT("CARRIED_OVER"))) { return; }
		// (A new man has nothing to carry over - and is told so now: looked at again after his first raid, three whole kits
		// that cost money were his for nothing.)
		if (St->Runs == 0 && St->OwnedOutfits.Num() == 0) { St->OwnedKit.Add(TEXT("CARRIED_OVER")); return; }
		static const int32 As[] = { 0, 1, 2, 3, 6, 5, 7 };
		for (int32 i = 0; i < UE_ARRAY_COUNT(As); ++i)
		{
			if (i > 2 && !St->OwnedOutfits.Contains(static_cast<uint8>(i))) { continue; }
			TArray<FName> Keys;
			Missing(*St, Parse(Presets()[As[i]].Kit, Issue()), Keys);
			for (const FName X : Keys) { if (Find(X)) { ZSSealProgress::Add(*St, X, 3); } else { St->OwnedKit.AddUnique(X); } }
		}
		if (St->KitItem.Num() == 0 && St->Outfit < UE_ARRAY_COUNT(As)) { ToSave(Parse(Presets()[As[St->Outfit]].Kit, Issue()), *St); }
		St->OwnedKit.Add(TEXT("CARRIED_OVER"));
	}

	/** The missions, each with its picture, what it is in a line, what it pays and what it asks for. */
	struct FJob { int32 Op; const TCHAR* Name; const TCHAR* Place; const TCHAR* Kind; const TCHAR* Line; int32 Pay; const TCHAR* Picture; };
	static const FJob Jobs[] = {
		{ 0, TEXT("COLD LANTERN"), TEXT("Eastern Afghanistan"), TEXT("Raid"), TEXT("A walled compound above a village, and the man who arms the valley. By helicopter, four men, seventy of theirs. Find his records and bring them out."), 6000, TEXT("Operation") },
		{ 2, TEXT("PAPER KITE"), TEXT("Northern Afghanistan"), TEXT("Manhunt"), TEXT("A crowded city, and somewhere in it a man with the trigger to a bomb. Hundreds of people are out. Find him before he is ready."), 8000, TEXT("OperationCity") },
		{ 3, TEXT("LONG DUSK"), TEXT("The Gulf coast"), TEXT("Sniper"), TEXT("One roof, one rifle and three minutes. Two snipers mean to kill our team at the bomb. Find them first. Bring your own long gun."), 9000, TEXT("OperationRoof") },
		{ 4, TEXT("STILL WATER"), TEXT("Northern Russia"), TEXT("Night, in black"), TEXT("Out of a black lake into a sleeping garrison. Fifty men and one colonel. Quiet pays: $5,000 more if nobody ever knows."), 7000, TEXT("OperationLake") },
		{ 5, TEXT("AMBER WARD"), TEXT("Kuwait, 1991"), TEXT("Bomb"), TEXT("Fight up the avenue and into a hospital full of people. Find the bomb and the pages its maker wrote, and take it apart before the clock runs out."), 8000, TEXT("OperationHosp") },
		{ 1, TEXT("NIGHT HERON"), TEXT("Eastern Afghanistan"), TEXT("Rescue"), TEXT("The valley's only doctor is a prisoner in that compound. Cut them loose and bring them home alive."), 7500, TEXT("OperationRescue") } };

	static void OpenMissions(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealMissions", "MISSIONS");
		Page.Subtitle = NSLOCTEXT("ZS", "SealMissionsSub", "Every one of them is different each time: where you start, where they stand, where he sleeps.");
		Page.GridCols = 3;
		Page.TileAspect = 2.45f;
		Page.bWide = true;
		Page.ConfirmWord = TEXT("BRIEFING");
		Page.OnClosed = [PC]() { Show(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			if (!St) { return; }
			const bool bHard = UZSGameUserSettings::Get()->bHardcoreRaid;
			for (const FJob& J : Jobs)
			{
				const int32 Op = J.Op;
				const bool bNoGun = Op == 3 && ZSSealGuns::Sniper(PC.Get()).IsNone();
				const float* Best = St->FastestBy.Find(Op);
				const int32 Won = St->WonBy.FindRef(Op);
				FString More = FString(TEXT("\n")) + (Won > 0 ? FString::Printf(TEXT("Won %d time%s."), Won, Won == 1 ? TEXT("") : TEXT("s")) : Best ? FString(TEXT("Won.")) : FString(TEXT("Not won yet.")))
					+ (Best ? FString::Printf(TEXT(" Fastest %s."), *Clock(*Best).ToString()) : FString()) + (bHard ? TEXT(" HARDCORE pays $2,000 more.") : TEXT(""));
				if (Op == 3) { More += bNoGun ? TEXT(" Needs a sniper rifle from the armory.") : *FString::Printf(TEXT(" You take the %s."), *GunName(ZSSealGuns::Sniper(PC.Get())).ToString()); }
				if (Op == 4) { More += TEXT(" Done in your black suit, film and all."); }
				FZSMenuItem& T = P.Items.Emplace_GetRef(Word(J.Name), [PC, Op]() { AZSGameMode_Seal::SetOperation(Op); OpenBrief(PC); }, FText::FromString(FString(J.Kind) + TEXT("  /  ") + J.Place), FText::FromString(FString(J.Name) + TEXT("\n") + J.Line + More));
				T.Image = UiPic(J.Picture) + TEXT("|") + UiPic(TEXT("Operation"));
				T.bFillImage = true;
				T.Tag = bNoGun ? Word(TEXT("NEEDS A SNIPER RIFLE")) : Money(J.Pay + (bHard ? 2000 : 0));
				T.bLocked = bNoGun;
			}
		};
		Page.Refresh(Page);
		const int32 Now = AZSGameMode_Seal::GetOperation();
		for (int32 i = 0; i < UE_ARRAY_COUNT(Jobs); ++i) { if (Jobs[i].Op == Now) { Page.Index = i; } }
		PC->PushMenu(Page);
	}

	/** Going round again: asked first, with what it means. */
	static void OpenPrestige(const FWeakPC& PC)
	{
		const UZSProfileSubsystem* Pr = Prof(PC);
		if (!Pr || !Pr->CanPrestige()) { return; }
		const int32 To = Pr->GetPrestige() + 1;
		FZSMenuPage Page;
		Page.Title = FText::FromString(FString::Printf(TEXT("PRESTIGE %d"), To));
		Page.Subtitle = FText::FromString(FString(ZSSealProgress::Badges()[FMath::Clamp(To, 1, ZSSealProgress::Badges().Num()) - 1].Name));
		Page.Items.Emplace(Word(TEXT("GO ROUND AGAIN")), [PC]()
		{
			UZSProfileSubsystem* P2 = Prof(PC);
			if (!P2 || !P2->CanPrestige()) { return; }
			FText Ignore;
			P2->DoPrestige(Ignore);
			if (FZSSealState* St = State(PC.Get())) { St->Badge = 0; P2->Save(); }
			Say(PC, FString::Printf(TEXT("Prestige %d: the %s badge is yours"), P2->GetPrestige(), ZSSealProgress::Badges()[FMath::Clamp(P2->GetPrestige(), 1, ZSSealProgress::Badges().Num()) - 1].Name));
			PC->PopMenu();
		}, FText::GetEmpty(), FText::FromString(FString::Printf(TEXT("WHAT CHANGES\nBack to level 1. Every mission pays %.1f times as much from now on, and you learn %.1f times as fast. You are paid $%s today, and the badge is yours.\n\nWHAT DOES NOT\nEverything you own, and everything that is open to you, stays as it is. So do your guns' levels."), ZSSealProgress::Multiplier(To), ZSSealProgress::Multiplier(To), *FText::AsNumber(UZSProfileSubsystem::PrestigeCashReward(To)).ToString())));
		Page.Items.Add(Back(PC));
		PC->PushMenu(Page);
	}

	static void OpenCareer(const FWeakPC& PC)
	{
		if (!PC.IsValid()) { return; }
		FZSMenuPage Page;
		Page.Title = NSLOCTEXT("ZS", "SealCareer", "CAREER");
		Page.GridCols = 7;
		Page.TileAspect = 1.55f;
		Page.bWide = true;
		Page.OnClosed = [PC]() { Show(PC); };
		Page.Refresh = [PC](FZSMenuPage& P)
		{
			P.Items.Reset();
			const FZSSealState* St = State(PC.Get());
			const UZSProfileSubsystem* Pr = Prof(PC);
			if (!St || !Pr) { return; }
			const int32 L = Pr->GetLevel(), Rank = Pr->GetPrestige();
			FString NextName;
			const int32 NextAt = Rank > 0 ? 0 : ZSSealProgress::NextOpening(L, NextName);
			P.Subtitle = FText::FromString(FString::Printf(TEXT("Level %d of %d, prestige %d of %d. %s"), L, UZSProfileSubsystem::MaxLevel, Rank, UZSProfileSubsystem::MaxPrestige, NextAt > 0 ? *FString::Printf(TEXT("Level %d opens the %s."), NextAt, *NextName.ToLower()) : TEXT("Everything is open to you.")));
			const bool bCan = Pr->CanPrestige(), bTop = Rank >= UZSProfileSubsystem::MaxPrestige;
			FZSMenuItem& Go = P.Items.Emplace_GetRef(Word(bTop ? TEXT("THE TOP") : TEXT("PRESTIGE")), [PC, bCan]() { if (bCan) { OpenPrestige(PC); } else { Say(PC, TEXT("Prestige opens at level 100")); } }, FText::GetEmpty(),
				FText::FromString(bTop ? FString(TEXT("TWENTY TIMES ROUND\nThere is nothing above this.")) : FString::Printf(TEXT("PRESTIGE\nAt level 100 you may go back to level 1 and round again, twenty times over. Each time a new badge, and a tenth more money and experience from every mission for good. You keep everything you own. Now: %.1f times the pay."), ZSSealProgress::Multiplier(Rank))));
			Go.Icon = UiPic(TEXT("Medal"));
			Go.Tag = bTop ? FText::GetEmpty() : bCan ? Word(TEXT("READY")) : FText::FromString(FString::Printf(TEXT("LEVEL %d OF 100"), L));
			const int32 Shown = St->Badge > 0 ? FMath::Min(St->Badge, Rank) : Rank;
			for (int32 i = 1; i <= ZSSealProgress::Badges().Num(); ++i)
			{
				const ZSSealProgress::FBadge& B = ZSSealProgress::Badges()[i - 1];
				const bool bMine = i <= Rank;
				FZSMenuItem& T = P.Items.Emplace_GetRef(Word(B.Name), [PC, i, bMine]()
				{
					FZSSealState* S2 = State(PC.Get());
					if (!S2) { return; }
					if (!bMine) { Say(PC, FString::Printf(TEXT("Yours at prestige %d"), i)); return; }
					S2->Badge = i;
					if (UZSProfileSubsystem* P2 = Prof(PC)) { P2->Save(); }
				}, FText::FromString(FString::Printf(TEXT("%d"), i)), FText::FromString(FString(B.Name).ToUpper() + TEXT("\n") + B.Line + (bMine ? TEXT("\nPress to wear it beside your name.") : *FString::Printf(TEXT("\nFor prestige %d. Every mission then pays %.1f times as much."), i, ZSSealProgress::Multiplier(i)))));
				T.Image = ZSSealProgress::BadgePicture(i);
				T.Icon = UiPic(TEXT("Medal"));
				T.bLocked = !bMine;
				if (bMine && i == Shown) { T.Tag = NSLOCTEXT("ZS", "SealWorn", "WORN"); }
			}
		};
		Page.Refresh(Page);
		PC->PushMenu(Page);
	}

	void FillRoot(FZSMenuPage& P, FWeakPC PC)
	{
		P.Items.Reset();
		const FZSSealState* St = State(PC.Get());
		if (!St) { return; }
		Carry(PC);
		NightRoom() = false;
		UE_LOG(LogZS, Log, TEXT("Seal menu: %d raids run, %d pieces of kit his."), St->Runs, St->OwnedKit.Num());
		FZSMenuItem& Go = P.Items.Emplace_GetRef(Word(AZSGameMode_Seal::OperationTitle()), [PC]() { OpenMissions(PC); }, NSLOCTEXT("ZS", "SealDeploy3", "MISSIONS"), FText::GetEmpty());
		Go.Image = UiPic(AZSGameMode_Seal::GetOperation() == 2 ? TEXT("OperationCity") : AZSGameMode_Seal::GetOperation() == 5 ? TEXT("OperationHosp") : AZSGameMode_Seal::GetOperation() == 4 ? TEXT("OperationLake") : AZSGameMode_Seal::GetOperation() == 3 ? TEXT("OperationRoof") : TEXT("Operation"));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealOperator", "OPERATOR"), [PC]() { OpenOperator(PC); }, FText::GetEmpty(), NSLOCTEXT("ZS", "SealOperD3", "WHAT YOU WEAR\nHelmets, carriers, clothing, gloves and boots, piece by piece."));
		P.Items.Emplace(NSLOCTEXT("ZS", "SealWeapons", "WEAPONS"), [PC]() { OpenLoadout(PC); }, FText::FromString(GunName(Primary(PC.Get())).ToString().ToUpper()), NSLOCTEXT("ZS", "SealLoadD3", "WHAT YOU CARRY\nRifles, machine guns and what goes on them."));
		if (const UZSProfileSubsystem* Pr = Prof(PC))
		{
			P.Items.Emplace(NSLOCTEXT("ZS", "SealCareer", "CAREER"), [PC]() { OpenCareer(PC); }, Pr->CanPrestige() ? Word(TEXT("PRESTIGE READY")) : FText::FromString(Pr->GetPrestige() > 0 ? FString::Printf(TEXT("PRESTIGE %d  LEVEL %d"), Pr->GetPrestige(), Pr->GetLevel()) : FString::Printf(TEXT("LEVEL %d"), Pr->GetLevel())),
				NSLOCTEXT("ZS", "SealCareerD", "CAREER\nA hundred levels, twenty times round, and a badge for each."));
		}
		P.Items.Emplace(NSLOCTEXT("ZS", "SealRecord", "SERVICE RECORD"), [PC]() { OpenRecord(PC); }, St->Runs == 0 ? FText::GetEmpty() : FText::Format(NSLOCTEXT("ZS", "SealRecordV", "{0} OF {1}"), FText::AsNumber(St->Won), FText::AsNumber(St->Runs)),
			NSLOCTEXT("ZS", "SealRecordD2", "SERVICE RECORD\nWhat you have done out there."));
		P.Items.Emplace(NSLOCTEXT("ZS", "MmSettings", "SETTINGS"), [PC]() { OpenSettings(PC); }, FText::GetEmpty(), NSLOCTEXT("ZS", "MmOptionsDMil", "SETTINGS\nField of view, look speed, aim assist and the rest."));
		for (FZSMenuItem& I : P.Items) { I.OnFocus = [PC]() { Show(PC); }; }
	}

	void FillMap(FZSMenuPage& Page)
	{
		Page.bTheatreMap = true;
		if (const int32 Op = AZSGameMode_Seal::GetOperation(); Op >= 2)
		{
			Page.MapImage = UiPic(Op == 5 ? TEXT("ReconHosp") : Op == 4 ? TEXT("ReconLake") : Op == 3 ? TEXT("ReconRoof") : TEXT("ReconCity"));
			Page.MapMid = Op == 5 ? FVector2D(-4500.f, 0.f) : Op == 4 ? FVector2D(-500.f, 0.f) : Op == 3 ? FVector2D(4000.f, -6000.f) : FVector2D(0.f, 0.f);
			Page.MapSpan = Op == 5 ? 33000.0 : Op == 4 ? 26000.0 : Op == 3 ? 36000.0 : 40000.0;
			Page.MapMarks.Reset();
			if (Op == 5) { Page.MapMarks = { { FVector2D(-18400.f, 0.f), TEXT("YOU START HERE") }, { FVector2D(-9400.f, 0.f), TEXT("CROSSROADS") }, { FVector2D(2000.f, 0.f), TEXT("HOSPITAL") }, { FVector2D(8600.f, 0.f), TEXT("PICKUP") } }; }
			else if (Op == 4) { Page.MapMarks = { { FVector2D(-8600.f, -8200.f), TEXT("YOU COME ASHORE HERE") }, { FVector2D(-200.f, -2600.f), TEXT("HEADQUARTERS") }, { FVector2D(-3600.f, 4000.f), TEXT("BARRACKS") }, { FVector2D(4600.f, -1600.f), TEXT("RADIO HUT") }, { FVector2D(3300.f, 3700.f), TEXT("GARAGE") }, { FVector2D(6000.f, 1000.f), TEXT("GATE") } }; }
			else if (Op == 3) { Page.MapMarks = { { FVector2D(7340.f, -14200.f), TEXT("YOUR ROOF") }, { FVector2D(9000.f, -5800.f), TEXT("THE BOMB") } }; }
			else { Page.MapMarks = { { FVector2D(-9480.f, -18300.f), TEXT("YOU GO IN HERE") }, { FVector2D(-8060.f, 1670.f), TEXT("MARKET") } }; }
			Page.MapNote = Op == 5 ? TEXT("OVERHEAD, BEFORE THE SMOKE.  NORTH IS UP.") : Op == 4 ? TEXT("OVERHEAD, YESTERDAY.  NORTH IS UP.  HE COULD BE IN ANY OF THEM.") : Op == 3 ? TEXT("OVERHEAD, THIS AFTERNOON.  NORTH IS UP.") : TEXT("OVERHEAD, THIS MORNING.  NORTH IS UP.  HE COULD BE IN ANY OF THESE STREETS.");
			return;
		}
		Page.MapImage = UiPic(TEXT("Recon"));
		Page.MapMid = FVector2D(-5000.f, 6000.f);
		Page.MapSpan = 42000.0;
		Page.MapMarks = { { FVector2D(-22600.f, -3400.f), TEXT("LANDING ZONE") }, { FVector2D(-6000.f, -200.f), TEXT("VILLAGE") }, { FVector2D(7400.f, 400.f), TEXT("COMPOUND GATE") }, { FVector2D(10900.f, 40.f), TEXT("THE TARGET") }, { FVector2D(10500.f, 4400.f), TEXT("EAST GATE") }, { FVector2D(3400.f, 16800.f), TEXT("PICKUP") } };
		Page.MapNote = TEXT("OVERHEAD, THIS MORNING.  NORTH IS UP.  GRID 70 M.");
	}

	int32 RaidXP(const UObject* W, bool bWon, int32 Kills)
	{
		// (By how long the job is: three minutes on a roof are not a valley on foot.)
		static const int32 Win[] = { 3500, 3500, 3000, 2000, 3500, 3500 };
		const UZSProfileSubsystem* P = W ? UZSProfileSubsystem::Get(W) : nullptr;
		return FMath::RoundToInt32((Kills * KillXP + (bWon ? Win[FMath::Clamp(AZSGameMode_Seal::GetOperation(), 0, 5)] : 0)) * ZSSealProgress::Multiplier(P ? P->GetPrestige() : 0));
	}

	struct FRank { int32 From; const TCHAR* Name; };
	static const FRank Ranks[] = { { 1, TEXT("SEAMAN") }, { 3, TEXT("PETTY OFFICER THIRD CLASS") }, { 6, TEXT("PETTY OFFICER SECOND CLASS") }, { 10, TEXT("PETTY OFFICER FIRST CLASS") }, { 15, TEXT("CHIEF PETTY OFFICER") },
		{ 21, TEXT("SENIOR CHIEF PETTY OFFICER") }, { 28, TEXT("MASTER CHIEF PETTY OFFICER") }, { 36, TEXT("WARRANT OFFICER") }, { 42, TEXT("CHIEF WARRANT OFFICER") }, { 48, TEXT("LIEUTENANT") }, { 55, TEXT("LIEUTENANT COMMANDER") }, { 64, TEXT("COMMANDER") }, { 73, TEXT("CAPTAIN") }, { 82, TEXT("REAR ADMIRAL") }, { 91, TEXT("VICE ADMIRAL") }, { 100, TEXT("ADMIRAL") } };

	const TCHAR* RankName(int32 Level)
	{
		const TCHAR* Name = Ranks[0].Name;
		for (const FRank& R : Ranks) { if (Level >= R.From) { Name = R.Name; } }
		return Name;
	}

	int32 NextRankLevel(int32 Level)
	{
		for (const FRank& R : Ranks) { if (R.From > Level) { return R.From; } }
		return 0;
	}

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
		// (Only what is open to him: the rest has its own line, by level.)
		const int32 L = P->GetUnlockLevel();
		for (const FItem& I : Items()) { if (!Owns(*St, I) && (L >= ZSSealProgress::KitLevel(I) || ZSSealProgress::Knows(*St, I.Id))) { Look(FString(I.Name).ToUpper(), I.Price); } }
		for (const ZSSealGuns::FGun& G : ZSSealGuns::Guns()) { if (!OwnsGun(*St, G.Id) && (L >= ZSSealProgress::GunLevel(G.Id) || ZSSealProgress::Knows(*St, G.Id))) { Look(GunName(G.Id).ToString().ToUpper(), G.Price); } }
		return Price > 0;
	}

	static const FItem* GReleased = nullptr;
	static TArray<ZSSealProgress::FLoss> GLost;
	const TArray<ZSSealProgress::FLoss>& Lost() { return GLost; }
	void Lose(const UObject* W, const TArray<FZSInventoryWeapon>& Guns)
	{
		GLost.Reset();
		if (FZSSealState* St = State(W)) { GLost = ZSSealProgress::TakeLosses(*St, Guns, Current(W)); }
	}

	bool Released(FString& Name, FString& Kind, FString& Picture, FLinearColor& Colour)
	{
		if (!GReleased) { return false; }
		Name = FString(GReleased->Name).ToUpper();
		Kind = FString(TierName(GReleased->Tier)).ToUpper() + TEXT("  /  ") + FString(Slot(GReleased->Slot).Name).ToUpper();
		Picture = Thumb(*GReleased);
		Colour = Tier(GReleased->Tier);
		return true;
	}

	void Bank(const UObject* W, bool bWon, int32 Pay, int32 Kills, int32 Loot, float Seconds, bool bAllHome, int32 XPAlreadyHis)
	{
		FZSSealState* St = State(W);
		UZSProfileSubsystem* P = St ? UZSProfileSubsystem::Get(W) : nullptr;
		GReleased = nullptr;
		if (bWon) { GLost.Reset(); }
		if (!P) { return; }
		if (!bWon && Pay > 0) { P->GiveCash(Pay); }
		++St->Runs;
		St->Kills += Kills;
		if (bWon)
		{
			++St->Won;
			++St->WonBy.FindOrAdd(AZSGameMode_Seal::GetOperation());
			St->AllHome += bAllHome ? 1 : 0;
			const int32 Op = AZSGameMode_Seal::GetOperation();
			St->Intel += (Op == 0 || Op == 2 ? 1 : 0) + Loot;      // (the records, or the telephone: the others bring none home)
			St->BestPay = FMath::Max(St->BestPay, Pay);
			St->Fastest = St->Fastest > 0.f ? FMath::Min(St->Fastest, Seconds) : Seconds;
			float& Best_ = St->FastestBy.FindOrAdd(Op);
			Best_ = Best_ > 0.f ? FMath::Min(Best_, Seconds) : Seconds;
			P->GiveCash(Pay);
			// Every raid he wins, supply releases a piece he does not have. The more he brought back, the better it may be.
			const uint8 Best = Loot >= 3 ? 3 : (Loot >= 1 || bAllHome ? 2 : 1);
			TArray<const FItem*> Can, Top;
			for (const FItem& I : Items())
			{
				if (I.Price <= 0 || Owns(*St, I) || I.Slot == ESlot::Face) { continue; }
				if (I.Tier <= Best) { Can.Add(&I); }
				if (I.Tier == Best) { Top.Add(&I); }
			}
			const TArray<const FItem*>& From = Top.Num() > 0 && FMath::FRand() < 0.5f ? Top : Can;
			if (From.Num() > 0)
			{
				GReleased = From[FMath::RandHelper(From.Num())];
				ZSSealProgress::Add(*St, FName(GReleased->Id));
				UE_LOG(LogZS, Log, TEXT("Seal: supply releases %s (tier %d)."), GReleased->Id, GReleased->Tier);
			}
		}
		// (What a man learns he keeps, win or lose; the money is for bringing it home.)
		// (Most of it was his the moment each man fell: only what is still owing now.)
		P->GiveXP(FMath::Max(0, RaidXP(W, bWon, Kills) - XPAlreadyHis));
		P->Save();
		UE_LOG(LogZS, Log, TEXT("Seal: banked %d, %d XP of which %d during the raid (level %d; raid %d, %d won)."), Pay, RaidXP(W, bWon, Kills), XPAlreadyHis, P->GetLevel(), St->Runs, St->Won);
	}
}
