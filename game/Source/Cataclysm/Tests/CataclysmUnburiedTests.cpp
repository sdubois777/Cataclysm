// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/CataclysmSixCreaturesFixture.h"

/** Death's swarm, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmUnburiedTest
{
	using FUnburied = ACataclysmUnburiedCharacter;
	using EIs = FUnburied::EIs;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::Takes;

	/** Whether the player's search finds it where it stands. */
	bool IsFound(const FNexusFight& Fight, FUnburied* One)
	{
		return UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, One->GetActorLocation(), 100.0f).Contains(One);
	}

	/** What twenty floors of a Death dungeon hold. */
	TMap<ECataclysmDungeonCreature, int32> WhatDeathFloorsHold()
	{
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::Death;
		TMap<ECataclysmDungeonCreature, int32> Held;
		for (int32 Seed = 11; Seed < 31; ++Seed)
		{
			const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
			if (Plan.IsBuilt())
			{
				for (const FCataclysmEnemyPlacement& Enemy : FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies)
				{
					++Held.FindOrAdd(Enemy.Creature);
				}
			}
		}
		return Held;
	}
}

#define CATACLYSM_UNBURIED_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedComesUpTest, "Cataclysm.Unburied.ItIsNowhereForASecondAndThenBurstsOutBesideThePlayer")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	TestTrue(TEXT("**it is a heap**"), One->WhatItIs() == EIs::Heap && One->HeapMesh->IsVisible());
	TestTrue(TEXT("**which can be struck**"), IsFound(Fight, One) && Takes(Fight, One) > 1.0f);

	const FVector Was = One->GetActorLocation();
	const float Early = LostTo(Fight, [&]
	{
		One->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
		TestTrue(TEXT("set-up: it is deep"), One->WhatItIs() == EIs::Deep && One->IsNowhere());
		TestEqual(TEXT("**its circle is marked**"), One->OwnMarkers.Num(), 1);
		const double Beside = FVector::Dist2D(One->ComesUpAt, Middle);
		TestTrue(FString::Printf(TEXT("**beside the player: %.0f cm**"), Beside), FMath::IsNearlyEqual(Beside, 125.0, 2.0));
		TestTrue(TEXT("**on the side it came from**"), FVector::DotProduct(One->ComesUpAt - Middle, Was - Middle) > 0.0);
		TestTrue(TEXT("it is not drawn"), One->IsHidden());
		TestFalse(TEXT("**and nothing finds it**"), IsFound(Fight, One));
		Fight.Pass(One, 0.9f);
	});
	TestEqual(TEXT("**in its warning it strikes nobody**"), Early, 0.0f);
	TestFalse(TEXT("**in the last quarter of it it is seen to climb out**"), One->IsHidden());
	TestTrue(TEXT("beside the player"), FVector::Dist2D(One->GetActorLocation(), One->ComesUpAt) < 60.0);
	TestFalse(TEXT("**and still nothing finds it**"), IsFound(Fight, One));

	const float Lost = LostTo(Fight, [&] { One->UseEnemyAbility(FUnburied::ComesUpAbility, Fight.Player, Middle); });
	TestTrue(TEXT("**who stays is struck**"), Lost > 1.0f);
	TestEqual(TEXT("once"), One->LastBurstCaught, 1);
	TestTrue(TEXT("**it is up, and can be struck**"), One->WhatItIs() == EIs::Up && IsFound(Fight, One) && !One->IsNowhere());
	TestFalse(TEXT("the heap is gone"), One->HeapMesh->IsVisible());
	TestEqual(TEXT("and its circle"), One->OwnMarkers.Num(), 0);
	TestTrue(TEXT("for half a second it does nothing else"), One->IsChannellingItsOwnAttack());
	Fight.Pass(One, 0.6f);
	TestFalse(TEXT("and then it may"), One->IsChannellingItsOwnAttack());
	TestTrue(TEXT("**on its arms it crawls**"),
			 FMath::IsNearlyEqual(One->GetCharacterMovement()->MaxWalkSpeed, FUnburied::CrawlSpeedCmPerSecond, 1.0f));

	// ANOTHER, AND A PLAYER WHO WALKS: out of the circle on its far side, the body's own half metre and a step more.
	FUnburied* Other = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	if (!Other)
	{
		return false;
	}
	One->Destroy();
	Fight.PutThePlayer(0.0, 0.0);
	Other->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	Fight.PutThePlayer(0.0, 130.0);
	Fight.Pass(Other, 0.95f);
	TestEqual(TEXT("**who has walked out is not struck**"),
			  LostTo(Fight, [&] { Other->UseEnemyAbility(FUnburied::ComesUpAbility, Fight.Player, Middle); }), 0.0f);
	TestEqual(TEXT("CONTROL: it did burst out"), Other->LastBurstCaught, 0);
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedStoppedTest, "Cataclysm.Unburied.StunnedOrPulledItComesUpWhereItIsWithoutItsBlow")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	Fight.PutThePlayer(0.0, 0.0);
	FUnburied* Stunned = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	FUnburied* Pulled = StandOne<FUnburied>(*this, Fight, 90.0, 900.0, /*bWithItsBrain=*/false);
	FUnburied* Below = StandOne<FUnburied>(*this, Fight, 270.0, 400.0, /*bWithItsBrain=*/false);
	FUnburied* Alone = StandOne<FUnburied>(*this, Fight, 0.0, 400.0, /*bWithItsBrain=*/false);
	if (!Stunned || !Pulled || !Below || !Alone)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	const FVector Was = Stunned->GetActorLocation();
	TestTrue(TEXT("set-up: it is stunned"),
			 UCataclysmSkillEffects::ApplyStun(Fight.Player, Stunned, 1.0f, 100.0f, /*bStunIsDesigned=*/true));
	Fight.Pass(Stunned, 0.1f);
	TestTrue(TEXT("**a heap that is stunned comes up**"), Stunned->WhatItIs() == EIs::Up);
	TestTrue(TEXT("**where it is**"), FVector::Dist2D(Stunned->GetActorLocation(), Was) < 10.0);

	TestTrue(TEXT("set-up: it is pulled"), UCataclysmSkillEffects::ApplyPull(Fight.Player, Pulled, 200.0f));
	Fight.Pass(Pulled, 0.1f);
	TestTrue(TEXT("**and one that is pulled**"), Pulled->WhatItIs() == EIs::Up);

	// IN THE SECOND OF ITS CIRCLE, by what was on it before.
	const float Lost = LostTo(Fight, [&]
	{
		Below->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
		Fight.Pass(Below, 0.3f);
		TestTrue(TEXT("set-up: it is deep"), Below->WhatItIs() == EIs::Deep);
		Below->NoteDisplaced();
		Fight.Pass(Below, 0.1f);
		TestTrue(TEXT("**one that is dragged while it is deep comes up**"), Below->WhatItIs() == EIs::Up && !Below->IsNowhere());
		TestEqual(TEXT("its circle is gone"), Below->OwnMarkers.Num(), 0);
		Below->UseEnemyAbility(FUnburied::ComesUpAbility, Fight.Player, Middle);
	});
	TestEqual(TEXT("**and strikes nobody**"), Lost, 0.0f);
	TestEqual(TEXT("it never burst out"), Below->LastBurstCaught, -1);

	// AND ONE WHOSE BRAIN GIVES THE ATTACK UP IS NOT LEFT DOWN THERE.
	Alone->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	Fight.Pass(Alone, 1.3f);
	TestTrue(TEXT("CONTROL: a little late it still waits"), Alone->WhatItIs() == EIs::Deep);
	Fight.Pass(Alone, 0.5f);
	TestTrue(TEXT("**with no order for its blow it comes up by itself**"), Alone->WhatItIs() == EIs::Up && !Alone->IsNowhere());
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedThreeTest, "Cataclysm.Unburied.AtMostThreeComeUpAtOnceAndEachOnASideOfItsOwn")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	TArray<FUnburied*> Group;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (FUnburied* One = StandOne<FUnburied>(*this, Fight, 150.0 + Index * 8.0, 600.0, /*bWithItsBrain=*/true))
		{
			Group.Add(One);
		}
	}
	if (!TestEqual(TEXT("set-up: eight of them, all on one side"), Group.Num(), 8))
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	const FVector Stays = Fight.Player->GetActorLocation();
	int32 Most = 0;
	double Nearest = TNumericLimits<double>::Max();
	TSet<FUnburied*> CameUp;
	Fight.Pass(nullptr, 6.0f, [&]
	{
		Fight.Player->SetActorLocation(Stays);
		TArray<FVector> Places;
		for (FUnburied* One : Group)
		{
			One->Tick(0.05f);
			if (One->WhatItIs() == EIs::Deep)
			{
				for (const FVector& Place : Places)
				{
					Nearest = FMath::Min(Nearest, FVector::Dist2D(Place, One->ComesUpAt));
				}
				Places.Add(One->ComesUpAt);
			}
			if (One->LastBurstCaught >= 0)
			{
				CameUp.Add(One);
			}
		}
		Most = FMath::Max(Most, Places.Num());
	});
	TestEqual(TEXT("**three at once and never more**"), Most, FUnburied::MostAtOnce);
	TestTrue(FString::Printf(TEXT("**no two on one place: %.0f cm**"), Nearest), Nearest >= FUnburied::ApartCm - 1.0);
	TestEqual(TEXT("**and in the end every one has come up**"), CameUp.Num(), 8);
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedGoesUnderTest, "Cataclysm.Unburied.ItGoesUnderAgainWhenNobodyIsWithinFourMetres")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, 300.0, /*bWithItsBrain=*/true);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	FVector Stays = Fight.Player->GetActorLocation();
	for (int32 Steps = 0; Steps < 60 && One->LastBurstCaught < 0; ++Steps)
	{
		Fight.Pass(One, 0.05f, [&] { Fight.Player->SetActorLocation(Stays); });
	}
	if (!TestTrue(TEXT("set-up: its brain brought it up"), One->WhatItIs() == EIs::Up))
	{
		return false;
	}
	bool bWent = false;
	const float Clawed = LostTo(Fight, [&]
	{
		Fight.Pass(One, 3.0f, [&] { Fight.Player->SetActorLocation(Stays); bWent |= One->WhatItIs() != EIs::Up; });
	});
	TestFalse(TEXT("**beside somebody it stays up**"), bWent);
	TestTrue(TEXT("**and claws**"), Clawed > 1.0f);

	Stays = One->GetActorLocation() + FVector(700.0, 0.0, 0.0);
	Fight.Player->SetActorLocation(Stays);
	Fight.Pass(One, 0.3f, [&] { Fight.Player->SetActorLocation(Stays); });
	TestTrue(TEXT("**7 m from them it does not go under at once**"), One->WhatItIs() == EIs::Up);
	Fight.Pass(One, 0.6f, [&] { Fight.Player->SetActorLocation(Stays); });
	TestTrue(TEXT("**but half a second later**"), One->WhatItIs() != EIs::Up);
	One->RefreshWalkSpeed();
	TestTrue(TEXT("and it runs again"),
			 FMath::IsNearlyEqual(One->GetCharacterMovement()->MaxWalkSpeed, FUnburied::DesignedWalkSpeedCmPerSecond, 1.0f));
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedMinionTest, "Cataclysm.Unburied.AMinionOrderedOntoOneThatIsDeepLooksForAnother")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* Marked = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	FUnburied* Other = StandOne<FUnburied>(*this, Fight, 90.0, 300.0, /*bWithItsBrain=*/false);
	if (!Marked || !Other)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Fight.Player, Fight.Room.At(135.0, 100.0, 60.0), /*Lifetime=*/60.0f, /*bBurns=*/false);
	const ACataclysmEnemyController* Brain = Imp ? Cast<ACataclysmEnemyController>(Imp->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a minion with its brain"), Brain))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the mark lands"), UCataclysmSkillEffects::ApplyNamedEffect(
		Fight.Player, Marked, UCataclysmCommand::QuarryTag(), /*DurationSeconds=*/60.0f, /*Magnitude=*/0.0f, NAME_None));
	TestTrue(TEXT("CONTROL: a heap is gone after"), Brain->ChooseTarget() == Marked);
	Marked->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	TestTrue(TEXT("set-up: it is deep, and the order still stands"),
			 Marked->IsNowhere() && UCataclysmCommand::OrderedTargetFor(Imp) == Marked);
	TestTrue(TEXT("**while it is deep the minion takes the other**"), Brain->ChooseTarget() == Other);
	Marked->UseEnemyAbility(FUnburied::ComesUpAbility, Fight.Player, FVector::ZeroVector);
	TestTrue(TEXT("**and once it is up the order holds again**"), Brain->ChooseTarget() == Marked);
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedSwitchTest, "Cataclysm.Unburied.NoneIsOnAFloorWhileItsSwitchIsOff")
{
	using namespace CataclysmUnburiedTest;
	using ECreature = ECataclysmDungeonCreature;
	TestFalse(TEXT("**it waits for its body**"), FCataclysmFloorPopulator::bTheUnburiedIsPlaced);
	const TMap<ECreature, int32> Now = WhatDeathFloorsHold();
	TestFalse(TEXT("**no Unburied**"), Now.Contains(ECreature::Unburied));
	TestTrue(TEXT("CONTROL: the floors hold Imps"), Now.Contains(ECreature::Imp));
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bTheUnburiedIsPlaced, true);
		TMap<ECreature, int32> Held = WhatDeathFloorsHold();
		TestTrue(TEXT("**switched on they take the Imps' place**"), Held.Contains(ECreature::Unburied) && !Held.Contains(ECreature::Imp));
		int32 Swarm = 0;
		Held.RemoveAndCopyValue(ECreature::Unburied, Swarm);
		Held.Add(ECreature::Imp, Swarm);
		TestTrue(TEXT("as many as there were, and nobody else's"), Held.OrderIndependentCompareEqual(Now));
	}
	TestTrue(TEXT("it has its class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::Unburied) == ACataclysmUnburiedCharacter::StaticClass());
	TestNotNull(TEXT("and its coming up a clip"), FCataclysmVoidBodies::Unburied().ClipOf(TEXT("Comes Up")));
	return true;
}

#undef CATACLYSM_UNBURIED_TEST

#endif // WITH_AUTOMATION_TESTS
