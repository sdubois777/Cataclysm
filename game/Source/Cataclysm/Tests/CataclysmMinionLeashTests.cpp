// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"

/**
 * The minion leash. Issue #2998.
 *
 * THE OWNER, 2026-11-28, verbatim: "We also need to implement some sort of tether for all minions. Something like, once
 * you get 20m away from them they move to catch up back to within 10m or something." Past 20 m a minion that walks drops
 * its target and walks back to its commander noticing nobody, and fights again within 10 m (both the owner's starting
 * figures, as console variables). A returning minion walks at 1.5 times its player's speed, and is NEVER placed beside
 * it: the owner, 2026-12-02 (issue #3039), "I don't want the minion leash to teleport your minions to you". Until then a
 * minion 40 m behind, or no nearer for 3 s, was placed there.
 *
 * NO AUTOMATION TEST TICKS A WALKING WORLD (`CataclysmMinionFollowSpeedTests.cpp` says why), so a test moves the minion
 * where the walk would have taken it and asks the brain again.
 *
 * A PLAYER NOBODY POSSESSES, at the origin, and an Imp it summoned: the minion table's ordinary walking row.
 */
namespace CataclysmMinionLeashTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	/** A player at the origin and a minion of `Row` it summoned at `Where`, with its brain. One set-up check. */
	struct FLeashed
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmMinion* Minion = nullptr;
		ACataclysmEnemyController* Brain = nullptr;

		bool IsComplete() const { return Player && Minion && Brain; }

		/** Puts the minion where its walk would have taken it. */
		void MoveMinionTo(float Metres) const { Minion->SetActorLocation(FVector(Metres * M, 0.0f, 0.0f)); }

		float MetresApart() const
		{
			return FVector::Dist2D(Minion->GetActorLocation(), Player->GetActorLocation()) / M;
		}
	};

	FLeashed SpawnLeashed(FAutomationTestBase& Test, UWorld* World, float Metres, const TCHAR* Row = TEXT("Imp"))
	{
		FLeashed Made;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Made.Player = World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
																   FVector::ZeroVector, FRotator::ZeroRotator, Params);
		Made.Minion = Made.Player ? ACataclysmMinion::Spawn(Made.Player, FVector(Metres * M, 0.0f, 0.0f),
															/*Lifetime=*/60.0f, /*bBurns=*/false, Row)
								  : nullptr;
		Made.Brain = Made.Minion ? Cast<ACataclysmEnemyController>(Made.Minion->GetController()) : nullptr;
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a player, and its %s minion with a brain, %.0f m off"), Row,
											Metres),
						   Made.IsComplete()))
		{
			return FLeashed();
		}
		return Made;
	}

	/** A monster standing `Metres` from the minion, across the line, with health to be fought. */
	ACataclysmEnemyCharacter* SpawnEnemyBeside(UWorld* World, const ACataclysmMinion* Minion, float Metres)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Minion->GetActorLocation() + FVector(0.0f, Metres * M, 0.0f),
			FRotator::ZeroRotator, Params);
		if (Enemy)
		{
			Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Enemy->SetHealth(100000.0f);
		}
		return Enemy;
	}

	/** Puts the enemy 2 m from wherever the minion now stands, so the minion always has someone in reach. */
	void KeepEnemyBeside(ACataclysmEnemyCharacter* Enemy, const ACataclysmMinion* Minion)
	{
		Enemy->SetActorLocation(Minion->GetActorLocation() + FVector(0.0f, 2.0f * M, 0.0f));
	}

	FString ActionName(ECataclysmBrainAction Action)
	{
		return UEnum::GetValueAsString(Action);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashBreakAndResumeTest,
	"Cataclysm.MinionLeash.PastTwentyMetresAMinionDropsItsTargetWalksBackAndFightsAgainWithinTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The issue's first case. An Imp 25 m from its player, a monster 2 m from it: it drops the monster and walks back. At
 * 15 m, the monster still 2 m from it, it is still walking back (the gap between the two distances). At 9 m it fights the
 * monster again. CONTROL: at 9 m it chooses the monster, so the empty target at 25 m and 15 m is the leash's doing.
 */
bool FCataclysmMinionLeashBreakAndResumeTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 25.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 2.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 2 m from the minion"), Enemy))
	{
		return false;
	}

	ECataclysmBrainAction Action = Leashed.Brain->Think();
	TestEqual(FString::Printf(TEXT("**25 m off, the minion walks back** (%s)"), *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestTrue(TEXT("its brain says it is returning"), Leashed.Brain->IsReturningToCommander());
	TestNull(TEXT("**and it dropped the monster 2 m from it**"), Leashed.Brain->CurrentTarget.Get());

	Leashed.MoveMinionTo(15.0f);
	KeepEnemyBeside(Enemy, Leashed.Minion);
	Action = Leashed.Brain->Think();
	TestEqual(FString::Printf(TEXT("**15 m off, inside the break-off distance, it is still walking back** (%s)"),
							  *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestNull(TEXT("and it still ignores the monster 2 m from it"), Leashed.Brain->CurrentTarget.Get());

	Leashed.MoveMinionTo(9.0f);
	KeepEnemyBeside(Enemy, Leashed.Minion);
	Action = Leashed.Brain->Think();
	TestNotEqual(FString::Printf(TEXT("**9 m off, it has stopped walking back** (%s)"), *ActionName(Action)),
				 static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestFalse(TEXT("its brain no longer says it is returning"), Leashed.Brain->IsReturningToCommander());
	TestTrue(TEXT("**CONTROL: and it goes after the monster again**"), Leashed.Brain->CurrentTarget.Get() == Enemy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashMageTest,
	"Cataclysm.MinionLeash.ASkeletalMageCastingAtAnEnemyStopsAndWalksBackPastTwentyMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2997, "the skelly mages from bone choir walk way too slow". Asked, the owner answered "Behind during fights"
 * (2026-11-29): a Skeletal Mage reaches 9 m, so it stands and casts at an enemy while the player moves on. Bone Choir's
 * mage kind, 25 m from its player, an enemy 6 m from it and within its reach: it drops the enemy and walks back. At 9 m,
 * the enemy still 6 m from it, it casts at the enemy again. CONTROL: at 9 m it chooses the enemy, so the empty target at
 * 25 m is the leash's doing and not the enemy being out of its notice.
 */
bool FCataclysmMinionLeashMageTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Mage = SpawnLeashed(*this, World, 25.0f, TEXT("SkeletalMage"));
	ACataclysmEnemyCharacter* Enemy = Mage.IsComplete() ? SpawnEnemyBeside(World, Mage.Minion, 6.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: an enemy 6 m from the mage, within its 9 m reach"), Enemy)
		|| !TestEqual(TEXT("set-up: Bone Choir's mage kind"), Mage.Minion->TypeName, FString(TEXT("SkeletalMage"))))
	{
		return false;
	}

	ECataclysmBrainAction Action = Mage.Brain->Think();
	TestEqual(FString::Printf(TEXT("**25 m off, the mage stops casting and walks back** (%s)"), *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestNull(TEXT("**and it dropped the enemy in its reach**"), Mage.Brain->CurrentTarget.Get());

	Mage.MoveMinionTo(9.0f);
	Enemy->SetActorLocation(Mage.Minion->GetActorLocation() + FVector(0.0f, 6.0f * M, 0.0f));
	Action = Mage.Brain->Think();
	TestNotEqual(FString::Printf(TEXT("9 m off, it has stopped walking back (%s)"), *ActionName(Action)),
				 static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestTrue(TEXT("**CONTROL: and it goes after the enemy 6 m from it again**"), Mage.Brain->CurrentTarget.Get() == Enemy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashFifteenTest,
	"Cataclysm.MinionLeash.AMinionFifteenMetresOffIsLeftAsItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The issue's second case. An Imp 15 m from its player, a monster 2 m from it: no change, it goes after the monster. */
bool FCataclysmMinionLeashFifteenTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 15.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 2.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 2 m from the minion"), Enemy))
	{
		return false;
	}

	const ECataclysmBrainAction Action = Leashed.Brain->Think();
	TestNotEqual(FString::Printf(TEXT("**15 m off, the minion does not walk back** (%s)"), *ActionName(Action)),
				 static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestFalse(TEXT("its brain does not say it is returning"), Leashed.Brain->IsReturningToCommander());
	TestTrue(TEXT("**and it goes after the monster 2 m from it**"), Leashed.Brain->CurrentTarget.Get() == Enemy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashGadgetTest,
	"Cataclysm.MinionLeash.AGadgetThatStaysWhereItIsPutIsNotLeashed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Bolt Turret, which stays where it is put, 25 m from its player: the leash leaves it alone, and it is not moved. */
bool FCataclysmMinionLeashGadgetTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 25.0f, TEXT("BoltTurret"));
	if (!Leashed.IsComplete()
		|| !TestTrue(TEXT("set-up: a Bolt Turret stays where it is put"), Leashed.Minion->StaysWhereItIsPut()))
	{
		return false;
	}

	const ECataclysmBrainAction Action = Leashed.Brain->Think();
	TestNotEqual(FString::Printf(TEXT("**a gadget 25 m off does not walk back** (%s)"), *ActionName(Action)),
				 static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestFalse(TEXT("its brain does not say it is returning"), Leashed.Brain->IsReturningToCommander());
	TestEqual(TEXT("and it was not moved"), Leashed.MetresApart(), 25.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashReturnSpeedTest,
	"Cataclysm.MinionLeash.AReturningMinionWalksAtOneAndAHalfTimesThePlayersSpeedAndAtOneAndAQuarterOnceItResumes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3039, the owner: "They should just stop what they're doing and run a little faster to catch up". An Imp 25 m
 * off breaks off and walks at 1.5 times its player's speed; brought within 10 m it fights again and walks at 1.25 times.
 * CONTROL: before it breaks off, 15 m off, it walks at 1.25 times, so the 1.5 is the leash's doing.
 */
bool FCataclysmMinionLeashReturnSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 15.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	const float PlayerSpeed = Leashed.Player->GetCharacterMovement()->MaxWalkSpeed;
	const auto MinionSpeed = [&Leashed]()
	{
		Leashed.Minion->RefreshWalkSpeed();
		return Leashed.Minion->GetCharacterMovement()->MaxWalkSpeed;
	};

	Leashed.Brain->Think();
	TestEqual(TEXT("CONTROL: 15 m off and not returning, it walks at 1.25 times its player's speed"), MinionSpeed(),
			  PlayerSpeed * 1.25f, 0.01f);

	Leashed.MoveMinionTo(25.0f);
	Leashed.Brain->Think();
	if (!TestTrue(TEXT("set-up: 25 m off, it walks back"), Leashed.Brain->IsReturningToCommander()))
	{
		return false;
	}
	TestEqual(TEXT("**walking back, it walks at 1.5 times its player's speed**"), MinionSpeed(), PlayerSpeed * 1.5f,
			  0.01f);

	Leashed.MoveMinionTo(9.0f);
	Leashed.Brain->Think();
	TestFalse(TEXT("set-up: 9 m off, it fights again"), Leashed.Brain->IsReturningToCommander());
	TestEqual(TEXT("**and walks at 1.25 times again**"), MinionSpeed(), PlayerSpeed * 1.25f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashNeverPlacedTest,
	"Cataclysm.MinionLeash.AMinionFortyFiveMetresBehindIsNotPlacedBesideItsPlayerAndWalksBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3039, the owner: "I don't want the minion leash to teleport your minions to you." An Imp 45 m off walks back and
 * stays 45 m off; 3.1 s later, no nearer, it still walks back and has not been moved. Until #3039 it was placed beside
 * its player in both cases.
 */
bool FCataclysmMinionLeashNeverPlacedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Far = SpawnLeashed(*this, World, 45.0f);
	if (!Far.IsComplete())
	{
		return false;
	}

	const ECataclysmBrainAction Action = Far.Brain->Think();
	TestEqual(FString::Printf(TEXT("45 m off, it walks back (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Returning));
	TestEqual(TEXT("**and it is not placed beside its player: still 45 m off**"), Far.MetresApart(), 45.0f, 0.01f);

	World->TimeSeconds += 3.1;
	Far.Brain->Think();
	TestTrue(TEXT("3.1 s later and no nearer, it is still walking back"), Far.Brain->IsReturningToCommander());
	TestEqual(TEXT("**and still not placed: 45 m off**"), Far.MetresApart(), 45.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
