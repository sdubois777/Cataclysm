// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGorgeCharacter.h"
#include "Character/CataclysmSplintererCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/** The Void's heavy fighter and its far shooter, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmGorgeAndSplintererTest
{
	using FGorge = ACataclysmGorgeCharacter;
	using FSplinterer = ACataclysmSplintererCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;

	/** One of `T` on a bearing, looking along plus X, and the player who lives through all of it. */
	template <typename T>
	T* StandOne(FAutomationTestBase& Test, const FNexusFight& Fight, double Bearing, double Along, bool bWithItsBrain)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* One = Fight.Player
			? Fight.Room.World->SpawnActor<T>(T::StaticClass(), FVector(30000.0, 30000.0, 0.0), FRotator::ZeroRotator, Spawn)
			: nullptr;
		if (!Test.TestNotNull(TEXT("set-up: one of them in the room"), One))
		{
			return nullptr;
		}
		One->SetActorLocation(FNexusFight::Standing(*One, Fight.Room.At(Bearing, Along, 0.0)));
		One->SetHealth(100000.0f);
		One->SetAttackDamage(100.0f);
		Fight.GiveThePlayerHealth();
		if (!bWithItsBrain)
		{
			One->DetachFromControllerPendingDestroy();
		}
		return One;
	}

	/** What a plain blow of 100 by the player takes from `One`. */
	float Takes(const FNexusFight& Fight, ACataclysmEnemyCharacter* One)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		const auto Health = [One]
		{
			using Vital = UCataclysmVitalAttributeSet;
			return One->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute())
				+ One->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetEnergyShieldAttribute());
		};
		const float Before = Health();
		UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, One, 100.0f, Delivery);
		return Before - Health();
	}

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

	Gorge->SetActorLocation(FNexusFight::Standing(*Gorge, Fight.Room.At(0.0, 1500.0, 0.0)));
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
	return true;
}

CATACLYSM_VOID_PAIR_TEST(FCataclysmSplintererStepTest, "Cataclysm.Splinterer.WhenSomebodyIsNearItIsGoneForHalfASecondAndComesOutEightMetresAway")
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
	const FVector Far = Fight.Player->GetActorLocation();
	bool bWent = false;
	Fight.Pass(One, 2.0f, [&] { Fight.Player->SetActorLocation(Far); bWent |= One->IsGone(); });
	TestFalse(TEXT("**6 m from somebody it does not leave**"), bWent);

	Fight.PutThePlayer(180.0, 250.0);
	const FVector Near = Fight.Player->GetActorLocation();
	FVector Was = FVector::ZeroVector;
	for (int32 Steps = 0; Steps < 60 && !One->IsGone(); ++Steps)
	{
		Was = One->GetActorLocation();
		Fight.Pass(One, 0.05f, [&] { Fight.Player->SetActorLocation(Near); });
	}
	if (!TestTrue(TEXT("**2.5 m from somebody it leaves**"), One->IsGone()))
	{
		return false;
	}
	TestTrue(TEXT("it is not drawn"), One->IsHidden());
	TestEqual(TEXT("**nothing finds it where it was**"),
			  UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, Was, 300.0f).Num(), 0);
	TestTrue(TEXT("the second tear is 8 m from the first"),
			 FMath::IsNearlyEqual(FVector::Dist2D(One->ComesOutAt, Was), FSplinterer::StepsAwayCm, 60.0));
	Fight.Pass(One, FSplinterer::GoneSeconds + 0.1f, [&] { Fight.Player->SetActorLocation(Near); });
	TestFalse(TEXT("**half a second later it is back**"), One->IsGone());
	TestFalse(TEXT("drawn"), One->IsHidden());
	TestTrue(TEXT("**at the second tear**"), FVector::Dist2D(One->GetActorLocation(), One->ComesOutAt) < 60.0);
	TestTrue(TEXT("CONTROL: and there it is found"),
			 UCataclysmTargeting::FindEnemiesInSphere(Fight.Room.World, Fight.Player, One->GetActorLocation(), 300.0f).Contains(One));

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

// ---- Both on a floor -------------------------------------------------------------------------------------------------

CATACLYSM_VOID_PAIR_TEST(FCataclysmVoidPairSwitchTest, "Cataclysm.VoidDungeon.NeitherTheGorgeNorTheSplintererIsOnAFloorWhileItsSwitchIsOff")
{
	using namespace CataclysmGorgeAndSplintererTest;
	using ECreature = ECataclysmDungeonCreature;
	TestFalse(TEXT("**the Gorge waits for its body**"), FCataclysmFloorPopulator::bTheGorgeIsPlaced);
	TestFalse(TEXT("**and the Splinterer**"), FCataclysmFloorPopulator::bTheSplintererIsPlaced);
	int32 OfBoth = 0;
	const TMap<ECreature, int32> Now = WhatVoidFloorsHold(OfBoth);
	TestTrue(TEXT("CONTROL: the floors hold Brutes, Wardens, Sentinels and Imps"),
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
