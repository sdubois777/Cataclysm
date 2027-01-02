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
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

// EVERY ENEMY THAT HIT THE PLAYER IS ANSWERED BY ITS NEAREST FEW, UNTIL IT DIES OR STOPS HITTING: the owner, 2026-12-18,
// "if an enemy hits you they instantly come back to kill it" (`UCataclysmMinionThreat::RetaliationTargetFor`, read by
// `ACataclysmEnemyController::ChooseTarget` after the Quarry order and before the gadget rules and the threat scale).
// Until 2027-01-01 one such enemy at a time was the target of every minion. Each test asks `ChooseTarget` of a real
// minion's brain. The player stands at the origin.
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationFarWeaponTest,
	"Cataclysm.MinionRetaliation.ASiegeWeaponFarFromThePlayerIsNoTargetAndOneNearHimIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A trebuchet of War's siege strikes the player ten times. With its edge half a metre past the leash's resume distance the Imp, 6 m out toward
 * it, goes after nobody, neither while the blows are fresh nor when only the threat is left, and takes a monster that strikes the player in the
 * meantime. With its edge half a metre within that distance the Imp takes it both ways.
 */
bool FCataclysmMinionRetaliationFarWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	for (const bool bNear : {false, true})
	{
		const FString Name = bNear ? TEXT("near: ") : TEXT("far: ");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FRig Rig = MakeRig(*this, World, FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmSiegeWeaponCharacter* Weapon = ACataclysmSiegeWeaponCharacter::Raise(World, ECataclysmSiegeWeapon::Trebuchet, FVector(14.0f * M, 0.0f, -90.0f));
		if (!Rig.IsComplete() || !TestNotNull(*(Name + TEXT("set-up: a weapon")), Weapon))
		{
			return false;
		}
		Weapon->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Weapon->SetHealth(100000.0f);
		FVector Where = Weapon->GetActorLocation();
		Where.X = ACataclysmEnemyController::LeashResumeCm() + Weapon->EdgeTowardCm(Rig.Player->GetActorLocation()) + (bNear ? -50.0f : 50.0f);
		Weapon->SetActorLocation(Where);
		TestTrue(*(Name + TEXT("set-up: within the leash's break distance, by which alone it would be a target")),
				 FVector::Dist(Where, Rig.Player->GetActorLocation()) < ACataclysmEnemyController::LeashBreakCm());

		const AActor* const Expected = bNear ? Weapon : nullptr;
		Strike(Weapon, Rig.Player, 10);
		Chooses(*this, *(Name + TEXT("**while its blows are fresh**")), Rig.Brain, Expected);
		Pass(World, UCataclysmMinionThreat::RetaliationSeconds + 0.1);
		TestTrue(*(Name + TEXT("set-up: its threat is left")), Rig.Threat->ThreatOf(Rig.Player, Weapon).AgainstPlayer > 0.0f);
		Chooses(*this, *(Name + TEXT("**and when only its threat is left**")), Rig.Brain, Expected);
		if (!bNear)
		{
			ACataclysmEnemyCharacter* Monster = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
			if (TestNotNull(*(Name + TEXT("set-up: a monster")), Monster))
			{
				Strike(Weapon, Rig.Player);
				Strike(Monster, Rig.Player);
				Strike(Weapon, Rig.Player);
				Chooses(*this, *(Name + TEXT("**the one that strikes the player from nearby is taken**")), Rig.Brain, Monster);
			}
		}
	}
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationKeepsTest,
	"Cataclysm.MinionRetaliation.AMinionKeepsTheAttackerItHasAndTakesTheOtherWhenThatOneGoesQuietOrDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two monsters strike the player: B first, C a second later and nearer to the Imp. The Imp, which has B, keeps it.
 * CONTROL: an Imp that has nobody takes C, the nearer to it. At 4.1 s, B having been quiet for that long, it takes C. B
 * then strikes again and the Imp keeps C; when C dies it takes B.
 */
bool FCataclysmMinionRetaliationKeepsTest::RunTest(const FString&)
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
	Chooses(*this, TEXT("CONTROL: with nobody of its own it takes C, the nearer to it"), Rig.Brain, C);
	Rig.Brain->CurrentTarget = B;
	Chooses(*this, TEXT("**after C's later blow the Imp that has B keeps it**"), Rig.Brain, B);
	Pass(World, 3.1);
	Chooses(*this, TEXT("**with B quiet for 4.1 s, the Imp takes C**"), Rig.Brain, C);
	Rig.Brain->CurrentTarget = C;
	Strike(B, Rig.Player);
	Chooses(*this, TEXT("CONTROL: B's new blow does not take the Imp from C"), Rig.Brain, C);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationFloorRuleTest,
	"Cataclysm.MinionRetaliation.ABlowOfTheFloorsOwnRulesTurnsNoMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * FROM PLAY, 2027-01-01: "sometimes all of my minions are getting stuck attacking a single point. No idea why, there's
 * nothing there." What a floor's rules strike with has no body (`ACataclysmFloorHazardSource`). The Imp, struck ten times
 * by the monster beside it, keeps to it after ten blows of the floor on the player and ten on itself; with that monster
 * gone it takes nobody. CONTROL: a monster that strikes the player once is taken.
 */
bool FCataclysmMinionRetaliationFloorRuleTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 1.0f * M, 0.0f));
	ACataclysmFloorHazardSource* Floor = ACataclysmFloorHazardSource::ForFloor(World);
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: a monster, and what the floor's rules strike with"), AtTheImp && Floor))
	{
		return false;
	}
	TestTrue(TEXT("set-up: it is hostile to the Imp, so its side alone keeps nobody from it"),
			 UCataclysmTargeting::IsHostileTo(Floor, Rig.Minion));

	Strike(AtTheImp, Rig.Minion, 10);
	Strike(Floor, Rig.Player, 9);
	FCataclysmDamageResult Struck;
	UCataclysmSkillEffects::ApplyDirectDamage(Floor, Rig.Player, 1.0f, FCataclysmHitDelivery(), &Struck);
	TestTrue(TEXT("set-up: the floor's blow reached the player's health"), Struck.DealtToHealth > 0.0f);
	Strike(Floor, Rig.Minion, 10);
	Chooses(*this, TEXT("**after the floor's blows, the Imp keeps to the monster striking it**"), Rig.Brain, AtTheImp);
	AtTheImp->Destroy();
	Chooses(*this, TEXT("**and with no enemy left it takes nobody**"), Rig.Brain, nullptr);

	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	Strike(AtThePlayer, Rig.Player);
	Chooses(*this, TEXT("CONTROL: a monster that strikes the player is taken"), Rig.Brain, AtThePlayer);
	return true;
}

/** Imps of the player's at these places, each with health and the target it is given, and their brains. */
static TArray<ACataclysmEnemyController*> RetaliationImpsAt(FAutomationTestBase& Test, ACataclysmPlayerCharacter* Player,
															const TArray<FVector>& Places, AActor* Fights)
{
	TArray<ACataclysmEnemyController*> Brains;
	for (const FVector& Where : Places)
	{
		ACataclysmMinion* Made =
			ACataclysmMinion::Spawn(Player, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
		if (ACataclysmEnemyController* Brain = Made ? Cast<ACataclysmEnemyController>(Made->GetController()) : nullptr)
		{
			CataclysmMinionRetaliationTest::GiveHealth(Made);
			Made->SetActorLocation(Where);
			Brain->CurrentTarget = Fights;
			Brains.Add(Brain);
		}
	}
	Test.TestEqual(TEXT("set-up: every Imp has a brain"), Brains.Num(), Places.Num());
	return Brains;
}

/** Five rounds in which each brain in turn chooses and holds what it chose. */
static void RetaliationRounds(const TArray<ACataclysmEnemyController*>& Brains)
{
	for (int32 Round = 0; Round < 5; ++Round)
	{
		for (ACataclysmEnemyController* Brain : Brains)
		{
			Brain->CurrentTarget = Brain->ChooseTarget();
		}
	}
}

static int32 RetaliationHolding(const TArray<ACataclysmEnemyController*>& Brains, const AActor* Enemy)
{
	int32 Held = 0;
	for (const ACataclysmEnemyController* Brain : Brains)
	{
		Held += Brain->CurrentTarget.Get() == Enemy ? 1 : 0;
	}
	return Held;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationNearestThreeTest,
	"Cataclysm.MinionRetaliation.TheNearestThreeAnswerAnEnemyThatHitThePlayerAndTheOthersKeepTheirs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three Imps on the player's right fight a Common there; three on its left fight another. A third Common, 6 m to the
 * left, strikes the player. The three on the left take it. The three on the right, WHO CHOOSE FIRST, have their own
 * again once the nearer ones have taken the places.
 */
bool FCataclysmMinionRetaliationNearestThreeTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OnTheRight = SpawnMonsterAt(World, FVector(7.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OnTheLeft = SpawnMonsterAt(World, FVector(-1.0f * M, 5.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Hits = SpawnMonsterAt(World, FVector(-6.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: three monsters"), OnTheRight && OnTheLeft && Hits))
	{
		return false;
	}
	TArray<ACataclysmEnemyController*> Right = RetaliationImpsAt(
		*this, Rig.Player, {FVector(6.0f * M, 1.2f * M, 0.0f), FVector(6.0f * M, -1.2f * M, 0.0f)}, OnTheRight);
	Rig.Brain->CurrentTarget = OnTheRight;
	Right.Add(Rig.Brain);
	const TArray<ACataclysmEnemyController*> Left = RetaliationImpsAt(
		*this, Rig.Player,
		{FVector(-1.0f * M, 0.0f, 0.0f), FVector(-1.0f * M, 1.2f * M, 0.0f), FVector(-1.0f * M, -1.2f * M, 0.0f)}, OnTheLeft);
	TArray<ACataclysmEnemyController*> All = Right;
	All.Append(Left);

	Strike(Hits, Rig.Player);
	RetaliationRounds(All);
	TestEqual(TEXT("**the three nearest take the one that hit the player**"), RetaliationHolding(Left, Hits), 3);
	TestEqual(TEXT("**and the three on the other side have their own**"), RetaliationHolding(Right, OnTheRight), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionRetaliationBothTest,
	"Cataclysm.MinionRetaliation.TwoThatHitThePlayerAreBothAnswered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two Commons, 6 m from the player on either side, strike it in the same moment. Of six Imps beside it three take the one
 * and three the other. Until 2027-01-01 all six took the first.
 */
bool FCataclysmMinionRetaliationBothTest::RunTest(const FString&)
{
	using namespace CataclysmMinionRetaliationTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRig Rig = MakeRig(*this, World, FVector(1.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* One = SpawnMonsterAt(World, FVector(-6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Other = SpawnMonsterAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), One && Other))
	{
		return false;
	}
	TArray<ACataclysmEnemyController*> Six = RetaliationImpsAt(
		*this, Rig.Player,
		{FVector(1.0f * M, 1.2f * M, 0.0f), FVector(1.0f * M, -1.2f * M, 0.0f), FVector(1.0f * M, 2.4f * M, 0.0f),
		 FVector(1.0f * M, -2.4f * M, 0.0f), FVector(1.0f * M, 3.6f * M, 0.0f)},
		nullptr);
	Six.Add(Rig.Brain);

	Strike(One, Rig.Player);
	Strike(Other, Rig.Player);
	RetaliationRounds(Six);
	TestEqual(TEXT("**three take the one**"), RetaliationHolding(Six, One), 3);
	TestEqual(TEXT("**and three the other**"), RetaliationHolding(Six, Other), 3);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
