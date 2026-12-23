// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class UCataclysmSkillTemplate;
struct FGameplayTagContainer;

/** What a length in metres is that an enchantment states. See `FCataclysmRowAreas`. */
enum class ECataclysmRowMetres : uint8
{
	/** A circle or an arc in which a skill does something to everyone at once. It grows with area of effect. */
	Area,

	/** A line. Its length stays as written, and its width grows with area of effect. */
	Line,

	/** Whom a skill picks, what sets a trap off, or how far something goes. It stays as written. */
	Distance,

	/** A length that belongs to no single skill. It stays as written. */
	NoSingleSkill,
};

/**
 * Which of the metres an enchantment states grow with area of effect. Ruled by the coordinating session on 2026-12-23:
 *
 * "Area of effect enlarges every circle and arc in which a skill does something to everyone at once, and makes lines wider,
 * never longer. That holds for an area an enchantment adds to a skill too, whether the skill has the area tag or not. It
 * leaves a distance as written that only says whom a skill picks, what sets a trap off, or how far something goes, and an
 * area that belongs to no single skill."
 *
 * EVERY ENCHANTMENT WHOSE TEXT STATES METRES HAS A NAME IN THE LIST, the stat or the action of its row, and
 * `Cataclysm.RowAreas.EveryRowThatStatesMetresIsListedAndGrowsAsItsKindSays` fails for one that has none. So whoever writes
 * the next such row decides what it is.
 */
struct CATACLYSM_API FCataclysmRowAreas
{
	/** What the metres of the row with this stat, action, condition or scale are; nothing for a name that is not listed. */
	static TOptional<ECataclysmRowMetres> KindOf(FName Name);

	/** `StatedCm` as `Skill` uses it now: times its area of effect for an area, as written for every other kind. */
	static float GrownCm(FName Name, float StatedCm, const UCataclysmSkillTemplate& Skill);

	/**
	 * The area of effect, as a multiplier, of the one skill a row names by its slot (`Slot.Heavy` among `RowTags`): the
	 * skill `Holder` has with all those tags, asked as that skill asks for itself. 1 for a row that names no slot, because
	 * its area belongs to no single skill. For what a row does in answer to an event, where no skill is at hand.
	 */
	static float OfTheSkillARowNames(const UAbilitySystemComponent* Holder, const FGameplayTagContainer& RowTags);
};
