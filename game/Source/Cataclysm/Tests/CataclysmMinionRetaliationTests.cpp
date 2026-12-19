// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

// AN ENEMY THAT HITS THE PLAYER BECOMES THE TARGET OF EVERY MINION THE PLAYER COMMANDS, UNTIL IT DIES OR STOPS HITTING:
// the owner, 2026-12-18, "if an enemy hits you they instantly come back to kill it", ruled by the coordinating session
// the same day (`UCataclysmMinionThreat::RetaliationTargetFor`, read by `ACataclysmEnemyController::ChooseTarget` after
// the Quarry order and before the gadget rules and the threat scale). Each test asks `ChooseTarget` of a real minion's
// brain. The player stands at the origin.
//
// THE MONSTER STRIKING THE MINION. Most tests first let a monster beside the minion strike it ten times, which builds 40
// against the minions. That is the owner's complaint: under the threat scale alone, a minion busy with the enemy
// striking it keeps to it after one blow on the player, since 40 against the minions to 10 against the player leans
// the scale to 0.55, where the minions' side weighs 0.91 and the player's 0.09.

namespace CataclysmMinionRetaliationTest
{
	constexpr float M = 100.0f;

	/** A player possessed by the game's own controller, a minion it summoned, its brain, and the threat subsystem. */
	struct FRig
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		ACataclysmMinion* Minion = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		UCataclysmMinionThreat* Threat = nullptr;

		bool IsComplete() const { return Player && System && Minion && Brain && Threat; }
	};

	void GiveHealth(AActor* Who)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}
	}

	/** The rig, with a minion of `TypeName` at `MinionAt`. */
	FRig MakeRig(FAutomationTestBase& Test, UWorld* World, const FVector& MinionAt, const TCHAR* TypeName = TEXT("Imp"))
	{
		FRig Made;
		ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
		FActorSpawnParameters OwnedByTheController;
		OwnedByTheController.Owner = Controller;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Made.Player = World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
																   FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (State && Controller && Made.Player)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Made.Player);
			Made.System = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Made.Player));
			Made.Minion = ACataclysmMinion::Spawn(Made.Player, MinionAt, /*Lifetime=*/60.0f, /*bBurns=*/false, TypeName);
			Made.Brain = Made.Minion ? Cast<ACataclysmEnemyController>(Made.Minion->GetController()) : nullptr;
		}
		Made.Threat = UCataclysmMinionThreat::In(World);
		if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a possessed player with a stat line, its %s with a brain, and "
												 "the threat subsystem"),
											TypeName),
						   Made.IsComplete()))
		{
			return FRig();
		}
		GiveHealth(Made.Player);
		GiveHealth(Made.Minion);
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

	/** `Times` blows of 1 from `From` on `To`, each landing at the world's present time. */
	void Strike(AActor* From, AActor* To, int32 Times = 1)
	{
		for (int32 Blow = 0; Blow < Times; ++Blow)
		{
			UCataclysmSkillEffects::ApplyDirectDamage(From, To, 1.0f);
		}
	}

	/** Moves the world's clock, which the threat subsystem reads as the present. */
	void Pass(UWorld* World, double Seconds) { World->TimeSeconds += Seconds; }

	/** Guard the Master's threat row on the player's stat line, a flag of one, or no row. */
	void HoldGuardTheMaster(UCataclysmAbilitySystemComponent* System, bool bHeld)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		if (bHeld)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			Row.Condition = ECataclysmStatCondition::Always;
			Lines.FindOrAdd(FName(UCataclysmMinionThreat::DoubleThreatStat)).Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Lines));
	}

	FString NameOf(const AActor* Actor) { return Actor ? Actor->GetName() : FString(TEXT("nothing")); }

	/** Whether the brain chooses `Expected`, reported with what it chose. */
	bool Chooses(FAutomationTestBase& Test, const TCHAR* What, ACataclysmEnemyController* Brain, const AActor* Expected)
	{
		const AActor* Chosen = Brain->ChooseTarget();
		return Test.TestTrue(*FString::Printf(TEXT("%s (expected %s, took %s)"), What, *NameOf(Expected),
											  *NameOf(Chosen)),
							 Chosen == Expected);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationOneHitTest,
	"Cataclysm.MinionRetaliation.OneBlowOnThePlayerTurnsAMinionFromTheMonsterStrikingIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S CASE. The Imp stands 3 m from the player; a monster beside it strikes it ten times. A second monster, 4 m
 * from the player on its other side, strikes the player once. CONTROL: before that blow, the Imp takes the monster
 * striking it. After it, the Imp takes the one that struck the player, which the threat scale alone would not.
 */
bool FCataclysmMinionRetaliationOneHitTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), AtTheImp && AtThePlayer))
	{
		return false;
	}

	Strike(AtTheImp, Rig.Minion, 10);
	Chooses(*this, TEXT("CONTROL: with nobody having hit the player, the Imp takes the monster striking it"), Rig.Brain,
			AtTheImp);
	Strike(AtThePlayer, Rig.Player);
	Chooses(*this, TEXT("**after one blow on the player, the Imp takes the monster that struck the player**"), Rig.Brain,
			AtThePlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationWindowTest,
	"Cataclysm.MinionRetaliation.TheMinionsLetGoFourSecondsAfterTheLastBlowOrEightWithGuardTheMaster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Imp, struck ten times by the monster beside it, takes the monster that struck the player once. 3.9 seconds after
 * that blow it still does; at 4.1 seconds it has let go, and the threat scale gives it back the monster striking it.
 * With Guard the Master held, after a second round of the same: at 4.1 seconds the Imp still takes the player's
 * attacker, and at 8.1 seconds it has let go.
 */
bool FCataclysmMinionRetaliationWindowTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), AtTheImp && AtThePlayer))
	{
		return false;
	}

	TestEqual(TEXT("set-up: without Guard the Master the window is 4 seconds"),
			  UCataclysmMinionThreat::RetaliationSecondsFor(Rig.Player), 4.0f, 0.0001f);
	Strike(AtTheImp, Rig.Minion, 10);
	Strike(AtThePlayer, Rig.Player);
	Pass(World, 3.9);
	Chooses(*this, TEXT("**3.9 s after the blow the Imp still takes the player's attacker**"), Rig.Brain, AtThePlayer);
	Pass(World, 0.2);
	Chooses(*this, TEXT("**4.1 s after it the Imp has let go and takes the monster striking it**"), Rig.Brain, AtTheImp);

	HoldGuardTheMaster(Rig.System, true);
	TestEqual(TEXT("set-up: with Guard the Master the window is 8 seconds"),
			  UCataclysmMinionThreat::RetaliationSecondsFor(Rig.Player), 8.0f, 0.0001f);
	Strike(AtTheImp, Rig.Minion, 10);
	Strike(AtThePlayer, Rig.Player);
	Pass(World, 4.1);
	Chooses(*this, TEXT("**with Guard the Master, 4.1 s after the blow the Imp still takes the player's attacker**"),
			Rig.Brain, AtThePlayer);
	Pass(World, 4.0);
	Chooses(*this, TEXT("**with Guard the Master, 8.1 s after it the Imp has let go**"), Rig.Brain, AtTheImp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationOneAtATimeTest,
	"Cataclysm.MinionRetaliation.OneAttackerAtATimeAndTheLatestTakesOverWhenItGoesQuietOrDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two monsters strike the player: B first, C a second later. The Imp takes B, not C, though C struck more recently and
 * the threat scale, leaning to the player, would take C. B strikes again at 2 s and the Imp keeps it at 5 s. C strikes
 * at 5.5 s; at 6.1 s, B having been quiet for 4.1 s, the Imp takes C. B then strikes again, and when C dies the Imp
 * takes B.
 */
bool FCataclysmMinionRetaliationOneAtATimeTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* B = SpawnMonsterAt(World, FVector(-3.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* C = SpawnMonsterAt(World, FVector(0.0f, 3.0f * M, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), B && C))
	{
		return false;
	}

	Strike(B, Rig.Player);
	Chooses(*this, TEXT("CONTROL: after B's blow the Imp takes B"), Rig.Brain, B);
	Pass(World, 1.0);
	Strike(C, Rig.Player);
	Chooses(*this, TEXT("**after C's later blow the Imp keeps to B**"), Rig.Brain, B);
	Pass(World, 1.0);
	Strike(B, Rig.Player);
	Pass(World, 3.0);
	Chooses(*this, TEXT("**3 s after B's second blow, the Imp still takes B**"), Rig.Brain, B);
	Pass(World, 0.5);
	Strike(C, Rig.Player);
	Pass(World, 0.6);
	Chooses(*this, TEXT("**with B quiet for 4.1 s, the Imp takes C, the latest to strike the player**"), Rig.Brain, C);
	Pass(World, 0.4);
	Strike(B, Rig.Player);
	Chooses(*this, TEXT("CONTROL: B's new blow does not take the Imp from C, which still strikes within the window"),
			Rig.Brain, C);
	UCataclysmSkillEffects::MarkDead(C);
	Chooses(*this, TEXT("**when C dies the Imp takes B, which struck the player since**"), Rig.Brain, B);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationQuarryTest,
	"Cataclysm.MinionRetaliation.AQuarryOrderComesBeforeRetaliation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster strikes the player, and the player marks a second monster, which has done nothing, as its Quarry. The Imp
 * takes the Quarry. CONTROL: before the mark, it takes the monster that struck the player.
 */
bool FCataclysmMinionRetaliationQuarryTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(-2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Marked = SpawnMonsterAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Striker && Marked))
	{
		return false;
	}

	Strike(Striker, Rig.Player);
	Chooses(*this, TEXT("CONTROL: before the mark the Imp takes the monster that struck the player"), Rig.Brain,
			Striker);
	if (!TestTrue(TEXT("set-up: the player's Quarry mark lands on the other monster"),
				  UCataclysmSkillEffects::ApplyNamedEffect(Rig.Player, Marked, UCataclysmCommand::QuarryTag(),
														   /*DurationSeconds=*/12.0f, /*Magnitude=*/0.0f, NAME_None)))
	{
		return false;
	}
	Chooses(*this, TEXT("**with the mark, the Imp takes the Quarry**"), Rig.Brain, Marked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationGadgetTest,
	"Cataclysm.MinionRetaliation.AGadgetKeepsItsOwnChoiceWhenThePlayerIsHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Bolt Turret stands 3 m from the player, a monster 2 m from it, and a second monster 2 m from the player on its other
 * side, 5 m from the turret. CONTROL: the turret takes the monster nearer to it. After the second monster strikes the
 * player, the turret still takes the nearer one: a gadget is a machine the player placed, not a follower.
 */
bool FCataclysmMinionRetaliationGadgetTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(0.0f, 3.0f * M, 0.0f), TEXT("BoltTurret"));
	ACataclysmEnemyCharacter* NearTheTurret = SpawnMonsterAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(0.0f, -2.0f * M, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), NearTheTurret && AtThePlayer)
		|| !TestTrue(TEXT("set-up: THE TURRET IS A GADGET. If not, DT_MinionTypes is older than "
						  "game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
					 Rig.Minion->IsGadget()))
	{
		return false;
	}

	Chooses(*this, TEXT("CONTROL: the turret takes the monster nearer to it"), Rig.Brain, NearTheTurret);
	Strike(AtThePlayer, Rig.Player);
	Chooses(*this, TEXT("**after the other monster strikes the player, the turret still takes the nearer one**"),
			Rig.Brain, NearTheTurret);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationRangedTest,
	"Cataclysm.MinionRetaliation.ASkeletalMageTurnsToAnAttackerBeyondItsBoltsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Skeletal Mage, which throws bolts, stands 2 m from the player; a monster beside it strikes it ten times. A second
 * monster 12 m from the player, on its other side, strikes the player once. CONTROL: before that blow, the mage takes
 * the monster striking it. After it, the mage takes the one that struck the player.
 */
bool FCataclysmMinionRetaliationRangedTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(2.0f * M, 0.0f, 0.0f), TEXT("SkeletalMage"));
	ACataclysmEnemyCharacter* AtTheMage = SpawnMonsterAt(World, FVector(2.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* FarOff = SpawnMonsterAt(World, FVector(-12.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), AtTheMage && FarOff)
		|| !TestTrue(TEXT("set-up: THE MAGE THROWS BOLTS. If not, DT_MinionTypes is older than "
						  "game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
					 Rig.Minion->BoltSpeedCmPerSecond > 0.0f && !Rig.Minion->IsDeployable()))
	{
		return false;
	}

	Strike(AtTheMage, Rig.Minion, 10);
	Chooses(*this, TEXT("CONTROL: with nobody having hit the player, the mage takes the monster striking it"), Rig.Brain,
			AtTheMage);
	Strike(FarOff, Rig.Player);
	Chooses(*this, TEXT("**after one blow on the player from 12 m, the mage takes the monster that struck the player**"),
			Rig.Brain, FarOff);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationDamageOverTimeTest,
	"Cataclysm.MinionRetaliation.ATickOfDamageOverTimeOnThePlayerTurnsNoMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Imp, struck ten times by the monster beside it. A second monster deals the player a tick of damage over time:
 * the Imp keeps to the monster striking it. CONTROL: once the second monster strikes the player with a blow, the Imp
 * takes it.
 */
bool FCataclysmMinionRetaliationDamageOverTimeTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), AtTheImp && AtThePlayer))
	{
		return false;
	}

	Strike(AtTheImp, Rig.Minion, 10);
	FCataclysmHitDelivery AsATick;
	AsATick.bIsDamageOverTime = true;
	FCataclysmDamageResult Ticked;
	UCataclysmSkillEffects::ApplyDirectDamage(AtThePlayer, Rig.Player, 1.0f, AsATick, &Ticked);
	TestTrue(TEXT("set-up: the tick reached the player's health"), Ticked.DealtToHealth > 0.0f);
	Chooses(*this, TEXT("**after a tick on the player, the Imp keeps to the monster striking it**"), Rig.Brain,
			AtTheImp);
	Strike(AtThePlayer, Rig.Player);
	Chooses(*this, TEXT("CONTROL: after a blow on the player, the Imp takes the monster that struck the player"),
			Rig.Brain, AtThePlayer);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
