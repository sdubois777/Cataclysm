// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmSingularityTestPlayer.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessFear.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "Character/CataclysmEnemyController.h"

/**
 * What the tests of the Avatar of Madness' passive tree share. The player and the creatures are the Singularity's tests': they
 * take any class' nodes. Here stands what is this tree's own: driving an enemy mad, and one enemy striking another.
 */
namespace CataclysmAvatarTest
{
	using namespace CataclysmSingularityNodeTest;

	/** Lay a madness on `Enemy` as the player's own ailment does. */
	inline bool Madden(const FSingularityPlayer& Player, AActor* Enemy, float Magnitude = 1.0f)
	{
		return UCataclysmAilments::Apply(Player.Character, Enemy, *UCataclysmAilments::KindNamed(TEXT("Madness")), Magnitude);
	}

	inline bool Frighten(const FSingularityPlayer& Player, AActor* Enemy)
	{
		return UCataclysmFear::ApplyFear(Player.Character, Enemy, 3.0f, Player.Character->GetActorLocation());
	}

	/** End its madness and its fear, and the 5 seconds in which it would refuse another. */
	inline void Calm(AActor* Enemy)
	{
		for (const FGameplayTag& Each : {UCataclysmTeams::MadnessTag(), UCataclysmFear::FearedTag(),
										 UCataclysmFear::FearImmuneTag(), UCataclysmSkillEffects::StunImmuneTag()})
		{
			UCataclysmSkillEffects::RemoveEffectsGranting(Enemy, Each);
		}
	}

	/** One step of the player's regeneration, which is the clock of what this tree does by itself. */
	inline void StepOf(const FSingularityPlayer& Player)
	{
		UCataclysmRegeneration::ApplyStep(Player.Character, UCataclysmRegeneration::StepSeconds, 100.0f);
	}

	/**
	 * Let a quarter of a second pass and make one step. The clock AND the timers, so that an effect ends when its time is over;
	 * in steps a float holds exactly, so that four of these are one second and not a little less.
	 */
	inline void QuarterSecond(const FSingularityPlayer& Player)
	{
		CataclysmTestWorld::RunClock(Player.Character->GetWorld(), 0.25f, 0.0625f);
		StepOf(Player);
	}

	/** How many seconds this madness or fear still lasts, or nought. */
	inline float SecondsLeftOf(const AActor* Enemy, const FGameplayTag& Tag)
	{
		float Most = 0.0f;
		for (const float Left : UCataclysmTargeting::AbilitySystemOf(Enemy)->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Most = FMath::Max(Most, Left);
		}
		return Most;
	}

	/** `Striker` lands one melee attack on `Struck` that deals its whole damage, 100 unless the test set another. */
	inline FCataclysmDamageResult Strikes(ACataclysmEnemyCharacter* Striker, AActor* Struck)
	{
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
		FCataclysmDamageResult Found;
		UCataclysmSkillEffects::ApplyHit(Striker, Struck, 100.0f, UCataclysmSkillShapes::TagsFromCell(SingularityMelee),
										 FCataclysmHitDelivery(), &Found);
		return Found;
	}

	/** A creature that deals 100 a blow. */
	inline ACataclysmEnemyCharacter* StrikerAt(UWorld* World, float X, float Y, int32 RarityStep = 0)
	{
		ACataclysmEnemyCharacter* Made = SingularityCreatureAt(World, X, Y, RarityStep);
		Made->SetAttackDamage(100.0f);
		return Made;
	}

	/** Turn a creature to the player: it sees in a cone and would not know of one behind it (issue #3188). */
	inline void LooksAt(const FSingularityPlayer& Player, ACataclysmEnemyCharacter* Creature)
	{
		Creature->SetActorRotation((Player.Character->GetActorLocation() - Creature->GetActorLocation()).GetSafeNormal2D().Rotation());
	}

	/** Give a creature its brain back, which `SingularityCreatureAt` takes away. Nothing ticks it: a test asks it. */
	inline ACataclysmEnemyController* BrainOf(ACataclysmEnemyCharacter* Creature)
	{
		if (!Creature->GetController())
		{
			Creature->SpawnDefaultController();
		}
		ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Creature->GetController());
		check(Brain);
		return Brain;
	}

	/** Whom it would attack now, or null. */
	inline AActor* ChoiceOf(ACataclysmEnemyCharacter* Creature) { return BrainOf(Creature)->ChooseTarget(); }

	/** What `Act` takes from this creature's health. */
	inline float TakenFrom(const ACataclysmEnemyCharacter* Creature, TFunctionRef<void()> Act)
	{
		const float Before = SingularityHealthOf(Creature);
		Act();
		return Before - SingularityHealthOf(Creature);
	}

	/** What `Act` adds to the Fervour of a player who held 50 before it. */
	inline float Gained(const FSingularityPlayer& Player, TFunctionRef<void()> Act)
	{
		Player.SetFervour(50.0f);
		Act();
		return Player.Fervour() - 50.0f;
	}

	/** A world, a level 100 player at its middle, and no evasion and no critical strikes. */
	struct FAvatarScene
	{
		explicit FAvatarScene(FAutomationTestBase& Test)
			: NeverEvaded(100.0f), NeverCritical(100.0f), World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()), Player(World)
		{
			bReady = Test.TestNotNull(TEXT("a world"), World) && Player.IsReady(Test);
		}
		~FAvatarScene()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		void Wait(float Seconds) const { World->TimeSeconds += Seconds; }

		const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded;
		const CataclysmTestWorld::FScopedCritRoll NeverCritical;
		UWorld* World;
		const FSingularityPlayer Player;
		bool bReady = false;
	};
}

/** One test of these files: its class, its name, and its body after it. */
#define CATACLYSM_AVATAR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

#endif // WITH_AUTOMATION_TESTS
