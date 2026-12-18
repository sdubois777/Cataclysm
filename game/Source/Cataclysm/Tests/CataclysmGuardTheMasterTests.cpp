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

// GUARD THE MASTER'S NEW EFFECT, slice M3 of the minion threat build, the owner's "Double threat + damage" of
// 2026-12-09: "Enemies that hit you build twice the threat with your minions, and your minions deal +3% increased damage
// per point to enemies with threat against you." Each test states the node's two rows by hand on a real player's stat
// line, as the slice C6e test did, so it does not wait for the design workbook.

namespace CataclysmGuardTheMasterTest
{
	constexpr float M = 100.0f;

	/** A player possessed by the game's own controller, an Imp it summoned, and the threat subsystem. */
	struct FMasterRig
	{
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmMinion* Imp = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmMinionThreat* Threat = nullptr;
		ACataclysmEnemyController* Brain = nullptr;

		bool IsComplete() const { return Player && Imp && System && Threat && Brain; }
	};

	void GiveHealth(AActor* Who)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}
	}

	FMasterRig MakeRig(FAutomationTestBase& Test, UWorld* World)
	{
		FMasterRig Made;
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
			Made.Imp = ACataclysmMinion::Spawn(Made.Player, FVector(2.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
											   /*bBurns=*/false, TEXT("Imp"));
			Made.System = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Made.Player));
			Made.Brain = Made.Imp ? Cast<ACataclysmEnemyController>(Made.Imp->GetController()) : nullptr;
		}
		Made.Threat = UCataclysmMinionThreat::In(World);
		if (!Test.TestTrue(TEXT("set-up: a possessed player with a stat line, its Imp with a brain, and the threat subsystem"),
						   Made.IsComplete()))
		{
			return FMasterRig();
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

	FCataclysmStatModifier Row(ECataclysmStatBucket Bucket, float Value,
							   ECataclysmStatCondition Condition = ECataclysmStatCondition::Always)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = Bucket;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		Made.Condition = Condition;
		return Made;
	}

	/** One line per stat, each holding its row, replacing the player's stat line. */
	void Lines(UCataclysmAbilitySystemComponent* System, const TArray<TPair<const TCHAR*, FCataclysmStatModifier>>& Rows)
	{
		TMap<FName, FCataclysmStatInputs> Made;
		for (const TPair<const TCHAR*, FCataclysmStatModifier>& Each : Rows)
		{
			Made.FindOrAdd(FName(Each.Key)).Modifiers.Add(Each.Value);
		}
		System->SetStatInputs(MoveTemp(Made));
	}

	/** Guard the Master's threat row: a flag of one, on at any point. */
	void HoldTheThreatRow(UCataclysmAbilitySystemComponent* System)
	{
		Lines(System, {{UCataclysmMinionThreat::DoubleThreatStat, Row(ECataclysmStatBucket::Flat, 1.0f)}});
	}

	/**
	 * One case of the choice test, in a world of its own. Monster Y, 3 m from the player, begins three attacks at it,
	 * which build 15 against the player; monster X, 4 m away on the other side, then strikes the player once, with
	 * the player holding Guard the Master's threat row when `bHeld`. The Imp stands 2 m from the player, both monsters
	 * within its reach; Y is the nearer to the player, so anything nearness adds goes to Y.
	 *
	 * @return 1 when the Imp's brain chooses X, 0 when it chooses Y, -1 when the set-up failed (reported)
	 */
	int32 ImpChoosesTheStriker(FAutomationTestBase& Test, bool bHeld)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FMasterRig Rig = MakeRig(Test, World);
		ACataclysmEnemyCharacter* Y = SpawnMonsterAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* X = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
		if (!Rig.IsComplete() || !Test.TestTrue(TEXT("set-up: two monsters"), X && Y))
		{
			return -1;
		}
		Rig.Imp->SetActorLocation(FVector(0.0f, 2.0f * M, 0.0f));
		for (int32 Attack = 0; Attack < 3; ++Attack)
		{
			UCataclysmMinionThreat::NoteAttackBegun(Y, Rig.Player);
		}
		if (bHeld)
		{
			HoldTheThreatRow(Rig.System);
		}
		UCataclysmSkillEffects::ApplyDirectDamage(X, Rig.Player, 1.0f);
		// A TEST OF THE THREAT SCALE, so the minions' retaliation against X, which struck the player and which comes
		// before the scale in `ChooseTarget`, is forgotten (2026-12-18). The table keeps what X's blow built.
		Rig.Threat->ForgetRetaliationsForTest();
		const float OnY = Rig.Threat->ThreatOf(Rig.Player, Y).AgainstPlayer;
		const float OnX = Rig.Threat->ThreatOf(Rig.Player, X).AgainstPlayer;
		Test.AddInfo(FString::Printf(TEXT("GUARD THE MASTER CHOICE (%s): Y holds %.2f, X %.2f"),
									 bHeld ? TEXT("held") : TEXT("not held"), OnY, OnX));
		if (!Test.TestTrue(TEXT("set-up: Y holds between 10 and 20 against the player"), OnY > 10.0f && OnY < 20.0f))
		{
			return -1;
		}
		const AActor* Chosen = Rig.Brain->ChooseTarget();
		return Chosen == X ? 1 : (Chosen == Y ? 0 : -1);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuardTheMasterDoublesTest,
	"Cataclysm.GuardTheMaster.ABlowOnAPlayerHoldingItBuildsTwiceTheThreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Enemies that hit you build twice the threat with your minions." CONTROL: with no row, a monster's blow on the player
 * builds 10 against the player. With the row, a second monster's blow builds 20.
 */
bool FCataclysmGuardTheMasterDoublesTest::RunTest(const FString&)
{
	using namespace CataclysmGuardTheMasterTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMasterRig Rig = MakeRig(*this, World);
	ACataclysmEnemyCharacter* Before = SpawnMonsterAt(World, FVector(-3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* After = SpawnMonsterAt(World, FVector(0.0f, 3.0f * M, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Before && After))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Before, Rig.Player, 1.0f);
	HoldTheThreatRow(Rig.System);
	UCataclysmSkillEffects::ApplyDirectDamage(After, Rig.Player, 1.0f);

	const float WithNoRow = Rig.Threat->ThreatOf(Rig.Player, Before).AgainstPlayer;
	const float WithTheRow = Rig.Threat->ThreatOf(Rig.Player, After).AgainstPlayer;
	AddInfo(FString::Printf(TEXT("GUARD THE MASTER THREAT: a blow on the player builds %.2f with no row, %.2f with it"),
							WithNoRow, WithTheRow));
	TestEqual(TEXT("CONTROL: with no row, a blow on the player builds 10"), WithNoRow, 10.0f, 0.001f);
	TestEqual(TEXT("**with the row, it builds 20**"), WithTheRow, 20.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuardTheMasterOnlyBlowsOnYouTest,
	"Cataclysm.GuardTheMaster.ItDoublesNeitherABlowOnAMinionNorAnAttackBegunAtThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Blows on the player only, as the text says and the coordinating session ruled. With the row, a monster's blow on the
 * Imp builds 4 against the minions and an attack it begins at the player builds 5 against the player. CONTROL: with no
 * row, the same deeds by two other monsters build the same 4 and 5, so the row changes neither.
 */
bool FCataclysmGuardTheMasterOnlyBlowsOnYouTest::RunTest(const FString&)
{
	using namespace CataclysmGuardTheMasterTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMasterRig Rig = MakeRig(*this, World);
	ACataclysmEnemyCharacter* PlainOnImp = SpawnMonsterAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* PlainAtPlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* HeldOnImp = SpawnMonsterAt(World, FVector(4.0f * M, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* HeldAtPlayer = SpawnMonsterAt(World, FVector(-4.0f * M, 2.0f * M, 0.0f));
	if (!Rig.IsComplete()
		|| !TestTrue(TEXT("set-up: four monsters"), PlainOnImp && PlainAtPlayer && HeldOnImp && HeldAtPlayer))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(PlainOnImp, Rig.Imp, 1.0f);
	UCataclysmMinionThreat::NoteAttackBegun(PlainAtPlayer, Rig.Player);
	HoldTheThreatRow(Rig.System);
	UCataclysmSkillEffects::ApplyDirectDamage(HeldOnImp, Rig.Imp, 1.0f);
	UCataclysmMinionThreat::NoteAttackBegun(HeldAtPlayer, Rig.Player);

	TestEqual(TEXT("CONTROL: with no row, a blow on the Imp builds 4 against the minions"),
			  Rig.Threat->MinionThreatOf(Rig.Imp, PlainOnImp).AgainstMinions, 4.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and an attack begun at the player builds 5"),
			  Rig.Threat->ThreatOf(Rig.Player, PlainAtPlayer).AgainstPlayer, 5.0f, 0.001f);
	TestEqual(TEXT("**with the row, a blow on the Imp still builds 4**"),
			  Rig.Threat->MinionThreatOf(Rig.Imp, HeldOnImp).AgainstMinions, 4.0f, 0.001f);
	TestEqual(TEXT("**and an attack begun at the player still builds 5**"),
			  Rig.Threat->ThreatOf(Rig.Player, HeldAtPlayer).AgainstPlayer, 5.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuardTheMasterDamageTest,
	"Cataclysm.GuardTheMaster.MinionsDealMoreToAnEnemyWithThreatAgainstThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your minions deal +3% increased damage per point to enemies with threat against you", one point's row by hand. A
 * monster strikes the player and so holds threat against it; the Imp's damage against it is 3% more. CONTROL: against a
 * monster that has done nothing, and so holds none, it is not.
 */
bool FCataclysmGuardTheMasterDamageTest::RunTest(const FString&)
{
	using namespace CataclysmGuardTheMasterTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FMasterRig Rig = MakeRig(*this, World);
	ACataclysmEnemyCharacter* Striker = SpawnMonsterAt(World, FVector(-3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Idle = SpawnMonsterAt(World, FVector(0.0f, 6.0f * M, 0.0f));
	if (!Rig.IsComplete() || !TestTrue(TEXT("set-up: two monsters"), Striker && Idle))
	{
		return false;
	}

	Lines(Rig.System, {{TEXT("minion_damage"), Row(ECataclysmStatBucket::Increased, 3.0f,
												   ECataclysmStatCondition::TargetHasThreatAgainstYou)}});
	UCataclysmSkillEffects::ApplyDirectDamage(Striker, Rig.Player, 1.0f);
	if (!TestTrue(TEXT("set-up: the striker holds threat against the player, the idle monster none"),
				  Rig.Threat->ThreatOf(Rig.Player, Striker).AgainstPlayer > 0.0f
					  && Rig.Threat->ThreatOf(Rig.Player, Idle).AgainstPlayer == 0.0f))
	{
		return false;
	}

	const float AgainstStriker =
		UCataclysmCommand::SummonerMultiplierAgainst(Rig.Player, TEXT("minion_damage"), Striker, Rig.Imp->TypeTags);
	const float AgainstIdle =
		UCataclysmCommand::SummonerMultiplierAgainst(Rig.Player, TEXT("minion_damage"), Idle, Rig.Imp->TypeTags);
	AddInfo(FString::Printf(TEXT("GUARD THE MASTER DAMAGE: minion damage %.4f against the striker, %.4f against the idle "
								 "monster"),
							AgainstStriker, AgainstIdle));
	TestEqual(TEXT("**the Imp deals 3% more to the monster with threat against the player**"), AgainstStriker, 1.03f,
			  0.0001f);
	TestEqual(TEXT("CONTROL: and not to the one with none"), AgainstIdle, 1.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGuardTheMasterChoiceTest,
	"Cataclysm.GuardTheMaster.TheDoubledBlowChangesWhichEnemyAMinionChooses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The doubling reaches the minion's choice, not only the table: the coordinating session's addition of 2026-12-09.
 * Monster Y has built 15 against the player by beginning three attacks; monster X then strikes it once. CONTROL, in a
 * world of its own: without the row, X's blow builds 10, and the Imp chooses Y. With the row, X's blow builds 20, and
 * the Imp chooses X.
 */
bool FCataclysmGuardTheMasterChoiceTest::RunTest(const FString&)
{
	using namespace CataclysmGuardTheMasterTest;

	const int32 WithNoRow = ImpChoosesTheStriker(*this, /*bHeld=*/false);
	const int32 WithTheRow = ImpChoosesTheStriker(*this, /*bHeld=*/true);
	TestEqual(TEXT("CONTROL: without the row, the Imp chooses Y, which holds more (0 is Y, 1 is X)"), WithNoRow, 0);
	TestEqual(TEXT("**with the row, the Imp chooses X, whose blow built twice the threat** (0 is Y, 1 is X)"), WithTheRow,
			  1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
