// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmReadyAssets.h"

#include "Cataclysm.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"

namespace CataclysmReadyAssetsFile
{
	TAutoConsoleVariable<int32> CVarLoadLooksAhead(
		TEXT("Cataclysm.LoadLooksAhead"), 1,
		TEXT("1: a skill's effects and movements load ahead, and a use never waits for one. 0: a use loads what it needs and "
			 "waits for it, to compare the two and for the films."));

	struct FKnown
	{
		TWeakObjectPtr<UObject> Kept;
		/** The load it is part of, until that is over. */
		TSharedPtr<FStreamableHandle> OnItsWay;
	};
	TMap<FName, FKnown>& Known()
	{
		static TMap<FName, FKnown> All;
		return All;
	}
	/** The newest of a test's, or none. */
	FCataclysmReadyAssets::FScopedDrawnGame* DrawnGame = nullptr;
	int32 Ended = 0;

	bool NeverWaits()
	{
		return (FApp::CanEverRender() || DrawnGame) && CVarLoadLooksAhead.GetValueOnGameThread() != 0;
	}

	void Keep(FKnown& Entry, UObject* Asset)
	{
		// KEPT, because these are spawned from code and nothing else refers to them.
		Asset->AddToRoot();
		Entry.Kept = Asset;
	}

	/** Notes what of `Paths` has arrived. What has not cannot be loaded, and is not asked for again. */
	void TakeIn(const TArray<FSoftObjectPath>& Paths, double AskedAt)
	{
		++Ended;
		int32 Here = 0;
		for (const FSoftObjectPath& Path : Paths)
		{
			FKnown& Entry = Known().FindOrAdd(FName(*Path.ToString()));
			Entry.OnItsWay.Reset();
			UObject* const Asset = Path.ResolveObject();
			if (Asset && !Entry.Kept.IsValid())
			{
				Keep(Entry, Asset);
			}
			Here += Asset ? 1 : 0;
		}
		UE_LOG(LogCataclysm, Log, TEXT("LOOKS: %d of %d files are ready, %.2f s after they were asked for"), Here, Paths.Num(),
			   FPlatformTime::Seconds() - AskedAt);
	}
}

UObject* FCataclysmReadyAssets::Find(const TCHAR* Path)
{
	using namespace CataclysmReadyAssetsFile;
	if (!Path || !*Path)
	{
		return nullptr;
	}
	const FName Name(Path);
	const FSoftObjectPath Asset(Path);
	if (FKnown* Before = Known().Find(Name))
	{
		// THE LOAD IS ASKED ITSELF, because the engine calls `TakeIn` a moment after the files are here.
		if (Before->OnItsWay.IsValid() && Before->OnItsWay->HasLoadCompleted())
		{
			Before->OnItsWay.Reset();
			if (UObject* Here = Asset.ResolveObject())
			{
				Keep(*Before, Here);
			}
		}
		if (!Before->OnItsWay.IsValid() || NeverWaits())
		{
			return Before->Kept.Get();
		}
	}
	if (UObject* Here = Asset.ResolveObject())
	{
		Keep(Known().FindOrAdd(Name), Here);
		return Here;
	}
	// ASKED FIRST WHETHER IT IS THERE, so a checkout without a pack logs no warning for each of its files.
	if (!FPackageName::DoesPackageExist(Asset.GetLongPackageName()))
	{
		Known().Add(Name);
		UE_LOG(LogCataclysm, Log, TEXT("LOOKS: there is no %s, so it is never drawn"), Path);
		return nullptr;
	}
	if (NeverWaits())
	{
		UE_LOG(LogCataclysm, Log, TEXT("LOOKS: %s was not ready, so this use goes on without it"), Path);
		LoadAhead({FString(Path)}, /*bWait=*/false);
		return nullptr;
	}
	UObject* Loaded = Asset.TryLoad();
	FKnown& Entry = Known().FindOrAdd(Name);
	Entry.OnItsWay.Reset();
	if (Loaded)
	{
		Keep(Entry, Loaded);
	}
	return Loaded;
}

void FCataclysmReadyAssets::LoadAhead(TConstArrayView<FString> Paths, bool bWait)
{
	using namespace CataclysmReadyAssetsFile;
	if (!NeverWaits())
	{
		return;
	}
	if (DrawnGame)
	{
		DrawnGame->AskedAhead.Append(Paths.GetData(), Paths.Num());
	}
	TArray<FSoftObjectPath> Wanted;
	for (const FString& Path : Paths)
	{
		const FSoftObjectPath Asset(Path);
		if (Known().Contains(FName(*Path)))
		{
			continue;
		}
		if (UObject* Here = Asset.ResolveObject())
		{
			Keep(Known().Add(FName(*Path)), Here);
		}
		else if (FPackageName::DoesPackageExist(Asset.GetLongPackageName()))
		{
			Wanted.Add(Asset);
		}
	}
	if (Wanted.IsEmpty())
	{
		return;
	}
	const TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		Wanted, FStreamableDelegate::CreateLambda([Wanted, AskedAt = FPlatformTime::Seconds()]() { TakeIn(Wanted, AskedAt); }));
	if (!Handle.IsValid())
	{
		return;
	}
	for (const FSoftObjectPath& Asset : Wanted)
	{
		Known().FindOrAdd(FName(*Asset.ToString())).OnItsWay = Handle;
	}
	if (bWait)
	{
		Handle->WaitUntilComplete();
	}
}

int32 FCataclysmReadyAssets::LoadsEnded()
{
	return CataclysmReadyAssetsFile::Ended;
}

FCataclysmReadyAssets::FScopedDrawnGame::FScopedDrawnGame()
{
	Before = CataclysmReadyAssetsFile::DrawnGame;
	CataclysmReadyAssetsFile::DrawnGame = this;
}

FCataclysmReadyAssets::FScopedDrawnGame::~FScopedDrawnGame()
{
	CataclysmReadyAssetsFile::DrawnGame = Before;
}
