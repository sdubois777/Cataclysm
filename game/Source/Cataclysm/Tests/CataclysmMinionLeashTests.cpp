// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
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
		// IT ACTS FROM THE FIRST MOMENT: how it rises or unfolds is no matter of these tests.
		Made.Minion->StandsReady();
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

/**
 * The issue's second case. An Imp 15 m from its player, a monster 3 m beyond it along the same line, 18 m from the
 * player: no change, it goes after the monster. Until slice M2's window B the monster stood 2 m to the Imp's side, its
 * centre 15.13 m from the player and its capsule inside the Imp's 15 m notice measured from the player, so the threat
 * choice's search from the player found it and the test no longer needed the minion's own reach. At 18 m only the
 * minion's own reach finds it.
 */
bool FCataclysmMinionLeashFifteenTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 15.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 0.0f) : nullptr;
	if (Enemy)
	{
		Enemy->SetActorLocation(Leashed.Minion->GetActorLocation() + FVector(3.0f * M, 0.0f, 0.0f));
	}
	if (!TestNotNull(TEXT("set-up: a monster 3 m beyond the minion, 18 m from the player"), Enemy))
	{
		return false;
	}

	const ECataclysmBrainAction Action = Leashed.Brain->Think();
	TestNotEqual(FString::Printf(TEXT("**15 m off, the minion does not walk back** (%s)"), *ActionName(Action)),
				 static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning));
	TestFalse(TEXT("its brain does not say it is returning"), Leashed.Brain->IsReturningToCommander());
	TestTrue(TEXT("**and it goes after the monster 3 m from it**"), Leashed.Brain->CurrentTarget.Get() == Enemy);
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

/**
 * Issue #3039, reopened 2026-12-02. The owner: "I was able to constantly outrun them by just using my movement ability
 * and they were never with me". The coordinating session's ruling: a returning minion walks at 1.5 times the GREATER of
 * its player's walk and the player's travel speed over the last 3 s, measured from the player's position, blinks
 * included; the 1.25 share applies only while that travel speed is not above the walk.
 *
 * THE TRAVEL SPEED IS READ FROM THE PLAYER'S ABILITY SYSTEM, which a player holds through its player state, so these
 * tests possess their player, as `CataclysmDungeonModifierEffectsTests.cpp`'s `FPossessedPlayer` does. The player is
 * sampled where a test says so, by `UCataclysmMovement::SampleStep`, as its own 0.25 s step samples it in play, with the
 * world's clock moved by hand between samples.
 */
namespace CataclysmMinionLeashTest
{
	/** A possessed player at the origin, its ability system, and an Imp it summoned at `Metres` along X, with its brain. */
	struct FTravelLeashed
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* Abilities = nullptr;
		ACataclysmMinion* Minion = nullptr;
		ACataclysmEnemyController* Brain = nullptr;

		bool IsComplete() const { return Player && Abilities && Minion && Brain; }

		float PlayerWalk() const { return Player->GetCharacterMovement()->MaxWalkSpeed; }

		/** Moves the player `Cm` along X. `bRelocated` tells the game it was put there at once, as every blink does. */
		void MovePlayer(float Cm, bool bRelocated) const
		{
			const FVector Was = Player->GetActorLocation();
			Player->SetActorLocation(Was + FVector(Cm, 0.0f, 0.0f));
			if (bRelocated)
			{
				UCataclysmMovement::NoteRelocatedInstantly(Player, Was);
			}
		}

		/** Puts the minion at `X` cm, keeping its own height, where its walk would have taken it. */
		void PutMinionAtX(double X) const
		{
			const FVector At = Minion->GetActorLocation();
			Minion->SetActorLocation(FVector(X, At.Y, At.Z));
		}

		/** The minion's walking speed now, refreshed as its tick refreshes it every frame. */
		float MinionSpeed() const
		{
			Minion->RefreshWalkSpeed();
			return Minion->GetCharacterMovement()->MaxWalkSpeed;
		}

		float MetresApartFromPlayer() const
		{
			return FVector::Dist2D(Minion->GetActorLocation(), Player->GetActorLocation()) / M;
		}
	};

	FTravelLeashed SpawnTravelLeashed(FAutomationTestBase& Test, UWorld* World, float Metres)
	{
		FTravelLeashed Made;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Made.Player = World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
																   FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (State && Controller && Made.Player)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Made.Player);
			Made.Abilities = Cast<UCataclysmAbilitySystemComponent>(Made.Player->GetAbilitySystemComponent());
			Made.Minion = ACataclysmMinion::Spawn(Made.Player, FVector(Metres * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
												  /*bBurns=*/false, TEXT("Imp"));
			Made.Brain = Made.Minion ? Cast<ACataclysmEnemyController>(Made.Minion->GetController()) : nullptr;
		}
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a possessed player with an ability system, and its Imp with a "
												 "brain, %.0f m along"), Metres),
						   Made.IsComplete()))
		{
			return FTravelLeashed();
		}
		Made.Minion->StandsReady();
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashBlinkSpeedTest,
	"Cataclysm.MinionLeash.APlayerWhoBlinksThirtyMetresInASecondGivesAReturningMinionMoreThanOneAndAHalfTimesItsWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Imp 25 m behind its player walks back. The player is put 30 m on in one 1 s step, as a blink puts it, and the game
 * told so. The player's travel speed reads 3000 cm/s, and the returning Imp walks at 1.5 times that, above 1.5 times the
 * walk. A second Imp 2 m from where the player landed, not walking back, walks at the same 1.5 times the travel speed:
 * the 1.25 share is only for a player not travelling faster than it walks. CONTROL: before the blink the returning Imp
 * walks at exactly 1.5 times the walk, so the rise is the blink's doing.
 */
bool FCataclysmMinionLeashBlinkSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, -25.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	const float Walk = Leashed.PlayerWalk();

	// THE FIRST SAMPLE ONLY REMEMBERS WHERE THE PLAYER STANDS.
	UCataclysmMovement::SampleStep(Leashed.Player);
	Leashed.Brain->Think();
	if (!TestTrue(TEXT("set-up: 25 m behind, the Imp walks back"), Leashed.Brain->IsReturningToCommander()))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: before the blink, it walks at exactly 1.5 times its player's walk"), Leashed.MinionSpeed(),
			  Walk * 1.5f, 0.01f);

	Leashed.MovePlayer(30.0f * M, /*bRelocated=*/true);
	World->TimeSeconds += 1.0;
	UCataclysmMovement::SampleStep(Leashed.Player);
	Leashed.Brain->Think();
	TestTrue(TEXT("set-up: 55 m behind now, it still walks back"), Leashed.Brain->IsReturningToCommander());

	const float Travel = ACataclysmEnemyController::CommanderTravelSpeedCmPerSecond(Leashed.Player);
	TestEqual(TEXT("**the player's travel speed counts the blink: 30 m in the 1 s step, 3000 cm/s**"), Travel, 3000.0f,
			  0.5f);
	const float Speed = Leashed.MinionSpeed();
	TestTrue(FString::Printf(TEXT("**the returning Imp walks faster than 1.5 times its player's walk (%.0f cm/s "
								  "against %.0f)**"),
							 Speed, Walk * 1.5f),
			 Speed > Walk * 1.5f + 1.0f);
	TestEqual(TEXT("**at 1.5 times the travel speed, 4500 cm/s**"), Speed, 4500.0f, 1.0f);

	// A SECOND IMP, A FRESH ACTOR, 2 M FROM WHERE THE PLAYER LANDED: it does not walk back.
	ACataclysmMinion* Near = ACataclysmMinion::Spawn(Leashed.Player, FVector(28.0f * M, 0.0f, 0.0f),
													 /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
	ACataclysmEnemyController* NearBrain = Near ? Cast<ACataclysmEnemyController>(Near->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a second Imp with a brain 2 m from the player"), NearBrain))
	{
		return false;
	}
	Near->StandsReady();
	NearBrain->Think();
	TestFalse(TEXT("set-up: 2 m off, the second Imp is not walking back"), NearBrain->IsReturningToCommander());
	Near->RefreshWalkSpeed();
	TestEqual(TEXT("**and while its player travels faster than it walks, it too walks at 1.5 times the travel speed, "
				   "not 1.25 times the walk**"),
			  Near->GetCharacterMovement()->MaxWalkSpeed, 4500.0f, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashKeepsUpWithBlinksTest,
	"Cataclysm.MinionLeash.AMinionBehindAPlayerWhoKeepsBlinkingClosesToTenMetresWithinFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Imp 25 m behind a player who walks at its own walking speed and blinks 12 m (Veilstep's reach, the longest movement
 * skill's) at the end of every second. Stepped every 0.25 s, the sampler's own step: the clock moves, the player walks and
 * perhaps blinks, the sampler looks, the Imp walks a step at its speed, and its brain asks whether it is back within
 * 10 m. The time that takes is measured on the world's clock.
 *
 * THE WALK IS READ, NEVER ASSUMED. The possessed player's movement speed attribute sets it, 460 cm/s in window w3039
 * (`ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond`, 400, holds only until the attributes arrive).
 *
 * THE FIGURES, AT 460. The player covers 4.6 m walked plus 12 m blinked each second, so its travel speed over 3 s reads
 * the walk plus 1200, 1660 cm/s, once a whole second has passed. The Imp walks at 1.5 times that, 2490 cm/s, closing
 * 8.3 m a second on average. Stepped exactly as here, a model of this loop closes the 15 m from 25 m to 10 m at 3.75 s
 * (also at 400; at 3.5 s for 500 and 600). N is 5 s, for margin. Before the fix the Imp walked at 1.5 times the walk,
 * 690 cm/s at 460, against the player's 1660, and never closed.
 */
bool FCataclysmMinionLeashKeepsUpWithBlinksTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	constexpr float Step = UCataclysmRegeneration::StepSeconds;
	constexpr float BlinkCm = 12.0f * M;
	constexpr int32 StepsPerBlink = 4;
	constexpr double WithinSeconds = 5.0;
	constexpr int32 MostSteps = 40;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, -25.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	const float Walk = Leashed.PlayerWalk();
	if (!TestTrue(FString::Printf(TEXT("set-up: the player walks, at %.1f cm/s"), Walk), Walk > 0.0f))
	{
		return false;
	}

	const double Start = World->GetTimeSeconds();
	UCataclysmMovement::SampleStep(Leashed.Player);
	Leashed.Brain->Think();
	if (!TestTrue(TEXT("set-up: 25 m behind, the Imp walks back"), Leashed.Brain->IsReturningToCommander()))
	{
		return false;
	}

	double ClosedAfter = -1.0;
	float LastTravel = 0.0f;
	float LastSpeed = 0.0f;
	for (int32 Index = 1; Index <= MostSteps; ++Index)
	{
		World->TimeSeconds += Step;
		Leashed.MovePlayer(Walk * Step, /*bRelocated=*/false);
		if (Index % StepsPerBlink == 0)
		{
			Leashed.MovePlayer(BlinkCm, /*bRelocated=*/true);
		}
		UCataclysmMovement::SampleStep(Leashed.Player);

		LastTravel = ACataclysmEnemyController::CommanderTravelSpeedCmPerSecond(Leashed.Player);
		LastSpeed = Leashed.MinionSpeed();
		const double PlayerX = Leashed.Player->GetActorLocation().X;
		Leashed.PutMinionAtX(FMath::Min(PlayerX, Leashed.Minion->GetActorLocation().X + LastSpeed * Step));

		Leashed.Brain->Think();
		if (!Leashed.Brain->IsReturningToCommander())
		{
			ClosedAfter = World->GetTimeSeconds() - Start;
			break;
		}
	}

	AddInfo(FString::Printf(TEXT("Closed to 10 m after %.2f s (-1 for never in %d steps); the player's travel speed "
								 "then %.0f cm/s, the Imp's speed %.0f cm/s, %.1f m apart."),
							ClosedAfter, MostSteps, LastTravel, LastSpeed, Leashed.MetresApartFromPlayer()));
	TestTrue(TEXT("**the Imp closes to within 10 m of a player who keeps blinking**"), ClosedAfter >= 0.0);
	TestTrue(FString::Printf(TEXT("**within %.0f s (it took %.2f s)**"), WithinSeconds, ClosedAfter),
			 ClosedAfter >= 0.0 && ClosedAfter <= WithinSeconds);
	// THE WALK PLUS THE BLINK EACH SECOND, read from the walk: 1660 cm/s at 460.
	const float ExpectedTravel = Walk + BlinkCm;
	TestEqual(FString::Printf(TEXT("and the travel speed it was measured from is the walk plus 12 m blinked each second, "
								   "%.0f cm/s"),
							  ExpectedTravel),
			  LastTravel, ExpectedTravel, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashWalkingPlayerControlTest,
	"Cataclysm.MinionLeash.AWalkingPlayerGivesAReturningMinionExactlyOneAndAHalfTimesItsWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL for the two above. A player walking at its own walking speed for 3 s, sampled every 0.25 s: its travel speed
 * reads its walk, and an Imp walking back walks at exactly 1.5 times the walk at every step, as before the reopening. A
 * second Imp 5 m from the player, not walking back, walks at 1.25 times the walk: a walking player's travel speed is not
 * above its walk.
 */
bool FCataclysmMinionLeashWalkingPlayerControlTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	constexpr float Step = UCataclysmRegeneration::StepSeconds;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, -25.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	const float Walk = Leashed.PlayerWalk();

	UCataclysmMovement::SampleStep(Leashed.Player);
	Leashed.Brain->Think();
	if (!TestTrue(TEXT("set-up: 25 m behind, the Imp walks back"), Leashed.Brain->IsReturningToCommander()))
	{
		return false;
	}

	int32 StepsAtOneAndAHalf = 0;
	constexpr int32 Steps = 12;
	float Travel = 0.0f;
	for (int32 Index = 1; Index <= Steps; ++Index)
	{
		World->TimeSeconds += Step;
		Leashed.MovePlayer(Walk * Step, /*bRelocated=*/false);
		UCataclysmMovement::SampleStep(Leashed.Player);
		Leashed.Brain->Think();
		Travel = ACataclysmEnemyController::CommanderTravelSpeedCmPerSecond(Leashed.Player);
		if (Leashed.Brain->IsReturningToCommander() && FMath::IsNearlyEqual(Leashed.MinionSpeed(), Walk * 1.5f, 0.01f))
		{
			++StepsAtOneAndAHalf;
		}
	}
	TestEqual(TEXT("the walking player's travel speed is its walk"), Travel, Walk, 0.01f);
	TestEqual(TEXT("**the returning Imp walked at exactly 1.5 times the walk at every one of the 12 steps**"),
			  StepsAtOneAndAHalf, Steps);

	ACataclysmMinion* Near = ACataclysmMinion::Spawn(
		Leashed.Player, Leashed.Player->GetActorLocation() - FVector(5.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
		/*bBurns=*/false, TEXT("Imp"));
	ACataclysmEnemyController* NearBrain = Near ? Cast<ACataclysmEnemyController>(Near->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a second Imp with a brain 5 m from the player"), NearBrain))
	{
		return false;
	}
	Near->StandsReady();
	NearBrain->Think();
	TestFalse(TEXT("set-up: 5 m off, the second Imp is not walking back"), NearBrain->IsReturningToCommander());
	Near->RefreshWalkSpeed();
	TestEqual(TEXT("**and it walks at 1.25 times the walk**"), Near->GetCharacterMovement()->MaxWalkSpeed, Walk * 1.25f,
			  0.01f);
	return true;
}

/**
 * Issue #3039, the owner's further answer: "The minions stick with me as long as I don't use a movement ability but when
 * they all stop to attack or wander off to attack something they lose out since I'm just rushing through the levels."
 * The coordinating session's ruling: while the player is TRAVELLING (`ACataclysmEnemyController::IsCommanderTravelling`,
 * travel speed above 1.1 times the walk), a minion picks from its ordinary search and from Guard the Master only what is
 * within 10 m of the PLAYER, measured from the player. A Quarry order, a taunt and a gadget are exempt.
 *
 * THE PLAYER IS MADE TRAVELLING THROUGH THE REAL RECORD: sampled where it stands, put 30 m on at once as a blink puts it
 * (and the game told so), and sampled again 1 s later, so its travel speed reads 3000 cm/s. Standing, it is sampled
 * twice 1 s apart where it stands, 0 cm/s. The minion and the monsters are then placed relative to where the player is.
 */
namespace CataclysmMinionLeashTest
{
	/** The player travelling through the record: 30 m blinked in a 1 s step. */
	void BlinkPlayerThirtyMetres(UWorld* World, const FTravelLeashed& Leashed)
	{
		UCataclysmMovement::SampleStep(Leashed.Player);
		Leashed.MovePlayer(30.0f * M, /*bRelocated=*/true);
		World->TimeSeconds += 1.0;
		UCataclysmMovement::SampleStep(Leashed.Player);
	}

	/** The player standing, through the record: sampled twice, 1 s apart, where it stands. */
	void StandPlayerOneSecond(UWorld* World, const FTravelLeashed& Leashed)
	{
		UCataclysmMovement::SampleStep(Leashed.Player);
		World->TimeSeconds += 1.0;
		UCataclysmMovement::SampleStep(Leashed.Player);
	}

	/** A point `X` and `Y` metres from where the player now stands, at the height the test stands everyone at. */
	FVector FromPlayer(const FTravelLeashed& Leashed, float X, float Y)
	{
		const FVector Player = Leashed.Player->GetActorLocation();
		return FVector(Player.X + X * M, Player.Y + Y * M, 0.0f);
	}

	/** A monster at `Where`, with health to be fought. */
	ACataclysmEnemyCharacter* SpawnEnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (Enemy)
		{
			Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Enemy->SetHealth(100000.0f);
		}
		return Enemy;
	}

	/** The Imp put 12 m on from the player and a monster spawned 15 m on, 3 m from the Imp. Null when not made. */
	ACataclysmEnemyCharacter* PlaceImpAndMonster(FAutomationTestBase& Test, UWorld* World, const FTravelLeashed& Leashed)
	{
		Leashed.Minion->SetActorLocation(FromPlayer(Leashed, 12.0f, 0.0f));
		ACataclysmEnemyCharacter* Enemy = SpawnEnemyAt(World, FromPlayer(Leashed, 15.0f, 0.0f));
		Test.TestNotNull(TEXT("set-up: a monster 15 m from the player and 3 m from its Imp"), Enemy);
		return Enemy;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashTravellingIgnoresFarTest,
	"Cataclysm.MinionLeash.WhileThePlayerTravelsAMinionLeavesAMonsterFifteenMetresFromThePlayerAndFollows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A travelling player, its Imp 12 m on, a monster 15 m from the player and 3 m from the Imp, well within the Imp's
 * notice. The Imp does not choose the monster and follows its player. Before the ruling it went after the monster.
 */
bool FCataclysmMinionLeashTravellingIgnoresFarTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, 12.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	BlinkPlayerThirtyMetres(World, Leashed);
	ACataclysmEnemyCharacter* Enemy = PlaceImpAndMonster(*this, World, Leashed);
	if (!Enemy
		|| !TestTrue(TEXT("set-up: the player is travelling"),
					 ACataclysmEnemyController::IsCommanderTravelling(Leashed.Player)))
	{
		return false;
	}

	const ECataclysmBrainAction Action = Leashed.Brain->Think();
	TestFalse(TEXT("set-up: 12 m off, the Imp is not walking back"), Leashed.Brain->IsReturningToCommander());
	TestNull(TEXT("**the Imp does not choose the monster 15 m from its travelling player**"),
			 Leashed.Brain->CurrentTarget.Get());
	TestEqual(FString::Printf(TEXT("**and it follows its player** (%s)"), *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Following));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashStandingKeepsFarTest,
	"Cataclysm.MinionLeash.WhileThePlayerStandsAMinionGoesAfterAMonsterFifteenMetresFromThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL for the test above: the same places, the player standing. The Imp chooses the monster 3 m from it. */
bool FCataclysmMinionLeashStandingKeepsFarTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, 12.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	StandPlayerOneSecond(World, Leashed);
	ACataclysmEnemyCharacter* Enemy = PlaceImpAndMonster(*this, World, Leashed);
	if (!Enemy
		|| !TestFalse(TEXT("set-up: the player is not travelling"),
					  ACataclysmEnemyController::IsCommanderTravelling(Leashed.Player)))
	{
		return false;
	}

	Leashed.Brain->Think();
	TestTrue(TEXT("**with its player standing, the Imp goes after the monster 3 m from it**"),
			 Leashed.Brain->CurrentTarget.Get() == Enemy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashTravellingPicksNearPlayerTest,
	"Cataclysm.MinionLeash.WhileThePlayerTravelsAMinionPicksAMonsterEightMetresFromThePlayerNotOneTwelve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A travelling player, its Imp 10 m on, monster A 12 m on (2 m from the Imp, 12 m from the player) and monster B 8 m to
 * the side of the player (8 m from it, about 12.8 m from the Imp). The Imp chooses B, within 10 m of the player, and not
 * A, the nearer to the Imp. Before the ruling it chose A, nearest to itself.
 */
bool FCataclysmMinionLeashTravellingPicksNearPlayerTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, 12.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	BlinkPlayerThirtyMetres(World, Leashed);
	Leashed.Minion->SetActorLocation(FromPlayer(Leashed, 10.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = SpawnEnemyAt(World, FromPlayer(Leashed, 12.0f, 0.0f));
	ACataclysmEnemyCharacter* Near = SpawnEnemyAt(World, FromPlayer(Leashed, 0.0f, 8.0f));
	if (!TestNotNull(TEXT("set-up: monster A, 12 m from the player"), Far)
		|| !TestNotNull(TEXT("set-up: monster B, 8 m from the player"), Near)
		|| !TestTrue(TEXT("set-up: the player is travelling"),
					 ACataclysmEnemyController::IsCommanderTravelling(Leashed.Player)))
	{
		return false;
	}

	const AActor* Chosen = Leashed.Brain->ChooseTarget();
	TestFalse(TEXT("**the Imp does not choose monster A, 12 m from its travelling player, though A is 2 m from it**"),
			  Chosen == Far);
	TestTrue(TEXT("**it chooses monster B, 8 m from the player**"), Chosen == Near);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashTravellingQuarryTest,
	"Cataclysm.MinionLeash.WhileThePlayerTravelsAQuarryFifteenMetresFromThePlayerIsStillObeyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The exemption. A travelling player, its Imp 12 m on, a monster 15 m on that the player marked as its Quarry. The Imp
 * chooses the marked monster: the player chose it, so the 10 m limit does not apply to it.
 */
bool FCataclysmMinionLeashTravellingQuarryTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, 12.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	BlinkPlayerThirtyMetres(World, Leashed);
	ACataclysmEnemyCharacter* Enemy = PlaceImpAndMonster(*this, World, Leashed);
	if (!Enemy
		|| !TestTrue(TEXT("set-up: the player is travelling"),
					 ACataclysmEnemyController::IsCommanderTravelling(Leashed.Player))
		|| !TestTrue(TEXT("set-up: the player's Quarry mark lands on the monster"),
					 UCataclysmSkillEffects::ApplyNamedEffect(Leashed.Player, Enemy, UCataclysmCommand::QuarryTag(),
															  /*DurationSeconds=*/12.0f, /*Magnitude=*/0.0f, NAME_None))
		|| !TestTrue(TEXT("set-up: and the Imp is ordered onto it"),
					 UCataclysmCommand::OrderedTargetFor(Leashed.Minion) == Enemy))
	{
		return false;
	}

	Leashed.Brain->Think();
	TestTrue(TEXT("**the Imp goes after its player's Quarry, 15 m from the travelling player**"),
			 Leashed.Brain->CurrentTarget.Get() == Enemy);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeashBelowTheMarginTest,
	"Cataclysm.MinionLeash.APlayerAtOnePointZeroFiveTimesItsWalkIsNotTravelling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3039, ruling (b): travelling means a travel speed above 1.1 times the walk, not merely above it. The player
 * moves 1.05 times its MEASURED walk in a 1 s step (483 cm at the 460 cm/s window w3039 measured), so its travel speed is
 * 1.05 times its walk. It is not travelling. Its Imp, 12 m on and not walking back, walks at 1.25 times the walk (575 at
 * 460), and still goes after a monster 15 m from the player and 3 m from the Imp. With a strict "above the walk" the
 * player would be travelling: the Imp would walk at 1.5 times 1.05 times the walk and would leave the monster.
 */
bool FCataclysmMinionLeashBelowTheMarginTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FTravelLeashed Leashed = SpawnTravelLeashed(*this, World, 12.0f);
	if (!Leashed.IsComplete())
	{
		return false;
	}
	// THE WALK IS READ, NEVER ASSUMED: the possessed player's movement speed attribute sets it.
	const float Walk = Leashed.PlayerWalk();
	if (!TestTrue(FString::Printf(TEXT("set-up: the player walks, at %.1f cm/s"), Walk), Walk > 0.0f))
	{
		return false;
	}
	const float Travel = 1.05f * Walk;

	UCataclysmMovement::SampleStep(Leashed.Player);
	// 1.05 TIMES THE WALK, IN CENTIMETRES, IN THE 1 S STEP THAT FOLLOWS.
	Leashed.MovePlayer(Travel, /*bRelocated=*/false);
	World->TimeSeconds += 1.0;
	UCataclysmMovement::SampleStep(Leashed.Player);
	ACataclysmEnemyCharacter* Enemy = PlaceImpAndMonster(*this, World, Leashed);
	if (!Enemy
		|| !TestEqual(FString::Printf(TEXT("set-up: the player's travel speed is 1.05 times its walk, %.1f cm/s"),
									  Travel),
					  ACataclysmEnemyController::CommanderTravelSpeedCmPerSecond(Leashed.Player), Travel, 0.5f))
	{
		return false;
	}

	TestFalse(TEXT("**at 1.05 times its walk, the player is not travelling**"),
			  ACataclysmEnemyController::IsCommanderTravelling(Leashed.Player));
	Leashed.Brain->Think();
	TestFalse(TEXT("set-up: 12 m off, the Imp is not walking back"), Leashed.Brain->IsReturningToCommander());
	TestTrue(TEXT("**its Imp still goes after the monster 15 m from the player**"),
			 Leashed.Brain->CurrentTarget.Get() == Enemy);
	TestEqual(FString::Printf(TEXT("**and walks at 1.25 times the walk, %.1f cm/s**"), Walk * 1.25f),
			  Leashed.MinionSpeed(), Walk * 1.25f, 0.01f);
	return true;
}

/**
 * A minion that cannot get back attacks what is beside it. Issue #3024.
 *
 * THE OWNER, 2026-12-02, verbatim: "My skelly mages seem to be dumb and get stuck staring at walls for entire floors.
 * Something with their pathing isn't working right." In the owner's logs of 2026-12-18 to 2026-12-21 a minion on its way
 * back to its player stood for four seconds or more 68 times, and an enemy struck it in 67 of them. A returning minion
 * notices nobody, so one shut in by enemies neither walked nor fought.
 *
 * THESE TESTS DO NOT SHOW A MINION BLOCKED BY BODIES: no automation test here ticks a walk. A minion that is not moved
 * between two thinking passes is what a blocked one looks like to its brain.
 */
namespace CataclysmMinionLeashTest
{
	/** Longer than the second a returning minion must stand before it attacks, and shorter than two of them. */
	constexpr double PastTheHeldSecond = 1.1;

	/** Breaks the minion off its player: one thinking pass past 20 m. Whether it is then walking back. */
	bool BreakOff(FAutomationTestBase& Test, const ACataclysmEnemyController* Brain, ECataclysmBrainAction Action)
	{
		return Test.TestEqual(*FString::Printf(TEXT("set-up: past 20 m, it walks back (%s)"), *ActionName(Action)),
							  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::Returning))
			&& Test.TestTrue(TEXT("set-up: and its brain says so"), Brain->IsReturningToCommander());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldAttacksTest,
	"Cataclysm.MinionHeldBack.AMinionThatCannotMoveOnItsWayBackAttacksTheMonsterBesideItUntilItCan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Imp 25 m from its player, a monster 1.5 m from it, inside its 2 m reach. Half a second without moving: it attacks
 * nobody. A second: it attacks the monster, and is still walking back. Moved a metre and a half: it attacks nobody again,
 * though its attack interval has passed.
 */
bool FCataclysmMinionHeldAttacksTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 25.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 1.5f) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 1.5 m from the minion"), Enemy)
		|| !TestTrue(TEXT("set-up: within its reach"), ACataclysmEnemyController::IsInReach(Leashed.Minion, Enemy))
		|| !BreakOff(*this, Leashed.Brain, Leashed.Brain->Think()))
	{
		return false;
	}

	World->TimeSeconds += 0.5;
	Leashed.Brain->Think();
	TestEqual(TEXT("half a second without moving, it has attacked nobody"), Leashed.Brain->AttacksOrdered, 0);

	World->TimeSeconds += PastTheHeldSecond - 0.5;
	const ECataclysmBrainAction Held = Leashed.Brain->Think();
	TestEqual(TEXT("**after a second without moving, it attacks the monster beside it**"),
			  Leashed.Brain->AttacksOrdered, 1);
	TestEqual(FString::Printf(TEXT("and that is what it is doing (%s)"), *ActionName(Held)), static_cast<int32>(Held),
			  static_cast<int32>(ECataclysmBrainAction::Attacking));
	TestTrue(TEXT("**and it is still on its way back**"), Leashed.Brain->IsReturningToCommander());
	TestNull(TEXT("having chosen nobody to go after"), Leashed.Brain->CurrentTarget.Get());

	World->TimeSeconds += PastTheHeldSecond;
	Leashed.Brain->Think();
	TestEqual(TEXT("still held, it attacks again when its attack interval has passed"), Leashed.Brain->AttacksOrdered, 2);

	World->TimeSeconds += PastTheHeldSecond;
	Leashed.MoveMinionTo(23.5f);
	Enemy->SetActorLocation(Leashed.Minion->GetActorLocation() + FVector(0.0f, 1.5f * M, 0.0f));
	const ECataclysmBrainAction Free = Leashed.Brain->Think();
	TestEqual(TEXT("**once it has moved a metre it attacks nobody, the monster still beside it**"),
			  Leashed.Brain->AttacksOrdered, 2);
	TestEqual(FString::Printf(TEXT("and only walks back (%s)"), *ActionName(Free)), static_cast<int32>(Free),
			  static_cast<int32>(ECataclysmBrainAction::Returning));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldMovingTest,
	"Cataclysm.MinionHeldBack.AMinionGettingBackAttacksNobodyOnTheWay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. The leash is unchanged for a minion that can walk: an Imp moved 1.5 m closer every half second for three
 * seconds, a monster always 1.5 m from it, attacks nobody.
 */
bool FCataclysmMinionHeldMovingTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 25.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 1.5f) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 1.5 m from the minion"), Enemy)
		|| !BreakOff(*this, Leashed.Brain, Leashed.Brain->Think()))
	{
		return false;
	}

	for (int32 Step = 1; Step <= 6; ++Step)
	{
		World->TimeSeconds += 0.5;
		Leashed.MoveMinionTo(25.0f - 1.5f * Step);
		Enemy->SetActorLocation(Leashed.Minion->GetActorLocation() + FVector(0.0f, 1.5f * M, 0.0f));
		Leashed.Brain->Think();
	}
	TestTrue(TEXT("set-up: 16 m off, it is still on its way back"), Leashed.Brain->IsReturningToCommander());
	TestEqual(TEXT("**three seconds of walking past monsters, and it attacked none**"), Leashed.Brain->AttacksOrdered, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldAloneTest,
	"Cataclysm.MinionHeldBack.AMinionHeldWithNobodyInReachOnlyWalksBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** CONTROL. An Imp that does not move for five seconds, the nearest monster 4 m off and out of its 2 m reach. */
bool FCataclysmMinionHeldAloneTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Leashed = SpawnLeashed(*this, World, 25.0f);
	ACataclysmEnemyCharacter* Enemy = Leashed.IsComplete() ? SpawnEnemyBeside(World, Leashed.Minion, 4.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 4 m from the minion"), Enemy)
		|| !BreakOff(*this, Leashed.Brain, Leashed.Brain->Think()))
	{
		return false;
	}

	ECataclysmBrainAction Action = ECataclysmBrainAction::Idle;
	for (int32 Pass = 0; Pass < 5; ++Pass)
	{
		World->TimeSeconds += 1.0;
		Action = Leashed.Brain->Think();
	}
	TestEqual(TEXT("**with nobody in its reach it attacks nobody**"), Leashed.Brain->AttacksOrdered, 0);
	TestEqual(FString::Printf(TEXT("and walks back (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Returning));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldMageTest,
	"Cataclysm.MinionHeldBack.ASkeletalMageThatCannotMoveOnItsWayBackCastsAtAnEnemySixMetresAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The owner's own case: Bone Choir's Skeletal Mage, 25 m off, an enemy 6 m from it and within its 9 m reach. */
bool FCataclysmMinionHeldMageTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeashed Mage = SpawnLeashed(*this, World, 25.0f, TEXT("SkeletalMage"));
	ACataclysmEnemyCharacter* Enemy = Mage.IsComplete() ? SpawnEnemyBeside(World, Mage.Minion, 6.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: an enemy 6 m from the mage"), Enemy)
		|| !BreakOff(*this, Mage.Brain, Mage.Brain->Think()))
	{
		return false;
	}

	World->TimeSeconds += PastTheHeldSecond;
	Mage.Brain->Think();
	TestEqual(TEXT("**after a second without moving, the mage casts at the enemy**"), Mage.Brain->AttacksOrdered, 1);
	TestTrue(TEXT("and is still on its way back"), Mage.Brain->IsReturningToCommander());
	return true;
}

namespace CataclysmMinionLeashTest
{
	/** A commander at the origin, a Succubus it has taken 25 m off, walking back to it, and a monster 6 m from her. */
	struct FHeldThrall
	{
		ACataclysmEnemyCharacter* Commander = nullptr;
		ACataclysmSuccubusCharacter* Thrall = nullptr;
		ACataclysmEnemyCharacter* Enemy = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
	};

	/** Spawns them. False, having said which, when a part of it failed. */
	bool SpawnHeldThrall(FAutomationTestBase& Test, UWorld* World, FHeldThrall& Out)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Out.Commander = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		// FACING THE MONSTER, +Y of it: nothing here ticks a turn, and Soulfire is not begun until it faces its target.
		Out.Thrall = World->SpawnActor<ACataclysmSuccubusCharacter>(ACataclysmSuccubusCharacter::StaticClass(),
			FVector(25.0f * M, 0.0f, 0.0f), FRotator(0.0f, 90.0f, 0.0f), Params);
		if (!Test.TestNotNull(TEXT("set-up: a commander"), Out.Commander)
			|| !Test.TestNotNull(TEXT("set-up: a Succubus"), Out.Thrall))
		{
			return false;
		}
		Out.Commander->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Out.Thrall->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Out.Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(),
			FVector(25.0f * M, 6.0f * M, 0.0f), FRotator::ZeroRotator, Params);
		Out.Brain = Cast<ACataclysmEnemyController>(Out.Thrall->GetController());
		if (!Test.TestNotNull(TEXT("set-up: a monster 6 m from it"), Out.Enemy)
			|| !Test.TestNotNull(TEXT("set-up: its brain"), Out.Brain))
		{
			return false;
		}
		Out.Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Out.Enemy->SetHealth(100000.0f);
		return Test.TestTrue(TEXT("set-up: the commander takes it"),
							 UCataclysmCommand::Subjugate(Out.Commander, Out.Thrall))
			&& BreakOff(Test, Out.Brain, Out.Brain->Think());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldThrallTest,
	"Cataclysm.MinionHeldBack.ATakenSuccubusThatCannotMoveOnItsWayBackFiresTheBoltItBegan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A thrall whose basic attack is a wind-up. A Succubus taken by a commander, 25 m from it, a monster 6 m from it: after a
 * second without moving it begins Soulfire, its basic attack and not its Wither, goes on winding up on the next pass
 * rather than being walked out of it, and fires.
 */
bool FCataclysmMinionHeldThrallTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FHeldThrall Held;
	if (!SpawnHeldThrall(*this, World, Held))
	{
		return false;
	}
	const ACataclysmSuccubusCharacter* Thrall = Held.Thrall;
	ACataclysmEnemyController* Brain = Held.Brain;

	World->TimeSeconds += PastTheHeldSecond;
	ECataclysmBrainAction Action = Brain->Think();
	if (!TestEqual(FString::Printf(TEXT("**after a second without moving, it begins an attack** (%s)"), *ActionName(Action)),
				   static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::WindingUp)))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Thrall->EnemyAbilities();
	TestTrue(TEXT("and it is its basic attack"),
			 Abilities.IsValidIndex(Brain->WindingUpAbility) && Abilities[Brain->WindingUpAbility].bIsBasicAttack);

	World->TimeSeconds += 0.25;
	Action = Brain->Think();
	TestEqual(FString::Printf(TEXT("**on the next pass it is still winding up, not walked out of it** (%s)"),
							  *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::WindingUp));
	TestEqual(TEXT("and has fired nothing yet"), Brain->AbilitiesUsed, 0);

	World->TimeSeconds += 0.3;
	Brain->Think();
	TestEqual(TEXT("**and when the wind-up is over it fires**"), Brain->AbilitiesUsed, 1);
	TestTrue(TEXT("still on its way back"), Brain->IsReturningToCommander());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionHeldThrallQuarryTest,
	"Cataclysm.MinionHeldBack.ATakenSuccubusHeldBesideItsCommandersQuarryCastsAgainSoonerAndDoesNotSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same Succubus, the monster marked as its commander's Quarry, which makes it attack that monster 1.3 times as often.
 * It fires, and once that shorter interval has passed and its ordinary one has not, it begins its next Soulfire. Written
 * first, before the change it asks for: its abilities waited for the ordinary interval and its plain attack for the
 * shorter one, so it struck a blow at a monster 6 m away in place of the bolt.
 */
bool FCataclysmMinionHeldThrallQuarryTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeashTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FHeldThrall Held;
	if (!SpawnHeldThrall(*this, World, Held)
		|| !TestTrue(TEXT("set-up: the commander's Quarry mark lands on the monster"),
					 UCataclysmSkillEffects::ApplyNamedEffect(Held.Commander, Held.Enemy, UCataclysmCommand::QuarryTag(),
															  /*DurationSeconds=*/60.0f, /*Magnitude=*/0.0f, NAME_None)))
	{
		return false;
	}
	const float Ordinary = Held.Thrall->SecondsBetweenAttacks();
	const float Hurried = Ordinary * UCataclysmCommand::AttackIntervalScaleFor(Held.Thrall, Held.Enemy);
	if (!TestTrue(FString::Printf(TEXT("set-up: it attacks the marked monster every %.2f s and any other every %.2f s"),
								  Hurried, Ordinary),
				  Hurried > 0.0f && Hurried < 0.9f * Ordinary))
	{
		return false;
	}

	World->TimeSeconds += PastTheHeldSecond;
	Held.Brain->Think();
	World->TimeSeconds += ACataclysmSuccubusCharacter::SoulfireWindUpSeconds + 0.05f;
	Held.Brain->Think();
	if (!TestEqual(TEXT("set-up: it has fired once"), Held.Brain->AbilitiesUsed, 1))
	{
		return false;
	}

	World->TimeSeconds += 0.5f * (Hurried + Ordinary);
	const ECataclysmBrainAction Action = Held.Brain->Think();
	TestEqual(FString::Printf(TEXT("**half way between the two intervals it begins its next bolt** (%s)"),
							  *ActionName(Action)),
			  static_cast<int32>(Action), static_cast<int32>(ECataclysmBrainAction::WindingUp));
	TestEqual(TEXT("**and has struck no plain blow**"), Held.Brain->AttacksOrdered, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
