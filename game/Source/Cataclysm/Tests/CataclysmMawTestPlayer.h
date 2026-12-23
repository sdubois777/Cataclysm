// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEating.h"
#include "Components/BoxComponent.h"
#include "Tests/CataclysmSingularityTestPlayer.h"

/** The player and the prey of the tests of The Maw's tree: the Singularity's test player, and creatures left nearly dead. */
namespace CataclysmMawTestPlayer
{
	using namespace CataclysmSingularityNodeTest;

	inline const TCHAR* const MawFervour = TEXT("TheMaw_basic_spine_000");

	/** A creature two metres in front of the player with this share of its health left. A hit takes about 0.03% of it. */
	inline ACataclysmEnemyCharacter* MawPrey(UWorld* World, float HealthPercent, int32 Rung = 0, float Metres = 2.0f)
	{
		ACataclysmEnemyCharacter* Made = SingularityCreatureAt(World, Metres, 0.0f, Rung);
		Made->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 1000.0f * HealthPercent);
		return Made;
	}

	/** Whether one hit on such a creature eats it. The creature is taken away again. NO TIME PASSES. */
	inline bool MawEats(FAutomationTestBase& Test, UWorld* World, const FSingularityPlayer& Player, float HealthPercent, int32 Rung = 0,
				 float Metres = 2.0f)
	{
		ACataclysmEnemyCharacter* Prey = MawPrey(World, HealthPercent, Rung, Metres);
		Player.System->Eating.LastEatenAtSeconds = -1.0f;
		const FCataclysmDamageResult Landed = Player.Hit(Prey, SingularityMelee);
		Test.TestTrue(TEXT("set-up: the hit lands"), Landed.DealtToHealth > 0.0f);
		const bool bEaten = UCataclysmEating::SecondsSinceEaten(Player.System) == 0.0f;
		const bool bDead = UCataclysmSkillEffects::IsDead(Prey);
		Test.TestTrue(TEXT("what is eaten is dead"), bDead || !bEaten);
		Prey->Destroy();
		return bEaten;
	}

	/** A wall two metres square and six tall, centred there: nobody sees through it. */
	inline AActor* MawWallAt(UWorld* World, float X, float Y)
	{
		AActor* Wall = World->SpawnActor<AActor>(SingularityAreaPlace(X, Y), FRotator::ZeroRotator);
		check(Wall);
		UBoxComponent* Body = NewObject<UBoxComponent>(Wall);
		Body->InitBoxExtent(FVector(100.0f, 100.0f, 300.0f));
		Body->SetCollisionProfileName(FName(TEXT("BlockAll")));
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocation(SingularityAreaPlace(X, Y));
		return Wall;
	}

	/** The curse the player carries while this stands: all its own damage falls by the 20% of the effect's row. */
	struct FMawWithered
	{
		explicit FMawWithered(const FSingularityPlayer& Player)
			: System(Player.System), Tag(UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch")))
		{
			System->AddLooseGameplayTag(Tag);
		}
		~FMawWithered() { System->RemoveLooseGameplayTag(Tag); }

		UCataclysmAbilitySystemComponent* System;
		FGameplayTag Tag;
	};

	inline float MawLimit(const FSingularityPlayer& Player) { return UCataclysmEating::LimitPercent(Player.System, nullptr); }
}

#define CATACLYSM_MAW_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** A world, a player in it, and the end of the test when either is missing. */
#define CATACLYSM_MAW_PLAYER() \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(false); }; \
	const FSingularityPlayer Player(World); \
	if (!Player.IsReady(*this)) \
	{ \
		return false; \
	}

#endif // WITH_AUTOMATION_TESTS
