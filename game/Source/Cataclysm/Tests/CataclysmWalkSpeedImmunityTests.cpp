// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AN IMMUNITY TO SLOWS TAKES AWAY ONLY WHAT MAKES A CREATURE SLOWER, AND EVERY RAISE STAYS. Issue #3032, ruled by the
 * coordinating session on 2026-12-23. Every factor of `ACataclysmEnemyCharacter::WalkSpeedMultiplierWithSlows`:
 *
 *   `CommanderMultiplier`                          raises
 *   `DrumsOfWarMultiplier`                         raises. An immunity dropped it until this change
 *   `WraithMultiplier`                             raises. 1 while the creature walks at a commander's pace
 *   the auras' `MovementRaised`                    raises
 *   `CrippleMultiplier`                            slows
 *   `GroundDownMultiplier`                         slows. Ground Down, and the slow of both speeds (Siphon)
 *   `AilmentSlowMultiplier`                        slows
 *   `AilmentWalkMultiplier`                        slows
 *   the auras' `MovementReduced`                   slows
 *
 * The two ailment factors are 1 in these tests: only another character's ailment riders move them.
 */
namespace CataclysmWalkSpeedImmunityTest
{
	template <typename TCreature>
	TCreature* WalkSpeedCreature(UWorld* World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<TCreature>(TCreature::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	void SetWalkSpeedTag(UCataclysmAbilitySystemComponent* System, const TCHAR* Name, bool bOn)
	{
		System->SetLooseGameplayTagCount(UCataclysmSkillShapes::StatusTagFor(Name), bOn ? 1 : 0);
	}

	/** The formula as it stood before this change, factor for factor. */
	float WalkSpeedBefore(const ACataclysmEnemyCharacter* Creature, const UCataclysmAbilitySystemComponent* System)
	{
		const float Raised = 1.0f + System->AuraSharePercentNow(ECataclysmAuraShareKind::MovementRaised) / 100.0f;
		const float Wraith = Creature->bWalkSpeedFollowsACommander ? 1.0f : Creature->WraithMultiplier();
		if (UCataclysmSkillTemplate::IsImmuneTo(Creature, TEXT("Slow")))
		{
			return Creature->CommanderMultiplier() * Wraith * Raised;
		}
		const float Reduced =
			1.0f - FMath::Clamp(System->AuraSharePercentNow(ECataclysmAuraShareKind::MovementReduced), 0.0f, 99.0f) / 100.0f;
		return Creature->CommanderMultiplier() * Creature->DrumsOfWarMultiplier() * Creature->CrippleMultiplier() * Wraith
			* Creature->GroundDownMultiplier() * Creature->AilmentSlowMultiplier() * Creature->AilmentWalkMultiplier()
			* Reduced * Raised;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWalkSpeedEveryCombinationTest,
	"Cataclysm.WalkSpeedImmunity.EveryCombinationIsAsBeforeExceptDrumsOfWarOnACreatureImmuneToSlows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWalkSpeedEveryCombinationTest::RunTest(const FString&)
{
	using namespace CataclysmWalkSpeedImmunityTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* Creature = WalkSpeedCreature<ACataclysmEnemyCharacter>(World);
	UCataclysmAbilitySystemComponent* System =
		Creature ? Cast<UCataclysmAbilitySystemComponent>(Creature->GetAbilitySystemComponent()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a creature with an ability system"), System))
	{
		return false;
	}

	// NINE THINGS, EACH ON OR OFF: 512 combinations. The slow of both speeds has no way off but time, so it is the
	// highest bit: the first 256 are without it.
	enum : int32
	{
		Immune = 1, Commander = 2, Drums = 4, Wraith = 8, Commanded = 16, Crippled = 32, AuraRaises = 64, AuraSlows = 128,
		BothSpeedsSlowed = 256, Combinations = 512
	};
	constexpr float Long = 1000.0f;
	int32 Changed = 0;
	int32 Wrong = 0;
	int32 Slower = 0;
	for (int32 Which = 0; Which < Combinations; ++Which)
	{
		System->RevokeImmunitiesFrom(World);
		if (Which & Immune)
		{
			System->GrantImmunity(TEXT("Slow"), World, Long);
		}
		SetWalkSpeedTag(System, TEXT("Commander"), (Which & Commander) != 0);
		SetWalkSpeedTag(System, TEXT("Drums of War"), (Which & Drums) != 0);
		SetWalkSpeedTag(System, TEXT("Cripple"), (Which & Crippled) != 0);
		Creature->bIsVengefulWraith = (Which & Wraith) != 0;
		Creature->bWalkSpeedFollowsACommander = (Which & Commanded) != 0;
		System->AuraShares.Reset();
		if (Which & AuraRaises)
		{
			System->HoldAuraShare(ECataclysmAuraShareKind::MovementRaised, World, 30.0f, Long);
		}
		if (Which & AuraSlows)
		{
			System->HoldAuraShare(ECataclysmAuraShareKind::MovementReduced, World, 40.0f, Long);
		}
		if (Which == BothSpeedsSlowed)
		{
			Creature->NoteBothSpeedsSlowed(20.0f, World->GetTimeSeconds() + Long);
		}

		const float Before = WalkSpeedBefore(Creature, System);
		const float Now = Creature->WalkSpeedMultiplierWithSlows();
		const bool bTheCorrection = (Which & Immune) && (Which & Drums);
		const float Expected = bTheCorrection ? Before * 1.5f : Before;
		Changed += FMath::IsNearlyEqual(Now, Before, 0.0001f) ? 0 : 1;
		Slower += Before < 0.999f ? 1 : 0;
		if (!FMath::IsNearlyEqual(Now, Expected, 0.0001f))
		{
			++Wrong;
			AddError(FString::Printf(TEXT("combination %d walks at %.4f and not %.4f"), Which, Now, Expected));
		}
	}
	TestEqual(TEXT("**every combination is as expected**"), Wrong, 0);
	TestEqual(TEXT("**only the 128 with both the immunity and Drums of War changed**"), Changed, 128);
	TestTrue(TEXT("CONTROL: some combinations are slowed"), Slower > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWalkSpeedDrumsWhileImmuneTest,
	"Cataclysm.WalkSpeedImmunity.ACreatureImmuneToSlowsKeepsDrumsOfWarSlowedOrNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWalkSpeedDrumsWhileImmuneTest::RunTest(const FString&)
{
	using namespace CataclysmWalkSpeedImmunityTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmImpCharacter* Imp = WalkSpeedCreature<ACataclysmImpCharacter>(World);
	UCataclysmAbilitySystemComponent* System =
		Imp ? Cast<UCataclysmAbilitySystemComponent>(Imp->GetAbilitySystemComponent()) : nullptr;
	if (!TestNotNull(TEXT("set-up: an Imp with an ability system"), System))
	{
		return false;
	}
	const auto Walks = [Imp]
	{
		Imp->RefreshWalkSpeed();
		return Imp->GetCharacterMovement()->MaxWalkSpeed;
	};
	const float Plain = Walks();
	TestTrue(TEXT("set-up: it walks"), Plain > 0.0f);

	SetWalkSpeedTag(System, TEXT("Drums of War"), true);
	TestEqual(TEXT("CONTROL: with Drums of War it walks half again as fast"), Walks(), Plain * 1.5f, 0.1f);
	SetWalkSpeedTag(System, TEXT("Cripple"), true);
	TestTrue(TEXT("CONTROL: and slower than that while crippled"), Walks() < Plain * 1.49f);

	System->GrantImmunity(TEXT("Slow"), World, 1000.0f);
	TestEqual(TEXT("**immune and crippled, it walks at 1.5 times its speed**"), Walks(), Plain * 1.5f, 0.1f);
	SetWalkSpeedTag(System, TEXT("Cripple"), false);
	TestEqual(TEXT("**immune and not slowed, the same**"), Walks(), Plain * 1.5f, 0.1f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
