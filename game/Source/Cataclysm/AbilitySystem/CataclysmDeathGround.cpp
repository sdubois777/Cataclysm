// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLookRows.h"

/**
 * THE GROUND DEATH'S SKILLS BREAK. Built by `tools/generate_death_grounds.py`. Only three of Death's graves have real depth (the owner's approved page):
 * every other one is torn black earth, `FCataclysmDeathGraves::Earth`.
 */
namespace CataclysmDeathGroundFile
{
	constexpr const TCHAR* OpenGrave = TEXT("/Game/Effects/Materials/MI_Death_Ground_OpenGrave.MI_Death_Ground_OpenGrave");
	constexpr const TCHAR* OneGrave = TEXT("/Game/Effects/Materials/MI_Death_Ground_OneGrave.MI_Death_Ground_OneGrave");
	/** Earth trickles back in and dust lies down as it fills. Nothing is thrown and no slab leans: those are the Warhammer's. */
	constexpr const TCHAR* Fills = TEXT("/Game/Effects/Systems/Skills/NS_Death_Fills.NS_Death_Fills");

	const FCataclysmGroundLookRow DeathRows[] = {
		// AS DEEP AS `tools/death_ground_pictures.py` was looked at with.
		{TEXT("Death_Greataxe_Movement"), OpenGrave, 130.0f, 0, 0.0f, 0.0f},
		// GRAVE RETURN'S: one body long, along the way it faces. Opened by its own looks (`FCataclysmDeathStones::GraveOf`), never by a blow.
		{TEXT("Death_Wand_Movement"), OneGrave, 55.0f, 0, 0.0f, 0.0f},
		// GRAVE MOUTH'S, the same torn pit made smaller. Opened by its own looks and closed as they end.
		{TEXT("Death_Staff_Special"), OpenGrave, 95.0f, 0, 0.0f, 0.0f},
	};

	const FCataclysmGroundLookParts Parts = {Fills, nullptr, {}, {}, {}};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::Death()
{
	return {CataclysmDeathGroundFile::DeathRows, &CataclysmDeathGroundFile::Parts};
}
