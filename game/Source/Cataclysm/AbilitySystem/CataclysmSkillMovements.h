// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAnimSequence;

/** Which part of a skill's use a movement of the body belongs to. */
enum class ECataclysmMovementPart : uint8
{
	/** As the use begins. A strike's blow waits for this clip's marker. */
	Start,
	/** The way of a leap through the air, or of a charge without a duration, fitted to the time it takes (`UCataclysmMovementSkill::LeapSeconds`). */
	Air,
	/** At each strike of a skill that strikes many times. Several rows are played in turn. */
	Again,
	/** As a skill that carried the user somewhere, or that lasted, has ended. */
	End,
	// IN PLACE OF `Start`, 2026-12-23, for a strike that an enchantment or a node has widened. A skill with no row for it begins as always.
	/** To half a circle before the user: a level sweep from far right to far left. */
	Wide,
	/** To a whole circle: once round on the spot. */
	Round,
	/**
	 * FOR AS LONG AS A SKILL LASTS, 2026-12-23: a buff's stance, or how a charge is run. The whole clip over and over, at the speed it was made,
	 * so its last pose must be its first. It begins when `Start` is over, or at once without one, comes back when another movement of the
	 * body is over, and is let go of however the skill ends. `End` follows when nothing else moves the body then.
	 */
	Held,
	/** How the body gets into a run it then goes on with (`Held`), for a charge that is seen to run. */
	SetsOff,
	/** In place of `Start` while another skill holds the body in a stance: the same strike from the hips up, the feet where that stance set them. */
	FromAStance,
	/** In place of `Start`, 2026-12-24, for a strike that one of the user's creatures deals for them: the body only orders it. */
	ByAnother,
	/** In place of `Air` for a leap that a row makes plough the ground: it stays on its feet all the way (Shockwave Leap's skill enchantment). */
	Ploughs,
	/**
	 * FOR THE BASIC ATTACK'S `Start` WHILE THIS SKILL LASTS, 2026-12-24: rows of the skill that lasts, and not of the basic attack. Unchained Fury's
	 * wide, wild swings. Several rows are played in turn. The one begun last of those that last is asked.
	 */
	ForTheBasic,
	/**
	 * IN PLACE OF `Start` FOR A USE THAT AN ENCHANTMENT MAKES ANOTHER THING OF, 2026-12-24: a pot or a mine that is thrown and not laid at the feet, a
	 * spinning whip that is left standing. A skill with no row for it begins as always.
	 */
	Otherwise,
};

/** Which way the weapon passes in front of the body as a movement strikes. An arc of light drawn with it goes the same way. */
enum class ECataclysmBladeGoes : uint8
{
	/** No row may say this. */
	Unstated,
	/** From the user's right to the left, and upward when it rises. */
	FromTheRight,
	/** From the user's left to the right. The same line the other way round, so it comes down where the other goes up. */
	FromTheLeft,
	/** A stab, a turn, or a movement that strikes nothing. */
	NotAcross,
};

/** Whose movement it is when the skill's weapon is in the left hand. Ruled 2026-12-23: the hand that holds the weapon strikes. */
enum class ECataclysmMovementHand : uint8
{
	/** A strike, made with the hand that holds the weapon. Two weapons of one type take turns. */
	Strikes,
	/** The weapon's hand moves and strikes nothing, so it does not count as a turn. */
	Holds,
	/** The whole body, or both arms. It stays as it was made. */
	Both,
};

/** One movement of one skill. The rows are in `CataclysmSkillMovements<type>.cpp`, one file for each damage type. */
struct FCataclysmSkillMovement
{
	/** The row of `game/Data/WeaponSkills.csv`. */
	const TCHAR* SkillRow;
	ECataclysmMovementPart Part;
	/** The clip's asset path. Its strike is the marker `UCataclysmSwingConnectsNotify` in it, and no number here. */
	const TCHAR* Path;
	/** Stated for every movement of every weapon. A test compares it with the hand in the clip. */
	ECataclysmBladeGoes Goes = ECataclysmBladeGoes::Unstated;
	/** The seconds of the clip that are played, at the speed it was made. `Until` nought is to its end. */
	float From = 0.0f;
	float Until = 0.0f;
	ECataclysmMovementHand Hand = ECataclysmMovementHand::Strikes;
	/** A throw, or a stab that leaves the weapon in the enemy: the hand is empty from the clip's strike until the movement is over. */
	bool bLetsGo = false;
};

/**
 * THE MOVEMENTS A SKILL HAS OF ITS OWN, in place of the three unarmed punches every skill took in turn. The owner, 2026-12-22:
 * "I don't want a character that's standing still doing nothing but casting a kamehameha".
 *
 * ALL OR NOTHING FOR ONE SKILL, as `FCataclysmSkillVisuals`. A clip made from a bought hero pack is not in git
 * (`tools/generate_player_movements.py` makes it), so a checkout without them moves as it did before.
 *
 * A SKILL WITH ROWS AND NO `Start` MOVES NOTHING AS IT BEGINS. Ashwalk is such a one: it is an escape, so it leaves at once and
 * the body moves where it arrives.
 */
struct CATACLYSM_API FCataclysmSkillMovements
{
	/** Every row of the table. */
	static TConstArrayView<FCataclysmSkillMovement> Table();

	/** Whether this skill has movements of its own: it has rows, and each one's clip loads. */
	static bool HasOwn(FName SkillRow);

	/** The `Turn`th movement of a skill's part, counted around, or null when it has none. */
	static const FCataclysmSkillMovement* Find(FName SkillRow, ECataclysmMovementPart Part, int32 Turn);

	/** Whether a skill is of this weapon type, as `ItemBases` names it: `Demonic_Dagger_Heavy` is the `Dagger`'s. */
	static bool BelongsTo(FName SkillRow, const FString& WeaponType);

	/** The clip at a path, asked of the disk once and kept, or null. */
	static UAnimSequence* ClipAt(const TCHAR* Path);

	/** FOR TESTS ONLY. While one of these lives its rows are the table: for a part no skill has a movement for yet. */
	struct CATACLYSM_API FScopedTestRows
	{
		explicit FScopedTestRows(TArray<FCataclysmSkillMovement>&& InRows);
		~FScopedTestRows();
		TArray<FCataclysmSkillMovement> Rows;
	};
};
