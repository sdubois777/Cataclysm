// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;

/**
 * What an attack in progress keeps: on its skill how many enemies it struck together and what it bought, and on the
 * character what conditions and events ask about it. Issue #3032.
 *
 * PUT ASIDE BETWEEN TWO FRAMES of an attack that takes several (`UCataclysmSkillTemplate::TakeAttack`), so that an attack of
 * another skill in between neither reads it nor clears it. The default is no attack in progress.
 */
struct FCataclysmAttackInHand
{
	int32 StruckTogether = -1;
	float IncreasedDamageBought = 0.0f;
	bool bBeganAtFullFervour = false;
	bool bFirstHitPending = false;
	bool bBitePaid = false;
};

/**
 * One attack's blows, priced and counted once and dealt in one go or a few at a time. Issue #3032. See
 * `UCataclysmSkillTemplate::BeginTheBlows`, `StrikeNext` and `FinishTheBlows`.
 */
struct FCataclysmBlowsInHand
{
	/** Everybody the attack strikes, in the order they are struck, and the next of them. */
	TArray<TWeakObjectPtr<AActor>> Struck;
	int32 Next = 0;

	float Percent = 0.0f;
	FCataclysmHitDelivery Delivery;
	bool bBeganAttack = false;

	/** A frame has passed since the attack began, so one that has died or gone since is left out. */
	bool bFramesPassed = false;

	/** What the blows so far came to, for what is paid once for the attack. */
	float Total = 0.0f;
	bool bAnyLanded = false;
	int32 EnemiesHitForFervour = 0;
	TArray<TWeakObjectPtr<AActor>> Pinned;

	int32 Left() const { return Struck.Num() - Next; }

	/** Everybody the attack strikes who is still in memory, dead or not. */
	TArray<AActor*> Together() const
	{
		TArray<AActor*> All;
		All.Reserve(Struck.Num());
		for (const TWeakObjectPtr<AActor>& Each : Struck)
		{
			if (AActor* const One = Each.Get(/*bEvenIfPendingKill=*/true))
			{
				All.Add(One);
			}
		}
		return All;
	}
};

/** One beat of an aura, whose blows may take several frames. Issue #3032. See `UCataclysmAuraSkill::StrikeOfTheBeat`. */
struct FCataclysmAuraBeat
{
	/** The player's own ring, or a follower's under Hive Mind: one attack each. */
	struct FRing
	{
		TArray<TWeakObjectPtr<AActor>> Inside;
		bool bFollowers = false;
		bool bBegun = false;
		FCataclysmBlowsInHand Blows;
		FCataclysmAttackInHand Attack;
	};
	TArray<FRing> Rings;
	int32 Ring = 0;

	/** Every enemy inside any ring once, and the last ring that strikes it, after whose blow the row's effects are laid. */
	TArray<TWeakObjectPtr<AActor>> Inside;
	TMap<TWeakObjectPtr<AActor>, int32> LastRingOf;

	float Percent = 0.0f;
	int32 UseNumber = 0;
	double BeganAt = 0.0;
	bool bInOneGo = false;
	bool bWasHeld = false;
	bool bByItsClock = false;

	int32 BlowsLeft() const
	{
		int32 Left = 0;
		for (int32 Each = Ring; Each < Rings.Num(); ++Each)
		{
			Left += Rings[Each].bBegun ? Rings[Each].Blows.Left() : Rings[Each].Inside.Num();
		}
		return Left;
	}
};
