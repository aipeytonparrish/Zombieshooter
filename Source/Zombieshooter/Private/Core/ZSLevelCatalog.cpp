#include "Core/ZSLevelCatalog.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

namespace ZSLevelCatalog
{
	const TArray<FEntry>& All()
	{
		static const TArray<FEntry> Entries = []()
		{
			// One operation for now (the round-based New York and bunker maps are still in the project, off the table).
			TArray<FEntry> E;
			// The SEAL team mission comes first: it is what PLAY offers. (The zombie operations follow it, untouched.)
			E.Add({ TEXT("EmberTide"), NSLOCTEXT("ZS", "Lvl_EmberTide", "Operation Ember Tide"),
				NSLOCTEXT("ZS", "Lvl_EmberTideDesc", "Southern Afghanistan, dusk. You lead Kestrel, a four-man Navy SEAL team, against a desert compound: thirty-five guards, one target, one truck out.\n\nTHIRD PERSON, close over the shoulder. Four or five hits and you are dead.\nNOTHING AT RISK: your guns come home."),
				TEXT("/Game/ZS/Maps/L_Raid?game=Raid"), 1, TEXT("/Game/ZS/UI/Thumbs/T_Map_EmberTide.T_Map_EmberTide") });
			E.Add({ TEXT("DeadCity"), NSLOCTEXT("ZS", "Lvl_DeadCity", "Operation Dead City - Ashford"),
				// The targets come from the operation itself, so this text can't drift from the game.
				FText::Format(NSLOCTEXT("ZS", "Lvl_DeadCityDesc2", "A ruined valley city, a square kilometre of it, overrun. The helicopter drops you at the LZ on the edge of town. Kill {0} infected or recover ${1} in valuables, then call the exfil on the roof of the LZ building and hold it for {2} seconds. Die and you lose everything you brought and found."),
					FText::AsNumber(GetDefault<AZSGameMode_Expedition>()->KillTarget), FText::AsNumber(GetDefault<AZSGameMode_Expedition>()->ValueTarget),
					FText::AsNumber(FMath::RoundToInt(GetDefault<AZSGameMode_Expedition>()->ExfilHold))),
				TEXT("/Game/ZS/Maps/L_Expedition?game=Expedition"), 1, TEXT("/Game/ZS/UI/Thumbs/T_Map_DeadCity.T_Map_DeadCity") });
			E.Add({ TEXT("LastLight"), NSLOCTEXT("ZS", "Lvl_LastLight", "Operation Last Light - Harbor"),
				FText::Format(NSLOCTEXT("ZS", "Lvl_LastLightDesc2", "Night in the harbor district: neon still burning over streets the dead have taken. Kill {0} infected or recover ${1} in valuables, then call the exfil at the LZ and hold it for {2} seconds.\n\nHARDER: the infected start at threat {3}.\nRICHER: everything you find is worth {4}% more, and the night market has goods of its own - silk, porcelain, jade."),
					FText::AsNumber(GetDefault<AZSGameMode_Expedition>()->KillTarget), FText::AsNumber(ScaledValueTarget(GetDefault<AZSGameMode_Expedition>()->ValueTarget, 1.35f)),
					FText::AsNumber(FMath::RoundToInt(GetDefault<AZSGameMode_Expedition>()->ExfilHold)), FText::AsNumber(2), FText::AsNumber(35)),
				TEXT("/Game/ZS/Maps/L_Harbor?game=Expedition"), 1, TEXT("/Game/ZS/UI/Thumbs/T_Map_Harbor.T_Map_Harbor") });
			E.Last().LootScale = 1.35f;   // keep in step with the description above
			E.Last().StartThreat = 2;
			E.Last().LootRegion = TEXT("Harbor");
			E.Add({ TEXT("TestCourse"), NSLOCTEXT("ZS", "Lvl_Test", "Training Yard"),
				NSLOCTEXT("ZS", "Lvl_TestDesc", "The graybox movement course outside the bunker. 18 spawn points, 3 ammo crates. Survive 20 rounds."),
				TEXT("/Game/ZS/Maps/Test/L_ZSTest?game=Survival"), 1, TEXT("/Game/ZS/UI/Thumbs/T_Map_TestCourse.T_Map_TestCourse") });
			return E;
		}();
		return Entries;
	}

	const FEntry* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FEntry& E) { return E.Id == Id; });
	}

	const FEntry* FindByMap(const FString& MapPackage)
	{
		return All().FindByPredicate([&MapPackage](const FEntry& E)
		{
			FString Map = E.MapURL;
			Map.Split(TEXT("?"), &Map, nullptr);
			return !Map.IsEmpty() && Map.Equals(MapPackage, ESearchCase::IgnoreCase);
		});
	}

	const TCHAR* BunkerURL()
	{
		// The military front end: the staging area in the SEAL mission's desert. (The zombie game's rooftop safe house
		// is still there: /Game/ZS/Maps/L_Rooftop?game=Bunker.)
		return TEXT("/Game/ZS/Maps/L_Raid?game=FrontEnd");
	}

	bool OpenBase(const UObject* WorldContext)
	{
		// (The package check needs the bare map name: with "?game=..." on it nothing is found.)
		FString Map, Options;
		if (!FString(BunkerURL()).Split(TEXT("?"), &Map, &Options))
		{
			Map = BunkerURL();
		}
		if (!WorldContext || !FPackageName::DoesPackageExist(Map))
		{
			return false;
		}
		UGameplayStatics::OpenLevel(WorldContext, FName(*Map), true, Options);
		return true;
	}
}
