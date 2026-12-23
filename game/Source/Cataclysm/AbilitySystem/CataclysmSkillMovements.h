// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAnimSequence;

/** Which part of a skill's use a movement of the body belongs to. */
enum class ECataclysmMovementPart : uint8
{
	/** As the use begins. A strike's blow waits for this clip's marker. */
	Start,
	/** At each strike of a skill that strikes many times. Several rows are played in turn. */
	Again,
	/** As a skill that carried the user somewhere, or that lasted, has ended. */
	End,
};

/** One movement of one skill. The rows are in `CataclysmSkillMovements.cpp`. */
struct FCataclysmSkillMovement
{
	/** The row of `game/Data/WeaponSkills.csv`. */
	const TCHAR* SkillRow;
	ECataclysmMovementPart Part;
	/** The clip's asset path. Its strike is the marker `UCataclysmSwingConnectsNotify` in it, and no number here. */
	const TCHAR* Path;
	/** The seconds of the clip that are played, at the speed it was made. `Until` nought is to its end. */
	float From = 0.0f;
	float Until = 0.0f;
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

	/** The clip at a path, asked of the disk once and kept, or null. */
	static UAnimSequence* ClipAt(const TCHAR* Path);
};
