// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Dungeon/CataclysmFieldSoil.h"

struct FCataclysmFloorPlan;
struct FCataclysmFieldStanding;

/**
 * WHAT PEOPLE, CARTS AND FIRE LEFT ON A FLOOR OF WAR'S FIELD, from its plan, its seed and what stands on it: a road to the far end with a branch to every engine, prints
 * where people walked and stood, water beside the roads, burnt earth at the engines.
 */
struct CATACLYSM_API FCataclysmFieldTraces
{
	/** How much ground lies past the grid's four sides, behind the palisade and below the brow. The marks count from that corner, this much before the grid's. */
	static constexpr float BeyondCm = 1200.0f;

	/** Two places where roads cross are at least so far apart, so that one sees one of them at a time. */
	static constexpr float CrossingsApartCm = 1600.0f;

	static FCataclysmFieldMarks Of(const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing);
};
