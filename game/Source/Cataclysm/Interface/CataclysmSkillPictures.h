// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FCataclysmWeaponSkill;

/**
 * WHERE A SKILL'S PICTURE LIES: the picture the skill bar and the skills page show for it. 2026-12-24.
 *
 * NO LIST SAYS WHICH PICTURE BELONGS TO WHICH SKILL. The asset's name is made of the skill's damage type, weapon type and
 * name, as `game/Data/WeaponSkills.csv` has them, so a skill that gets a picture needs no line of code and no row.
 * `tools/skill_pictures.py` names the files by the same rule; `tools/tests/test_skill_pictures.py` compares the two and
 * names every skill of the four finished Cataclysms without a picture and every picture without a skill.
 */
struct CATACLYSM_API FCataclysmSkillPictures
{
	/** "T_Skill_Demonic_Axe_ButchersHeat": letters and figures only, because an asset's name may hold nothing else. */
	static FString NameFor(const FString& DamageType, const FString& WeaponType, const FString& Skill);

	/** "T_Basic_Axe": a basic attack is its weapon's and the same for every damage type. */
	static FString NameForBasicAttack(const FString& WeaponType);

	/** The picture of a skill or of a basic attack, or nothing when there is none: such a skill shows its name alone. */
	static FString PathFor(const FCataclysmWeaponSkill& Skill);

	/** The picture of the skill a row of the table of skills describes, looked up once for each row. */
	static FString PathForRow(FName Row);
};
