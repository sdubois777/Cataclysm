// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmSkillMovements.h"

/** The rows of `FCataclysmSkillMovements::Table`, one file for each damage type: `CataclysmSkillMovements<type>.cpp`. */
namespace CataclysmSkillMovementRows
{
	TConstArrayView<FCataclysmSkillMovement> Demonic();
	TConstArrayView<FCataclysmSkillMovement> Death();
	TConstArrayView<FCataclysmSkillMovement> Void();
	TConstArrayView<FCataclysmSkillMovement> War();
	/** War's Warhammer and Greataxe. */
	TConstArrayView<FCataclysmSkillMovement> WarHeavy();
	TConstArrayView<FCataclysmSkillMovement> WarClose();
	/** War's Dagger and Whip. */
	TConstArrayView<FCataclysmSkillMovement> WarCunning();
	TConstArrayView<FCataclysmSkillMovement> WarGreatsword();
	TConstArrayView<FCataclysmSkillMovement> WarSpear();
}
