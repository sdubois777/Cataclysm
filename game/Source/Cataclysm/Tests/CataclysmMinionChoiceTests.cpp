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

// WHAT A MINION ATTACKS, CHOSEN BY THREAT: slice M2 of the minion threat build, ruled by the owner on 2026-12-09
// (`ACataclysmEnemyController::ChooseByThreat`), with a pick of each minion's own and only as many on one enemy as it
// takes since 2027-01-01 (`UCataclysmMinionThreat::IsFullFor`). Each test asks `ChooseTarget` of a real Imp's brain. The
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

	/** A monster of one rung: Common 0, Elite 1, Legendary 2, Herald 3, Boss 4. */
	ACataclysmEnemyCharacter* SpawnRankAt(UWorld* World, const FVector& Where, int32 RarityStep)
	{
		ACataclysmEnemyCharacter* Enemy = SpawnMonsterAt(World, Where);
		if (Enemy)
		{
			Enemy->SetRarityStep(RarityStep);
			Enemy->SetActorLocation(Where);
		}
		return Enemy;
	}

	/** Imps of the player's at these places, with health, and their brains. Empty when one of them was not made. */
	TArray<ACataclysmEnemyController*> SummonAt(FAutomationTestBase& Test, ACataclysmPlayerCharacter* Player,
												const TArray<FVector>& Places)
	{
		TArray<ACataclysmEnemyController*> Brains;
		for (const FVector& Where : Places)
		{
			ACataclysmMinion* Made =
				ACataclysmMinion::Spawn(Player, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
			ACataclysmEnemyController* Brain = Made ? Cast<ACataclysmEnemyController>(Made->GetController()) : nullptr;
			if (Brain)
			{
				GiveHealth(Made);
				Made->SetActorLocation(Where);
				Brains.Add(Brain);
			}
		}
		return Test.TestEqual(TEXT("set-up: every Imp has a brain"), Brains.Num(), Places.Num())
			? Brains
			: TArray<ACataclysmEnemyController*>();
	}

	/** `Count` places on a ring of `RadiusCm` round the player. */
	TArray<FVector> RingOf(int32 Count, float RadiusCm)
	{
		TArray<FVector> Places;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Places.Add(FRotator(0.0f, 360.0f * Index / Count, 0.0f).RotateVector(FVector(RadiusCm, 0.0f, 0.0f)));
		}
		return Places;
	}

	/** Each brain in turn chooses and holds what it chose, as `Think` does, once. Returns how many changed. */
	int32 OneRound(const TArray<ACataclysmEnemyController*>& Brains)
	{
		int32 Changed = 0;
		for (ACataclysmEnemyController* Brain : Brains)
		{
			AActor* Chosen = Brain->ChooseTarget();
			Changed += Chosen != Brain->CurrentTarget.Get() ? 1 : 0;
			Brain->CurrentTarget = Chosen;
		}
		return Changed;
	}

	/** Rounds until nobody changes any more, and at most twenty, which is reported. */
	void ChooseUntilSettled(FAutomationTestBase& Test, const TArray<ACataclysmEnemyController*>& Brains)
	{
		int32 Rounds = 0;
		while (OneRound(Brains) > 0 && ++Rounds < 20)
		{
		}
		Test.TestTrue(*FString::Printf(TEXT("they settle and do not trade places to and fro (%d rounds)"), Rounds),
					  Rounds < 20);
	}

	int32 HowManyHold(const TArray<ACataclysmEnemyController*>& Brains, const AActor* Enemy)
	{
		int32 Held = 0;
		for (const ACataclysmEnemyController* Brain : Brains)
		{
			Held += Brain->CurrentTarget.Get() == Enemy ? 1 : 0;
		}
		return Held;
	}

	/** How many different enemies they hold, and how many hold the one held by most. */
	void SpreadOf(const TArray<ACataclysmEnemyController*>& Brains, int32& OutDifferent, int32& OutMostOnOne)
	{
		TMap<const AActor*, int32> Held;
		OutMostOnOne = 0;
		for (const ACataclysmEnemyController* Brain : Brains)
		{
			if (const AActor* Target = Brain->CurrentTarget.Get())
			{
				OutMostOnOne = FMath::Max(OutMostOnOne, ++Held.FindOrAdd(Target));
			}
		}
		OutDifferent = Held.Num();
	}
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
 * THE 0 END. The player walks along +X at its walking speed with the cursor behind it to its left. One monster stands
 * 6 m ahead along the walk and 1 m aside; another stands 6.7 m toward the cursor, nearer the Imp, and more than 10 m from
 * the point 6 m ahead. With nothing threatening anybody, the Imp takes the one ahead along the walk. CONTROL: with the
 * cursor moved to the other side, the choice is the same. CONTROL: with the player standing, the Imp takes the monster
 * nearest itself. Since 2027-01-01 what stands within the 10 m is chosen by nearness to the Imp, so the second monster is
 * outside them here; until then it stood 5 m from the player.
 */
bool FCataclysmMinionChoiceAheadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(-2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Ahead = SpawnMonsterAt(World, FVector(6.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* TowardTheCursor = SpawnMonsterAt(World, FVector(-3.0f * M, 6.0f * M, 0.0f));
	UCharacterMovementComponent* Movement = Rig.IsComplete() ? Rig.Player->GetCharacterMovement() : nullptr;
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Ahead && TowardTheCursor)
		|| !TestNotNull(TEXT("set-up: the player's movement"), Movement))
	{
		return false;
	}

	Movement->Velocity = FVector(Movement->MaxWalkSpeed, 0.0f, 0.0f);
	Rig.Controller->PointCursorForTest(nullptr, FVector(-10.0f * M, 20.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the walking player leads its minions"),
				  ACataclysmEnemyController::IsCommanderMovingForTheLead(Rig.Player)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("**the Imp takes the monster ahead along the walk** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Ahead);
	Rig.Controller->PointCursorForTest(nullptr, FVector(-10.0f * M, -20.0f * M, 0.0f));
	TestTrue(*FString::Printf(TEXT("CONTROL: with the cursor moved to the other side, the same (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Ahead);
	Movement->Velocity = FVector::ZeroVector;
	TestTrue(*FString::Printf(TEXT("CONTROL: with the player standing, the monster nearest the Imp (took %s)"),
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceSpreadTest,
	"Cataclysm.MinionChoice.TwelveMinionsTakeAtLeastFourOfSixCommonsAndNoMoreThanThreeOfThemOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER, 2027-01-01: "they move in a herd and they all attack the same thing at all times". Twelve Imps stand round
 * the player and six Common enemies to one side of it, the nearest 5 m off. Every Imp takes one, no enemy has more than
 * three, and so at least four are taken. Until that day all twelve took the one nearest the player.
 */
bool FCataclysmMinionChoiceSpreadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(2.5f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	TArray<FVector> Ring = RingOf(12, 2.5f * M);
	Ring.RemoveAt(0);
	TArray<ACataclysmEnemyController*> Brains = SummonAt(*this, Rig.Player, Ring);
	Brains.Add(Rig.Brain);
	for (const FVector& Where : {FVector(5.0f, 0.0f, 0.0f), FVector(5.0f, 1.5f, 0.0f), FVector(6.0f, -1.5f, 0.0f),
								 FVector(7.0f, 1.0f, 0.0f), FVector(7.0f, -2.0f, 0.0f), FVector(8.0f, 0.0f, 0.0f)})
	{
		SpawnMonsterAt(World, Where * M);
	}
	if (!TestEqual(TEXT("set-up: twelve Imps"), Brains.Num(), 12))
	{
		return false;
	}

	ChooseUntilSettled(*this, Brains);
	int32 Different = 0;
	int32 MostOnOne = 0;
	SpreadOf(Brains, Different, MostOnOne);
	AddInfo(FString::Printf(TEXT("MINION PLACES: twelve Imps on %d enemies, at most %d on one"), Different, MostOnOne));
	TestEqual(TEXT("**no Imp stands idle**"), HowManyHold(Brains, nullptr), 0);
	TestTrue(TEXT("**no Common enemy has more than three**"), MostOnOne <= UCataclysmMinionThreat::PlacesRoundACommon);
	TestTrue(TEXT("**and at least four are taken**"), Different >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceSummonedTest,
	"Cataclysm.MinionChoice.AMinionSummonedBesideThePlayerTakesAnEnemyNearItThatTheOthersHaveNotFilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER, 2027-01-01: "Even if I just summon something and there's enemies near me, it goes and attacks with the rest
 * that were already out." Three Imps fight a Common 2 m from the player; another Common stands 3 m from the player on
 * its other side, and a third 9 m off. An Imp summoned beside the player takes the second. CONTROL: with the three
 * fighting nobody, it takes the first, the nearest to it.
 */
bool FCataclysmMinionChoiceSummonedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(1.0f * M, 1.0f * M, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	const TArray<ACataclysmEnemyController*> Three = SummonAt(
		*this, Rig.Player, {FVector(3.0f * M, 0.0f, 0.0f), FVector(3.0f * M, 1.0f * M, 0.0f), FVector(3.0f * M, -1.0f * M, 0.0f)});
	ACataclysmEnemyCharacter* Fought = SpawnMonsterAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OtherNear = SpawnMonsterAt(World, FVector(0.0f, -3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* FarOff = SpawnMonsterAt(World, FVector(9.0f * M, 0.0f, 0.0f));
	if (Three.IsEmpty() || !TestTrue(TEXT("set-up: three monsters"), Fought && OtherNear && FarOff))
	{
		return false;
	}

	TestTrue(*FString::Printf(TEXT("CONTROL: with nobody fighting, it takes the nearest to it (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Fought);
	ChooseUntilSettled(*this, Three);
	TestEqual(TEXT("set-up: the three fight the first"), HowManyHold(Three, Fought), 3);
	TestTrue(TEXT("it is full for the fourth"), Rig.Threat->IsFullFor(Rig.Imp, Rig.Player, Fought));
	TestTrue(*FString::Printf(TEXT("**the fourth takes the other one near the player** (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == OtherNear);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceOwnFightTest,
	"Cataclysm.MinionChoice.AMinionMayAlwaysFightWhatStrikesItThoughItsPlacesAreTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three Imps fight a Common, which is full for a fourth; the fourth takes another. Once the full one strikes the fourth
 * five times, it is not full for it, and the fourth takes it.
 */
bool FCataclysmMinionChoiceOwnFightTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(1.0f * M, 1.0f * M, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	const TArray<ACataclysmEnemyController*> Three = SummonAt(
		*this, Rig.Player, {FVector(3.0f * M, 0.0f, 0.0f), FVector(3.0f * M, 1.0f * M, 0.0f), FVector(3.0f * M, -1.0f * M, 0.0f)});
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Other = SpawnMonsterAt(World, FVector(0.0f, -3.0f * M, 0.0f));
	if (Three.IsEmpty() || !TestTrue(TEXT("set-up: two monsters"), Striker && Other))
	{
		return false;
	}

	for (ACataclysmEnemyController* Brain : Three)
	{
		Brain->CurrentTarget = Striker;
	}
	TestTrue(*FString::Printf(TEXT("CONTROL: not struck, the fourth takes the other (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Other);
	for (int32 Blow = 0; Blow < 5; ++Blow)
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Striker, Rig.Imp, 1.0f);
	}
	TestFalse(TEXT("**what strikes it is not full for it**"), Rig.Threat->IsFullFor(Rig.Imp, Rig.Player, Striker));
	TestTrue(*FString::Printf(TEXT("**and it fights it** (took %s)"), *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Striker);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceStunnedTest,
	"Cataclysm.MinionChoice.StunnedMinionsLeaveTheirPlacesToOthers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three Imps have a Common, which is full for a fourth; the fourth takes another. They keep it while they are stunned, and
 * until this was so the Common was left alone for as long. Now the fourth takes it.
 */
bool FCataclysmMinionChoiceStunnedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(1.0f * M, 1.0f * M, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	const TArray<ACataclysmEnemyController*> Three = SummonAt(
		*this, Rig.Player, {FVector(3.0f * M, 0.0f, 0.0f), FVector(3.0f * M, 1.0f * M, 0.0f), FVector(3.0f * M, -1.0f * M, 0.0f)});
	ACataclysmEnemyCharacter* Near = SpawnMonsterAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Other = SpawnMonsterAt(World, FVector(0.0f, -3.0f * M, 0.0f));
	if (Three.IsEmpty() || !TestTrue(TEXT("set-up: two monsters"), Near && Other))
	{
		return false;
	}
	for (ACataclysmEnemyController* Brain : Three)
	{
		Brain->CurrentTarget = Near;
	}
	TestTrue(TEXT("CONTROL: full for the fourth while the three can act"), Rig.Threat->IsFullFor(Rig.Imp, Rig.Player, Near));
	for (ACataclysmEnemyController* Brain : Three)
	{
		UCataclysmSkillEffects::ApplyStun(Near, Brain->GetPawn(), /*DurationSeconds=*/5.0f, /*DamageDealt=*/1.0f,
										  /*bStunIsDesigned=*/true);
		if (!TestTrue(TEXT("set-up: stunned"), UCataclysmSkillEffects::CannotAct(Brain->GetPawn())))
		{
			return false;
		}
	}
	TestFalse(TEXT("**not full once the three are stunned**"), Rig.Threat->IsFullFor(Rig.Imp, Rig.Player, Near));
	TestTrue(*FString::Printf(TEXT("**and the fourth takes it** (took %s)"), *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Near);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceLastEnemyTest,
	"Cataclysm.MinionChoice.WithOneEnemyLeftEveryMinionGoesForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** NOBODY STANDS IDLE: eight Imps and one Common, which has places for three. All eight take it. */
bool FCataclysmMinionChoiceLastEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(0.0f, 1.0f * M, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	const TArray<ACataclysmEnemyController*> Brains = SummonAt(*this, Rig.Player, RingOf(8, 2.5f * M));
	ACataclysmEnemyCharacter* Last = SpawnMonsterAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	if (Brains.IsEmpty() || !TestNotNull(TEXT("set-up: a monster"), Last))
	{
		return false;
	}

	ChooseUntilSettled(*this, Brains);
	TestEqual(TEXT("**all eight go for the last enemy**"), HowManyHold(Brains, Last), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceBossTest,
	"Cataclysm.MinionChoice.EveryMinionGoesForABossThatHitThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Boss has no limit of places. It strikes the player, three Commons stand about, and all eight Imps take the Boss. */
bool FCataclysmMinionChoiceBossTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(0.0f, 1.0f * M, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	const TArray<ACataclysmEnemyController*> Brains = SummonAt(*this, Rig.Player, RingOf(8, 2.5f * M));
	ACataclysmEnemyCharacter* Boss =
		SpawnRankAt(World, FVector(6.0f * M, 0.0f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	SpawnMonsterAt(World, FVector(-5.0f * M, 0.0f, 0.0f));
	SpawnMonsterAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	SpawnMonsterAt(World, FVector(0.0f, -5.0f * M, 0.0f));
	if (Brains.IsEmpty() || !TestTrue(TEXT("set-up: a Boss"), Boss && Boss->IsBoss()))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Boss, Rig.Player, 1.0f);
	ChooseUntilSettled(*this, Brains);
	TestEqual(TEXT("**all eight go for the Boss**"), HowManyHold(Brains, Boss), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceRanksTest,
	"Cataclysm.MinionChoice.AnEliteTakesFourMinionsAndALegendarySix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Twelve Imps round the player; an Elite 5 m from it, a Legendary 8 m and a Common 13 m the same way, so that every Imp
 * has the Elite nearest and the Common farthest. Four take the Elite, six the Legendary and the last two the Common.
 */
bool FCataclysmMinionChoiceRanksTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(2.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	TArray<FVector> Ring = RingOf(12, 2.0f * M);
	Ring.RemoveAt(0);
	TArray<ACataclysmEnemyController*> Brains = SummonAt(*this, Rig.Player, Ring);
	Brains.Add(Rig.Brain);
	ACataclysmEnemyCharacter* Elite = SpawnRankAt(World, FVector(5.5f * M, 0.0f, 0.0f), 1);
	ACataclysmEnemyCharacter* Legendary = SpawnRankAt(World, FVector(8.5f * M, 0.0f, 0.0f), 2);
	ACataclysmEnemyCharacter* Common = SpawnRankAt(World, FVector(13.0f * M, 0.0f, 0.0f), 0);
	if (!TestEqual(TEXT("set-up: twelve Imps"), Brains.Num(), 12)
		|| !TestTrue(TEXT("set-up: an Elite, a Legendary and a Common"), Elite && Legendary && Common))
	{
		return false;
	}

	TestEqual(TEXT("a Herald has nine places"),
			  UCataclysmMinionThreat::PlacesRound(SpawnRankAt(World, FVector(60.0f * M, 0.0f, 0.0f), 3)), 9);
	TestEqual(TEXT("and what is no creature with a rank has no limit"), UCataclysmMinionThreat::PlacesRound(Rig.Player),
			  UCataclysmMinionThreat::NoLimitOfPlaces);
	ChooseUntilSettled(*this, Brains);
	TestEqual(TEXT("**four take the Elite**"), HowManyHold(Brains, Elite), 4);
	TestEqual(TEXT("**six the Legendary**"), HowManyHold(Brains, Legendary), 6);
	TestEqual(TEXT("**and the last two the Common**"), HowManyHold(Brains, Common), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceFinishesTest,
	"Cataclysm.MinionChoice.AMinionThatStrikesItsEnemyFinishesItThoughAnotherComesNearer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An Imp 7 m from the player has an enemy in its reach, and another comes nearer to it. It keeps the one it strikes.
 * CONTROL: with its own 4 m off, still to be walked to, it takes the nearer one.
 */
bool FCataclysmMinionChoiceFinishesTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(7.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Its = SpawnMonsterAt(World, FVector(7.9f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Comes = SpawnMonsterAt(World, FVector(12.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Its && Comes)
		|| !TestTrue(TEXT("set-up: the first is in the Imp's reach"), ACataclysmEnemyController::IsInReach(Rig.Imp, Its)))
	{
		return false;
	}

	Rig.Brain->CurrentTarget = Its;
	Comes->SetActorLocation(FVector(6.5f * M, 0.0f, 0.0f));
	TestTrue(*FString::Printf(TEXT("**it keeps the one it strikes** (took %s)"), *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Its);
	Its->SetActorLocation(FVector(11.0f * M, 0.0f, 0.0f));
	TestTrue(*FString::Printf(TEXT("CONTROL: with its own 4 m off, it takes the nearer (took %s)"),
							  *NameOf(Rig.Brain->ChooseTarget())),
			 Rig.Brain->ChooseTarget() == Comes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoiceHerdTest,
	"Cataclysm.MinionChoice.TenMinionsInAPackAreNotOnOneEnemyAsInTheOwnersLog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S LOG OF 2027-01-01, in small: in the seconds in which four or more of their minions struck, 80% of them
 * struck one and the same enemy. Ten Imps round the player; ten Commons and an Elite come at it from one side. Twelve
 * rounds of half a second: the enemies walk up to the player, one of them strikes it in every second round, each Imp
 * chooses in turn and walks to what it chose. The share of the Imps on one and the same enemy, over the rounds, is at most
 * 0.45. By the rule before that day every Imp was given the same enemy in each of these rounds, a share of 1.
 */
bool FCataclysmMinionChoiceHerdTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(2.5f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	TArray<FVector> Ring = RingOf(10, 2.5f * M);
	Ring.RemoveAt(0);
	TArray<ACataclysmEnemyController*> Brains = SummonAt(*this, Rig.Player, Ring);
	Brains.Add(Rig.Brain);
	TArray<ACataclysmEnemyCharacter*> Pack;
	for (int32 Index = 0; Index < 11; ++Index)
	{
		// TWO ROWS OF FIVE, 9 and 11 m off and 1.5 m apart, and the Elite behind them.
		const FVector Where = Index == 10 ? FVector(12.5f, 0.0f, 0.0f)
										  : FVector(Index < 5 ? 9.0f : 11.0f, 1.5f * (Index % 5 - 2), 0.0f);
		Pack.Add(SpawnRankAt(World, Where * M, Index == 10 ? 1 : 0));
	}
	if (!TestEqual(TEXT("set-up: ten Imps"), Brains.Num(), 10)
		|| !TestFalse(TEXT("set-up: a pack of eleven"), Pack.Contains(nullptr)))
	{
		return false;
	}

	const auto StepToward = [](AActor* Who, const FVector& To, float StepCm, float StopsAtCm)
	{
		const FVector At = Who->GetActorLocation();
		const float LeftCm = static_cast<float>(FVector::Dist2D(At, To)) - StopsAtCm;
		if (LeftCm > 0.0f)
		{
			Who->SetActorLocation(At + (To - At).GetSafeNormal2D() * FMath::Min(LeftCm, StepCm));
		}
	};
	constexpr int32 Rounds = 12;
	float Shares = 0.0f;
	float Differents = 0.0f;
	int32 Idle = 0;
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		World->TimeSeconds += 0.5;
		for (int32 Index = 0; Index < Pack.Num(); ++Index)
		{
			StepToward(Pack[Index], Rig.Player->GetActorLocation(), 1.5f * M, (1.5f + 0.3f * (Index % 5)) * M);
		}
		Rig.Threat->RunNearnessPass(0.5f);
		if (Round >= 4 && Round % 2 == 0)
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Pack[Round % Pack.Num()], Rig.Player, 1.0f);
		}
		OneRound(Brains);
		int32 Different = 0;
		int32 MostOnOne = 0;
		SpreadOf(Brains, Different, MostOnOne);
		Shares += static_cast<float>(MostOnOne) / Brains.Num();
		Differents += Different;
		Idle += HowManyHold(Brains, nullptr);
		for (ACataclysmEnemyController* Brain : Brains)
		{
			if (Brain->CurrentTarget)
			{
				StepToward(Brain->GetPawn(), Brain->CurrentTarget->GetActorLocation(), 2.5f * M, 0.9f * M);
			}
		}
	}
	const float Share = Shares / Rounds;
	AddInfo(FString::Printf(TEXT("MINION SPREAD: %.1f, %.2f"), Differents / Rounds, Share));
	TestEqual(TEXT("no Imp stands idle in any round"), Idle, 0);
	TestTrue(*FString::Printf(TEXT("**at most 0.45 of them are on one and the same enemy (%.2f)**"), Share), Share <= 0.45f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionChoicePlaceRoundTheLeadTest,
	"Cataclysm.MinionChoice.EachMinionHasAPlaceOfItsOwnRoundThePointItIsLedTo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER, 2027-01-01: "they move in a herd". The point six metres ahead of the player is one for all; each of three
 * Imps walks to a place of its own within 3 m to either side and 1.5 m along the way, the same one whenever it is asked.
 */
bool FCataclysmMinionChoicePlaceRoundTheLeadTest::RunTest(const FString&)
{
	using namespace CataclysmMinionChoiceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceRig Rig = MakeRig(*this, World, FVector(-2.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete())
	{
		return false;
	}
	TArray<ACataclysmEnemyController*> Brains = SummonAt(
		*this, Rig.Player, {FVector(-2.0f * M, 2.0f * M, 0.0f), FVector(-2.0f * M, -2.0f * M, 0.0f)});
	Brains.Add(Rig.Brain);
	if (!TestEqual(TEXT("set-up: three Imps"), Brains.Num(), 3))
	{
		return false;
	}

	const FVector Lead = Rig.Player->GetActorLocation() + FVector(6.0f * M, 0.0f, 0.0f);
	TArray<FVector> Places;
	for (const ACataclysmEnemyController* Brain : Brains)
	{
		const ACataclysmCharacterBase* Imp = Cast<ACataclysmCharacterBase>(Brain->GetPawn());
		const FVector Place = ACataclysmEnemyController::PlaceRoundTheLead(*Imp, *Rig.Player, Lead);
		TestTrue(*FString::Printf(TEXT("its place is %.1f m along and %.1f m aside"), (Place.X - Lead.X) / M,
								  (Place.Y - Lead.Y) / M),
				 FMath::Abs(Place.X - Lead.X) <= ACataclysmEnemyController::PlaceAlongCm + 0.1f
					 && FMath::Abs(Place.Y - Lead.Y) <= ACataclysmEnemyController::PlaceAsideCm + 0.1f);
		TestTrue(TEXT("**and the same when it is asked again**"),
				 Place.Equals(ACataclysmEnemyController::PlaceRoundTheLead(*Imp, *Rig.Player, Lead), 0.01f));
		for (const FVector& Before : Places)
		{
			TestFalse(TEXT("**and no other's**"), Place.Equals(Before, 1.0f));
		}
		Places.Add(Place);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
