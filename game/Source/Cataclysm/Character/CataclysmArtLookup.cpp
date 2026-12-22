// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmArtLookup.h"

#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"

namespace CataclysmArtLookup
{
	namespace
	{
		/** Paths `TryLoad` found no file for. */
		TSet<FString> MissingFiles;

		/** Paths `FirstTimeMissing` has been asked about. */
		TSet<FString> SaidMissing;

		int32 SearchCount = 0;
	}

	UObject* TryLoad(const TCHAR* Path)
	{
		check(IsInGameThread());
		if (MissingFiles.Contains(Path))
		{
			return nullptr;
		}

		++SearchCount;
		const FSoftObjectPath Asset(Path);
		UObject* Loaded = Asset.TryLoad();

		// ONLY A FILE THAT IS NOT THERE IS REMEMBERED. A load that failed for another reason is tried again next time,
		// as it always was.
		if (!Loaded && !FPackageName::DoesPackageExist(Asset.GetLongPackageName()))
		{
			MissingFiles.Add(Path);
		}
		return Loaded;
	}

	bool FirstTimeMissing(const TCHAR* Path)
	{
		check(IsInGameThread());
		bool bSaidBefore = false;
		SaidMissing.Add(Path, &bSaidBefore);
		return !bSaidBefore;
	}

	int32 Searches()
	{
		return SearchCount;
	}
}
