// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLookRows.h"

/**
 * THE GROUND THE VOID'S STAFF BREAKS. Crush presses those it strikes to the floor, and the floor under its fist breaks: a star of cracks no deeper than a hand,
 * and a few stones that jump out of them and lie until it closes. `CataclysmVoidLooks.cpp` says when, how wide and how long. THE CRACKS, THE STONES AND THE
 * DUST ARE WAR'S (`CataclysmWarGround.cpp`), which have no colour and no glow of a type: a hole throws no light.
 */
namespace CataclysmVoidGroundFile
{
	constexpr const TCHAR* Cracks = TEXT("/Game/Effects/Materials/MI_War_Ground_Ruts.MI_War_Ground_Ruts");

	/** No terrain draws it and no strike opens it by itself: it has no `Ground` moment in the table of effects. */
	const FCataclysmGroundLookRow VoidRows[] = {
		{TEXT("Void_Staff_Heavy"), Cracks, 10.0f, 8, 0.0f, 0.0f},
	};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::Void()
{
	return {CataclysmVoidGroundFile::VoidRows, CataclysmGroundLookRows::War().Parts};
}
