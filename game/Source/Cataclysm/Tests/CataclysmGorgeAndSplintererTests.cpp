// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGorgeCharacter.h"
#include "Character/CataclysmSplintererCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/CataclysmSixCreaturesFixture.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/** The Void's heavy fighter and its far shooter, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmGorgeAndSplintererTest
{
	using FGorge = ACataclysmGorgeCharacter;
	using FSplinterer = ACataclysmSplintererCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::Takes;

	/** The two switches as given, and as they were when this ends. */
	struct FPlaced
	{
		FPlaced(bool bGorge, bool bSplinterer)
			: bWasGorge(FCataclysmFloorPopulator::bTheGorgeIsPlaced)
			, bWasSplinterer(FCataclysmFloorPopulator::bTheSplintererIsPlaced)
		{
			FCataclysmFloorPopulator::bTheGorgeIsPlaced = bGorge;
			FCataclysmFloorPopulator::bTheSplintererIsPlaced = bSplinterer;
		}
		~FPlaced()
		{
			FCataclysmFloorPopulator::bTheGorgeIsPlaced = bWasGorge;
			FCataclysmFloorPopulator::bTheSplintererIsPlaced = bWasSplinterer;
		}
		FPlaced(const FPlaced&) = delete;
		FPlaced& operator=(const FPlaced&) = delete;
		const bool bWasGorge;
		const bool bWasSplinterer;
	};

	/** Pairs of Voidling groups drawn as one kind on twenty floors of a Void dungeon, and what is wrong with any. */
	int32 PairsOfVoidlingGroups(TArray<FString>& OutWrong)
	{
		using FPopulator = FCataclysmFloorPopulator;
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::Void;
		int32 Pairs = 0;
		for (int32 Seed = 11; Seed < 31; ++Seed)
		{
			const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
			if (!Plan.IsBuilt())
			{
				continue;
			}
			const FCataclysmFloorPopulation Floor = FPopulator::Populate(Plan, 1.0f, Brief);
			TMap<int32, int32> Voidlings;
			for (const FCataclysmEnemyPlacement& Enemy : Floor.Enemies)
			{
				if (Enemy.Creature == ECataclysmDungeonCreature::Voidling)
				{
					++Voidlings.FindOrAdd(Enemy.Pack);
				}
			}
			for (const TPair<int32, int32>& Group : Voidlings)
			{
				if (Group.Value > 3)
				{
					OutWrong.Add(FString::Printf(TEXT("seed %d: a group of %d"), Seed, Group.Value));
				}
				// THE SECOND GROUP IS THE NEXT IN NUMBER. Two groups of the sixth kind may follow each other too, which stand
				// at least as far apart and as a rule farther, so only those in one room and near are counted.
				if (!Voidlings.Contains(Group.Key + 1))
				{
					continue;
				}
				const FIntPoint One = Floor.PackSites[Group.Key];
				const FIntPoint Other = Floor.PackSites[Group.Key + 1];
				const int32 Apart = CataclysmFloorDistancesFrom(Plan, One)[Plan.IndexOf(Other)];
				if (Apart < FPopulator::LeastCellsBetweenPacks)
				{
					OutWrong.Add(FString::Printf(TEXT("seed %d: two groups %d cells apart"), Seed, Apart));
				}
				Pairs += Apart <= FPopulator::MostCellsToTheSecondSpot && FPopulator::IsOpenFloorBetween(Plan, One, Other) ? 1 : 0;
			}
		}
		return Pairs;
	}

	/** What twenty floors of a Void dungeon hold. */
	TMap<ECataclysmDungeonCreature, int32> WhatVoidFloorsHold(int32& OutGroupsOfBoth)
	{
		FCataclysmFloorBrief Brief;
		Brief.Cataclysm = ECataclysmType::Void;
		TMap<ECataclysmDungeonCreature, int32> Held;
		OutGroupsOfBoth = 0;
		for (int32 Seed = 11; Seed < 31; ++Seed)
		{
			const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
			if (!Plan.IsBuilt())
			{
				continue;
			}
			TSet<int32> OfGorges;
			TSet<int32> OfSplinterers;
			for (const FCataclysmEnemyPlacement& Enemy : FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief).Enemies)
			{
				++Held.FindOrAdd(Enemy.Creature);
				if (Enemy.Creature == ECataclysmDungeonCreature::Gorge)
				{
					OfGorges.Add(Enemy.Pack);
				}
				if (Enemy.Creature == ECataclysmDungeonCreature::Splinterer)
				{
					OfSplinterers.Add(Enemy.Pack);
				}
			}
			OutGroupsOfBoth += OfGorges.Intersect(OfSplinterers).Num();
		}
		return Held;
	}
}

#define CATACLYSM_VOID_PAIR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---- The Gorge -------------------------------------------------------------------------------------------------------

CATACLYSM_VOID_PAIR_TEST(FCataclysmGorgeBiteTest, "Cataclysm.Gorge.ItBitesWhoeverStandsInTheMarkedLaneAsItArrives")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FGorge* Gorge = StandOne<FGorge>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!Gorge)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 450.0);
	Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
	TestEqual(TEXT("**its lane is marked, though it is under two metres wide**"), Gorge->OwnMarkers.Num(), 1);
	TestTrue(TEXT("5 m long"), FMath::IsNearlyEqual(FVector::Dist2D(Gorge->LaneFrom, Gorge->LaneTo), 500.0, 1.0));

	const float Early = LostTo(Fight, [&]
	{
		Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
		Fight.Pass(Gorge, 0.2f);
	});
	TestEqual(TEXT("**on its way it touches nobody**"), Early, 0.0f);
	const float Lost = LostTo(Fight, [&] { Fight.Pass(Gorge, 0.3f); });
	TestTrue(TEXT("**as it arrives it bites**"), Lost > 1.0f);
	TestEqual(TEXT("one, once"), Gorge->LastBiteCaught, 1);
	TestEqual(TEXT("**dust under each of its four hands and drops out of its mouth**"), Gorge->ThrownUpByItsBlow.Num(), 5);
	for (const FGorge::FThrownUp& Each : Gorge->ThrownUpByItsBlow)
	{
		TestTrue(TEXT("**where it landed**"), FVector::Dist2D(Each.At, Gorge->GetActorLocation()) < 300.0);
	}
	TestEqual(TEXT("the lane is gone"), Gorge->OwnMarkers.Num(), 0);
	TestTrue(TEXT("**and it stands at the lane's end**"),
			 FVector::Dist2D(Gorge->GetActorLocation(), Gorge->LaneTo) < 60.0);

	// ONE WHO STEPS OUT OF IT: 0.8 m to the edge, the body's own half metre, and a step more.
	Fight.Pass(Gorge, 2.5f);
	Gorge->SetActorLocation(FNexusFight::Standing(*Gorge, Fight.Room.At(0.0, 0.0, 0.0)));
	Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
	Fight.PutThePlayer(45.0, 300.0);
	TestEqual(TEXT("**who has left the lane is not bitten**"), LostTo(Fight, [&]
	{
		Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
		Fight.Pass(Gorge, 0.5f);
	}), 0.0f);
	TestEqual(TEXT("CONTROL: it did bite"), Gorge->LastBiteCaught, 0);
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmGorgeBodyInItsWayTest, "Cataclysm.Gorge.StoppedByTheBodyOfWhoeverStandsStillInItsLaneItBitesThem")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FGorge* Gorge = StandOne<FGorge>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!Gorge)
	{
		return false;
	}
	// THE ENGINE'S OWN WALKING STEP pushes the two bodies apart, as in play, and no test world runs it by itself. Without it
	// the Gorge flies through the player to the lane's end, which is why no other test here showed the fault.
	UCharacterMovementComponent* Movement = Gorge->GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Walking);
	constexpr float FrameSeconds = 1.0f / 60.0f;
	const auto Frames = [&](int32 Count)
	{
		for (int32 Frame = 0; Frame < Count; ++Frame)
		{
			CataclysmTestWorld::RunClock(Fight.Room.World, FrameSeconds, FrameSeconds);
			Gorge->Tick(FrameSeconds);
			Movement->TickComponent(FrameSeconds, LEVELTICK_All, nullptr);
		}
	};
	// A METRE AND A HALF SHORT OF THE LANE'S END.
	Fight.PutThePlayer(0.0, FGorge::BiteLengthCm - 150.0);
	Frames(3);
	TestEqual(TEXT("set-up: the Gorge is as wide as in play"),
			  Gorge->GetSimpleCollisionRadius(), FCataclysmVoidBodies::Gorge().CapsuleRadiusCm, 0.1f);

	Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
	const float Early = LostTo(Fight, [&]
	{
		Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
		// A TENTH OF A SECOND BEFORE THE FLIGHT WOULD BE OVER, and already against them.
		Frames(15);
	});
	TestTrue(TEXT("CONTROL: the player's body has stopped it, short of them"),
			 Gorge->IsCharging() && FVector::Dist2D(Gorge->GetActorLocation(), Gorge->LaneTo) > 200.0);
	TestEqual(TEXT("**it bites no sooner than its mark on the floor says**"), Early, 0.0f);

	const float Lost = LostTo(Fight, [&] { Frames(12); });
	TestTrue(TEXT("**it bites whoever stopped it**"), Lost > 1.0f);
	TestEqual(TEXT("one, once"), Gorge->LastBiteCaught, 1);
	TestTrue(TEXT("**and stands there with its mouth open**"), Gorge->IsItsMouthOpen() && !Gorge->IsCharging());
	TestEqual(TEXT("the lane is gone"), Gorge->OwnMarkers.Num(), 0);
	TestTrue(TEXT("CONTROL: it never came to the lane's end"),
			 FVector::Dist2D(Gorge->GetActorLocation(), Gorge->LaneTo) > 200.0);
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmGorgeMouthTest, "Cataclysm.Gorge.WhileItsMouthIsOpenItStandsStillAndTakesHalfAsMuchDamageAgain")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FGorge* Gorge = StandOne<FGorge>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!Gorge)
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 900.0);
	const float Shut = Takes(Fight, Gorge);
	TestTrue(TEXT("CONTROL: a blow hurts it"), Shut > 1.0f);
	Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
	Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
	Fight.Pass(Gorge, 0.5f);
	TestTrue(TEXT("set-up: it bit, and its mouth is open"), Gorge->IsItsMouthOpen());
	TestTrue(TEXT("**it begins nothing else**"), Gorge->IsChannellingItsOwnAttack());
	const float Open = Takes(Fight, Gorge);
	TestTrue(FString::Printf(TEXT("**half as much again: %.1f against %.1f**"), Open, Shut),
			 FMath::IsNearlyEqual(Open / Shut, FGorge::OpenMouthDamageTakenMultiplier, 0.01f));
	Fight.Pass(Gorge, FGorge::MouthStaysOpenSeconds + FGorge::MouthShutsSeconds);
	TestFalse(TEXT("**then it is shut**"), Gorge->IsItsMouthOpen());
	TestTrue(TEXT("and it takes what it took"), FMath::IsNearlyEqual(Takes(Fight, Gorge), Shut, Shut * 0.01f));
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmGorgeStoppedTest, "Cataclysm.Gorge.StunnedOnItsWayItBitesNobodyAndAWallEndsItsLane")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FGorge* Gorge = StandOne<FGorge>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!Gorge)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 450.0);
	const float Lost = LostTo(Fight, [&]
	{
		Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
		Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
		Fight.Pass(Gorge, 0.1f);
		TestTrue(TEXT("set-up: it is stunned on its way"),
				 Gorge->IsCharging() && UCataclysmSkillEffects::ApplyStun(Fight.Player, Gorge, 1.0f, 100.0f, /*bStunIsDesigned=*/true));
		Fight.Pass(Gorge, 0.6f);
	});
	TestEqual(TEXT("**it bites nobody**"), Lost, 0.0f);
	TestEqual(TEXT("it never arrived"), Gorge->LastBiteCaught, -1);
	TestFalse(TEXT("**and has no open mouth**"), Gorge->IsItsMouthOpen());
	TestEqual(TEXT("its lane is gone"), Gorge->OwnMarkers.Num(), 0);

	// FRIGHTENED, called back by its leash or caught at a corner, its charge ends where it is; and held back it never arrives.
	for (const bool bHeldBack : {false, true})
	{
		Fight.Pass(Gorge, 1.0f);
		const FVector Starts = FNexusFight::Standing(*Gorge, Fight.Room.At(0.0, 0.0, 0.0));
		Gorge->SetActorLocation(Starts);
		Gorge->LastBiteCaught = -1;
		const float LostNow = LostTo(Fight, [&]
		{
			Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
			Gorge->UseEnemyAbility(FGorge::BiteAbility, Fight.Player, Gorge->LaneTo);
			Fight.Pass(Gorge, 0.1f);
			TestTrue(TEXT("set-up: it flies"), Gorge->IsCharging());
			if (!bHeldBack)
			{
				Gorge->CancelCharge();
			}
			Fight.Pass(Gorge, 0.7f, [&]
			{
				if (bHeldBack)
				{
					Gorge->SetActorLocation(Starts);
				}
			});
		});
		TestEqual(bHeldBack ? TEXT("**held back in its flight it bites nobody**") : TEXT("**ended short it bites nobody**"), LostNow, 0.0f);
		TestEqual(TEXT("**it never arrived**"), Gorge->LastBiteCaught, -1);
		TestTrue(TEXT("**no open mouth, no lane, and the flight is over**"), !Gorge->IsItsMouthOpen() && Gorge->OwnMarkers.IsEmpty()
				 && !Gorge->IsCharging() && !Gorge->IsChannellingItsOwnAttack());
	}

	Gorge->SetActorLocation(FNexusFight::Standing(*Gorge, Fight.Room.At(0.0, 1500.0, 0.0)));
	Fight.PutThePlayer(0.0, 1700.0);
	Gorge->BeginEnemyAbilityWindUp(FGorge::BiteAbility, Fight.Player);
	const double Long = FVector::Dist2D(Gorge->LaneFrom, Gorge->LaneTo);
	TestTrue(FString::Printf(TEXT("**3 m from the wall its lane ends there: %.0f cm**"), Long), Long > 50.0 && Long < 450.0);
	return true;
}

// ---- The Splinterer --------------------------------------------------------------------------------------------------

CATACLYSM_VOID_PAIR_TEST(FCataclysmSplintererShardTest, "Cataclysm.Splinterer.ItsShardComesOutOfATearBesideThePlayerAndNotFromItself")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FSplinterer* One = StandOne<FSplinterer>(*this, Fight, 180.0, 900.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	const FVector ToIt = (One->GetActorLocation() - Middle).GetSafeNormal2D();
	for (int32 Time = 0; Time < 12; ++Time)
	{
		Fight.PutThePlayer(0.0, 0.0);
		One->BeginEnemyAbilityWindUp(FSplinterer::ShardAbility, Fight.Player);
		TestEqual(TEXT("**its lane is marked, 80 cm wide**"), One->OwnMarkers.Num(), 1);
		const double From = FVector::Dist2D(One->TearAt, Middle);
		TestTrue(FString::Printf(TEXT("**the tear is 3 m from the player: %.0f cm**"), From), FMath::IsNearlyEqual(From, 300.0, 2.0));
		TestTrue(TEXT("**the tear spits black drops as it opens, toward the player**"), One->ThrownUpByItsBlow.Num() == 1
				 && FVector::Dist2D(One->ThrownUpByItsBlow[0].At, One->TearAt) < 1.0
				 && FVector::DotProduct(FRotator(0.0, One->ThrownUpByItsBlow[0].YawDegrees, 0.0).Vector(), (Middle - One->TearAt).GetSafeNormal2D()) > 0.99);
		TestTrue(TEXT("**never on the way to the Splinterer**"),
				 FVector::DotProduct((One->TearAt - Middle).GetSafeNormal2D(), ToIt) <= 0.51);
		TestTrue(TEXT("the lane goes through the player's place"),
				 FMath::PointDistToSegment(Middle, FVector(One->TearAt.X, One->TearAt.Y, Middle.Z),
										   FVector(One->LaneTo.X, One->LaneTo.Y, Middle.Z)) < 2.0);
		const bool bStays = Time % 2 == 0;
		if (!bStays)
		{
			// OUT OF ITS SIDE: 40 cm to the edge, the body's own half metre, and a step more.
			const FVector Aside = FVector::CrossProduct((One->LaneTo - One->TearAt).GetSafeNormal2D(), FVector::UpVector);
			Fight.Player->SetActorLocation(Fight.Player->GetActorLocation() + Aside * 130.0);
		}
		const float Lost = LostTo(Fight, [&]
		{
			One->UseEnemyAbility(FSplinterer::ShardAbility, Fight.Player, Middle);
			Fight.Pass(One, 0.6f);
		});
		TestTrue(bStays ? TEXT("**who stays is struck**") : TEXT("**who steps aside is not**"), bStays ? Lost > 1.0f : Lost == 0.0f);
	}

	// ORDERED, as one that serves the player is: one blow, when the shard arrives, and none as it leaves the tear.
	Fight.PutThePlayer(0.0, 0.0);
	TestEqual(TEXT("**an ordered shard strikes nobody as it leaves**"),
			  LostTo(Fight, [&] { One->UseOrdinaryAttackOn(FSplinterer::ShardAbility, Fight.Player); }), 0.0f);
	TestTrue(TEXT("**but when it arrives**"), LostTo(Fight, [&] { Fight.Pass(One, 0.6f); }) > 1.0f);

	// SEEN TO LEAVE THE TEAR HIGHER THAN IT STRIKES, whatever body the Splinterer wears.
	Fight.PutThePlayer(90.0, 1500.0);
	One->BeginEnemyAbilityWindUp(FSplinterer::ShardAbility, Fight.Player);
	One->UseEnemyAbility(FSplinterer::ShardAbility, Fight.Player, Fight.Player->GetActorLocation());
	ACataclysmProjectile* const Shard = One->LastShotFired;
	if (!TestNotNull(TEXT("a shard"), Shard))
	{
		return false;
	}
	const FVector Leaves = Shard->GetActorLocation();
	const auto High = [&] { return Shard->GetActorLocation().Z - One->TearAt.Z; };
	TestEqual(TEXT("**it strikes at 90 cm**"), High(), 90.0, 0.5);
	TestEqual(TEXT("**and is seen at the tear's middle, 158 cm up**"), High() + Shard->DrawnBesideBy().Z, 158.0, 0.5);
	Shard->Step(0.04f);
	const double Seen = Shard->DrawnBesideBy().Z;
	TestTrue(TEXT("**it comes down as it flies**"), Seen > 1.0 && Seen < 67.0);
	Shard->Step(0.06f);
	TestTrue(TEXT("CONTROL: it has flown 2 metres"), FVector::Dist2D(Shard->GetActorLocation(), Leaves) >= 200.0);
	TestTrue(TEXT("**and from there it is seen where it strikes**"), Shard->DrawnBesideBy().IsNearlyZero(0.1));
	TestEqual(TEXT("the line it strikes on stayed level"), High(), 90.0, 0.5);
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmSplintererStepTest, "Cataclysm.Splinterer.WhenSomebodyIsNearItFoldsIntoItsTearIsGoneForHalfASecondAndComesOutEightMetresAway")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FSplinterer* One = StandOne<FSplinterer>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = One ? Cast<ACataclysmEnemyController>(One->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: it has its brain"), Brain))
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 600.0);
	// IT LOOKS AT THE PLAYER (issue #3188): in a test nothing turns, and it sees no one behind it beyond 3 m.
	One->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
	const FVector Far = Fight.Player->GetActorLocation();
	bool bWent = false;
	Fight.Pass(One, 2.0f, [&] { Fight.Player->SetActorLocation(Far); bWent |= One->IsGone(); });
	TestFalse(TEXT("**6 m from somebody it does not leave**"), bWent);
	// UNTIL A SHARD HAS JUST LEFT, so that the next attack is 2.5 seconds away.
	One->LastShotFired = nullptr;
	for (int32 Steps = 0; Steps < 80 && !One->LastShotFired; ++Steps)
	{
		Fight.Pass(One, 0.05f, [&] { Fight.Player->SetActorLocation(Far); });
	}
	TestNotNull(TEXT("set-up: a shard has just left"), One->LastShotFired.Get());
	TestEqual(TEXT("set-up: and is remembered for an echo"), One->LastAttackUsed, static_cast<int32>(FSplinterer::ShardAbility));

	Fight.PutThePlayer(180.0, 250.0);
	const FVector Near = Fight.Player->GetActorLocation();
	FVector Was = FVector::ZeroVector;
	float FoldedFor = 0.0f;
	float Smallest = 1.0f;
	float BeganAfter = -1.0f;
	for (int32 Steps = 0; Steps < 80 && !One->IsGone(); ++Steps)
	{
		BeganAfter = BeganAfter < 0.0f && One->Steps == FSplinterer::ESteps::GoesIn ? Steps * 0.05f : BeganAfter;
		Was = One->GetActorLocation();
		Fight.Pass(One, 0.05f, [&] { Fight.Player->SetActorLocation(Near); });
		if (One->Steps == FSplinterer::ESteps::GoesIn)
		{
			FoldedFor += 0.05f;
			Smallest = FMath::Min(Smallest, One->SizeNow());
			if (FoldedFor < 0.3f)
			{
				TestEqual(TEXT("**at first at its whole size**"), One->SizeNow(), 1.0f);
				TestTrue(TEXT("**and there to be struck**"), Takes(Fight, One) > 1.0f);
			}
		}
	}
	TestTrue(FString::Printf(TEXT("**it begins within two thoughts, right after a shard: %.2f s**"), BeganAfter),
			 BeganAfter >= 0.0f && BeganAfter <= 2.0f * ACataclysmEnemyController::ThinkIntervalSeconds + 0.06f);
	TestTrue(FString::Printf(TEXT("**it folds for half a second: %.2f**"), FoldedFor), FMath::IsNearlyEqual(FoldedFor, 0.5f, 0.11f));
	TestTrue(FString::Printf(TEXT("**and shrinks at the end: %.2f**"), Smallest), Smallest < 0.7f);
	if (!TestTrue(TEXT("**2.5 m from somebody it leaves**"), One->IsGone()))
	{
		return false;
	}
	TestEqual(TEXT("**its echo would shoot, and not step away: the step is no attack**"), One->LastAttackUsed,
			  static_cast<int32>(FSplinterer::ShardAbility));
	TestTrue(TEXT("it is not drawn"), One->IsHidden());
	TestEqual(TEXT("**nothing finds it where it was**"),
			  UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, Was, 300.0f).Num(), 0);
	TestTrue(TEXT("the second tear is 8 m from the first"),
			 FMath::IsNearlyEqual(FVector::Dist2D(One->ComesOutAt, Was), FSplinterer::StepsAwayCm, 60.0));
	TestTrue(TEXT("**and it stands open there while it is gone**"),
			 One->Tear.IsValid() && FVector::Dist2D(One->Tear->GetActorLocation(), One->ComesOutAt) < 1.0);
	float Smaller = 1.0f;
	Fight.Pass(One, FSplinterer::GoneSeconds + 0.1f, [&]
	{
		Fight.Player->SetActorLocation(Near);
		Smaller = One->IsGone() ? 1.0f : FMath::Min(Smaller, One->SizeNow());
	});
	TestFalse(TEXT("**half a second later it is back**"), One->IsGone());
	TestTrue(FString::Printf(TEXT("**it grew out of the tear: %.2f**"), Smaller), Smaller < 1.0f);
	TestFalse(TEXT("the second tear went as it came out"), One->Tear.IsValid());
	TestFalse(TEXT("drawn"), One->IsHidden());
	TestTrue(TEXT("**at the second tear**"), FVector::Dist2D(One->GetActorLocation(), One->ComesOutAt) < 60.0);
	TestTrue(TEXT("CONTROL: and there it is found"),
			 UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, One->GetActorLocation(), 300.0f).Contains(One));

	Fight.Pass(One, FSplinterer::UnfoldsSeconds, [&] { Fight.Player->SetActorLocation(Near); });
	TestTrue(TEXT("**and stands at its whole size, where a body stands**"), One->Steps == FSplinterer::ESteps::Not
			 && One->GetMesh()->GetRelativeLocation().Equals(FVector(0.0, 0.0, -FCataclysmVoidBodies::Splinterer().CapsuleHalfHeightCm), 0.1)
			 && One->GetMesh()->GetRelativeScale3D().Equals(FVector(FCataclysmVoidBodies::Splinterer().MeshScale), 0.001));

	// AND NOT AGAIN AT ONCE.
	bool bAgain = false;
	Fight.Pass(One, 3.0f, [&]
	{
		Fight.Player->SetActorLocation(One->GetActorLocation() + FVector(250.0, 0.0, 0.0));
		bAgain |= One->IsGone();
	});
	TestFalse(TEXT("**and it does not leave again for 10 seconds**"), bAgain);
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmSplintererSizeTest, "Cataclysm.Splinterer.StunnedAsItFoldsItStaysAtItsWholeSizeAndItsTearsOpenAndShutByTime")
{
	using namespace CataclysmGorgeAndSplintererTest;
	FNexusFight Fight(*this);
	FSplinterer* One = StandOne<FSplinterer>(*this, Fight, 0.0, 0.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 250.0);
	const FVector Was = One->GetActorLocation();
	One->UseEnemyAbility(FSplinterer::StepAbility, Fight.Player, Was);
	Fight.Pass(One, 0.45f);
	TestTrue(TEXT("set-up: it is smaller already"), One->SizeNow() < 1.0f);
	TestTrue(TEXT("set-up: stunned"), UCataclysmSkillEffects::ApplyStun(Fight.Player, One, 1.0f, 100.0f, /*bStunIsDesigned=*/true));
	Fight.Pass(One, 0.5f);
	TestTrue(TEXT("**stunned as it folds it does not go**"), One->Steps == FSplinterer::ESteps::Not && !One->IsHidden()
			 && FVector::Dist2D(One->GetActorLocation(), Was) < 5.0);
	TestEqual(TEXT("**and has its whole size**"), One->SizeNow(), 1.0f);

	// THE SHARD'S TEAR: there with the warning, away 0.35 seconds after the blow.
	One->BeginEnemyAbilityWindUp(FSplinterer::ShardAbility, Fight.Player);
	ACataclysmSplintererTear* const Tear = One->Tear.Get();
	if (!TestNotNull(TEXT("**a tear opens with the warning**"), Tear))
	{
		return false;
	}
	TestTrue(TEXT("where the shard leaves"), FVector::Dist2D(Tear->GetActorLocation(), One->TearAt) < 1.0);
	TestEqual(TEXT("**from nothing**"), Tear->SizeNow(), 0.0f);
	Tear->Tick(0.2f);
	TestEqual(TEXT("to its size in 0.15 seconds"), Tear->SizeNow(), 1.0f);
	One->UseEnemyAbility(FSplinterer::ShardAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestTrue(TEXT("**with the blow it begins to shut**"), Tear->IsShutting());
	Tear->Tick(0.19f);
	TestEqual(TEXT("at first at its size"), Tear->SizeNow(), 1.0f);
	Tear->Tick(0.1f);
	TestTrue(TEXT("then smaller"), Tear->SizeNow() < 0.5f && Tear->SizeNow() > 0.0f);
	Tear->Tick(0.1f);
	TestFalse(TEXT("**and it is gone**"), IsValid(Tear));
	return true;
}

// ---- Both on a floor -------------------------------------------------------------------------------------------------

CATACLYSM_VOID_PAIR_TEST(FCataclysmVoidPairSwitchTest, "Cataclysm.VoidDungeon.ItsFloorsHoldTheGorgeAndTheSplintererInPlaceOfTheDemonsWhileTheirSwitchesAreOn")
{
	using namespace CataclysmGorgeAndSplintererTest;
	using ECreature = ECataclysmDungeonCreature;
	TestTrue(TEXT("**the Gorge has its body and is placed**"), FCataclysmFloorPopulator::bTheGorgeIsPlaced);
	TestTrue(TEXT("**and the Splinterer**"), FCataclysmFloorPopulator::bTheSplintererIsPlaced);
	int32 OfBoth = 0;
	TArray<FString> Wrong;
	int32 PairsNow = 0;
	TMap<ECreature, int32> Now;
	{
		const FPlaced Placed(false, false);
		PairsNow = PairsOfVoidlingGroups(Wrong);
		Now = WhatVoidFloorsHold(OfBoth);
	}
	TestTrue(TEXT("CONTROL: switched off the floors hold Brutes, Wardens, Sentinels and Imps"),
			 Now.Contains(ECreature::Brute) && Now.Contains(ECreature::AbyssalWarden)
			 && Now.Contains(ECreature::CorruptedSentinel) && Now.Contains(ECreature::Imp));
	TestFalse(TEXT("**no Gorge**"), Now.Contains(ECreature::Gorge));
	TestFalse(TEXT("**no Splinterer**"), Now.Contains(ECreature::Splinterer));
	{
		const FPlaced Placed(true, false);
		const TMap<ECreature, int32> Held = WhatVoidFloorsHold(OfBoth);
		TestTrue(TEXT("the Gorge alone takes the Brutes' place"), Held.Contains(ECreature::Gorge) && !Held.Contains(ECreature::Brute));
		TestTrue(TEXT("and nobody else's"), Held.Contains(ECreature::AbyssalWarden) && Held.Contains(ECreature::CorruptedSentinel)
				 && Held.Contains(ECreature::Imp) && !Held.Contains(ECreature::Splinterer));
	}
	{
		const FPlaced Placed(false, true);
		const TMap<ECreature, int32> Held = WhatVoidFloorsHold(OfBoth);
		TestTrue(TEXT("the Splinterer alone takes the Corrupted Sentinel's"),
				 Held.Contains(ECreature::Splinterer) && !Held.Contains(ECreature::CorruptedSentinel));
		TestTrue(TEXT("and nobody else's"), Held.Contains(ECreature::AbyssalWarden) && Held.Contains(ECreature::Brute)
				 && Held.Contains(ECreature::Imp) && !Held.Contains(ECreature::Gorge));
	}
	{
		const FPlaced Placed(true, true);
		const TMap<ECreature, int32> Held = WhatVoidFloorsHold(OfBoth);
		for (const ECreature Demon : {ECreature::Imp, ECreature::Hellhound, ECreature::Brute, ECreature::AbyssalWarden,
									  ECreature::CorruptedSentinel, ECreature::Succubus})
		{
			TestFalse(FString::Printf(TEXT("**with both no %s is left**"), CataclysmDungeonCreatureName(Demon)), Held.Contains(Demon));
		}
		TestTrue(TEXT("**and some groups are of one Gorge and one Splinterer**"), OfBoth > 0);
		const int32 Pairs = PairsOfVoidlingGroups(Wrong);
		TestTrue(FString::Printf(TEXT("**two groups of Voidlings stand in the Imps' place, in one room: %d pairs, %d with the "
									  "switches off**"), Pairs, PairsNow), Pairs >= 5 && Pairs > 2 * PairsNow);
		TestTrue(TEXT("CONTROL: there are more Voidlings than with the switches off"),
				 Held.FindRef(ECreature::Voidling) > Now.FindRef(ECreature::Voidling));
		TestTrue(FString::Printf(TEXT("**no group is larger than three and none nearer to the other than 16 m: %s**"),
								 *FString::Join(Wrong, TEXT("; "))), Wrong.IsEmpty());

		// AND IN A HORDE WAVE, which halves groups: not the pair, and not the Voidlings that have lost their second group.
		int32 PairsInAWave = 0;
		int32 InAWave = 0;
		int32 Three = 0;
		for (int32 Seed = 11; Seed < 31; ++Seed)
		{
			const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
			FCataclysmFloorBrief Wave;
			Wave.Cataclysm = ECataclysmType::Void;
			Wave.bWaveWalksIn = true;
			Wave.bOneWave = true;
			TMap<int32, TMap<ECreature, int32>> Packs;
			for (const FCataclysmEnemyPlacement& Enemy : FCataclysmFloorPopulator::Populate(Plan, 1.0f, Wave).Enemies)
			{
				++Packs.FindOrAdd(Enemy.Pack).FindOrAdd(Enemy.Creature);
				++InAWave;
			}
			for (const TPair<int32, TMap<ECreature, int32>>& Pack : Packs)
			{
				PairsInAWave += Pack.Value.Contains(ECreature::Gorge) && Pack.Value.Contains(ECreature::Splinterer) ? 1 : 0;
				Three += Pack.Value.FindRef(ECreature::Voidling) == 3 ? 1 : 0;
			}
		}
		TestTrue(FString::Printf(TEXT("**in twenty waves of %d creatures %d groups are one of each**"), InAWave, PairsInAWave), PairsInAWave > 0);
		TestTrue(FString::Printf(TEXT("**and %d are of three Voidlings**"), Three), Three > 0);
	}
	TestTrue(TEXT("the Gorge has its class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::Gorge) == ACataclysmGorgeCharacter::StaticClass());
	TestTrue(TEXT("and the Splinterer"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::Splinterer) == ACataclysmSplintererCharacter::StaticClass());
	TestNotNull(TEXT("the Bite has a clip"), FCataclysmVoidBodies::Gorge().ClipOf(TEXT("Bite")));
	TestNotNull(TEXT("and the Shard"), FCataclysmVoidBodies::Splinterer().ClipOf(TEXT("Shard")));
	return true;
}

#undef CATACLYSM_VOID_PAIR_TEST

#endif // WITH_AUTOMATION_TESTS
