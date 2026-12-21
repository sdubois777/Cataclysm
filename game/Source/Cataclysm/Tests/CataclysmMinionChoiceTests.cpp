// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"

// WHAT A MINION ATTACKS, CHOSEN BY ITS PLAYER'S THREAT TABLE: slice M2 of the minion threat build, ruled by the owner on
// 2026-12-09 (`ACataclysmEnemyController::ChooseByThreat`). Each test asks `ChooseTarget` of a real Imp's brain. The
// player stands at the origin unless a test says it walks.

namespace CataclysmMinionChoiceTest
{
	constexpr float M = 100.0f;

	/** A player possessed by the game's own controller, its controller, and an Imp it summoned, with health. */
	struct FChoiceRig
	{
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmMinion* Imp = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		UCataclysmMinionThreat* Threat = nullptr;

		bool IsComplete() const { return Controller && Player && Imp && Brain && Threat; }
	};

	void GiveHealth(AActor* Who)
	{
		const IAbilitySystemInterface* Holder = Cast<IAbilitySystemInterface>(Who);
		if (UAbilitySystemComponent* Its = Holder ? Holder->GetAbilitySystemComponent() : nullptr)
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}
	}

	FChoiceRig MakeRig(FAutomationTestBase& Test, UWorld* World, const FVector& ImpAt)
	{
		FChoiceRig Made;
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
			Made.Imp = ACataclysmMinion::Spawn(Made.Player, ImpAt, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
			Made.Brain = Made.Imp ? Cast<ACataclysmEnemyController>(Made.Imp->GetController()) : nullptr;
		}
		Made.Threat = UCataclysmMinionThreat::In(World);
		if (!Test.TestTrue(TEXT("set-up: a possessed player, its Imp with a brain, and the threat subsystem"),
						   Made.IsComplete()))
		{
			return FChoiceRig();
		}
		GiveHealth(Made.Player);
		GiveHealth(Made.Imp);
		Made.Threat->ForgetAllForTest();
		return Made;
	}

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

	FString NameOf(const AActor* Actor) { return Actor ? Actor->GetName() : FString(TEXT("nothing")); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceSwarmTest,
	"Cataclysm.MinionChoice.AMinionTurnsFromTheEnemyBesideItToOneHittingThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE SWARM CASE, the owner's complaint. The Imp stands 3 m from the player with a monster 2.5 m from the player, beside
 * it; a second monster stands 4 m away on the player's other side. CONTROL: with nothing threatening anybody, the Imp
 * takes the monster beside it, the nearest to the player. Once the second monster strikes the player, the Imp turns to
 * it.
 */
bool FCataclysmMinionChoiceSwarmTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = SpawnMonsterAt(World, FVector(2.5f * M, 0.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Beside && Striker))
	{
		return false;
	}

	TestTrue(*FString::Printf(TEXT("CONTROL: with no threat the Imp takes the monster beside it (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Beside);
	UCataclysmSkillEffects::ApplyDirectDamage(Striker, Rig.Player, 1.0f);
	TestTrue(*FString::Printf(TEXT("**once the other monster strikes the player, the Imp turns to it** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Striker);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceDefendTest,
	"Cataclysm.MinionChoice.WithOnlyTheMinionsUnderAttackAMinionTakesTheirAttacker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster 2 m from the player, the nearest to it, and a second 5 m away that strikes the Imp. After one blow the lean
 * is 2 / 9, so clearing the way still outweighs defending: CONTROL, the Imp keeps to the monster nearest the player.
 * After five blows the lean is 0.4, and the Imp takes the monster striking it.
 */
bool FCataclysmMinionChoiceDefendTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Nearest = SpawnMonsterAt(World, FVector(2.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(-5.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Nearest && AtTheImp))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(AtTheImp, Rig.Imp, 1.0f);
	TestTrue(*FString::Printf(TEXT("CONTROL: after one blow on the Imp it keeps to the monster nearest the player "
								   "(took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Nearest);
	for (int32 Blow = 0; Blow < 4; ++Blow)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(AtTheImp, Rig.Imp, 1.0f);
	}
	TestTrue(*FString::Printf(TEXT("**after five blows on the Imp it takes the monster striking it** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == AtTheImp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceStickyTest,
	"Cataclysm.MinionChoice.AMinionKeepsItsTargetUnlessAnotherScoresAQuarterMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two monsters each strike the player once. The one 3 m from the player then stands near it for half a second and holds
 * 11 against the player to the other's 10, which stands 6 m off. CONTROL: with no current target the Imp takes the one
 * holding 11. With the 10 as its current target it keeps it, since 11 is less than 1.25 times 10. Once the near one also
 * begins an attack at the player, 16 to 10, the Imp turns to it.
 */
bool FCataclysmMinionChoiceStickyTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(1.0f * M, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Held = SpawnMonsterAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Near = SpawnMonsterAt(World, FVector(-3.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Held && Near))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Held, Rig.Player, 1.0f);
	UCataclysmSkillEffects::ApplyDirectDamage(Near, Rig.Player, 1.0f);
	// A TEST OF THE THREAT SCALE, so the minions' retaliation against an enemy that hits the player, which comes before
	// it in `ChooseTarget` and would take the one that struck first, is forgotten (2026-12-18).
	Rig.Threat->ForgetRetaliationsForTest();
	Rig.Threat->RunNearnessPass(0.5f);
	if (!TestEqual(TEXT("set-up: the near monster holds 11 against the player"),
				   Rig.Threat->ThreatOf(Rig.Player, Near).AgainstPlayer, 11.0f, 0.001f)
		|| !TestEqual(TEXT("set-up: the other holds 10"), Rig.Threat->ThreatOf(Rig.Player, Held).AgainstPlayer, 10.0f,
					  0.001f))
	{
		return false;
	}

	Rig.Brain->CurrentTarget = nullptr;
	TestTrue(*FString::Printf(TEXT("CONTROL: with no current target the Imp takes the one holding 11 (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Near);
	Rig.Brain->CurrentTarget = Held;
	TestTrue(*FString::Printf(TEXT("**holding the 10, the Imp keeps it against 11** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Held);
	UCataclysmMinionThreat::NoteAttackBegun(Near, Rig.Player);
	TestTrue(*FString::Printf(TEXT("**against 16 it turns** (took %s)"), *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Near);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceAheadTest,
	"Cataclysm.MinionChoice.AtRestAMinionTakesTheEnemyAheadOfTheWalkAndNotTowardTheCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE 0 END. The player walks along +X at its walking speed with the cursor 20 m to its left (+Y). One monster stands
 * 6 m ahead along the walk and 1 m aside; another stands 5 m toward the cursor, nearer the player. With nothing
 * threatening anybody, the Imp takes the one ahead along the walk. CONTROL: with the cursor moved 20 m to the right, the
 * choice is the same. CONTROL: with the player standing, the Imp takes the monster nearest the player.
 */
bool FCataclysmMinionChoiceAheadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(-2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Ahead = SpawnMonsterAt(World, FVector(6.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* TowardTheCursor = SpawnMonsterAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	UCharacterMovementComponent* Movement = Rig.IsComplete() ? Rig.Player->GetCharacterMovement() : nullptr;
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Ahead && TowardTheCursor)
		|| !TestNotNull(TEXT("set-up: the player's movement"), Movement))
	{
		return false;
	}

	Movement->Velocity = FVector(Movement->MaxWalkSpeed, 0.0f, 0.0f);
	Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, 20.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the walking player leads its minions"),
				  ACataclysmEnemyController::IsCommanderMovingForTheLead(Rig.Player)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("**the Imp takes the monster ahead along the walk** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Ahead);
	Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, -20.0f * M, 0.0f));
	TestTrue(*FString::Printf(TEXT("CONTROL: with the cursor moved to the other side, the same (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Ahead);
	Movement->Velocity = FVector::ZeroVector;
	TestTrue(*FString::Printf(TEXT("CONTROL: with the player standing, the monster nearest the player (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == TowardTheCursor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceQuarryTest,
	"Cataclysm.MinionChoice.AQuarryOrderStillComesBeforeThreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster strikes the player, and the player marks a second monster, which has done nothing, as its Quarry. The Imp
 * takes the Quarry. CONTROL: before the mark, it takes the monster that struck the player.
 */
bool FCataclysmMinionChoiceQuarryTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(-2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Marked = SpawnMonsterAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Striker && Marked))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Striker, Rig.Player, 1.0f);
	TestTrue(*FString::Printf(TEXT("CONTROL: before the mark, the Imp takes the monster that struck the player (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Striker);
	if (!TestTrue(TEXT("set-up: the player's Quarry mark lands on the other monster"),
				  UCataclysmSkillEffects::ApplyNamedEffect(Rig.Player, Marked, UCataclysmCommand::QuarryTag(),
														   /*DurationSeconds=*/12.0f, /*Magnitude=*/0.0f, NAME_None)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("**with the mark, the Imp takes the Quarry** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Marked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceFreshTest,
	"Cataclysm.MinionChoice.AMinionSummonedLaterIgnoresAnEnemyStrikingAnotherMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * EACH MINION HAS ITS OWN THREAT TABLE, the owner's request of 2026-12-18: "prevents minions spawning immediately rushing
 * to help the one minion getting attacked". A monster 5 m from the player strikes the Imp five times; another stands
 * 2 m from the player, the nearest to it. CONTROL: the struck Imp takes the monster striking it. A second Imp summoned
 * afterwards takes the monster nearest the player, not the one striking the first Imp.
 */
bool FCataclysmMinionChoiceFreshTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Nearest = SpawnMonsterAt(World, FVector(2.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(-5.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Nearest && AtTheImp))
	{
		return false;
	}

	for (int32 Blow = 0; Blow < 5; ++Blow)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(AtTheImp, Rig.Imp, 1.0f);
	}
	TestTrue(*FString::Printf(TEXT("CONTROL: the Imp struck five times takes the monster striking it (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == AtTheImp);

	ACataclysmMinion* Fresh =
		ACataclysmMinion::Spawn(Rig.Player, FVector(0.0f, 3.0f * M, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false,
								TEXT("Imp"));
	ACataclysmEnemyController* FreshBrain = Fresh ? Cast<ACataclysmEnemyController>(Fresh->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a second Imp with a brain"), FreshBrain))
	{
		return false;
	}
	GiveHealth(Fresh);
	TestTrue(*FString::Printf(TEXT("**the Imp summoned afterwards takes the monster nearest the player** (took %s)"),
							  *NameOf(FreshBrain->ChooseTarget())),
			 FreshBrain->ChooseTarget() == Nearest);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceOwnAttackerTest,
	"Cataclysm.MinionChoice.AMinionStruckItselfAnswersItsAttackerAndTheMinionBesideItDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Imps, both summoned before anything happens: one 3 m from the player, the other 3 m from it on another side. A
 * monster 5 m from the player strikes the second Imp five times; another stands 2 m from the player, the nearest to it.
 * CONTROL: before the blows, the second Imp takes the monster nearest the player. After them, it takes the monster
 * striking it, and the first Imp, never struck, still takes the monster nearest the player.
 */
bool FCataclysmMinionChoiceOwnAttackerTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Struck =
		Rig.IsComplete() ? ACataclysmMinion::Spawn(Rig.Player, FVector(0.0f, 3.0f * M, 0.0f), /*Lifetime=*/60.0f,
												   /*bBurns=*/false, TEXT("Imp"))
						 : nullptr;
	ACataclysmEnemyController* StruckBrain =
		Struck ? Cast<ACataclysmEnemyController>(Struck->GetController()) : nullptr;
	ACataclysmEnemyCharacter* Nearest = SpawnMonsterAt(World, FVector(2.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(-5.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestNotNull(TEXT("set-up: a second Imp with a brain"), StruckBrain)
		|| !TestTrue(TEXT("set-up: two monsters"), Nearest && Striker))
	{
		return false;
	}
	GiveHealth(Struck);

	TestTrue(*FString::Printf(TEXT("CONTROL: before the blows the second Imp takes the monster nearest the player "
								   "(took %s)"),
							  *NameOf(StruckBrain->ChooseTarget())),
			 StruckBrain->ChooseTarget() == Nearest);
	for (int32 Blow = 0; Blow < 5; ++Blow)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Striker, Struck, 1.0f);
	}
	TestTrue(*FString::Printf(TEXT("**struck five times, the second Imp takes the monster striking it** (took %s)"),
							  *NameOf(StruckBrain->ChooseTarget())),
			 StruckBrain->ChooseTarget() == Striker);
	TestTrue(*FString::Printf(TEXT("**the first Imp, never struck, still takes the monster nearest the player** "
								   "(took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Nearest);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
