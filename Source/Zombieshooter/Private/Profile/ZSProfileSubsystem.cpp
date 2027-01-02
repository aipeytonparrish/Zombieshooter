#include "Profile/ZSProfileSubsystem.h"
#include "Profile/ZSLoot.h"
#include "Core/ZSGearCatalog.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Core/ZSCharacterCatalog.h"
#include "Profile/ZSSaveGame.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Engine/CurveTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealProgress.h"
#include "Zombieshooter.h"

const TCHAR* UZSProfileSubsystem::SlotName = TEXT("Profile0");

UZSProfileSubsystem* UZSProfileSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UZSProfileSubsystem>() : nullptr;
}

void UZSProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LevelCurves = LoadObject<UCurveTable>(nullptr, TEXT("/Game/ZS/Data/CT_ZSLevels.CT_ZSLevels"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	Load();
}

// The engine writes a save straight over the old one: the power going at that moment left half a file and nothing else. So the new one is
// written beside it, read back, and only then takes its place; the one before it is kept, and read when the newest will not open. (Round 10.)
namespace ZSSafeSave
{
	FString PathOf(const FString& Slot, const TCHAR* Tail = TEXT("")) { return FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + Tail + TEXT(".sav")); }
	const TCHAR* const NewTail = TEXT("_new");
	const TCHAR* const BeforeTail = TEXT("_before");

	/** A file that opens and is all there: what the engine writes last is the word None. Of a file cut short it would make a half-empty profile without a word. */
	USaveGame* Open(const FString& File)
	{
		TArray<uint8> Data;
		if (!FFileHelper::LoadFileToArray(Data, *File, FILEREAD_Silent) || Data.Num() < 64) { return nullptr; }
		bool bWhole = false;
		for (int32 i = Data.Num() - 24; i + 5 <= Data.Num() && !bWhole; ++i) { bWhole = FMemory::Memcmp(Data.GetData() + i, "None", 5) == 0; }
		return bWhole ? UGameplayStatics::LoadGameFromMemory(Data) : nullptr;
	}
}

bool UZSProfileSubsystem::WriteSlot(USaveGame* Object, const FString& Slot)
{
	using namespace ZSSafeSave;
	TArray<uint8> Data, Back;
	IFileManager& Files = IFileManager::Get();
	if (!Object || !UGameplayStatics::SaveGameToMemory(Object, Data) || Data.Num() == 0) { return false; }
	const FString NewFile = PathOf(Slot, NewTail), Now = PathOf(Slot), Old = PathOf(Slot, BeforeTail);
	if (FFileHelper::SaveArrayToFile(Data, *NewFile) && FFileHelper::LoadFileToArray(Back, *NewFile, FILEREAD_Silent) && Back == Data)
	{
		// (Only a save that opens is worth keeping as the one before.)
		if (Files.FileExists(*Now) && Open(Now)) { Files.Move(*Old, *Now, true, true); }
		if (Files.Move(*Now, *NewFile, true, true)) { return true; }
	}
	UE_LOG(LogZS, Warning, TEXT("Save: %s could not be put in place the careful way, written straight."), *Now);
	return UGameplayStatics::SaveGameToSlot(Object, Slot, 0);
}

USaveGame* UZSProfileSubsystem::ReadSlot(const FString& Slot)
{
	if (USaveGame* Now = ZSSafeSave::Open(ZSSafeSave::PathOf(Slot))) { return Now; }
	// (The newest is damaged, or the power went between the two moves: the finished new one first, then the one before.)
	for (const TCHAR* Tail : { ZSSafeSave::NewTail, ZSSafeSave::BeforeTail })
	{
		if (USaveGame* Kept = ZSSafeSave::Open(ZSSafeSave::PathOf(Slot, Tail)))
		{
			UE_LOG(LogZS, Warning, TEXT("Save: %s would not open; %s%s was read instead."), *Slot, *Slot, Tail);
			return Kept;
		}
	}
	return nullptr;
}

void UZSProfileSubsystem::Load()
{
	Profile = Cast<UZSSaveGame>(ReadSlot(SlotName));
#if !UE_BUILD_SHIPPING
	// (Tests: a copy of somebody's progress, read and never written.)
	FString From;
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")) && FParse::Value(FCommandLine::Get(), TEXT("ZSSaveFrom="), From))
	{
		if (UZSSaveGame* Other = Cast<UZSSaveGame>(ZSSafeSave::Open(From))) { Profile = Other; UE_LOG(LogZS, Log, TEXT("Profile: a test copy, %s."), *From); }
	}
#endif
	if ((!Profile || !ZSSafeSave::Open(ZSSafeSave::PathOf(SlotName))) && UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		// A save is there but would not load (locked, damaged, from a newer build): keep a copy before anything
		// can write over it.
		const FString Dir = FPaths::ProjectSavedDir() / TEXT("SaveGames");
		const FString Src = Dir / (FString(SlotName) + TEXT(".sav"));
		const FString Bak = Dir / FString::Printf(TEXT("%s.unreadable-%s.sav"), *FString(SlotName), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
		IFileManager::Get().Copy(*Bak, *Src);
		UE_LOG(LogZS, Error, TEXT("Save %s exists but failed to load - copied to %s; %s."), *Src, *Bak, Profile ? TEXT("the one before it is used") : TEXT("a new profile is started"));
	}
	if (!Profile)
	{
		Profile = Cast<UZSSaveGame>(UGameplayStatics::CreateSaveGameObject(UZSSaveGame::StaticClass()));
		if (ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody))
		{
			Profile->Look.Body = ZSCharacterCatalog::ModularBody;
		}
		Profile->Look.LookVersion = 1;
		ZSSealProgress::CarryOver(Profile->Seal, Profile->Level);      // (nothing to carry: the new rules from the first day)
		EnsureStarterWeapons();
		EnsureLoadouts();
		UE_LOG(LogZS, Log, TEXT("New profile created."));
		Save();
		return;
	}

	EnsureLoadouts();   // version 1 saves had a single loadout
	if (Profile->Seal.Rules < 11)
	{
		// (Round 11's rules: what he owns is kept; the rifle he carries has learnt from the men it has dropped.)
		ZSSealProgress::CarryOver(Profile->Seal, Profile->Level);
		const FName Gun = ZSSealGuns::FindGun(Profile->Seal.Primary) ? Profile->Seal.Primary : FName(TEXT("SF_CQB"));
		int32& Learnt = Profile->WeaponXP.FindOrAdd(Gun);
		Learnt = FMath::Max(Learnt, Profile->Seal.Kills * 100);
	}
	Profile->Version = UZSSaveGame::CurrentVersion;
	if (Profile->Look.LookVersion < 1 && ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody))
	{
		// The main character is now the modular survivor (its kit is bought piece by piece in the locker).
		Profile->Look.Body = ZSCharacterCatalog::ModularBody;
		Profile->Look.LookVersion = 1;
	}

	// The previous session ended mid-run: that is a fail (force quit).
	if (Profile->bRunActive)
	{
		ForceQuitResult = FZSRunResult();
		ForceQuitResult.Outcome = EZSRunOutcome::ForceQuit;
		ForceQuitResult.LevelBefore = ForceQuitResult.LevelAfter = Profile->Level;
		ForceQuitResult.LostItems = LoseDeployedWeapons();
		if (Profile->bRunExpedition)
		{
			ForceQuitResult.LostItems.Append(LoseWornPaidGear());
		}
		Profile->bRunExpedition = false;
		ForceQuitResult.LevelXP = Profile->LevelXP;
		ForceQuitResult.LevelXPNeeded = XPToNext(Profile->Level);
		Profile->bRunActive = false;
		Profile->Stats.Runs++;
		bHasForceQuitNotice = true;
		UE_LOG(LogZS, Warning, TEXT("Previous run was not finished (force quit) - deployed gear lost."));
		Save();
	}
	UE_LOG(LogZS, Log, TEXT("Profile loaded: level %d (%d XP), $%lld, %d weapons."), Profile->Level, Profile->LevelXP, Profile->Cash, Profile->Weapons.Num());
}

void UZSProfileSubsystem::Save()
{
#if !UE_BUILD_SHIPPING
	// Automated screenshot / test launches (-ZSAutoShot=...) quit mid-run; they must never touch the player's save
	// (the next launch would count it as a force quit and take the deployed weapons).
	// Any -ZSAuto... automation flag (substitute guns, cover tests, bots) counts as a test launch.
	// (20 Dec: and the war's test switches - -ZSWarSide=, -ZSWarMission=, -ZSWarTerritory=, -ZSWarLevel=, ... - change the war in
	// memory; a launch with one and no -ZSNoSave that lost would have saved "war lost" into the player's profile.)
	static const bool bReadOnly = FCString::Strifind(FCommandLine::Get(), TEXT("-ZSAuto")) != nullptr || FCString::Strifind(FCommandLine::Get(), TEXT("-ZSWar")) != nullptr
		|| FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave"));
	if (bReadOnly)
	{
		return;
	}
#endif
	if (Profile)
	{
		WriteSlot(Profile, SlotName);
	}
}

// ---- Queries --------------------------------------------------------------------------------

int32 UZSProfileSubsystem::GetLevel() const { return Profile ? Profile->Level : 1; }
int32 UZSProfileSubsystem::GetPrestige() const { return Profile ? Profile->Prestige : 0; }
int32 UZSProfileSubsystem::GetUnlockLevel() const { return GetPrestige() > 0 ? MaxLevel : GetLevel(); }
bool UZSProfileSubsystem::CanPrestige() const { return Profile && Profile->Level >= MaxLevel && Profile->Prestige < MaxPrestige; }
float UZSProfileSubsystem::GetPrestigeBonus() const { return FMath::Min(MaxPrestigeBonus, PrestigeBonusPerRank * GetPrestige()); }

FText UZSProfileSubsystem::PrestigeTier(int32 Rank)
{
	if (Rank <= 0) { return NSLOCTEXT("ZS", "TierNone", "Unranked"); }
	if (Rank < 5) { return NSLOCTEXT("ZS", "TierBronze", "Bronze"); }
	if (Rank < 10) { return NSLOCTEXT("ZS", "TierSilver", "Silver"); }
	if (Rank < 15) { return NSLOCTEXT("ZS", "TierGold", "Gold"); }
	if (Rank < 20) { return NSLOCTEXT("ZS", "TierPlatinum", "Platinum"); }
	if (Rank < MaxPrestige) { return NSLOCTEXT("ZS", "TierObsidian", "Obsidian"); }
	return NSLOCTEXT("ZS", "TierMaster", "Master");
}

FLinearColor UZSProfileSubsystem::PrestigeColor(int32 Rank)
{
	if (Rank <= 0) { return FLinearColor(0.8f, 0.8f, 0.8f, 1.f); }
	if (Rank < 5) { return FLinearColor(0.85f, 0.5f, 0.25f, 1.f); }
	if (Rank < 10) { return FLinearColor(0.8f, 0.85f, 0.9f, 1.f); }
	if (Rank < 15) { return FLinearColor(1.f, 0.8f, 0.2f, 1.f); }
	if (Rank < 20) { return FLinearColor(0.6f, 0.95f, 1.f, 1.f); }
	if (Rank < MaxPrestige) { return FLinearColor(0.7f, 0.45f, 1.f, 1.f); }
	return FLinearColor(1.f, 0.15f, 0.15f, 1.f);
}

TArray<FText> UZSProfileSubsystem::PrestigeRewards(int32 Rank)
{
	TArray<FText> Out;
	const int32 Pct = FMath::RoundToInt(FMath::Min(MaxPrestigeBonus, PrestigeBonusPerRank * Rank) * 100.f);
	Out.Add(FText::Format(NSLOCTEXT("ZS", "PrRwBonus", "+{0}% XP and cash on every won run (permanent)"), FText::AsNumber(Pct)));
	Out.Add(FText::Format(NSLOCTEXT("ZS", "PrRwCash", "${0} payout"), FText::AsNumber(PrestigeCashReward(Rank))));
	if (Rank == 1 || PrestigeTier(Rank).ToString() != PrestigeTier(Rank - 1).ToString())
	{
		Out.Add(FText::Format(NSLOCTEXT("ZS", "PrRwEmblem", "{0} prestige emblem"), PrestigeTier(Rank)));
	}
	for (const ZSCharacterCatalog::FTint& T : ZSCharacterCatalog::Tints())
	{
		if (T.RequiredPrestige == Rank)
		{
			Out.Add(FText::Format(NSLOCTEXT("ZS", "PrRwTint", "Exclusive glove tint: {0}"), T.DisplayName));
		}
	}
	return Out;
}

bool UZSProfileSubsystem::DoPrestige(FText& OutMessage)
{
	if (!CanPrestige())
	{
		OutMessage = Profile && Profile->Prestige >= MaxPrestige ? NSLOCTEXT("ZS", "PrMaxed", "You are already a Prestige Master.")
			: FText::Format(NSLOCTEXT("ZS", "PrNeedLevel", "Reach level {0} to prestige."), FText::AsNumber(MaxLevel));
		return false;
	}
	Profile->Prestige++;
	Profile->Level = 1;
	Profile->LevelXP = 0;
	Profile->Cash += PrestigeCashReward(Profile->Prestige);
	Save();
	OutMessage = FText::Format(NSLOCTEXT("ZS", "PrDone", "PRESTIGE {0} ({1}).  +${2}.  Level reset to 1 - everything you own stays."),
		FText::AsNumber(Profile->Prestige), PrestigeTier(Profile->Prestige), FText::AsNumber(PrestigeCashReward(Profile->Prestige)));
	UE_LOG(LogZS, Log, TEXT("Prestiged to rank %d."), Profile->Prestige);
	return true;
}

void UZSProfileSubsystem::SetPrestigeDebug(int32 Rank)
{
	if (!Profile) { return; }
	Profile->Prestige = FMath::Clamp(Rank, 0, MaxPrestige);
	Save();
}
int32 UZSProfileSubsystem::GetLevelXP() const { return Profile ? Profile->LevelXP : 0; }
int64 UZSProfileSubsystem::GetCash() const { return Profile ? Profile->Cash : 0; }

const TArray<FZSValuable>& UZSProfileSubsystem::GetStash() const
{
	static const TArray<FZSValuable> Empty;
	return Profile ? Profile->Stash : Empty;
}

int32 UZSProfileSubsystem::GetStashValue() const
{
	int32 Total = 0;
	for (const FZSValuable& V : GetStash()) { Total += V.Value; }
	return Total;
}

int32 UZSProfileSubsystem::SellStash(FName Id, FText& OutMessage)
{
	int32 Paid = 0, Count = 0;
	FString Name;
	if (Profile)
	{
		for (int32 i = Profile->Stash.Num() - 1; i >= 0; --i)
		{
			const FZSValuable& V = Profile->Stash[i];
			if (Id.IsNone() || V.Id == Id)
			{
				Paid += V.Value;
				Name = V.Name;
				++Count;
				Profile->Stash.RemoveAt(i);
			}
		}
	}
	if (Count == 0)
	{
		OutMessage = NSLOCTEXT("ZS", "StashEmpty", "Nothing to sell.");
		return 0;
	}
	OutMessage = Id.IsNone()
		? FText::Format(NSLOCTEXT("ZS", "StashSoldAll", "Sold {0} valuables to the camp for ${1}."), FText::AsNumber(Count), FText::AsNumber(Paid))
		: FText::Format(NSLOCTEXT("ZS", "StashSoldSome", "Sold {0} x{1} for ${2}."), FText::FromString(Name), FText::AsNumber(Count), FText::AsNumber(Paid));
	Profile->Cash += Paid;
	Save();
	return Paid;
}

TArray<FText> UZSProfileSubsystem::GetWornPaidGearNames() const
{
	TArray<FText> Names;
	if (!Profile)
	{
		return Names;
	}
	for (int32 S = 0; S < (int32)ZSGearCatalog::ESlot::Count; ++S)
	{
		const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(ZSGearCatalog::WornIn(Profile->Look, (ZSGearCatalog::ESlot)S));
		if (G && G->Price > 0)
		{
			Names.Add(G->DisplayName);
		}
	}
	return Names;
}
const FZSLifetimeStats& UZSProfileSubsystem::GetStats() const { static FZSLifetimeStats Empty; return Profile ? Profile->Stats : Empty; }

const TArray<FZSInventoryWeapon>& UZSProfileSubsystem::GetWeapons() const
{
	static TArray<FZSInventoryWeapon> Empty;
	return Profile ? Profile->Weapons : Empty;
}

int32 UZSProfileSubsystem::XPToNext(int32 Level) const
{
	const float L = static_cast<float>(FMath::Clamp(Level, 1, MaxLevel));
	float Needed = 800.f + 250.f * FMath::Pow(L, 1.25f);   // same formula Data/ZSLevels.csv was generated from
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (Round 11, a hundred levels: three or four at first for a mission won, one and a bit near the top; some seventy missions in all.)
		Needed = 1000.f + 42.f * (L - 1.f);
	}
	else if (LevelCurves)
	{
		static const FString Ctx(TEXT("ZSLevels"));
		if (const FRealCurve* Curve = LevelCurves->FindCurve(TEXT("XPToNext"), Ctx, false))
		{
			Needed = Curve->Eval(L, Needed);
		}
	}
	if (GetPrestige() > 0)
	{
		Needed *= PrestigeXPScale;
	}
	return FMath::Max(1, FMath::RoundToInt(Needed));
}

const FZSInventoryWeapon* UZSProfileSubsystem::FindWeapon(const FGuid& Id) const
{
	return (Profile && Id.IsValid()) ? Profile->Weapons.FindByPredicate([&Id](const FZSInventoryWeapon& W) { return W.InstanceId == Id; }) : nullptr;
}

FZSInventoryWeapon* UZSProfileSubsystem::FindWeaponMutable(const FGuid& Id)
{
	return const_cast<FZSInventoryWeapon*>(FindWeapon(Id));
}

const FZSCharacterLook& UZSProfileSubsystem::GetLook() const
{
	static FZSCharacterLook Default;
	return Profile ? Profile->Look : Default;
}

void UZSProfileSubsystem::SetLook(const FZSCharacterLook& Look)
{
	if (Profile) { Profile->Look = Look; Save(); OnLookChanged.Broadcast(); }
}

// ---- Inventory ------------------------------------------------------------------------------

bool UZSProfileSubsystem::OwnsGear(FName Id) const
{
	const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id);
	return Profile && (Profile->OwnedGear.Contains(Id) || (G && G->Price <= 0));
}

bool UZSProfileSubsystem::OwnsCamo(FName CamoId) const
{
	const ZSWeaponCatalog::FCamo* C = ZSWeaponCatalog::FindCamo(CamoId);
	return C && (C->Price <= 0 || (Profile && Profile->OwnedCamos.Contains(CamoId)));
}

bool UZSProfileSubsystem::BuyCamo(FName ItemId, FName CamoId, FText& OutMessage)
{
	const ZSWeaponCatalog::FCamo* C = ZSWeaponCatalog::FindCamo(CamoId);
	if (!Profile || !C || C->Price <= 0)
	{
		return false;
	}
	if (!Profile->OwnedCamos.Contains(CamoId))
	{
		if (Profile->Cash < C->Price)
		{
			OutMessage = FText::Format(NSLOCTEXT("ZS", "CamoCash", "{0} costs ${1}."), C->DisplayName, FText::AsNumber(C->Price));
			return false;
		}
		Profile->Cash -= C->Price;
		Profile->OwnedCamos.Add(CamoId);
	}
	Profile->WeaponCamo.Add(ItemId, CamoId);
	Save();
	OutMessage = FText::Format(NSLOCTEXT("ZS", "CamoBought", "{0} bought - wear it on any gun."), C->DisplayName);
	return true;
}

FName UZSProfileSubsystem::GetWeaponCharm(FName ItemId) const
{
	return Profile ? Profile->WeaponCharm.FindRef(ItemId) : NAME_None;
}

bool UZSProfileSubsystem::OwnsCharm(FName CharmId) const
{
	const ZSWeaponCatalog::FCharm* C = ZSWeaponCatalog::FindCharm(CharmId);
	return C && (C->Price <= 0 || (Profile && Profile->OwnedCharms.Contains(CharmId)));
}

bool UZSProfileSubsystem::SetWeaponCharm(FName ItemId, FName CharmId, FText& OutMessage)
{
	const ZSWeaponCatalog::FCharm* C = ZSWeaponCatalog::FindCharm(CharmId);
	if (!Profile || !C)
	{
		return false;
	}
	const bool bBuying = !OwnsCharm(CharmId);
	if (bBuying)
	{
		if (Profile->Cash < C->Price)
		{
			OutMessage = FText::Format(NSLOCTEXT("ZS", "CharmCash", "{0} costs ${1}."), C->DisplayName, FText::AsNumber(C->Price));
			return false;
		}
		Profile->Cash -= C->Price;
		Profile->OwnedCharms.Add(CharmId);
	}
	Profile->WeaponCharm.Add(ItemId, CharmId);
	Save();
	OutMessage = bBuying ? FText::Format(NSLOCTEXT("ZS", "CharmBought", "{0} bought - hang it on any gun."), C->DisplayName)
		: FText::Format(NSLOCTEXT("ZS", "CharmSet", "{0} hung on the gun."), C->DisplayName);
	return true;
}

bool UZSProfileSubsystem::BuyGear(FName Id, FText& OutMessage)
{
	const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id);
	if (!Profile || !G)
	{
		return false;
	}
	if (OwnsGear(Id))
	{
		WearGear(Id, true);
		return true;
	}
	if (GetUnlockLevel() < G->RequiredLevel)
	{
		OutMessage = FText::Format(NSLOCTEXT("ZS", "GearLocked", "Reach level {0} first."), FText::AsNumber(G->RequiredLevel));
		return false;
	}
	if (Profile->Cash < G->Price)
	{
		OutMessage = NSLOCTEXT("ZS", "GearCash", "Not enough cash.");
		return false;
	}
	Profile->Cash -= G->Price;
	Profile->OwnedGear.Add(Id);
	OutMessage = FText::Format(NSLOCTEXT("ZS", "GearBought", "Bought {0}."), G->DisplayName);
	WearGear(Id, true);   // saves
	return true;
}

void UZSProfileSubsystem::WearGear(FName Id, bool bWear)
{
	const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id);
	if (!Profile || !G || (bWear && !OwnsGear(Id)))
	{
		return;
	}
	FZSCharacterLook L = Profile->Look;
	ZSGearCatalog::WornIn(L, G->Slot) = bWear ? Id : NAME_None;
	SetLook(L);
}

void UZSProfileSubsystem::ClearGear(int32 Slot)
{
	if (!Profile)
	{
		return;
	}
	FZSCharacterLook L = Profile->Look;
	ZSGearCatalog::WornIn(L, (ZSGearCatalog::ESlot)FMath::Clamp(Slot, 0, (int32)ZSGearCatalog::ESlot::Count - 1)) = NAME_None;
	SetLook(L);
}

FGuid UZSProfileSubsystem::AddWeapon(FName ItemId)
{
	FZSInventoryWeapon& W = Profile->Weapons.AddDefaulted_GetRef();
	W.InstanceId = FGuid::NewGuid();
	W.ItemId = ItemId;
	return W.InstanceId;
}

void UZSProfileSubsystem::EnsureStarterWeapons()
{
	for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
	{
		if (!E.bStarter)
		{
			continue;
		}
		const bool bOwned = Profile->Weapons.ContainsByPredicate([&E](const FZSInventoryWeapon& W) { return W.ItemId == E.ItemId; });
		if (!bOwned)
		{
			AddWeapon(E.ItemId);
		}
	}
}

TArray<FText> UZSProfileSubsystem::LoseDeployedWeapons()
{
	TArray<FText> Names;
	for (const FGuid& Id : Profile->DeployedWeapons)
	{
		if (FindWeapon(Id))
		{
			Names.Add(DescribeWeapon(Id));
			Profile->Weapons.RemoveAll([&Id](const FZSInventoryWeapon& W) { return W.InstanceId == Id; });
			Profile->Stats.WeaponsLost++;
		}
	}
	Profile->DeployedWeapons.Reset();
	CleanLoadouts();
	FillEmptySlots(ActiveLoadoutRef());
	return Names;
}

// ---- Loadouts -------------------------------------------------------------------------------

void UZSProfileSubsystem::EnsureLoadouts()
{
	const bool bMigrate = Profile->Loadouts.Num() == 0;
	while (Profile->Loadouts.Num() < NumLoadouts)
	{
		FZSLoadout& L = Profile->Loadouts.AddDefaulted_GetRef();
		L.Name = FString::Printf(TEXT("LOADOUT %d"), Profile->Loadouts.Num());
	}
	Profile->Loadouts.SetNum(NumLoadouts);
	if (bMigrate)
	{
		Profile->Loadouts[0].Primary = Profile->PrimaryWeapon;
		Profile->Loadouts[0].Secondary = Profile->SecondaryWeapon;
		for (const FZSInventoryWeapon& W : Profile->Weapons)
		{
			const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId);
			if (!E)
			{
				continue;
			}
			FGuid& Slot = E->bPrimary ? Profile->Loadouts[0].Primary : Profile->Loadouts[0].Secondary;
			if (!FindWeapon(Slot)) { Slot = W.InstanceId; }
		}
	}
	Profile->ActiveLoadout = FMath::Clamp(Profile->ActiveLoadout, 0, NumLoadouts - 1);
	CleanLoadouts();
}

void UZSProfileSubsystem::CleanLoadouts()
{
	for (FZSLoadout& L : Profile->Loadouts)
	{
		if (!FindWeapon(L.Primary)) { L.Primary.Invalidate(); }
		if (!FindWeapon(L.Secondary)) { L.Secondary.Invalidate(); }
	}
}

FZSLoadout& UZSProfileSubsystem::ActiveLoadoutRef()
{
	if (Profile->Loadouts.Num() != NumLoadouts)
	{
		EnsureLoadouts();
	}
	return Profile->Loadouts[Profile->ActiveLoadout];
}

int32 UZSProfileSubsystem::GetActiveLoadoutIndex() const { return Profile ? Profile->ActiveLoadout : 0; }

FZSLoadout UZSProfileSubsystem::GetLoadout(int32 Index) const
{
	return (Profile && Profile->Loadouts.IsValidIndex(Index)) ? Profile->Loadouts[Index] : FZSLoadout();
}

void UZSProfileSubsystem::SetActiveLoadout(int32 Index)
{
	if (Profile && Profile->Loadouts.IsValidIndex(Index)) { Profile->ActiveLoadout = Index; Save(); }
}

bool UZSProfileSubsystem::AssignToLoadout(int32 Index, const FGuid& WeaponId)
{
	const FZSInventoryWeapon* W = FindWeapon(WeaponId);
	const ZSWeaponCatalog::FEntry* E = W ? ZSWeaponCatalog::Find(W->ItemId) : nullptr;
	if (!E || !Profile->Loadouts.IsValidIndex(Index))
	{
		return false;
	}
	FZSLoadout& L = Profile->Loadouts[Index];
	(E->bPrimary ? L.Primary : L.Secondary) = WeaponId;
	Save();
	return true;
}

void UZSProfileSubsystem::ClearLoadoutSlot(int32 Index, bool bPrimary)
{
	if (Profile && Profile->Loadouts.IsValidIndex(Index))
	{
		(bPrimary ? Profile->Loadouts[Index].Primary : Profile->Loadouts[Index].Secondary).Invalidate();
		Save();
	}
}

FText UZSProfileSubsystem::DescribeWeapon(const FGuid& WeaponId) const
{
	const FZSInventoryWeapon* W = FindWeapon(WeaponId);
	if (!W)
	{
		return NSLOCTEXT("ZS", "EmptySlot", "(empty)");
	}
	FText Name = ZSWeaponCatalog::DisplayName(W->ItemId);
	if (W->Rarity != EZSRarity::Common || W->Bonuses.Num() > 0)
	{
		Name = FText::Format(NSLOCTEXT("ZS", "WeaponRarity", "[{0} {1}] {2}"), ZSLoot::RarityName(W->Rarity), FText::AsNumber(ZSLoot::GearScore(*W)), Name);
	}
	return W->Attachments.Num() > 0
		? FText::Format(NSLOCTEXT("ZS", "WeaponPlus", "{0} +{1}"), Name, FText::AsNumber(W->Attachments.Num()))
		: Name;
}

TArray<FText> UZSProfileSubsystem::GetLoadoutNames(int32 Index) const
{
	TArray<FText> Names;
	if (!Profile)
	{
		return Names;
	}
	const FZSLoadout L = GetLoadout(Index < 0 ? Profile->ActiveLoadout : Index);
	if (FindWeapon(L.Primary)) { Names.Add(DescribeWeapon(L.Primary)); }
	if (FindWeapon(L.Secondary)) { Names.Add(DescribeWeapon(L.Secondary)); }
	return Names;
}

// ---- Market / armory ------------------------------------------------------------------------

int32 UZSProfileSubsystem::MarketDay()
{
	return static_cast<int32>(FDateTime::UtcNow().GetTicks() / ETimespan::TicksPerDay);
}

FTimespan UZSProfileSubsystem::TimeToMarketRefresh()
{
	const FDateTime Now = FDateTime::UtcNow();
	return (Now.GetDate() + FTimespan::FromDays(1.0)) - Now;
}

TArray<FZSMarketOffer> UZSProfileSubsystem::GetMarketOffers() const
{
	// Seeded by the UTC day: the stock is the same all day and changes at midnight UTC.
	FRandomStream Rng(MarketDay() * 7919 + 17);
	TArray<FZSMarketOffer> Offers;
	TArray<const ZSWeaponCatalog::FEntry*> Rotating;
	for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
	{
		if (E.bStarter)
		{
			FZSMarketOffer& O = Offers.AddDefaulted_GetRef();
			O.ItemId = E.ItemId;
			O.Price = O.FullPrice = E.Price;
			O.bStarter = true;
		}
		else
		{
			Rotating.Add(&E);
		}
	}
	for (int32 i = Rotating.Num() - 1; i > 0; --i)
	{
		Rotating.Swap(i, Rng.RandRange(0, i));
	}
	for (int32 i = 0; i < FMath::Min(DailyWeaponSlots, Rotating.Num()); ++i)
	{
		FZSMarketOffer& O = Offers.AddDefaulted_GetRef();
		O.ItemId = Rotating[i]->ItemId;
		O.Price = O.FullPrice = Rotating[i]->Price;
	}
	if (Offers.Num() > 0)
	{
		FZSMarketOffer& Deal = Offers[Rng.RandRange(0, Offers.Num() - 1)];
		Deal.bDeal = true;
		Deal.Price = FMath::RoundToInt(Deal.FullPrice * (1.f - DealDiscount) / 10.f) * 10;
	}
	return Offers;
}

bool UZSProfileSubsystem::BuyWeapon(FName ItemId, FText& OutMessage)
{
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId);
	int32 Price = -1;
	for (const FZSMarketOffer& O : GetMarketOffers())
	{
		if (O.ItemId == ItemId) { Price = O.Price; }
	}
	if (!Profile || !E || Price < 0)
	{
		OutMessage = NSLOCTEXT("ZS", "NotInStock", "Not in stock today.");
		return false;
	}
	if (GetUnlockLevel() < E->RequiredLevel)
	{
		OutMessage = FText::Format(NSLOCTEXT("ZS", "NeedLevel", "Requires level {0}."), FText::AsNumber(E->RequiredLevel));
		return false;
	}
	if (Profile->Cash < Price)
	{
		OutMessage = FText::Format(NSLOCTEXT("ZS", "NeedCash", "Not enough cash (${0} needed)."), FText::AsNumber(Price));
		return false;
	}
	if (Profile->Weapons.Num() >= MaxWeapons)
	{
		OutMessage = NSLOCTEXT("ZS", "InvFull", "Armory full - sell something first.");
		return false;
	}
	Profile->Cash -= Price;
	const FGuid Id = AddWeapon(ItemId);
	FZSLoadout& L = ActiveLoadoutRef();
	FGuid& Slot = E->bPrimary ? L.Primary : L.Secondary;
	if (!FindWeapon(Slot)) { Slot = Id; }
	Save();
	OutMessage = FText::Format(NSLOCTEXT("ZS", "Bought", "Bought {0}."), E->DisplayName);
	return true;
}

int32 UZSProfileSubsystem::GetSellPrice(const FGuid& WeaponId) const
{
	const FZSInventoryWeapon* W = FindWeapon(WeaponId);
	const ZSWeaponCatalog::FEntry* E = W ? ZSWeaponCatalog::Find(W->ItemId) : nullptr;
	if (!E)
	{
		return 0;
	}
	int32 Value = E->Price;
	for (const FName A : W->Attachments)
	{
		if (const ZSWeaponCatalog::FAttachment* Att = ZSWeaponCatalog::FindAttachment(A)) { Value += Att->Price; }
	}
	return FMath::RoundToInt(Value * SellFraction * (1.f + 0.15f * (int32)W->Rarity) / 10.f) * 10;   // rarer loot is worth a little more (never above the market price)
}

bool UZSProfileSubsystem::SellWeapon(const FGuid& WeaponId, FText& OutMessage)
{
	if (!FindWeapon(WeaponId))
	{
		return false;
	}
	const int32 Price = GetSellPrice(WeaponId);
	OutMessage = FText::Format(NSLOCTEXT("ZS", "Sold", "Sold {0} for ${1}."), DescribeWeapon(WeaponId), FText::AsNumber(Price));
	Profile->Cash += Price;
	Profile->Weapons.RemoveAll([&WeaponId](const FZSInventoryWeapon& X) { return X.InstanceId == WeaponId; });
	CleanLoadouts();
	FillEmptySlots(ActiveLoadoutRef());
	Save();
	return true;
}

FText UZSProfileSubsystem::CanFitAttachment(const FGuid& WeaponId, FName AttachmentId) const
{
	const FZSInventoryWeapon* W = FindWeapon(WeaponId);
	const ZSWeaponCatalog::FEntry* E = W ? ZSWeaponCatalog::Find(W->ItemId) : nullptr;
	const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttachmentId);
	if (!E || !A || !E->Attachments.Contains(AttachmentId))
	{
		return NSLOCTEXT("ZS", "AttIncompatible", "Doesn't fit this gun.");
	}
	if (W->Attachments.Contains(AttachmentId))
	{
		return NSLOCTEXT("ZS", "AttFitted", "Fitted.");
	}
	for (const FName Other : W->Attachments)
	{
		const ZSWeaponCatalog::FAttachment* O = ZSWeaponCatalog::FindAttachment(Other);
		if (O && O->Slot == A->Slot)
		{
			return FText::Format(NSLOCTEXT("ZS", "AttSlotTaken", "{0} slot taken by {1}."), ZSWeaponCatalog::SlotName(A->Slot), O->DisplayName);
		}
	}
	if (W->Attachments.Num() >= ZSWeaponCatalog::MaxAttachments)
	{
		return FText::Format(NSLOCTEXT("ZS", "AttMaxN", "This gun already has {0} attachments."), FText::AsNumber(ZSWeaponCatalog::MaxAttachments));
	}
	if (GetWeaponLevel(W->ItemId) < A->RequiredLevel)
	{
		return FText::Format(NSLOCTEXT("ZS", "NeedWeaponLevel", "Unlocks at {0} level {1} (level it up by getting kills with it)."),
			E->DisplayName, FText::AsNumber(A->RequiredLevel));
	}
	if (GetCash() < A->Price)
	{
		return FText::Format(NSLOCTEXT("ZS", "NeedCash", "Not enough cash (${0} needed)."), FText::AsNumber(A->Price));
	}
	return FText::GetEmpty();
}

bool UZSProfileSubsystem::BuyAttachment(const FGuid& WeaponId, FName AttachmentId, FText& OutMessage)
{
	OutMessage = CanFitAttachment(WeaponId, AttachmentId);
	if (!OutMessage.IsEmpty())
	{
		return false;
	}
	const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttachmentId);
	Profile->Cash -= A->Price;
	FindWeaponMutable(WeaponId)->Attachments.Add(AttachmentId);
	Save();
	OutMessage = FText::Format(NSLOCTEXT("ZS", "Fitted2", "Fitted {0}."), A->DisplayName);
	return true;
}

bool UZSProfileSubsystem::RemoveAttachment(const FGuid& WeaponId, FName AttachmentId)
{
	FZSInventoryWeapon* W = FindWeaponMutable(WeaponId);
	if (W && W->Attachments.Remove(AttachmentId) > 0)
	{
		Save();
		return true;
	}
	return false;
}

// ---- Runs -----------------------------------------------------------------------------------

void UZSProfileSubsystem::FillEmptySlots(FZSLoadout& L)
{
	auto PickSlot = [this](FGuid& Slot, bool bPrimary)
	{
		if (const FZSInventoryWeapon* W = FindWeapon(Slot))
		{
			const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W->ItemId);
			if (E && E->bPrimary == bPrimary)
			{
				return;
			}
		}
		Slot.Invalidate();
		for (const FZSInventoryWeapon& W : Profile->Weapons)
		{
			const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(W.ItemId);
			if (E && E->bPrimary == bPrimary)
			{
				Slot = W.InstanceId;
				return;
			}
		}
	};
	PickSlot(L.Primary, true);
	PickSlot(L.Secondary, false);
}

TArray<FText> UZSProfileSubsystem::LoseWornPaidGear()
{
	TArray<FText> Lost;
	if (!Profile)
	{
		return Lost;
	}
	for (int32 S = 0; S < (int32)ZSGearCatalog::ESlot::Count; ++S)
	{
		FName& Worn = ZSGearCatalog::WornIn(Profile->Look, (ZSGearCatalog::ESlot)S);
		const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Worn);
		if (G && G->Price > 0)
		{
			Lost.Add(G->DisplayName);
			Profile->OwnedGear.Remove(Worn);
			Worn = NAME_None;
		}
	}
	return Lost;
}

TArray<FZSInventoryWeapon> UZSProfileSubsystem::BeginRun(bool bExpedition)
{
	if (!Profile)
	{
		return {};
	}
	// Never deploy unarmed: with no weapons at all the quartermaster lends a starter sidearm (it becomes yours).
	if (Profile->Weapons.Num() == 0)
	{
		for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
		{
			if (E.bStarter && !E.bPrimary) { ActiveLoadoutRef().Secondary = AddWeapon(E.ItemId); break; }
		}
		UE_LOG(LogZS, Log, TEXT("No weapons owned: issued a free sidearm."));
	}

	// Fill empty / invalid slots of the active preset with an owned weapon of the right kind.
	FZSLoadout& L = ActiveLoadoutRef();
	FillEmptySlots(L);

	Profile->DeployedWeapons.Reset();
	if (L.Primary.IsValid()) { Profile->DeployedWeapons.Add(L.Primary); }
	if (L.Secondary.IsValid()) { Profile->DeployedWeapons.Add(L.Secondary); }
	Profile->bRunActive = true;
	Profile->bRunExpedition = bExpedition;
	Save();
	return GetDeployedWeapons();
}

bool UZSProfileSubsystem::IsRunActive() const
{
	return Profile && Profile->bRunActive;
}

TArray<FZSInventoryWeapon> UZSProfileSubsystem::GetDeployedWeapons() const
{
	TArray<FZSInventoryWeapon> Out;
	if (Profile)
	{
		for (const FGuid& Id : Profile->DeployedWeapons)
		{
			if (const FZSInventoryWeapon* W = FindWeapon(Id))
			{
				Out.Add(*W);
			}
		}
	}
	return Out;
}

TArray<FName> UZSProfileSubsystem::GetDeployedItemIds() const
{
	TArray<FName> Ids;
	for (const FZSInventoryWeapon& W : GetDeployedWeapons())
	{
		Ids.Add(W.ItemId);
	}
	return Ids;
}

TArray<FText> UZSProfileSubsystem::GetAtRiskNames() const
{
	TArray<FText> Names;
	if (Profile)
	{
		for (const FGuid& Id : Profile->DeployedWeapons)
		{
			Names.Add(DescribeWeapon(Id));
		}
	}
	return Names;
}

int32 UZSProfileSubsystem::AddXP(int32 Amount)
{
	int32 Gained = 0;
	Profile->TotalXP += Amount;
	Profile->LevelXP += Amount;
	while (Profile->Level < MaxLevel && Profile->LevelXP >= XPToNext(Profile->Level))
	{
		Profile->LevelXP -= XPToNext(Profile->Level);
		Profile->Level++;
		Gained++;
	}
	if (Profile->Level >= MaxLevel)
	{
		Profile->LevelXP = FMath::Min(Profile->LevelXP, XPToNext(MaxLevel));   // banked toward nothing until you prestige
	}
	return Gained;
}

FZSRunResult UZSProfileSubsystem::EndRun(EZSRunOutcome Outcome, const FZSRunStats& Stats)
{
	FZSRunResult R;
	if (!Profile)
	{
		return R;
	}
	R.Outcome = Outcome;
	R.bExpedition = Stats.bExpedition;
	R.bObjectiveDone = Stats.bObjectiveDone;
	R.HaulItems = Stats.Haul.Num();
	R.Haul = Stats.Haul;
	for (const FZSValuable& V : Stats.Haul) { R.HaulValue += V.Value; }
	R.RoundReached = Stats.RoundReached;
	R.Kills = Stats.Kills;
	R.Headshots = Stats.Headshots;
	R.TasksCompleted = Stats.TasksCompleted;
	R.RunTime = Stats.RunTime;
	R.XPEarned = Stats.XPEarned;
	R.CashEarned = Stats.CashEarned;
	R.LevelBefore = Profile->Level;

	if (Outcome == EZSRunOutcome::Won)
	{
		// Expeditions pay their completion bonus in the run (only if the objective was met); no flat win bonus.
		R.XPBonus = Stats.bExpedition ? 0 : WinBonusXP;
		R.CashBonus = Stats.bExpedition ? 0 : WinBonusCash;
		const float PB = GetPrestigeBonus();
		if (PB > 0.f)
		{
			const int32 BonusXP = FMath::RoundToInt((R.XPEarned + R.XPBonus) * PB);
			const int32 BonusCash = FMath::RoundToInt((R.CashEarned + R.CashBonus) * PB);
			R.XPBonus += BonusXP;
			R.CashBonus += BonusCash;
			R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "PrBonusLine", "Prestige {0} bonus +{1}%: +{2} XP, ${3}"), FText::AsNumber(Profile->Prestige),
				FText::AsNumber(FMath::RoundToInt(PB * 100.f)), FText::AsNumber(BonusXP), FText::AsNumber(BonusCash)));
		}
		R.XPKept = R.XPEarned + R.XPBonus;
		R.CashKept = R.CashEarned + R.CashBonus;
		AddXP(R.XPKept);
		Profile->Cash += R.CashKept;
		Profile->Stats.Wins++;
		// The haul goes into the stash: sell it to the camp or keep it.
		Profile->Stash.Append(Stats.Haul);
		Profile->DeployedWeapons.Reset();
		for (const FZSInventoryWeapon& L : Stats.Loot)
		{
			if (Profile->Weapons.Num() >= MaxWeapons)
			{
				// Inventory full: salvaged for cash instead.
				const ZSWeaponCatalog::FEntry* LE = ZSWeaponCatalog::Find(L.ItemId);
				const int32 Salvage = ZSLoot::SellValue(LE ? LE->Price : 1000, L.Rarity);
				Profile->Cash += Salvage;
				R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "LootSalvaged", "Inventory full - salvaged {0} for ${1}"), ZSLoot::Describe(L), FText::AsNumber(Salvage)));
				continue;
			}
			Profile->Weapons.Add(L);
			R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "LootBanked", "Loot banked: {0}"), ZSLoot::Describe(L)));
		}
	}
	else
	{
		R.LostItems = LoseDeployedWeapons();
		if (Stats.bExpedition)
		{
			// Expeditions: the bought gear you wore in is lost with you, like the guns.
			R.LostItems.Append(LoseWornPaidGear());
		}
		if (Stats.Haul.Num() > 0)
		{
			int32 Lost = 0;
			for (const FZSValuable& V : Stats.Haul) { Lost += V.Value; }
			R.LostItems.Add(FText::Format(NSLOCTEXT("ZS", "HaulLost", "Haul left behind: {0} valuables worth ${1}"), FText::AsNumber(Stats.Haul.Num()), FText::AsNumber(Lost)));
		}
		for (const FZSInventoryWeapon& L : Stats.Loot)
		{
			R.LostItems.Add(FText::Format(NSLOCTEXT("ZS", "LootLost", "Loot left behind: {0}"), ZSLoot::Describe(L)));
		}
	}

	R.LevelAfter = Profile->Level;
	R.LevelXP = Profile->LevelXP;
	R.LevelXPNeeded = XPToNext(Profile->Level);
	for (int32 L = R.LevelBefore + 1; L <= R.LevelAfter; ++L)
	{
		R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "LevelUnlock", "Level {0} reached"), FText::AsNumber(L)));
		if (L == MaxLevel && Profile->Prestige < MaxPrestige)
		{
			R.Unlocks.Add(NSLOCTEXT("ZS", "PrAvailable", "MAX LEVEL - you can PRESTIGE at the mission board"));
		}
		if (Profile->Prestige > 0)
		{
			continue;   // everything is already unlocked
		}
		for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
		{
			if (E.RequiredLevel == L) { R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "UnlockWeapon", "Market: {0}"), E.DisplayName)); }
		}
		for (const ZSWeaponCatalog::FAttachment& A : ZSWeaponCatalog::Attachments())
		{
			if (A.RequiredLevel == L) { R.Unlocks.Add(FText::Format(NSLOCTEXT("ZS", "UnlockAtt", "Armory: {0}"), A.DisplayName)); }
		}
	}

	FZSLifetimeStats& S = Profile->Stats;
	S.Runs++;
	S.Kills += Stats.Kills;
	S.Headshots += Stats.Headshots;
	S.HighestRound = FMath::Max(S.HighestRound, Stats.RoundReached);
	S.PlaySeconds += Stats.RunTime;

	Profile->bRunActive = false;
	Profile->bRunExpedition = false;
	Save();
	UE_LOG(LogZS, Log, TEXT("Run ended (%d): XP earned %d kept %d, cash earned %d kept %d, level %d -> %d, lost %d weapon(s)."),
		(int32)Outcome, R.XPEarned, R.XPKept, R.CashEarned, R.CashKept, R.LevelBefore, R.LevelAfter, R.LostItems.Num());
	return R;
}

bool UZSProfileSubsystem::ConsumeForceQuitNotice(FZSRunResult& OutResult)
{
	if (!bHasForceQuitNotice)
	{
		return false;
	}
	bHasForceQuitNotice = false;
	OutResult = ForceQuitResult;
	return true;
}

// ---- Debug ----------------------------------------------------------------------------------

void UZSProfileSubsystem::ResetProfile()
{
	Profile = Cast<UZSSaveGame>(UGameplayStatics::CreateSaveGameObject(UZSSaveGame::StaticClass()));
	EnsureStarterWeapons();
	EnsureLoadouts();
	Save();
}

void UZSProfileSubsystem::GiveCash(int64 Amount)
{
	if (Profile) { Profile->Cash = FMath::Max<int64>(0, Profile->Cash + Amount); Save(); }
}

void UZSProfileSubsystem::GiveXP(int32 Amount)
{
	if (Profile) { AddXP(FMath::Max(0, Amount)); Save(); }
}

int32 UZSProfileSubsystem::EarnXP(int32 Amount)
{
	if (!Profile || Amount <= 0) { return 0; }
	const int32 Gained = AddXP(Amount);
	bEarnedUnsaved = true;
	if (Gained > 0) { SaveEarned(); }
	return Gained;
}

int32 UZSProfileSubsystem::EarnGunXP(FName Gun, int32 Amount)
{
	if (!Profile || Gun.IsNone() || Amount <= 0) { return 0; }
	const int32 Was = GetWeaponLevel(Gun);
	Profile->WeaponXP.FindOrAdd(Gun) += Amount;
	bEarnedUnsaved = true;
	return GetWeaponLevel(Gun) - Was;
}

void UZSProfileSubsystem::SaveEarned()
{
	if (bEarnedUnsaved) { bEarnedUnsaved = false; Save(); }
}

// ---- Weapon levels ----------------------------------------------------------------------------

int32 UZSProfileSubsystem::GetWeaponLevel(FName ItemId) const
{
	int32 XP, Needed;
	int32 Level = 1;
	int32 Total = Profile ? Profile->WeaponXP.FindRef(ItemId) : 0;
	while (Level < MaxWeaponLevel && Total >= WeaponXPToNext(Level))
	{
		Total -= WeaponXPToNext(Level);
		++Level;
	}
	(void)XP; (void)Needed;
	return Level;
}

void UZSProfileSubsystem::GetWeaponLevelProgress(FName ItemId, int32& OutXP, int32& OutNeeded) const
{
	int32 Level = 1;
	int32 Total = Profile ? Profile->WeaponXP.FindRef(ItemId) : 0;
	while (Level < MaxWeaponLevel && Total >= WeaponXPToNext(Level))
	{
		Total -= WeaponXPToNext(Level);
		++Level;
	}
	OutXP = Level >= MaxWeaponLevel ? 0 : Total;
	OutNeeded = Level >= MaxWeaponLevel ? 0 : WeaponXPToNext(Level);
}

TArray<FText> UZSProfileSubsystem::AddWeaponXP(FName ItemId, int32 Amount)
{
	TArray<FText> Messages;
	if (!Profile || ItemId.IsNone() || Amount <= 0)
	{
		return Messages;
	}
	const int32 Before = GetWeaponLevel(ItemId);
	Profile->WeaponXP.FindOrAdd(ItemId) += Amount;
	const int32 After = GetWeaponLevel(ItemId);
	const FText Name = ZSWeaponCatalog::DisplayName(ItemId);
	for (int32 L = Before + 1; L <= After; ++L)
	{
		FString Unlocks;
		if (const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId))
		{
			for (const FName AttId : E->Attachments)
			{
				const ZSWeaponCatalog::FAttachment* A = ZSWeaponCatalog::FindAttachment(AttId);
				if (A && A->RequiredLevel == L) { Unlocks += (Unlocks.IsEmpty() ? TEXT("") : TEXT(", ")) + A->DisplayName.ToString(); }
			}
		}
		for (const ZSWeaponCatalog::FCamo& C : ZSWeaponCatalog::Camos())
		{
			if (C.RequiredLevel == L) { Unlocks += (Unlocks.IsEmpty() ? TEXT("") : TEXT(", ")) + C.DisplayName.ToString() + TEXT(" camo"); }
		}
		Messages.Add(Unlocks.IsEmpty()
			? FText::Format(NSLOCTEXT("ZS", "WeaponLevelUp", "{0} reached level {1}"), Name, FText::AsNumber(L))
			: FText::Format(NSLOCTEXT("ZS", "WeaponLevelUpUnlock", "{0} reached level {1} - unlocked {2}"), Name, FText::AsNumber(L), FText::FromString(Unlocks)));
	}
	return Messages;
}

FName UZSProfileSubsystem::GetWeaponCamo(FName ItemId) const
{
	return Profile ? Profile->WeaponCamo.FindRef(ItemId) : NAME_None;
}

bool UZSProfileSubsystem::SetWeaponCamo(FName ItemId, FName CamoId, FText& OutMessage)
{
	const ZSWeaponCatalog::FCamo* C = ZSWeaponCatalog::FindCamo(CamoId);
	if (!Profile || !C)
	{
		return false;
	}
	if (C->Price > 0 && !OwnsCamo(CamoId))
	{
		return BuyCamo(ItemId, CamoId, OutMessage);
	}
	if (C->Price <= 0 && GetWeaponLevel(ItemId) < C->RequiredLevel)
	{
		OutMessage = FText::Format(NSLOCTEXT("ZS", "CamoLocked", "{0} unlocks at weapon level {1}."), C->DisplayName, FText::AsNumber(C->RequiredLevel));
		return false;
	}
	Profile->WeaponCamo.Add(ItemId, CamoId);
	Save();
	OutMessage = FText::Format(NSLOCTEXT("ZS", "CamoSet", "{0} camo applied."), C->DisplayName);
	return true;
}
