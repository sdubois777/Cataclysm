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
			Begins(Stun, Stunned, 0.0f);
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
	const float Falling = Fall ? Fall->GetPlayLength() : 0.0f;
	if (Now == EHeld::Not || Now == EHeld::Stunned || (Now == EHeld::GetsUp && Left > WasLeft + 0.01f))
	{
		// AND ONCE MORE IF IT IS KNOCKED DOWN AGAIN while it gets up. ITS SHARE OF A TIME TOO SHORT FOR BOTH.
		Now = EHeld::Down;
		Begins(Fall, Down, Falling * FMath::Min(1.0f, Left / FMath::Max(Falling + GettingUp, UE_KINDA_SMALL_NUMBER)));
	}
	else if (Now == EHeld::Down && !bOnceStillPlays && Left > 0.0f && Left <= GettingUp)
	{
		// ALL THAT IS LEFT and no more, so that it stands when it may act again.
		Now = EHeld::GetsUp;
		Begins(GetUp, StandsWith, Left);
	}
	WasLeft = Left;
	return true;
}
