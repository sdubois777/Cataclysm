// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmMinionBodies.h"

/**
 * The rows of `FCataclysmMinionBodies`, one file for each damage type, so that several people can add rows at once. Each file
 * is `CataclysmMinionBodies<Name>.cpp`.
 */
namespace CataclysmMinionBodyRows
{
	/** What every damage type shares: the iron jaw for a skill turned into a trap, the lantern staff for one turned into a gadget. */
	TConstArrayView<FCataclysmMinionBody> Common();
	TConstArrayView<FCataclysmMinionBody> Death();
	TConstArrayView<FCataclysmMinionBody> Demonic();
	TConstArrayView<FCataclysmMinionBody> Void();
	TConstArrayView<FCataclysmMinionBody> War();
}
