// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

// THE MINION THREAT TABLE, slice M1 of the minion threat build (`docs/Proposal_Minion_Threat.md`, ruled by the owner on
// 2026-12-09). The expected figures are the ruled play-test values written out, 10, 5, 2, 4 and 2, a 3 s half-life and
// a rest weight of 5, and not read back from `UCataclysmMinionThreat`, so a changed constant fails a test here.

namespace CataclysmMinionThreatTest
{
	constexpr float M = 100.0f;

	/** A player possessed by the game's own controller, as `CataclysmMinionLeadTests.cpp` makes one, or null. */
	ACataclysmPlayerCharacter* SpawnPlayer(FAutomationTestBase& Test, UWorld* World)
	{
		ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
		FActorSpawnParameters OwnedByTheController;
		OwnedByTheController.Owner = Controller;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (State && Controller && Player)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
		}
		Test.TestNotNull(TEXT("set-up: a player possessed by the game's own controller"), Player);
		return Player;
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

	/** Health enough that the test's blows kill nothing, set as `CataclysmBasicReachTests.cpp` sets it. */
	void GiveHealth(AActor* Who)
	{
		const IAbilitySystemInterface* Holder = Cast<IAbilitySystemInterface>(Who);
		if (UAbilitySystemComponent* Its = Holder ? Holder->GetAbilitySystemComponent() : nullptr)
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}
	}

	/** The world's threat subsystem, failing the test when it has none. */
	UCataclysmMinionThreat* ThreatIn(FAutomationTestBase& Test, UWorld* World)
	{
		UCataclysmMinionThreat* Threat = UCataclysmMinionThreat::In(World);
		Test.TestNotNull(TEXT("set-up: the world has the minion threat subsystem"), Threat);
		return Threat;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatBlowWeightsTest,
	"Cataclysm.MinionThreat.ABlowOnThePlayerBuildsMoreThreatThanABlowOnAMinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster strikes the player and a second monster strikes the player's Imp, each one real blow through the damage
 * pipeline. The first holds 10 against the player, the second 4 against the minions, and neither holds anything
 * against the other. CONTROL: a third monster that did nothing holds nothing.
 */
bool FCataclysmMinionThreatBlowWeightsTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(*this, World);
	UCataclysmMinionThreat* Threat = ThreatIn(*this, World);
	ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(2.0f * M, 0.0f, 0.0f), 60.0f, false,
														   TEXT("Imp"))
								   : nullptr;
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(1.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Idle = SpawnMonsterAt(World, FVector(1.0f * M, -1.0f * M, 0.0f));
	if (!Player || !Threat || !TestNotNull(TEXT("set-up: the player's Imp"), Imp)
		|| !TestTrue(TEXT("set-up: three monsters"), AtThePlayer && AtTheImp && Idle))
	{
		return false;
	}
	GiveHealth(Player);
	GiveHealth(Imp);
	Threat->ForgetAllForTest();

	UCataclysmSkillEffects::ApplyDirectDamage(AtThePlayer, Player, 10.0f);
	UCataclysmSkillEffects::ApplyDirectDamage(AtTheImp, Imp, 10.0f);

	const FCataclysmThreat FromThePlayersStriker = Threat->ThreatOf(Player, AtThePlayer);
	// THE BLOW ON THE IMP IS IN THE IMP'S OWN TABLE, since 2026-12-18; the player's holds only threat against the player.
	const FCataclysmThreat FromTheImpsStriker = Threat->MinionThreatOf(Imp, AtTheImp);
	TestEqual(TEXT("**the blow on the player builds 10 against the player**"), FromThePlayersStriker.AgainstPlayer, 10.0f,
			  0.001f);
	TestEqual(TEXT("**the blow on the Imp builds 4 against the minions**"), FromTheImpsStriker.AgainstMinions, 4.0f,
			  0.001f);
	TestTrue(TEXT("**a blow on the player builds more threat than a blow on a minion**"),
			 FromThePlayersStriker.Total() > FromTheImpsStriker.Total());
	TestEqual(TEXT("the player's striker holds nothing against the minions"), FromThePlayersStriker.AgainstMinions, 0.0f);
	TestEqual(TEXT("the Imp's striker holds nothing against the player"),
			  Threat->ThreatOf(Player, AtTheImp).AgainstPlayer, 0.0f);
	TestEqual(TEXT("**the player's table holds nothing of the blow on the Imp**"),
			  Threat->ThreatOf(Player, AtTheImp).Total(), 0.0f);
	TestEqual(TEXT("CONTROL: a monster that did nothing holds nothing"), Threat->ThreatOf(Player, Idle).Total(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatHalvesTest,
	"Cataclysm.MinionThreat.ThreatHalvesEveryThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A table given 10 against the player at 100 s reads 10 at 100 s, 5 at 103 s and 2.5 at 106 s. CONTROL: nothing fades
 * at nought seconds, the 10 read at the moment it was added. The same through the world's table, by moving the world's
 * clock: what a blow built is half of it three seconds later. That half compares the table with itself rather than with
 * the 10 a blow on the player is ruled to build, so a changed blow weight fails the test above and not this one.
 */
bool FCataclysmMinionThreatHalvesTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = SpawnMonsterAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a monster"), Enemy))
	{
		return false;
	}

	FCataclysmThreatTable Table;
	Table.Add(Enemy, ECataclysmThreatAgainst::Player, 10.0f, 100.0);
	TestEqual(TEXT("CONTROL: nothing fades at nought seconds"), Table.Read(Enemy, 100.0).AgainstPlayer, 10.0f, 0.001f);
	TestEqual(TEXT("**three seconds later it is half**"), Table.Read(Enemy, 103.0).AgainstPlayer, 5.0f, 0.001f);
	TestEqual(TEXT("**six seconds later it is a quarter**"), Table.Read(Enemy, 106.0).AgainstPlayer, 2.5f, 0.001f);

	// THROUGH THE WORLD'S TABLE AND THE WORLD'S CLOCK.
	ACataclysmPlayerCharacter* Player = SpawnPlayer(*this, World);
	UCataclysmMinionThreat* Threat = ThreatIn(*this, World);
	if (!Player || !Threat)
	{
		return false;
	}
	GiveHealth(Player);
	Threat->ForgetAllForTest();
	UCataclysmMinionThreat::NoteBlow(Enemy, Player);
	const float AtOnce = Threat->ThreatOf(Player, Enemy).AgainstPlayer;
	TestTrue(TEXT("CONTROL: the world's table holds the blow's threat at once"), AtOnce > 0.0f);
	World->TimeSeconds += 3.0;
	TestEqual(TEXT("**and half of it when the world's clock has moved three seconds**"),
			  Threat->ThreatOf(Player, Enemy).AgainstPlayer, AtOnce / 2.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatLeanTest,
	"Cataclysm.MinionThreat.TheLeanIsNoughtAtRestBelowAHalfForMinionsAndPastAHalfForThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * D = (0 x R + 0.5 x M + 1 x P) / (R + M + P), with a rest weight R of 5. An empty table leans 0. With 20 against the
 * minions only it is 10 / 25 = 0.4: above nought and below a half. With 20 against the player as well it is 30 / 45,
 * two thirds: past a half.
 */
bool FCataclysmMinionThreatLeanTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* AtMinions = SpawnMonsterAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtPlayer = SpawnMonsterAt(World, FVector(-5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two monsters"), AtMinions && AtPlayer))
	{
		return false;
	}

	FCataclysmThreatTable Table;
	TestEqual(TEXT("**with no threat the lean is nought**"), Table.Lean(10.0), 0.0f, 0.0001f);
	Table.Add(AtMinions, ECataclysmThreatAgainst::Minions, 20.0f, 10.0);
	TestEqual(TEXT("**with only the minions threatened it is 0.4**"), Table.Lean(10.0), 0.4f, 0.0001f);
	TestTrue(TEXT("which is below a half"), Table.Lean(10.0) < 0.5f);
	Table.Add(AtPlayer, ECataclysmThreatAgainst::Player, 20.0f, 10.0);
	TestEqual(TEXT("**with the player threatened as well it is two thirds**"), Table.Lean(10.0), 2.0f / 3.0f, 0.0001f);
	TestTrue(TEXT("which is past a half"), Table.Lean(10.0) > 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatAttackBegunTest,
	"Cataclysm.MinionThreat.AnAttackBegunAtThePlayerOrAMinionBuildsThreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster begins an attack at the player and holds 5 against the player; another begins one at the Imp and holds 2
 * against the minions. CONTROL: the Imp beginning an attack at a monster builds nothing, because a monster is not on
 * the player's side.
 */
bool FCataclysmMinionThreatAttackBegunTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(*this, World);
	UCataclysmMinionThreat* Threat = ThreatIn(*this, World);
	ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(2.0f * M, 0.0f, 0.0f), 60.0f, false,
														   TEXT("Imp"))
								   : nullptr;
	ACataclysmEnemyCharacter* AtThePlayer = SpawnMonsterAt(World, FVector(1.0f * M, 1.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AtTheImp = SpawnMonsterAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!Player || !Threat || !TestNotNull(TEXT("set-up: the player's Imp"), Imp)
		|| !TestTrue(TEXT("set-up: two monsters"), AtThePlayer && AtTheImp))
	{
		return false;
	}
	Threat->ForgetAllForTest();

	UCataclysmMinionThreat::NoteAttackBegun(AtThePlayer, Player);
	UCataclysmMinionThreat::NoteAttackBegun(AtTheImp, Imp);
	TestEqual(TEXT("**an attack begun at the player builds 5 against the player**"),
			  Threat->ThreatOf(Player, AtThePlayer).AgainstPlayer, 5.0f, 0.001f);
	TestEqual(TEXT("**an attack begun at the Imp builds 2 against it, in its own table**"),
			  Threat->MinionThreatOf(Imp, AtTheImp).AgainstMinions, 2.0f, 0.001f);

	UCataclysmMinionThreat::NoteAttackBegun(Imp, AtTheImp);
	TestEqual(TEXT("CONTROL: the Imp's attack on a monster builds nothing for the Imp"),
			  Threat->ThreatOf(Player, Imp).Total(), 0.0f);
	TestEqual(TEXT("CONTROL: and adds nothing to the monster it began at"),
			  Threat->MinionThreatOf(Imp, AtTheImp).AgainstMinions, 2.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatNearnessTest,
	"Cataclysm.MinionThreat.AnEnemyWithinFourMetresOfThePlayerBuildsTwoASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A monster 2 m from the player and one 8 m away. One second's nearness pass gives the near one 2 against the player.
 * CONTROL: the one 8 m away gains nothing.
 */
bool FCataclysmMinionThreatNearnessTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(*this, World);
	UCataclysmMinionThreat* Threat = ThreatIn(*this, World);
	ACataclysmEnemyCharacter* Near = SpawnMonsterAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = SpawnMonsterAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!Player || !Threat || !TestTrue(TEXT("set-up: two monsters"), Near && Far))
	{
		return false;
	}
	Threat->ForgetAllForTest();

	Threat->RunNearnessPass(1.0f);
	TestEqual(TEXT("**the monster 2 m away gains 2 against the player in a second**"),
			  Threat->ThreatOf(Player, Near).AgainstPlayer, 2.0f, 0.001f);
	TestEqual(TEXT("CONTROL: the monster 8 m away gains nothing"), Threat->ThreatOf(Player, Far).Total(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionThreatKeptTest,
	"Cataclysm.MinionThreat.ATableKeepsThirtyTwoEnemiesAndDropsTheLowest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thirty-three monsters, the first given 1 against the player and each later one 1 more. The table holds 32, and the
 * one dropped is the first, which held the least. CONTROL: with 32 added, all 32 are held.
 */
bool FCataclysmMinionThreatKeptTest::RunTest(const FString&)
{
	using namespace CataclysmMinionThreatTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	TArray<ACataclysmEnemyCharacter*> Monsters;
	for (int32 Index = 0; Index < 33; ++Index)
	{
		Monsters.Add(SpawnMonsterAt(World, FVector(10.0f * M + Index * 2.0f * M, 0.0f, 0.0f)));
	}
	if (!TestFalse(TEXT("set-up: thirty-three monsters"), Monsters.Contains(nullptr)))
	{
		return false;
	}

	FCataclysmThreatTable Table;
	for (int32 Index = 0; Index < 32; ++Index)
	{
		Table.Add(Monsters[Index], ECataclysmThreatAgainst::Player, 1.0f + Index, 10.0);
	}
	TestEqual(TEXT("CONTROL: with 32 added, all 32 are held"), Table.Num(), 32);
	Table.Add(Monsters[32], ECataclysmThreatAgainst::Player, 33.0f, 10.0);
	TestEqual(TEXT("**with a thirty-third, the table still holds 32**"), Table.Num(), 32);
	TestEqual(TEXT("**the one dropped is the first, which held the least**"),
			  Table.Read(Monsters[0], 10.0).AgainstPlayer, 0.0f);
	TestEqual(TEXT("and the thirty-third is held"), Table.Read(Monsters[32], 10.0).AgainstPlayer, 33.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
