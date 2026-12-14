#include "Core/ZSLevelCatalog.h"

namespace ZSLevelCatalog
{
	const TArray<FEntry>& All()
	{
		static const TArray<FEntry> Entries = []()
		{
			// One operation for now (the round-based New York and bunker maps are still in the project, off the table).
			TArray<FEntry> E;
			E.Add({ TEXT("DeadCity"), NSLOCTEXT("ZS", "Lvl_DeadCity", "Operation Dead City - Ashford"),
				NSLOCTEXT("ZS", "Lvl_DeadCityDesc", "A ruined valley city, a square kilometre of it, overrun. The helicopter drops you at the LZ on the edge of town. Kill 1,000 infected or recover $10,000 in valuables, then call the exfil and hold the LZ for 30 seconds. Die and you lose everything you brought and found."),
				TEXT("/Game/ZS/Maps/L_Expedition?game=Expedition"), 1, TEXT("/Game/ZS/UI/Thumbs/T_Map_DeadCity.T_Map_DeadCity") });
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

	const TCHAR* BunkerURL()
	{
		return TEXT("/Game/ZS/Maps/L_Rooftop");   // the safe house (L_Bunker is the old one)
	}
}
