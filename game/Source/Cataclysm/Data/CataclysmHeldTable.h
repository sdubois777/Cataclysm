// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UDataTable;

/**
 * Load an imported DataTable and keep it in memory for as long as the game runs.
 *
 * WHY IT IS HELD. Issue #2969. The game finds its tables by path from code, so nothing else in a packaged game refers to
 * them: each garbage collection freed every table that no loader held, and the next call read it from disk again on the
 * game thread. A row pointer kept across a collection would have pointed at freed memory too. The editor keeps assets
 * loaded, so neither shows there.
 *
 * EVERY LOADER OF A TABLE GOES THROUGH HERE OR ROOTS WHAT IT LOADS ITSELF;
 * `tools/tests/test_every_data_table_loader_holds_its_table.py` reads each one.
 */
namespace CataclysmHeldTable
{
	/** The table at `Path`, rooted, or null when there is none. The caller says why it could not be loaded. */
	CATACLYSM_API const UDataTable* Load(const TCHAR* Path);
}
