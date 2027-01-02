// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmEnemyVisuals.h"

/** THE ROWS OF EACH CATACLYSM'S CREATURES, one file for each: `CataclysmEnemyVisuals<name>.cpp`. */
namespace CataclysmEnemyVisualRows
{
	TConstArrayView<FCataclysmEnemyVisual> Demonic();
	TConstArrayView<FCataclysmEnemyVisual> Death();
	TConstArrayView<FCataclysmEnemyVisual> War();
	TConstArrayView<FCataclysmEnemyVisual> Void();
}
