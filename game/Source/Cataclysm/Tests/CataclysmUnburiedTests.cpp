// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/CataclysmSixCreaturesFixture.h"
#include "Tests/CataclysmTestSkip.h"

/** Death's swarm, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmUnburiedTest
{
	using FUnburied = ACataclysmUnburiedCharacter;
	using EIs = FUnburied::EIs;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::Takes;
	using CataclysmSixCreaturesTest::WhatFloorsHold;

	/** Whether the player's search finds it where it stands. */
	bool IsFound(const FNexusFight& Fight, FUnburied* One)
	{
		return UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, One->GetActorLocation(), 100.0f).Contains(One);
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
	TestTrue(TEXT("**and its crawl plays as fast as it was made for**"), One->DesignedJogSpeedCmPerSecond() == FUnburied::CrawlSpeedCmPerSecond);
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
	FUnburied* Feared = StandOne<FUnburied>(*this, Fight, 45.0, 400.0, /*bWithItsBrain=*/false);
	if (!Stunned || !Pulled || !Below || !Alone || !Feared)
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

	Feared->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	Fight.Pass(Feared, 0.3f);
	const FVector WentIn = Feared->GetActorLocation();
	TestTrue(TEXT("set-up: it is deep"), Feared->WhatItIs() == EIs::Deep);
	Feared->FleeFrom(Middle, Fight.Room.World->GetTimeSeconds() + 2.0f);
	Fight.Pass(Feared, 0.1f);
	TestTrue(TEXT("**and one that is frightened comes up where it is**"), Feared->WhatItIs() == EIs::Up && !Feared->IsNowhere()
			 && FVector::Dist2D(Feared->GetActorLocation(), WentIn) < 10.0);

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
	// ALL ON ONE SIDE AND OUT OF REACH OF THEIR CLAWS; then all round the player and within it, where those who wait stand in play.
	for (const bool bClose : {false, true})
	{
		FNexusFight Fight(*this);
		TArray<FUnburied*> Group;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			if (FUnburied* One = StandOne<FUnburied>(*this, Fight, 150.0 + Index * (bClose ? 45.0 : 8.0), bClose ? 115.0 : 450.0,
													 /*bWithItsBrain=*/true))
			{
				Group.Add(One);
			}
		}
		if (!TestEqual(TEXT("set-up: eight of them"), Group.Num(), 8))
		{
			return false;
		}
		Fight.PutThePlayer(0.0, 0.0);
		const FVector Stays = Fight.Player->GetActorLocation();
		int32 Most = 0;
		double Nearest = TNumericLimits<double>::Max();
		TSet<FUnburied*> CameUp;
		TMap<FUnburied*, double> WentDownAt;
		int32 StruckAtNothing = 0;
		Fight.Pass(nullptr, 6.0f, [&]
		{
			Fight.Player->SetActorLocation(Stays);
			TArray<FVector> Places;
			for (FUnburied* One : Group)
			{
				One->Tick(0.05f);
				const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(One->GetController());
				StruckAtNothing += One->LastBurstCaught < 0 && Brain && Brain->AttacksOrdered > 0 ? 1 : 0;
				if (One->WhatItIs() == EIs::Deep)
				{
					if (!WentDownAt.Contains(One))
					{
						WentDownAt.Add(One, Fight.Room.World->GetTimeSeconds());
					}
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
		TestEqual(TEXT("**one that waits orders no blow of the claws it has not**"), StruckAtNothing, 0);
		TArray<double> When;
		WentDownAt.GenerateValueArray(When);
		When.Sort();
		for (int32 Which = FUnburied::MostAtOnce; Which < When.Num(); ++Which)
		{
			// A SECOND FOR THE ONE BEFORE, and a thought each: the brain that lands its blow and the brain that sees the place free.
			const double Waited = When[Which] - When[Which - FUnburied::MostAtOnce];
			TestTrue(FString::Printf(TEXT("**a place is taken as soon as it is free: %.2f s**"), Waited),
					 Waited <= FUnburied::ComesUpWindUpSeconds + 2.0 * ACataclysmEnemyController::ThinkIntervalSeconds + 0.11);
		}
	}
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
	// A METRE FROM IT, in its claws' reach: in a test it does not walk.
	Fight.PutThePlayer(180.0, 200.0);
	Stays = Fight.Player->GetActorLocation();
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

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedEchoTest, "Cataclysm.Unburied.AnEchoWhoseLastAttackWasAClawBurstsOut")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, 120.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	TestEqual(TEXT("CONTROL: a heap that is no echo does nothing"), LostTo(Fight, [&] { One->AttackTarget(Fight.Player); }), 0.0f);
	One->bIsAnEchoOfThePast = true;
	TestTrue(TEXT("**an echo strikes**"), LostTo(Fight, [&] { One->AttackTarget(Fight.Player); }) > 1.0f);
	TestTrue(TEXT("and is seen as a body"), One->WhatItIs() == EIs::Up);
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedOrderedTest, "Cataclysm.Unburied.OrderedOntoSomebodyFarAwayItBurstsOutThereFromAHeapAndFromTheDeep")
{
	using namespace CataclysmUnburiedTest;
	for (const bool bDeep : {false, true})
	{
		FNexusFight Fight(*this);
		FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, bDeep ? 400.0 : 1500.0, /*bWithItsBrain=*/false);
		if (!One)
		{
			return false;
		}
		Fight.PutThePlayer(0.0, 0.0);
		if (bDeep)
		{
			One->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
			TestTrue(TEXT("set-up: it is deep"), One->WhatItIs() == EIs::Deep);
			Fight.PutThePlayer(0.0, 1500.0);
		}
		TestTrue(TEXT("**who is ordered to be struck is struck**"),
				 LostTo(Fight, [&] { One->StrikeAsARuleOrders(Fight.Player); }) > 1.0f);
		TestEqual(TEXT("**by the burst itself, once**"), One->LastBurstCaught, 1);
		TestTrue(TEXT("**and there it stands, up**"), One->WhatItIs() == EIs::Up && !One->IsNowhere()
				 && FVector::Dist2D(One->GetActorLocation(), Fight.Player->GetActorLocation()) < 300.0);
		TestTrue(TEXT("nothing is marked"), One->OwnMarkers.IsEmpty());
	}
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedSeenTest, "Cataclysm.Unburied.ItsEarthRunsToTheCircleAndOpensThereAndItsBlowThrowsEarthUp")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 0.0);
	Fight.Pass(One, 0.1f);
	const bool bHasItsFiles = One->GetMesh()->GetSkeletalMeshAsset() && One->HeapMesh->GetSkeletalMeshAsset() && One->FetchedAnimation && One->GoesUnderAnimation;

	One->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	ACataclysmUnburiedsEarth* const Earth = One->Earth.Get();
	if (!TestNotNull(TEXT("**the earth runs on over it when it is deep**"), Earth))
	{
		return false;
	}
	const auto EarthPasses = [Earth, One, &Fight](float Seconds) { Fight.Pass(One, Seconds, [Earth] { if (IsValid(Earth)) { Earth->Tick(0.05f); } }); };
	const double Goes = FVector::Dist2D(Earth->GetActorLocation(), One->ComesUpAt);
	EarthPasses(0.45f);
	const double Left = FVector::Dist2D(Earth->GetActorLocation(), One->ComesUpAt);
	TestTrue(FString::Printf(TEXT("**half way there after half of its time: %.0f of %.0f cm**"), Left, Goes), Left < 0.7 * Goes && Left > 0.3 * Goes);
	TestFalse(TEXT("and still shut"), Earth->IsOpen());
	EarthPasses(0.35f);
	TestTrue(TEXT("**before its warning ends the floor opens in the circle**"), Earth->IsOpen() && FVector::Dist2D(Earth->GetActorLocation(), One->ComesUpAt) < 1.0);
	if (bHasItsFiles)
	{
		TestTrue(TEXT("**and its coming up plays**"), One->IsPlayingAOneShot() && One->LastPlayedAnimation && One->LastPlayedAnimation->GetName() == TEXT("Comes_Up"));
	}
	const FVector ToThePlayer = (Fight.Player->GetActorLocation() - One->GetActorLocation()).GetSafeNormal2D();
	TestTrue(TEXT("**it comes up looking at the player**"), FVector::DotProduct(One->GetActorForwardVector(), ToThePlayer) > 0.95);

	One->UseEnemyAbility(FUnburied::ComesUpAbility, Fight.Player, Fight.Player->GetActorLocation());
	int32 Effects = 0;
	int32 Broken = 0;
	for (const FUnburied::FThrownUp& Each : One->ThrownUpByItsBlow)
	{
		(Each.What.ToString().StartsWith(TEXT("/Game/")) ? Effects : Broken) += 1;
		TestTrue(TEXT("**all of it inside its circle**"), FVector::Dist2D(Each.At, One->ComesUpAt) <= FUnburied::CircleRadiusCm);
	}
	TestEqual(TEXT("**earth as it breaks through and again as its claws come down**"), Effects, 2);
	TestEqual(TEXT("**stones, and a crack that stays**"), Broken, 2);
	EarthPasses(1.6f);
	TestFalse(TEXT("**the floor has shut again**"), IsValid(Earth));

	// FETCHED UP BY A STUN: the floor opens where it is, and it comes out of it before it lies there stunned.
	FUnburied* Stunned = StandOne<FUnburied>(*this, Fight, 90.0, 700.0, /*bWithItsBrain=*/false);
	if (!Stunned)
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyStun(Fight.Player, Stunned, 2.0f, 100.0f, /*bStunIsDesigned=*/true);
	Fight.Pass(Stunned, 0.1f);
	TestTrue(TEXT("**the floor opens where it was**"), Stunned->Earth.IsValid() && Stunned->Earth->IsOpen()
			 && FVector::Dist2D(Stunned->Earth->GetActorLocation(), Stunned->GetActorLocation()) < 10.0);
	if (bHasItsFiles)
	{
		TestTrue(TEXT("**and it is seen to come out of it**"), Stunned->LastPlayedAnimation == Stunned->FetchedAnimation);
	}

	// NOBODY'S EARTH RUNS ON WHEN IT IS KILLED BELOW.
	FUnburied* Killed = StandOne<FUnburied>(*this, Fight, 270.0, 400.0, /*bWithItsBrain=*/false);
	if (!Killed)
	{
		return false;
	}
	Killed->BeginEnemyAbilityWindUp(FUnburied::ComesUpAbility, Fight.Player);
	const TWeakObjectPtr<ACataclysmUnburiedsEarth> ItsEarth = Killed->Earth;
	TestTrue(TEXT("set-up: its earth runs"), ItsEarth.IsValid());
	Killed->Destroy();
	TestFalse(TEXT("**one that is taken away below leaves none**"), ItsEarth.IsValid());
	if (!bHasItsFiles)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("without its body and its heap no movement plays"));
	}
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedSignsTest, "Cataclysm.Unburied.WhatLiesOnItsBodyLiesOnItsHeapToo")
{
	using namespace CataclysmUnburiedTest;
	FNexusFight Fight(*this);
	FUnburied* One = StandOne<FUnburied>(*this, Fight, 180.0, 400.0, /*bWithItsBrain=*/false);
	UMaterialInterface* const Any = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!One || !TestNotNull(TEXT("set-up: a material"), Any))
	{
		return false;
	}
	const FName Why(TEXT("Test"));
	TestTrue(TEXT("set-up: what is seen is its heap"), One->HeapMesh->IsVisible() && !One->GetMesh()->IsVisible());
	TestNull(TEXT("set-up: nothing lies on the heap"), One->HeapMesh->GetOverlayMaterial());
	UCataclysmBodyLayers::PutOn(*One->GetMesh(), *Any, Why);
	TestTrue(TEXT("**WHAT IS LAID ON ITS BODY IS SEEN ON THE HEAP**, and it is the same, so its numbers are too"),
			 One->HeapMesh->GetOverlayMaterial() && One->HeapMesh->GetOverlayMaterial() == One->GetMesh()->GetOverlayMaterial());
	UCataclysmBodyLayers::TakeOff(*One->GetMesh(), Why);
	TestNull(TEXT("**and goes with it**"), One->HeapMesh->GetOverlayMaterial());

	if (!One->GetMesh()->GetSkeletalMeshAsset() || !LoadObject<UMaterialInterface>(nullptr, FCataclysmDeathSigns::BodyMaterial))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Unburied's model or the material of ash is not there"));
		return true;
	}
	FCataclysmDeathSigns::Ash(*One->GetMesh(), 0.0f);
	TestTrue(TEXT("**A WEAKENED HEAP IS ASHEN**"), One->HeapMesh->GetOverlayMaterial() && One->HeapMesh->GetOverlayMaterial()->GetBaseMaterial()
		== LoadObject<UMaterialInterface>(nullptr, FCataclysmDeathSigns::BodyMaterial)->GetBaseMaterial());
	return true;
}

CATACLYSM_UNBURIED_TEST(FCataclysmUnburiedSwitchTest, "Cataclysm.Unburied.DeathsFloorsHoldItInTheImpsPlaceWhileItsSwitchIsOn")
{
	using namespace CataclysmUnburiedTest;
	using ECreature = ECataclysmDungeonCreature;
	TestTrue(TEXT("**it has its body and is placed**"), FCataclysmFloorPopulator::bTheUnburiedIsPlaced);
	TMap<ECreature, int32> Now;
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bTheUnburiedIsPlaced, false);
		Now = WhatFloorsHold(ECataclysmType::Death);
	}
	TestFalse(TEXT("**switched off there is no Unburied**"), Now.Contains(ECreature::Unburied));
	TestTrue(TEXT("CONTROL: the floors hold Imps"), Now.Contains(ECreature::Imp));
	{
		TMap<ECreature, int32> Held = WhatFloorsHold(ECataclysmType::Death);
		TestTrue(TEXT("**they take the Imps' place**"), Held.Contains(ECreature::Unburied) && !Held.Contains(ECreature::Imp));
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
