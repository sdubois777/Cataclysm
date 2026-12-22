// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmCharacterBase;
class UCataclysmAbilitySystemComponent;

/**
 * Wade In, the first option of the Ravager's 25-point capstone (`Ravager_capstone_25`): "Every second, each enemy within 4
 * metres of you takes 5% of your weapon damage for each enemy within 4 metres, up to 50%. This is damage over time, not a
 * hit." The owner's Ravager tree edit, 2026-12-21.
 *
 * TWO ROWS: the 4 metres (`MetresStat`), and the 5% (`WeaponPercentStat`), which is scaled by the enemies within the same
 * 4 metres and stops at ten of them. So the count and the cap are the stat pipeline's and not this file's.
 *
 * WHO IS NEAR IS FOUND BY THE WALK THAT COUNTS THEM, `UCataclysmTargetCandidates::HostileActorsWithinMetres`, which
 * `UCataclysmAbilitySystemComponent::WithEnemiesInReach` counts with. So the enemies that take the damage are exactly the
 * ones it is worked out from. The sphere search most skills use also finds an enemy whose middle is outside and whose edge
 * is inside; alone, such an enemy would be found and counted as none, and take nothing.
 *
 * PRICED AS GROUND A SKILL LEAVES IS, by `UCataclysmSkillEffects::DamageOverTimeWithNoTarget`: a row for damage over time
 * raises it and a row for melee attacks does not. Worked out again at every payment, where ground is priced once.
 *
 * DEMONIC DAMAGE, which the sentence does not say: a judgement of the edit, the Ravager's own type.
 */
class CATACLYSM_API FCataclysmWadeIn
{
public:
	/** How near an enemy stands to take it, in metres. Above nought means the option is held. */
	static const TCHAR* MetresStat;

	/** The per cent of the holder's weapon damage each of them takes a second. */
	static const TCHAR* WeaponPercentStat;

	/** What each enemy near `Holder` is sent now, before its own defences. Nought with none near. */
	static float DamageASecond(const UCataclysmAbilitySystemComponent* Holder);

	/**
	 * One regeneration step of `Holder`'s Wade In: its clock moves on, and once a second every enemy near takes the
	 * damage. A dead holder and one without the option pay nothing and start again from nought.
	 *
	 * @return how many enemies took damage in this step
	 */
	static int32 Step(ACataclysmCharacterBase* Holder, float StepSeconds);

	/** What the screen says of it, "Wade In: 3 within 4 m, 15% a second", or nothing for a character without it. */
	static FString DisplayLine(const UCataclysmAbilitySystemComponent* Holder);
};
