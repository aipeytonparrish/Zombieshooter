#include "Zombieshooter.h"
#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"

/** "-ZSLoadList=name" (editor builds, tests): every asset package loaded while the game ran, in Saved/LoadLists/<name>.txt.
 *  Tools/Package/make_cook_list.py makes the packaged game's contents out of these. "-ZSLoadTrace=text": who asked for a
 *  package with that text in its name, in the log. */
class FZombieshooterModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if WITH_EDITOR
		if (!FParse::Value(FCommandLine::Get(), TEXT("ZSLoadList="), Name)) { return; }
		FParse::Value(FCommandLine::Get(), TEXT("ZSLoadTrace="), Trace);
		FCoreUObjectDelegates::OnAssetLoaded.AddLambda([this](UObject* O)
		{
			const FString P = O ? O->GetPackage()->GetName() : FString();
			bool bHad = false;
			if (P.StartsWith(TEXT("/Game/"))) { Seen.Add(P, &bHad); }
			if (!bHad && !Trace.IsEmpty() && P.Contains(Trace)) { UE_LOG(LogZS, Log, TEXT("Loaded: %s"), *P); FDebug::DumpStackTraceToLog(ELogVerbosity::Log); }
		});
		FCoreDelegates::OnEnginePreExit.AddLambda([this]()
		{
			for (TObjectIterator<UPackage> It; It; ++It) { const FString P = It->GetName(); if (P.StartsWith(TEXT("/Game/"))) { Seen.Add(P); } }
			TArray<FString> All = Seen.Array();
			All.Sort();
			FFileHelper::SaveStringArrayToFile(All, *(FPaths::ProjectSavedDir() / TEXT("LoadLists") / Name + TEXT(".txt")));
		});
#endif
	}

private:
	FString Name, Trace;
	TSet<FString> Seen;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FZombieshooterModule, Zombieshooter, "Zombieshooter");

DEFINE_LOG_CATEGORY(LogZS);
