// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Loading a creature's body on a machine that may not have it.
 *
 * THE ART PACKS ARE NOT IN GIT, so a worktree, a fresh clone and continuous integration have none of them, and every
 * creature there keeps its placeholder cylinder. Each creature used to look for its body on the disk again when it was
 * created and to log again that the body is missing. One whole test run on 2026-12-21, in a worktree, wrote 671,976 of
 * those warnings, one for each creature, and the engine's test controller keeps every warning until the run ends.
 *
 * WITH THE ART NOTHING CHANGES. A file that is there is loaded as before, on every call.
 *
 * ART ADDED WHILE THE EDITOR IS OPEN is not seen until that editor is started again, if a creature that wears it was
 * created there first.
 *
 * On the game thread only, where actors are created.
 */
namespace CataclysmArtLookup
{
	/** The asset at `Path`, or null. A path whose file is not on this machine is searched for once in the process. */
	CATACLYSM_API UObject* TryLoad(const TCHAR* Path);

	/** True the first time it is asked about `Path` in this process and false after, so a warning is written once. */
	CATACLYSM_API bool FirstTimeMissing(const TCHAR* Path);

	/** How many times `TryLoad` has gone to the engine for an asset. Read by tests. */
	CATACLYSM_API int32 Searches();
}
