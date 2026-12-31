// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmGroundLook.h"

/** The rows of `ACataclysmGroundLook::RowFor`, one file for each damage type: `CataclysmGroundLooks<type>.cpp`. */
namespace CataclysmGroundLookRows
{
	/** What one damage type's skills break the ground with. EACH NAMES ITS OWN materials, dust and stones: Demonic's glow and burn. */
	struct FOfAType
	{
		TConstArrayView<FCataclysmGroundLookRow> Rows;
		const FCataclysmGroundLookParts* Parts = nullptr;
	};

	FOfAType Demonic();
	FOfAType Death();
	FOfAType War();
	FOfAType Void();
}
