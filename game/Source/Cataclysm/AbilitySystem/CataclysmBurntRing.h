// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

/**
 * THE STRIP OF BURNT GROUND round Conflagration and Living Pyre, 2026-12-25: one flat ring, as wide as strip and soot, with one material that lets it glow in
 * places. `tools/generate_burnt_ring.py` makes both. THE FLAMES AND THE SMOKE over it are the skills' effects (`tools/generate_skill_effects.py`), which count
 * the same glows from the same moment. It goes with its bearer and does not turn with them.
 */
struct CATACLYSM_API FCataclysmBurntRing
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	static const TCHAR* const Model;
	static const TCHAR* const Material;

	/** The reach the model is made for. It is drawn larger or smaller as a whole, as the flames on it are. */
	static constexpr float MadeForCm = 400.0f;
};
