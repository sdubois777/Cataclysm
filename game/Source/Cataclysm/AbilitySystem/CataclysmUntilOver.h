// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * Work a use of a skill leaves going after the use has ended: a cut that stands, a tear, a spear that flies on, arms that wait, a
 * moon that rolls, an eye, a blow that lands a second later. HELD BY AN OBJECT THAT OUTLIVES THE SKILL, which a change of weapon takes back, and in one list, because
 * each of them is at a place of a floor: `EndAll` ends them when that floor is left (`CataclysmFloorContents.cpp`), as the
 * devices' strikes and the ground zones end. Batch 4 of the Void's skill enchantments and the ruling of 2026-12-23 on it.
 */
struct CATACLYSM_API FCataclysmUntilOver
{
	/** Ask `Goes` every `EverySeconds`, first after that long, until it answers no or `HeldBy` is gone. */
	static void Ask(UObject& HeldBy, UWorld& World, float EverySeconds, TFunction<bool()> Goes);

	/** End everything that is going in `World`. @return how many */
	static int32 EndAll(const UWorld& World);
};
