// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE COMBAT SUMMARY'S COUNTS, noted where the game already logs a blow or writes a creature's health, and written once
 * a floor by `ACataclysmDungeonGameMode::NoteTheFloorsClearTime` as a "COMBAT SUMMARY" line. Ordered by the
 * coordinating session on 2026-12-20 so the owner's tier 2 play can say the player's real damage per second at each
 * level: the boss fights of 2026-12-19 showed 683 a second at level 18 against the model's 241, and the log said
 * neither the character's level nor the time spent fighting on an ordinary floor.
 *
 * Each function finds the dungeon game mode through `Context`'s world and DOES NOTHING WITHOUT ONE, so a test or a
 * world with another game mode is untouched. Nothing here changes a blow.
 */
namespace CataclysmCombatSummary
{
	/** A blow the player's skills (`bByMinion` false) or a minion of the player's dealt to a creature, as its HIT OUT
	 *  or MINION BLOW line says it: what landed, energy shield included, and what of that reached health. It is also a
	 *  moment of combat. */
	CATACLYSM_API void NoteBlow(const UObject* Context, bool bByMinion, float Landed, float ToHealth);

	/** A moment of combat with no damage counted: a creature's blow on the player. */
	CATACLYSM_API void NoteMoment(const UObject* Context);

	/** Health a creature lost to damage, measured across the write in `UCataclysmVitalAttributeSet`: every blow and
	 *  every damage over time tick, whoever dealt it. */
	CATACLYSM_API void NoteCreatureHealthLost(const UObject* Context, float Lost);
}
