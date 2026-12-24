// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmHeldMovements.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCharacterBase.h"

bool FCataclysmHeldMovements::Show(const ACataclysmCharacterBase& Creature, UAnimSequence* StandsWith, bool bOnceStillPlays,
								   FBegins Begins)
{
	if (!UCataclysmSkillEffects::IsKnockedDown(&Creature))
	{
		if (!UCataclysmSkillEffects::IsStunned(&Creature))
		{
			Now = EHeld::Not;
			return false;
		}
		if (Now != EHeld::Stunned)
		{
			Now = EHeld::Stunned;
			Begins(Stun, Stunned);
		}
		return true;
	}

	float Left = 0.0f;
	if (const UAbilitySystemComponent* const Its = Creature.GetAbilitySystemComponent())
	{
		for (const float Each : Its->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
				 FGameplayTagContainer(UCataclysmSkillEffects::KnockedDownTag()))))
		{
			Left = FMath::Max(Left, Each);
		}
	}
	const float GettingUp = GetUp ? GetUp->GetPlayLength() : 0.0f;
	if (Now == EHeld::Not || Now == EHeld::Stunned || (Now == EHeld::GetsUp && Left > GettingUp + 0.1f))
	{
		// AND ONCE MORE IF IT IS KEPT DOWN while it gets up.
		Now = EHeld::Down;
		Begins(Fall, Down);
	}
	else if (Now == EHeld::Down && !bOnceStillPlays && Left > 0.0f && Left <= GettingUp)
	{
		Now = EHeld::GetsUp;
		Begins(GetUp, StandsWith);
	}
	return true;
}
