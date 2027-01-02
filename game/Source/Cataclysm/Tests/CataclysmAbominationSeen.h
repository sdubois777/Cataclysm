// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "Character/CataclysmAbominationLooks.h"

/** What the Cursed Abomination was seen to show, for the tests of its two fights. */
namespace CataclysmAbominationSeen
{
	using FAnswer = FCataclysmEnemyVisuals::FScopedTestAnswer;

	/** Every one of its effects of this name that was asked for while this answer lived. */
	inline TArray<FCataclysmEnemyVisuals::FAsked> Of(const FAnswer& Answer, const TCHAR* What)
	{
		return Answer.Asked.FilterByPredicate([What](const FCataclysmEnemyVisuals::FAsked& One)
			{ return One.Owner == FName(FCataclysmAbominationLooks::Owner) && One.Attack == FName(What); });
	}
}
