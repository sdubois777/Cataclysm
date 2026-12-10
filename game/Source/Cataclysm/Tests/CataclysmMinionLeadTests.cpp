// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"

/**
 * The minion lead. 2026-12-02.
 *
 * THE OWNER, verbatim: "You know what the biggest problem is with minions in arpgs? They're always lagging behind. They
 * never move ahead of you to clear the way so you end up stopping and waiting for them to get close enough to aggro on
 * what's ahead." The owner chose "Lead toward cursor". While a player moves (velocity above half its walk, or travelling
 * as issue #3039 measures it), its minions walk to a point 6 m ahead of it toward the cursor, or to the cursor when it
 * is nearer, and look for an enemy within 10 m of that point before anything else. `docs/DECISIONS.md` has the rulings.
 *
 * A PLAYER POSSESSED BY THE GAME'S OWN `ACataclysmPlayerController`, because only such a player leads, at the origin.
 * THE CURSOR IS GIVEN BY HAND (`PointCursorForTest`); a test world has none to trace. NO AUTOMATION TEST TICKS A WALKING
 * WORLD, so the player's walk is its movement component's velocity, set by hand, and a minion's walk is read from where
 * its brain sent it (`LastFollowGoal`) and, where a test needs it, carried out by moving the minion by hand.
 */
namespace CataclysmMinionLeadTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	/** A player possessed by the game's own controller, at the origin, with its ability system. */
	struct FLeadRig
	{
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;

		bool IsComplete() const { return Controller && Player && Player->GetAbilitySystemComponent(); }

		float Walk() const { return Player->GetCharacterMovement()->MaxWalkSpeed; }

		/** The player walking along `Direction` at its walking speed, as its movement component would report it. */
		void WalkAlong(const FVector& Direction) const
		{
			Player->GetCharacterMovement()->Velocity = Direction.GetSafeNormal() * Walk();
		}

		void Stand() const { Player->GetCharacterMovement()->Velocity = FVector::ZeroVector; }

		/** A point `X` and `Y` metres from where the player stands, at the player's height. */
		FVector From(float X, float Y) const
		{
			const FVector At = Player->GetActorLocation();
			return FVector(At.X + X * M, At.Y + Y * M, At.Z);
		}

		/** The cursor on the floor `X` and `Y` metres from the player, over no enemy. */
		void PointCursor(float X, float Y) const { Controller->PointCursorForTest(nullptr, From(X, Y)); }

		/** The player travelling through the record, as the #3039 tests make it: 30 m blinked in a 1 s step. */
		void Blink(UWorld* World) const
		{
			UCataclysmMovement::SampleStep(Player);
			const FVector Was = Player->GetActorLocation();
			Player->SetActorLocation(Was + FVector(30.0f * M, 0.0f, 0.0f));
			UCataclysmMovement::NoteRelocatedInstantly(Player, Was);
			World->TimeSeconds += 1.0;
			UCataclysmMovement::SampleStep(Player);
		}
	};

	FLeadRig MakeRig(FAutomationTestBase& Test, UWorld* World)
	{
		FLeadRig Made;
		// THE PLAYER STATE OWNED BY ITS CONTROLLER, as `CataclysmWhipAimTests.cpp` makes it and the engine does in play.
		Made.Controller = World->SpawnActor<ACataclysmPlayerController>();
		FActorSpawnParameters OwnedByTheController;
		OwnedByTheController.Owner = Made.Controller;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Made.Player = World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
																   FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (State && Made.Controller && Made.Player)
		{
			Made.Controller->SetPlayerState(State);
			Made.Controller->Possess(Made.Player);
		}
		if (!Test.TestTrue(TEXT("set-up: a player possessed by the game's own controller, with an ability system"),
						   Made.IsComplete())
			|| !Test.TestTrue(TEXT("set-up: it has a walking speed"), Made.Walk() > 0.0f))
		{
			return FLeadRig();
		}
		return Made;
	}

	/** A minion of `Row` the player summoned at `Where`, and its brain, or nulls. */
	struct FLedMinion
	{
		ACataclysmMinion* Minion = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		bool IsComplete() const { return Minion && Brain; }
	};

	FLedMinion SpawnMinion(FAutomationTestBase& Test, AActor* Summoner, const FVector& Where,
						   const TCHAR* Row = TEXT("Imp"))
	{
		FLedMinion Made;
		Made.Minion = ACataclysmMinion::Spawn(Summoner, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, Row);
		Made.Brain = Made.Minion ? Cast<ACataclysmEnemyController>(Made.Minion->GetController()) : nullptr;
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a %s minion with a brain"), Row), Made.IsComplete()))
		{
			return FLedMinion();
		}
		return Made;
	}

	/** A monster at `Where`, with health to be fought. */
	ACataclysmEnemyCharacter* SpawnMonsterAt(UWorld* World, const FVector& Where)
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

	/** How far apart two points are across the floor, in centimetres. */
	float Across(const FVector& A, const FVector& B) { return static_cast<float>(FVector::Dist2D(A, B)); }

	FString ActionName(ECataclysmBrainAction Action) { return UEnum::GetValueAsString(Action); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadTowardTheCursorTest,
	"Cataclysm.MinionLead.AMinionBesideAWalkingPlayerWalksTowardAPointSixMetresAheadTowardTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player walks along +X; the cursor is 20 m to its left (+Y), so the cursor and the walk point different ways. An
 * Imp 2 m to the player's right walks to 6 m along +Y, toward the cursor, and not to the player nor along the walk.
 */
bool FCataclysmMinionLeadTowardTheCursorTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(0.0f, -2.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));
	Rig.PointCursor(0.0f, 20.0f);

	const ECataclysmBrainAction Action = Imp.Brain->Think();
	const FVector Expected = Rig.From(0.0f, 6.0f);
	TestEqual(FString::Printf(TEXT("it follows (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Following));
	TestTrue(TEXT("**it is led**"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**to 6 m from the player toward the cursor, 0 cm off**"), Across(Imp.Brain->LastFollowGoal, Expected),
			  0.0f, 1.0f);

	FVector Asked;
	TestTrue(TEXT("CONTROL: the player's lead point is that point"),
			 ACataclysmEnemyController::LeadPointOf(Rig.Player, Asked) && Across(Asked, Expected) <= 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadNearCursorTest,
	"Cataclysm.MinionLead.ACursorNearerThanSixMetresLeadsOnlyToTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player walks along +X. With the cursor 4 m ahead the Imp is led to the cursor, 4 m out, and not 6 m. With the
 * cursor 0.5 m from the player, within the 1 m where its direction is not used, it is led 6 m along the walk instead.
 */
bool FCataclysmMinionLeadNearCursorTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(-5.0f, 0.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));

	Rig.PointCursor(4.0f, 0.0f);
	Imp.Brain->Think();
	TestTrue(TEXT("with the cursor 4 m ahead, it is led"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**to the cursor, 4 m ahead, 0 cm off**"), Across(Imp.Brain->LastFollowGoal, Rig.From(4.0f, 0.0f)),
			  0.0f, 1.0f);

	// AND TO THE SIDE, 0.5 M: a direction that near is not used, and the walk's is.
	Rig.PointCursor(0.0f, 0.5f);
	Imp.Brain->Think();
	TestTrue(TEXT("with the cursor 0.5 m off, it is still led"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**6 m along the walk, not toward a cursor within 1 m, 0 cm off**"),
			  Across(Imp.Brain->LastFollowGoal, Rig.From(6.0f, 0.0f)), 0.0f, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadNoCursorTest,
	"Cataclysm.MinionLead.WithNoCursorTheLeadIsSixMetresAlongTheWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The player walks along +Y and the cursor points at nothing: the Imp is led 6 m along +Y. */
bool FCataclysmMinionLeadNoCursorTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(-4.0f, 0.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.Controller->ForgetCursorForTest();
	FVector Nothing;
	if (!TestFalse(TEXT("set-up: the cursor points at nothing"), Rig.Controller->AimPointUnderCursor(Nothing)))
	{
		return false;
	}
	Rig.WalkAlong(FVector(0.0f, 1.0f, 0.0f));

	Imp.Brain->Think();
	TestTrue(TEXT("**it is led**"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**6 m along the walk, 0 cm off**"), Across(Imp.Brain->LastFollowGoal, Rig.From(0.0f, 6.0f)), 0.0f,
			  1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadChoosesAheadTest,
	"Cataclysm.MinionLead.AMinionBehindAWalkingPlayerChoosesAMonsterFifteenAndThreeQuarterMetresAheadAlongItsWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player walks along +X; its Imp is 4 m behind it. A monster stands 15.75 m ahead of the player, and the Imp
 * chooses it, as the enemy within 10 m of the point 6 m along the walk that the minion threat choice's 0 end looks for.
 * CONTROL: the player standing, the Imp does not. The standing half now holds the owner's 0 end of 2026-12-09, the
 * enemy nearest the player within the minion's notice, with the enemy nearest the minion within its notice after it.
 *
 * BOTH MARGINS BY THE MEASURE THE CODE USES, any part of the capsule (`CapsuleReachesInto`), whose radius is 0.48 m
 * here: the capsule's edge is 9.27 m from the point 6 m ahead, 0.73 m inside the 10 m; and 15.27 m from the player,
 * 0.27 m outside the Imp's 15 m, and 19.27 m from the Imp. At 15.5 m it was 2 cm outside. Until slice M2 the monster
 * stood 14 m ahead; the 0 end would take it with the player standing.
 */
bool FCataclysmMinionLeadChoosesAheadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(-4.0f, 0.0f)) : FLedMinion();
	ACataclysmEnemyCharacter* Monster = Imp.IsComplete() ? SpawnMonsterAt(World, Rig.From(15.75f, 0.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 15.75 m ahead of the player"), Monster)
		|| !TestTrue(TEXT("set-up: the Imp notices from no further than 15 m"), Imp.Minion->NoticesFromCm() <= 1500.0f))
	{
		return false;
	}
	Rig.PointCursor(20.0f, 0.0f);

	Rig.Stand();
	TestNull(TEXT("CONTROL: with its player standing, the Imp chooses nothing"), Imp.Brain->ChooseTarget());

	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));
	TestTrue(TEXT("**with its player walking, the Imp chooses the monster 9.75 m from the point along its walk**"),
			 Imp.Brain->ChooseTarget() == Monster);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadStandingTest,
	"Cataclysm.MinionLead.AStandingPlayersMinionsGatherAroundThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL for the lead. The player stands, the cursor 20 m ahead: an Imp 8 m off follows the player itself, as before
 * the lead, and is not led. A player walking at a quarter of its walk, under the half that leads, is followed the same.
 */
bool FCataclysmMinionLeadStandingTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(0.0f, 8.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.PointCursor(20.0f, 0.0f);
	Rig.Stand();

	const ECataclysmBrainAction Action = Imp.Brain->Think();
	TestEqual(FString::Printf(TEXT("it follows (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Following));
	TestFalse(TEXT("**with its player standing, it is not led**"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**it walks to the player, 0 cm off**"),
			  Across(Imp.Brain->LastFollowGoal, Rig.Player->GetActorLocation()), 0.0f, 1.0f);

	Rig.Player->GetCharacterMovement()->Velocity = FVector(0.25f * Rig.Walk(), 0.0f, 0.0f);
	Imp.Brain->Think();
	TestFalse(TEXT("and with its player at a quarter of its walk, it is not led"), Imp.Brain->bLastFollowLed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadMageReachTest,
	"Cataclysm.MinionLead.ASkeletalMageWithAMonsterInReachStaysAtItsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player walks along +X toward a cursor 20 m ahead. Its Skeletal Mage is 2 m to its right, and a monster is 8 m
 * further right, within the mage's 9 m reach and about 11.7 m from the lead point. The mage takes the monster and does
 * not walk: neither to the lead point nor toward the monster.
 */
bool FCataclysmMinionLeadMageReachTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Mage =
		Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(0.0f, -2.0f), TEXT("SkeletalMage")) : FLedMinion();
	ACataclysmEnemyCharacter* Monster = Mage.IsComplete() ? SpawnMonsterAt(World, Rig.From(0.0f, -10.0f)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a monster 8 m from the mage"), Monster))
	{
		return false;
	}
	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));
	Rig.PointCursor(20.0f, 0.0f);

	const ECataclysmBrainAction Action = Mage.Brain->Think();
	TestTrue(TEXT("**the mage takes the monster within its reach**"), Mage.Brain->CurrentTarget.Get() == Monster);
	TestTrue(FString::Printf(TEXT("**and does not walk, to the lead point or toward the monster** (%s)"),
							 *ActionName(Action)),
			 Action != ECataclysmBrainAction::Following && Action != ECataclysmBrainAction::Chasing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadGadgetTest,
	"Cataclysm.MinionLead.AGadgetDoesNotMoveWhileThePlayerWalks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Bolt Turret 5 m from a player walking toward a cursor 20 m ahead: it has no lead point and is not led. */
bool FCataclysmMinionLeadGadgetTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Turret =
		Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(-5.0f, 0.0f), TEXT("BoltTurret")) : FLedMinion();
	if (!Turret.IsComplete()
		|| !TestTrue(TEXT("set-up: a Bolt Turret stays where it is put"), Turret.Minion->StaysWhereItIsPut()))
	{
		return false;
	}
	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));
	Rig.PointCursor(20.0f, 0.0f);
	FVector Asked;
	if (!TestTrue(TEXT("set-up: the player itself has a lead point"),
				  ACataclysmEnemyController::LeadPointOf(Rig.Player, Asked)))
	{
		return false;
	}

	const FVector Was = Turret.Minion->GetActorLocation();
	const ECataclysmBrainAction Action = Turret.Brain->Think();
	TestFalse(TEXT("**the turret has no lead point**"), ACataclysmEnemyController::LeadPointFor(Turret.Minion, Asked));
	TestNotEqual(FString::Printf(TEXT("**it does not follow** (%s)"), *ActionName(Action)), static_cast<int32>(Action),
				 static_cast<int32>(ECataclysmBrainAction::Following));
	TestFalse(TEXT("its brain was not led"), Turret.Brain->bLastFollowLed);
	TestEqual(TEXT("and it was not moved"), Across(Turret.Minion->GetActorLocation(), Was), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadTenSecondsTest,
	"Cataclysm.MinionLead.TenSecondsOfWalkingNeverBreaksTheLeashNorAlternates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ten seconds of the player walking along +X, the cursor kept 10 m ahead of it, in steps of 0.25 s, sampled as the game
 * samples. An Imp starts 2 m to its right. After each pass of its brain the Imp is moved as its walk would move it: toward
 * where it was sent, at its own walking speed, stopping 3 m short as the move's acceptance does. At every step it is led
 * and none walks back on the leash, and it ends ahead of the player. Before the lead it ended behind it.
 */
bool FCataclysmMinionLeadTenSecondsTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	constexpr float Step = UCataclysmRegeneration::StepSeconds;
	constexpr int32 Steps = 40;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(0.0f, -2.0f)) : FLedMinion();
	if (!Imp.IsComplete() || !TestEqual(TEXT("set-up: a step is 0.25 s"), Step, 0.25f))
	{
		return false;
	}
	const float Walk = Rig.Walk();
	Rig.WalkAlong(FVector(1.0f, 0.0f, 0.0f));
	UCataclysmMovement::SampleStep(Rig.Player);

	int32 Led = 0;
	int32 Returning = 0;
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		World->TimeSeconds += Step;
		Rig.Player->SetActorLocation(Rig.Player->GetActorLocation() + FVector(Walk * Step, 0.0f, 0.0f));
		UCataclysmMovement::SampleStep(Rig.Player);
		Rig.PointCursor(10.0f, 0.0f);

		Imp.Brain->Think();
		Led += Imp.Brain->bLastFollowLed ? 1 : 0;
		Returning += Imp.Brain->IsReturningToCommander() ? 1 : 0;

		// THE WALK THE BRAIN ASKED FOR, carried out by hand: toward the goal, at its speed, 3 m short of it.
		Imp.Minion->RefreshWalkSpeed();
		const FVector At = Imp.Minion->GetActorLocation();
		const FVector Goal(Imp.Brain->LastFollowGoal.X, Imp.Brain->LastFollowGoal.Y, At.Z);
		const float Left = Across(At, Goal) - ACataclysmEnemyController::FollowDistanceCm;
		if (Left > 0.0f)
		{
			const float Walked = FMath::Min(Left, Imp.Minion->GetCharacterMovement()->MaxWalkSpeed * Step);
			Imp.Minion->SetActorLocation(At + (Goal - At).GetSafeNormal2D() * Walked);
		}
	}

	const float AheadCm = static_cast<float>(Imp.Minion->GetActorLocation().X - Rig.Player->GetActorLocation().X);
	AddInfo(FString::Printf(TEXT("MINION LEAD WALK: led %d of %d steps, walking back %d; ends %.1f m ahead"), Led, Steps,
							Returning, AheadCm / M));
	TestEqual(TEXT("**it is led at every one of the 40 steps**"), Led, Steps);
	TestEqual(TEXT("**and walks back on the leash at none**"), Returning, 0);
	TestTrue(FString::Printf(TEXT("**and ends at least 2 m ahead of the player (%.1f m)**"), AheadCm / M),
			 AheadCm >= 2.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadTravellingAheadTest,
	"Cataclysm.MinionLead.WhileThePlayerTravelsAMonsterFifteenMetresAheadIsNotChosenEvenWithTheCursorOnIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player travels (30 m blinked in a 1 s step, as the #3039 tests make it), at a velocity of nought. Its Imp is 2 m
 * ahead of it and a monster 15 m ahead: outside the 10 m from the player that #3039 allows a travelling player's
 * minions. CONTROL: with the cursor pointing at nothing, the Imp does not choose it, as the #3039 rule says. And with the
 * cursor pointing 20 m ahead, past the monster, it still does not: the owner's ruling of 2026-12-09 that the cursor
 * decides only where minions walk. Until slice M2 the cursor's lead point chose it.
 */
bool FCataclysmMinionLeadTravellingAheadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(2.0f, 0.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.Blink(World);
	Imp.Minion->SetActorLocation(Rig.From(2.0f, 0.0f));
	ACataclysmEnemyCharacter* Monster = SpawnMonsterAt(World, Rig.From(15.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a monster 15 m ahead of the player"), Monster)
		|| !TestTrue(TEXT("set-up: the player is travelling"), ACataclysmEnemyController::IsCommanderTravelling(Rig.Player))
		|| !TestEqual(TEXT("set-up: at a velocity of nought"), Rig.Player->GetCharacterMovement()->Velocity.Size2D(), 0.0,
					  0.01))
	{
		return false;
	}

	Rig.Controller->ForgetCursorForTest();
	TestFalse(TEXT("CONTROL: with no cursor, the Imp does not choose the monster"), Imp.Brain->ChooseTarget() == Monster);

	Rig.PointCursor(20.0f, 0.0f);
	TestFalse(TEXT("**with the cursor ahead, the Imp still does not choose the monster 15 m from the player**"),
			  Imp.Brain->ChooseTarget() == Monster);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadMonsterSummonerTest,
	"Cataclysm.MinionLead.AMonsterSummonersMinionsDoNotLead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster walking along +X at its walking speed, and an Imp it summoned 8 m off. The monster is no player's pawn, so it
 * has no lead point and its Imp follows the monster itself, as before the lead. The coordinating session's ruling.
 */
bool FCataclysmMinionLeadMonsterSummonerTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Summoner = SpawnMonsterAt(World, FVector::ZeroVector);
	const FLedMinion Imp = Summoner ? SpawnMinion(*this, Summoner, FVector(0.0f, 8.0f * M, 0.0f)) : FLedMinion();
	if (!Imp.IsComplete()
		|| !TestTrue(TEXT("set-up: the Imp's commander is the monster"),
					 UCataclysmCommand::CommanderOf(Imp.Minion) == Summoner))
	{
		return false;
	}
	UCharacterMovementComponent* Movement = Summoner->GetCharacterMovement();
	if (!TestTrue(TEXT("set-up: the monster has a walking speed"), Movement && Movement->MaxWalkSpeed > 0.0f))
	{
		return false;
	}
	Movement->Velocity = FVector(Movement->MaxWalkSpeed, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: the monster is moving, as the lead measures it"),
				  ACataclysmEnemyController::IsCommanderMovingForTheLead(Summoner)))
	{
		return false;
	}

	FVector Asked;
	TestFalse(TEXT("**the monster has no lead point**"), ACataclysmEnemyController::LeadPointOf(Summoner, Asked));
	const ECataclysmBrainAction Action = Imp.Brain->Think();
	TestEqual(FString::Printf(TEXT("its Imp follows (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Following));
	TestFalse(TEXT("**and is not led**"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**it walks to the monster, 0 cm off**"), Across(Imp.Brain->LastFollowGoal, Summoner->GetActorLocation()),
			  0.0f, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadBlinkTest,
	"Cataclysm.MinionLead.APlayerWhoBlinksTowardTheCursorIsLedEvenAtZeroVelocity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's addition: a player chaining movement skills is the owner's #3039 complaint, and a blink
 * leaves the velocity at nought. The player travels (30 m blinked in a 1 s step) with the cursor 20 m to its left; its
 * Imp, 5 m behind, is led to 6 m toward the cursor. CONTROL: with the cursor pointing at nothing there is no direction,
 * and it follows the player itself.
 */
bool FCataclysmMinionLeadBlinkTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(-5.0f, 0.0f)) : FLedMinion();
	if (!Imp.IsComplete())
	{
		return false;
	}
	Rig.Blink(World);
	Imp.Minion->SetActorLocation(Rig.From(-5.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the player is travelling"), ACataclysmEnemyController::IsCommanderTravelling(Rig.Player))
		|| !TestEqual(TEXT("set-up: at a velocity of nought"), Rig.Player->GetCharacterMovement()->Velocity.Size2D(), 0.0,
					  0.01))
	{
		return false;
	}

	Rig.Controller->ForgetCursorForTest();
	Imp.Brain->Think();
	TestFalse(TEXT("CONTROL: with no cursor and no velocity, it is not led"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("CONTROL: and walks to the player, 0 cm off"),
			  Across(Imp.Brain->LastFollowGoal, Rig.Player->GetActorLocation()), 0.0f, 1.0f);

	Rig.PointCursor(0.0f, 20.0f);
	const ECataclysmBrainAction Action = Imp.Brain->Think();
	TestEqual(FString::Printf(TEXT("it follows (%s)"), *ActionName(Action)), static_cast<int32>(Action),
			  static_cast<int32>(ECataclysmBrainAction::Following));
	TestTrue(TEXT("**with the cursor to the player's left, it is led**"), Imp.Brain->bLastFollowLed);
	TestEqual(TEXT("**to 6 m toward the cursor, 0 cm off**"), Across(Imp.Brain->LastFollowGoal, Rig.From(0.0f, 6.0f)),
			  0.0f, 1.0f);
	return true;
}

namespace CataclysmMinionLeadTest
{
	/** Guard the Master's flag row on `Abilities`, set by hand as `CataclysmMinionLeashTests.cpp` sets it. */
	void GiveGuardTheMasterForTheLead(UCataclysmAbilitySystemComponent* Abilities)
	{
		FCataclysmStatModifier Flag;
		Flag.Bucket = ECataclysmStatBucket::Flat;
		Flag.Source = ECataclysmModifierSource::PassiveKeystone;
		Flag.Value = 1.0f;
		Flag.Condition = ECataclysmStatCondition::Always;
		TMap<FName, FCataclysmStatInputs> Made;
		Made.FindOrAdd(FName(UCataclysmCommand::TurnOnLastAttackerStat)).Modifiers.Add(Flag);
		Abilities->SetStatInputs(MoveTemp(Made));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionLeadGuardTheMasterTest,
	"Cataclysm.MinionLead.WhileThePlayerTravelsGuardTheMastersAttackerNearTheLeadPointIsTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling: while the player travels, Guard the Master's last attacker is taken within 10 m of
 * the player OR of the lead point. The player travels (30 m blinked in a 1 s step, velocity nought) toward a cursor 20 m
 * ahead, holds Guard the Master, and its last blow came from a monster 12 m on and 6 m to the side: about 13.4 m from the
 * player, past the 10 m the #3039 rule allows, and about 8.5 m from the lead point 6 m ahead. A SECOND MONSTER STANDS 1 M
 * FROM THE LEAD POINT, so the search around the lead point would choose it: taking the attacker is Guard the Master's
 * clause and not that search. The Imp, 2 m ahead of the player, takes the attacker. CONTROL: with the cursor pointing at
 * nothing there is no lead point, and the Imp does not take it, as the #3039 rule says.
 */
bool FCataclysmMinionLeadGuardTheMasterTest::RunTest(const FString&)
{
	using namespace CataclysmMinionLeadTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FLeadRig Rig = MakeRig(*this, World);
	const FLedMinion Imp = Rig.IsComplete() ? SpawnMinion(*this, Rig.Player, Rig.From(2.0f, 0.0f)) : FLedMinion();
	UCataclysmAbilitySystemComponent* Abilities =
		Rig.IsComplete() ? Cast<UCataclysmAbilitySystemComponent>(Rig.Player->GetAbilitySystemComponent()) : nullptr;
	if (!Imp.IsComplete() || !TestNotNull(TEXT("set-up: the player's ability system is this project's"), Abilities))
	{
		return false;
	}
	Rig.Blink(World);
	Imp.Minion->SetActorLocation(Rig.From(2.0f, 0.0f));
	ACataclysmEnemyCharacter* Attacker = SpawnMonsterAt(World, Rig.From(12.0f, 6.0f));
	ACataclysmEnemyCharacter* Decoy = SpawnMonsterAt(World, Rig.From(6.0f, 1.0f));
	if (!TestNotNull(TEXT("set-up: the attacker, about 13.4 m from the player"), Attacker)
		|| !TestNotNull(TEXT("set-up: a second monster 1 m from the lead point"), Decoy)
		|| !TestTrue(TEXT("set-up: the player is travelling"), ACataclysmEnemyController::IsCommanderTravelling(Rig.Player)))
	{
		return false;
	}

	GiveGuardTheMasterForTheLead(Abilities);
	FCataclysmLastBlow Blow;
	Blow.Attacker = Attacker;
	Blow.WorldSeconds = World->GetTimeSeconds();
	Abilities->RecordLastBlow(MoveTemp(Blow));
	if (!TestTrue(TEXT("set-up: Guard the Master names the attacker as the player's last attacker"),
				  UCataclysmCommand::CommandersLastAttackerFor(Imp.Minion) == Attacker))
	{
		return false;
	}

	Rig.Controller->ForgetCursorForTest();
	TestFalse(TEXT("CONTROL: with no cursor and so no lead point, the Imp does not take the attacker"),
			  Imp.Brain->ChooseTarget() == Attacker);

	Rig.PointCursor(20.0f, 0.0f);
	const AActor* Chosen = Imp.Brain->ChooseTarget();
	TestTrue(TEXT("**with the cursor ahead, the Imp takes the attacker 8.5 m from the lead point**"), Chosen == Attacker);
	TestFalse(TEXT("**and not the monster 1 m from the lead point, which the search there would choose**"),
			  Chosen == Decoy);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
