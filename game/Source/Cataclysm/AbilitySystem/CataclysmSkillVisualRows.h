// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmSkillVisuals.h"

struct FCataclysmDeathLook;

/** The rows of `FCataclysmSkillVisuals::Table`, one file for each damage type: `CataclysmSkillVisuals<type>.cpp`. */
namespace CataclysmSkillVisualRows
{
	/**
	 * EVERY ENEMY A BLOW STRUCK SHOWS IT, up to this many at once, the nearest to where the strike happens first. The coordinating session's ruling of
	 * 2026-12-23; until then the last three or four did.
	 */
	constexpr int32 StruckAtOnce = 12;

	TConstArrayView<FCataclysmSkillVisual> Demonic();
	TConstArrayView<FCataclysmSkillVisual> Death();

	/** What Death shows beside them, made of models and of bodies (`CataclysmDeathLooks.h`). */
	TConstArrayView<FCataclysmDeathLook> DeathSigns();
}
