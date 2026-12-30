// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Dungeon/CataclysmArenaBossStrength.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * What the ordinary dungeons defeated do to the boss of an arena of the Cataclysm boss dungeon. Issue #3037, slice S4.
 * `FCataclysmArenaBossStrength` has the design's table and the coordinating session's judgements of 2026-12-04.
 *
 * EVERY FIXTURE'S STARTING STATE, AND WHERE IT COMES FROM:
 * - the run is `UCataclysmEmpireRun::Begin(1)` and one `AdvanceDay`, as `Cataclysm.BossFloor.` builds its run, and the
 *   first dungeon that is not a Cow Level is taken and rewritten: Cataclysm-type, no sub-type and no modifiers, sent by
 *   the run's first active Cataclysm, with TWO ARENAS, so it is walked as two floors (slice S3: floor N is arena N). The
 *   second arena, floor 2, is the one each test names: War's, whose boss is the Warlord (a Gatekeeper, since slice
 *   L1a), or Demonic's, whose boss is the Psyker (`ACataclysmDungeonGameMode::CataclysmBossClassFor`). The first
 *   arena is the other of the two. The contributions a test gives are sent by floor 2's Cataclysm, so its arena
 *   holds every one of them whole;
 * - `EnemyScale` is 0, so the population places each arena's boss and nothing else;
 * - THE SAME FLOOR IS BUILT TWICE, first with no contributions and then with the ones the test names, by walking back to
 *   floor 1 and down again. Floor 2 is built from the same seed both times, so its boss is the same creature at the
 *   same rung with the same figures, and what differs is what the contributions gave. `Cataclysm.BossFloor.` rebuilds a
 *   floor the same way.
 * NOTHING HERE ASSERTS A FIGURE THE SCORE MODEL PRICES: every check is a ratio of the second build to the first.
 */
namespace CataclysmArenaContributionsTest
{
	/** A player character possessed by a controller, as the dungeon game mode finds one. */
	struct FArenaPlayer
	{
		explicit FArenaPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (State && Controller && Character)
			{
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
			}
		}

		bool IsUsable() const { return State && Controller && Character && Character->GetAbilitySystemComponent(); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};

	/** What a boss is made of, as far as its contributions reach. */
	struct FBossFigures
	{
		float Health = 0.0f;
		float Damage = 0.0f;
		float Armour = 0.0f;
		float SecondsBetweenAttacks = 0.0f;
		int32 Modifiers = 0;
		int32 PerCall = 0;
		TArray<float> WindUps;
	};

	FBossFigures FiguresOf(const ACataclysmEnemyCharacter& Boss)
	{
		FBossFigures Out;
		Out.Health = Boss.GetStartingMaxHealth();
		Out.Damage = Boss.GetStartingAttackDamage();
		Out.Armour = Boss.GetStartingArmour();
		Out.SecondsBetweenAttacks = Boss.SecondsBetweenAttacks();
		Out.Modifiers = Boss.ModifierRows.Num();
		Out.PerCall = Boss.ContributedCreaturesPerCall;
		for (const FCataclysmEnemyAbility& Ability : Boss.EnemyAbilities())
		{
			Out.WindUps.Add(Ability.WindUpSeconds);
		}
		return Out;
	}

	/** `Count` contributions of one sub-type, sent by `Sender`. */
	TArray<FCataclysmContribution> Contributions(int32 Count, ECataclysmDungeonSubType SubType, ECataclysmType Sender)
	{
		TArray<FCataclysmContribution> Out;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FCataclysmContribution One;
			One.Sender = Sender;
			One.SubType = SubType;
			Out.Add(One);
		}
		return Out;
	}

	/** The world, the game mode and the run, and the dungeon taken for the arena. */
	struct FArenaScene
	{
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		/** The Cataclysm whose contributions the tests give: floor 2's arena's, or the sender of an ordinary dungeon. */
		ECataclysmType Sender = ECataclysmType::None;
		int32 DungeonIndex = INDEX_NONE;
	};

	/**
	 * Makes the scene and rewrites one dungeon as the file's comment says, of `Type`, and enters it. `Type` is Cataclysm
	 * for every test but the control, which walks an ordinary dungeon of two floors whose last floor has a boss at its
	 * exit. `LastArena` is the Cataclysm of floor 2's arena, and is read only for a Cataclysm-type dungeon.
	 */
	bool MakeScene(FAutomationTestBase& Test, UWorld* World, ECataclysmDungeonType Type, FArenaScene& Out,
				   ECataclysmType LastArena = ECataclysmType::War)
	{
		Out.Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
		Out.Run = NewObject<UCataclysmEmpireRun>();
		if (!Test.TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Out.Mode)
			|| !Test.TestNotNull(TEXT("set-up: a run was made"), Out.Run))
		{
			return false;
		}
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(1);
		Out.Run->AdvanceDay();
		Out.Mode->SetEmpireRunForTests(Out.Run);
		Out.Mode->EnemyScale = 0.0f; // THE BOSS AND NOTHING ELSE ON A FLOOR.
		if (!Test.TestTrue(TEXT("set-up: the run faces a Cataclysm"), !Out.Run->ActiveCataclysms.IsEmpty()))
		{
			return false;
		}
		Out.Sender = Out.Run->ActiveCataclysms[0];

		Out.DungeonIndex = Out.Run->Dungeons.IndexOfByPredicate([](const FCataclysmDungeon& Standing)
		{
			return Standing.SubType != ECataclysmDungeonSubType::CowLevel;
		});
		if (!Test.TestTrue(TEXT("set-up: the run has a dungeon to walk"), Out.DungeonIndex != INDEX_NONE))
		{
			return false;
		}
		FCataclysmDungeon& Dungeon = Out.Run->Dungeons[Out.DungeonIndex];
		Dungeon.Floors = 2;
		Dungeon.Type = Type;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		Dungeon.Cataclysm = Out.Sender;
		Dungeon.Arenas.Reset();
		if (Type == ECataclysmDungeonType::Cataclysm)
		{
			Dungeon.Arenas = {LastArena == ECataclysmType::Demonic ? ECataclysmType::War : ECataclysmType::Demonic,
							  LastArena};
			Out.Sender = LastArena;
		}
		return Test.TestTrue(TEXT("set-up: the dungeon was entered"), Out.Mode->EnterEmpireDungeon(Dungeon.DungeonId))
			&& Test.TestEqual(TEXT("set-up: and it is walked as two floors"), Out.Mode->ChooseTotalFloors(), 2);
	}

	/**
	 * The Gatekeeper, or the Psyker, which is one, that the population placed on this floor, or null. On a Demonic floor
	 * that is no arena, the Abyssal Warden at the Boss rung (2026-12-23).
	 */
	ACataclysmEnemyCharacter* FloorGatekeeper(const ACataclysmDungeonGameMode* Mode)
	{
		for (ACataclysmEnemyCharacter* Enemy : Mode->FloorEnemies)
		{
			if (IsValid(Enemy) && ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Enemy))
			{
				return Enemy;
			}
		}
		return nullptr;
	}

	/**
	 * Builds floor 2 with no contributions and reads its boss, then gives the run `Given`, builds floor 2 again and
	 * reads it again. `OutBoss` is the second build's boss.
	 */
	bool BeforeAndAfter(FAutomationTestBase& Test, const FArenaScene& Scene, const TArray<FCataclysmContribution>& Given,
						FBossFigures& OutBefore, FBossFigures& OutAfter, ACataclysmEnemyCharacter*& OutBoss)
	{
		Scene.Run->CataclysmContributions.Reset();
		if (!Test.TestTrue(TEXT("set-up: floor 2 was reached"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		const ACataclysmEnemyCharacter* Before = FloorGatekeeper(Scene.Mode);
		if (!Test.TestNotNull(TEXT("set-up: floor 2 has its boss with nothing contributed"), Before))
		{
			return false;
		}
		OutBefore = FiguresOf(*Before);

		Scene.Run->CataclysmContributions = Given;
		if (!Test.TestTrue(TEXT("set-up: floor 1 was reached again"), Scene.Mode->GoToFloor(1))
			|| !Test.TestTrue(TEXT("set-up: and floor 2 rebuilt"), Scene.Mode->GoToFloor(2)))
		{
			return false;
		}
		OutBoss = FloorGatekeeper(Scene.Mode);
		if (!Test.TestNotNull(TEXT("set-up: floor 2 has its boss again"), OutBoss))
		{
			return false;
		}
		OutAfter = FiguresOf(*OutBoss);
		return true;
	}

	/** One arena's world, scene and the two readings, for the tests that only compare figures. */
	struct FArenaRun
	{
		FBossFigures Before;
		FBossFigures After;
		ACataclysmEnemyCharacter* Boss = nullptr;
		FArenaScene Scene;
	};

	/** The ratio of two figures, with a figure of nought read as no change, so a failed read cannot pass as a ratio. */
	float Ratio(float After, float Before)
	{
		return Before > 0.0f ? After / Before : -1.0f;
	}
}

// ---------------------------------------------------------------------------
// Which arena holds which
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsCountTest,
	"Cataclysm.ArenaContributions.EachArenaHoldsItsSendersContributionsAndAnEvenShareOfTheUnplaced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsCountTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	using ESub = ECataclysmDungeonSubType;

	// TWO ARENAS, DEMONIC'S AND DEATH'S. Three Elite dungeons Demonic sent, one Timed dungeon Death sent, two Elite
	// dungeons nobody sent, and one Siege dungeon War sent, which has no arena here.
	const TArray<ECataclysmType> Arenas = {ECataclysmType::Demonic, ECataclysmType::Death};
	TArray<FCataclysmContribution> Given = Contributions(3, ESub::Elite, ECataclysmType::Demonic);
	Given.Append(Contributions(1, ESub::Timed, ECataclysmType::Death));
	Given.Append(Contributions(2, ESub::Elite, ECataclysmType::None));
	Given.Append(Contributions(1, ESub::Siege, ECataclysmType::War));

	const FCataclysmArenaContributions Demonic =
		UCataclysmEmpireRun::ContributionsToTheArenaOf(ECataclysmType::Demonic, Arenas, Given);
	const FCataclysmArenaContributions Death =
		UCataclysmEmpireRun::ContributionsToTheArenaOf(ECataclysmType::Death, Arenas, Given);

	TestEqual(TEXT("Demonic's arena holds its own 3 Elite and half of the 2 nobody sent"), Demonic.Of(ESub::Elite), 4.0f);
	TestEqual(TEXT("and none of Death's Timed one"), Demonic.Of(ESub::Timed), 0.0f);
	TestEqual(TEXT("and half of War's Siege one, which has no arena"), Demonic.Of(ESub::Siege), 0.5f);
	TestEqual(TEXT("Death's arena holds half of the 2 Elite nobody sent and none of Demonic's"), Death.Of(ESub::Elite), 1.0f);
	TestEqual(TEXT("and its own Timed one"), Death.Of(ESub::Timed), 1.0f);
	TestEqual(TEXT("and the other half of War's Siege one"), Death.Of(ESub::Siege), 0.5f);
	TestEqual(TEXT("CONTROL: the two arenas hold every contribution between them, once"),
			  Demonic.Total() + Death.Total(), static_cast<float>(Given.Num()));

	// A BOSS DUNGEON WITH NO ARENAS, built by hand, has one arena and it holds everything.
	const FCataclysmArenaContributions Alone = UCataclysmEmpireRun::ContributionsToTheArenaOf(
		ECataclysmType::Demonic, TArray<ECataclysmType>(), Given);
	TestEqual(TEXT("with no arenas named, the one arena holds every contribution"), Alone.Total(),
			  static_cast<float>(Given.Num()));

	// "EVERY 4" IS ROUNDED DOWN AFTER ADDING, AND A SHARE A HAIR UNDER A WHOLE NUMBER COUNTS AS IT.
	TestEqual(TEXT("3.9999 Horde is 1 step of 4"), FCataclysmArenaBossStrength::WholeStepsOf(3.9999f, 4), 1);
	TestEqual(TEXT("3.9 Horde is no step of 4"), FCataclysmArenaBossStrength::WholeStepsOf(3.9f, 4), 0);
	TestEqual(TEXT("7 Volatile is 1 step of 4"), FCataclysmArenaBossStrength::WholeStepsOf(7.0f, 4), 1);
	TestEqual(TEXT("8 Volatile is 2 steps of 4"), FCataclysmArenaBossStrength::WholeStepsOf(8.0f, 4), 2);
	return true;
}

// ---------------------------------------------------------------------------
// One per sub-type
// ---------------------------------------------------------------------------

/**
 * Builds the arena of `LastArena` on floor 2 twice, the second time with `Count` contributions of `SubType` from that
 * Cataclysm, and returns false when the set-up failed. Declared as a macro body so every sub-type's test reads as the
 * rule it checks.
 */
#define CATACLYSM_ARENA_BEFORE_AND_AFTER(Count, SubType, LastArena, Out)                                            \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();                                                \
	if (!TestNotNull(TEXT("a test world was created"), World))                                                      \
	{                                                                                                               \
		return false;                                                                                               \
	}                                                                                                               \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };                                         \
	const CataclysmArenaContributionsTest::FArenaPlayer Player(World);                                             \
	CataclysmArenaContributionsTest::FArenaRun Out;                                                                \
	if (!TestTrue(TEXT("a possessed player"), Player.IsUsable())                                                    \
		|| !CataclysmArenaContributionsTest::MakeScene(*this, World, ECataclysmDungeonType::Cataclysm, Out.Scene,  \
				LastArena))                                                                                         \
	{                                                                                                               \
		return false;                                                                                               \
	}                                                                                                               \
	if (!CataclysmArenaContributionsTest::BeforeAndAfter(*this, Out.Scene,                                         \
			CataclysmArenaContributionsTest::Contributions(Count, SubType, Out.Scene.Sender),                      \
			Out.Before, Out.After, Out.Boss))                                                                       \
	{                                                                                                               \
		return false;                                                                                               \
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsEliteTest,
	"Cataclysm.ArenaContributions.EliteContributionsRaiseTheBossesMaximumHealthTwoPercentEachCompounded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsEliteTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::Elite, ECataclysmType::War, Arena)

	TestEqual(TEXT("10 Elite contributions raise the boss's maximum health by 1.02 to the tenth, compounded"),
			  Ratio(Arena.After.Health, Arena.Before.Health), FMath::Pow(1.02f, 10.0f), 1.0e-3f);
	TestNotEqual(TEXT("CONTROL: which is not ten 2% steps added"), Ratio(Arena.After.Health, Arena.Before.Health), 1.2f);
	TestEqual(TEXT("CONTROL: and its damage is as it was"), Arena.After.Damage, Arena.Before.Damage);
	TestEqual(TEXT("CONTROL: and the time between its attacks"), Arena.After.SecondsBetweenAttacks,
			  Arena.Before.SecondsBetweenAttacks);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsSacrificialTest,
	"Cataclysm.ArenaContributions.SacrificialContributionsRaiseItsDamageTwoPercentEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsSacrificialTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::Sacrificial, ECataclysmType::War, Arena)

	TestEqual(TEXT("10 Sacrificial contributions raise the boss's damage by 1.02 to the tenth"),
			  Ratio(Arena.After.Damage, Arena.Before.Damage), FMath::Pow(1.02f, 10.0f), 1.0e-3f);
	TestEqual(TEXT("CONTROL: and its health is as it was"), Arena.After.Health, Arena.Before.Health);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsTimedTest,
	"Cataclysm.ArenaContributions.TimedContributionsShortenTheTimeBetweenItsAttacksButNotItsWindUps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsTimedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::Timed, ECataclysmType::War, Arena)

	TestEqual(TEXT("10 Timed contributions divide the time between its attacks by 1.02 to the tenth"),
			  Ratio(Arena.Before.SecondsBetweenAttacks, Arena.After.SecondsBetweenAttacks), FMath::Pow(1.02f, 10.0f),
			  1.0e-3f);
	TestTrue(TEXT("and every attack's wind-up keeps its length, so a telegraph is still one to walk out of"),
			 Arena.After.WindUps == Arena.Before.WindUps && !Arena.Before.WindUps.IsEmpty());
	TestEqual(TEXT("CONTROL: and its health is as it was"), Arena.After.Health, Arena.Before.Health);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsSiegeTest,
	"Cataclysm.ArenaContributions.SiegeContributionsRaiseItsArmourFourPercentEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsSiegeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::Siege, ECataclysmType::War, Arena)

	if (!TestTrue(TEXT("set-up: the boss has armour to raise"), Arena.Before.Armour > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("10 Siege contributions raise the boss's armour by 1.04 to the tenth"),
			  Ratio(Arena.After.Armour, Arena.Before.Armour), FMath::Pow(1.04f, 10.0f), 1.0e-3f);
	TestEqual(TEXT("CONTROL: and its health is as it was"), Arena.After.Health, Arena.Before.Health);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsHordeCallTest,
	"Cataclysm.ArenaContributions.EveryFourHordeContributionsAddAnImpToEachCallAndToTheCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsHordeCallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	using Gatekeeper_t = ACataclysmGatekeeperCharacter;
	// 9 HORDE: two whole steps of 4, and a remainder of 1 that gives nothing.
	// DEATH'S ARENA, WHOSE BOSS KEEPS THE GATEKEEPER'S CALL THE DAMNED IN ITS LIST. War's boss was the plain Gatekeeper
	// until the Warlord (slice L1a of the War boss, 2026-12-11), who calls nothing.
	CATACLYSM_ARENA_BEFORE_AND_AFTER(9, ECataclysmDungeonSubType::Horde, ECataclysmType::Death, Arena)

	TestEqual(TEXT("CONTROL: with nothing contributed it calls no more than its own"), Arena.Before.PerCall, 0);
	TestEqual(TEXT("9 Horde contributions add 2 creatures to each call, the remainder of 1 giving nothing"),
			  Arena.After.PerCall, 2);
	TestEqual(TEXT("CONTROL: and a boss that calls takes no health for them"), Arena.After.Health, Arena.Before.Health);

	Gatekeeper_t* Boss = Cast<Gatekeeper_t>(Arena.Boss);
	if (!TestNotNull(TEXT("set-up: the boss is a Gatekeeper"), Boss))
	{
		return false;
	}
	Boss->UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, Boss->GetActorLocation());
	TestEqual(TEXT("one call brings its 3 Imps and the 2 contributed"), Boss->ImpsStillAlive(),
			  Gatekeeper_t::CallTheDamnedCount + 2);
	for (int32 Cast = 0; Cast < 4; ++Cast)
	{
		Boss->UseEnemyAbility(Gatekeeper_t::CallTheDamnedAbility, nullptr, Boss->GetActorLocation());
	}
	TestEqual(TEXT("and the most alive at once is its 6 and the 2 contributed, however many times it calls"),
			  Boss->ImpsStillAlive(), Gatekeeper_t::CallTheDamnedMaxAlive + 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsHordeNoCallTest,
	"Cataclysm.ArenaContributions.HordeContributionsGiveABossThatCallsNothingTwoPercentHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsHordeNoCallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	// DEMONIC'S ARENA, WHOSE BOSS IS THE PSYKER, which has no Summon among its attacks.
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::Horde, ECataclysmType::Demonic, Arena)

	if (!TestTrue(TEXT("set-up: Demonic's arena's boss is the Psyker"), Arena.Boss->IsA<ACataclysmPsykerCharacter>()))
	{
		return false;
	}
	for (const FCataclysmEnemyAbility& Ability : Arena.Boss->EnemyAbilities())
	{
		if (!TestTrue(TEXT("set-up: the Psyker calls nothing"), Ability.Shape != ECataclysmSkillShape::Summon))
		{
			return false;
		}
	}
	TestEqual(TEXT("10 Horde contributions raise a boss that calls nothing by 1.02 to the tenth in health"),
			  Ratio(Arena.After.Health, Arena.Before.Health), FMath::Pow(1.02f, 10.0f), 1.0e-3f);
	TestEqual(TEXT("and it has no creatures per call"), Arena.After.PerCall, 0);
	TestEqual(TEXT("CONTROL: and its damage is as it was"), Arena.After.Damage, Arena.Before.Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsVolatileTest,
	"Cataclysm.ArenaContributions.EveryFourVolatileContributionsDrawOneMoreModifier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsVolatileTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	CATACLYSM_ARENA_BEFORE_AND_AFTER(8, ECataclysmDungeonSubType::Volatile, ECataclysmType::War, Arena)

	TestEqual(TEXT("8 Volatile contributions draw 2 modifiers more than the boss's rung carries"),
			  Arena.After.Modifiers, Arena.Before.Modifiers + 2);
	TestEqual(TEXT("and the boss says it wants them, so a later draw keeps them"),
			  Arena.Boss->ContributedModifiers, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsNoSubTypeTest,
	"Cataclysm.ArenaContributions.AContributionWithNoSubTypeRaisesHealthAndDamageOnePercentEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsNoSubTypeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	// 9, THE OWNER'S SAVE'S COUNT: its `BasicDungeonsCleared`, which a load converts into contributions with no sender
	// and no sub-type (`FCataclysmSaveApply::RunInto`), and DEMONIC'S ARENA, the owner's save's one, whose boss is the
	// Psyker. Here they are sent by Demonic so its arena holds all 9, as the owner's one arena does; the even share of
	// contributions with no sender is `EachArenaHoldsItsSendersContributionsAndAnEvenShareOfTheUnplaced`'s.
	CATACLYSM_ARENA_BEFORE_AND_AFTER(9, ECataclysmDungeonSubType::None, ECataclysmType::Demonic, Arena)

	if (!TestTrue(TEXT("set-up: Demonic's arena's boss is the Psyker"), Arena.Boss->IsA<ACataclysmPsykerCharacter>()))
	{
		return false;
	}

	TestEqual(TEXT("9 contributions with no sub-type raise the boss's health by 1.01 to the ninth"),
			  Ratio(Arena.After.Health, Arena.Before.Health), FMath::Pow(1.01f, 9.0f), 1.0e-3f);
	TestEqual(TEXT("and its damage by the same"), Ratio(Arena.After.Damage, Arena.Before.Damage),
			  FMath::Pow(1.01f, 9.0f), 1.0e-3f);
	TestEqual(TEXT("CONTROL: and the time between its attacks is as it was"), Arena.After.SecondsBetweenAttacks,
			  Arena.Before.SecondsBetweenAttacks);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsCowLevelTest,
	"Cataclysm.ArenaContributions.CowLevelContributionsChangeNothingHere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsCowLevelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	// THEIR ITEM QUANTITY IS THE HOARD'S, slice S6. Nothing about the fight moves.
	CATACLYSM_ARENA_BEFORE_AND_AFTER(10, ECataclysmDungeonSubType::CowLevel, ECataclysmType::War, Arena)

	TestEqual(TEXT("10 Cow Level contributions leave its health"), Arena.After.Health, Arena.Before.Health);
	TestEqual(TEXT("its damage"), Arena.After.Damage, Arena.Before.Damage);
	TestEqual(TEXT("its armour"), Arena.After.Armour, Arena.Before.Armour);
	TestEqual(TEXT("the time between its attacks"), Arena.After.SecondsBetweenAttacks, Arena.Before.SecondsBetweenAttacks);
	TestEqual(TEXT("its modifiers"), Arena.After.Modifiers, Arena.Before.Modifiers);
	TestEqual(TEXT("and its calls as they were"), Arena.After.PerCall, Arena.Before.PerCall);
	return true;
}

// ---------------------------------------------------------------------------
// Who takes them, and a load
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsOnlyTheBossTest,
	"Cataclysm.ArenaContributions.OnlyTheArenasBossTakesThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsOnlyTheBossTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FArenaPlayer Player(World);
	FArenaScene Scene;
	// AN ORDINARY DUNGEON OF TWO FLOORS, whose last floor has a boss at its exit at the Boss rung, 4.
	if (!TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !MakeScene(*this, World, ECataclysmDungeonType::Basic, Scene))
	{
		return false;
	}
	FBossFigures Before;
	FBossFigures After;
	ACataclysmEnemyCharacter* Boss = nullptr;
	if (!BeforeAndAfter(*this, Scene, Contributions(10, ECataclysmDungeonSubType::Elite, Scene.Sender), Before, After,
						Boss))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the ordinary dungeon's boss is not a Cataclysm boss"), Scene.Mode->CataclysmBossNow() == nullptr);
	TestEqual(TEXT("an ordinary dungeon's boss takes none of the run's 10 Elite contributions"), After.Health,
			  Before.Health);

	// AND THE FUNCTION ITSELF REFUSES A CREATURE OUTSIDE A CATACLYSM-TYPE DUNGEON, whatever calls it.
	const float Health = Boss->GetStartingMaxHealth();
	Scene.Mode->GiveTheArenaBossItsContributions(Boss, /*bRestored=*/false);
	TestEqual(TEXT("and given them by hand in an ordinary dungeon, it still takes none"), Boss->GetStartingMaxHealth(),
			  Health);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsRestoredTest,
	"Cataclysm.ArenaContributions.ARestoredBossCarriesItsContributionsOnceAndNotTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsRestoredTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FArenaPlayer Player(World);
	FArenaScene Scene;
	if (!TestTrue(TEXT("a possessed player"), Player.IsUsable())
		|| !MakeScene(*this, World, ECataclysmDungeonType::Cataclysm, Scene))
	{
		return false;
	}
	TArray<FCataclysmContribution> Given = Contributions(10, ECataclysmDungeonSubType::Elite, Scene.Sender);
	Given.Append(Contributions(10, ECataclysmDungeonSubType::Timed, Scene.Sender));
	Given.Append(Contributions(8, ECataclysmDungeonSubType::Horde, Scene.Sender));
	Scene.Run->CataclysmContributions = Given;
	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Scene.Mode->GoToFloor(2)))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Rebuilt = Scene.Mode->CataclysmBossNow();
	if (!TestNotNull(TEXT("set-up: the rebuilt floor's Cataclysm boss stands"), Rebuilt))
	{
		return false;
	}
	// THE LOAD DESTROYS THE REBUILT FLOOR'S CREATURES AND PUTS THE SAVED ONE BACK, its Starting figures from its record:
	// already raised by its contributions when it was saved.
	const float SavedHealth = Rebuilt->GetStartingMaxHealth();
	Rebuilt->Destroy();

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ACataclysmGatekeeperCharacter* Saved = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector(800.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("set-up: the saved Cataclysm boss was put back"), Saved))
	{
		return false;
	}
	Saved->SetRarityStep(ACataclysmDungeonGameMode::CataclysmBossRung);
	Saved->SetHealth(SavedHealth);
	const float IntervalWithNothing = Saved->SecondsBetweenAttacks();
	FCataclysmSavedCreature Record;
	Record.RarityStep = ACataclysmDungeonGameMode::CataclysmBossRung;
	Scene.Mode->RestoreCreatureRoles(*Saved, Record);

	if (!TestTrue(TEXT("set-up: the restored Gatekeeper is the Cataclysm boss again"), Scene.Mode->CataclysmBossNow() == Saved))
	{
		return false;
	}
	TestEqual(TEXT("its health is the saved figure, and its 10 Elite contributions are not given a second time"),
			  Saved->GetStartingMaxHealth(), SavedHealth);
	TestEqual(TEXT("its 10 Timed contributions, which a save does not hold, are given again"),
			  IntervalWithNothing / Saved->SecondsBetweenAttacks(), FMath::Pow(1.02f, 10.0f), 1.0e-3f);
	TestEqual(TEXT("and so are its 8 Horde contributions' 2 creatures per call"), Saved->ContributedCreaturesPerCall, 2);
	return true;
}

// ---------------------------------------------------------------------------
// The arena's multiples by tier: five times from 2026-12-05, 1.75 and 0.053 at tier 1 from 2026-12-18, and 1.89 and
// 0.0946 at tier 2 from 2026-12-19, and 0.00807 from 2026-12-20; tiers 3 to 8 scaled from tier 2 from 2026-12-21; and
// tiers 2 to 8 from the owner's play from 2026-12-30
// ---------------------------------------------------------------------------

/**
 * EVERY ARENA BOSS HOLDS ITS TIER'S MULTIPLE OF THE HEALTH AND ATTACK DAMAGE ITS RUNG GIVES, with nothing contributed:
 * 1.75 and 0.053 at tier 1 (the owner's rulings of 2026-12-18), and since 2026-12-30, from the owner's play, 4.44 and
 * 0.05 at tier 2, 3.94 and 0.0234 at tier 3 and up to 6.7 and 0.0207 at tier 8 (1.89 and 0.00807 at tier 2 until then).
 * WAR'S WARLORD TAKES SIX TENTHS OF THE HEALTH MULTIPLE FROM TIER 2, its own `ShareOfTheArenasHealth`, because it stands
 * behind its shield and its guard; the rounds of tiers 2 and 4 below hold that, tier 1's that it takes all of it there, and that the other two take it whole. Two dungeons cover
 * all three bosses at both rungs: the first's arenas are War's at the Boss rung and the Psyker's at the Cataclysm Boss
 * rung, the second's the Psyker's at the Boss rung and Death's Gatekeeper of the graveyard at the Cataclysm Boss rung.
 * Each figure is compared with the one the design's enemy score gives the boss's archetype row on that floor, at that
 * rung and tier, read the way the population reads it, so the comparison holds whatever the score model prices. The
 * tier is set with the console variable, which wins over the game mode's own, as the enemy strength tests set it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaContributionsMultiplesByTierTest,
	"Cataclysm.ArenaContributions.EveryArenaBossHoldsItsTiersMultiplesOfItsRungsHealthAndDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaContributionsMultiplesByTierTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaContributionsTest;
	IConsoleVariable* TierVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DifficultyTier"));
	if (!TestNotNull(TEXT("set-up: the difficulty tier console variable"), TierVariable))
	{
		return false;
	}
	const int32 TierBefore = TierVariable->GetInt();
	ON_SCOPE_EXIT { TierVariable->Set(TierBefore, ECVF_SetByConsole); };

	TestEqual(TEXT("the arena's tier 1 health multiple is the ruled 1.75"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossHealthMultiplier(1), 1.75f);
	TestEqual(TEXT("the arena's tier 1 damage multiple is the ruled 0.053"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossDamageMultiplier(1), 0.053f);
	TestEqual(TEXT("the arena's tier 2 health multiple is the ruled 4.44"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossHealthMultiplier(2), 4.44f);
	TestEqual(TEXT("the arena's tier 2 damage multiple is the ruled 0.05"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossDamageMultiplier(2), 0.05f);
	TestEqual(TEXT("the arena's tier 3 health multiple is the ruled 3.94"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossHealthMultiplier(3), 3.94f);
	TestEqual(TEXT("the arena's tier 3 damage multiple is the ruled 0.0234"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossDamageMultiplier(3), 0.0234f);
	TestEqual(TEXT("the arena's tier 8 health multiple is the ruled 6.7"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossHealthMultiplier(8), 6.7f);
	TestEqual(TEXT("the arena's tier 8 damage multiple is the ruled 0.0207"),
			  ACataclysmDungeonGameMode::CataclysmArenaBossDamageMultiplier(8), 0.0207f);

	struct FArenaFloor
	{
		int32 Floor;
		int32 Rung;
		const TCHAR* Boss;
	};
	struct FDungeon
	{
		ECataclysmType LastArena;
		FArenaFloor Floors[2];
	};
	const FDungeon Dungeons[] = {
		{ECataclysmType::Demonic, {{1, ACataclysmEnemyCharacter::FirstBossRarityStep, TEXT("War")},
								   {2, ACataclysmDungeonGameMode::CataclysmBossRung, TEXT("Demonic")}}},
		{ECataclysmType::Death, {{1, ACataclysmEnemyCharacter::FirstBossRarityStep, TEXT("Demonic")},
								 {2, ACataclysmDungeonGameMode::CataclysmBossRung, TEXT("Death")}}},
	};

	int32 Checked = 0;
	bool bDeathChecked = false;
	int32 WarTiersChecked = 0;
	FString Seen;
	for (const FDungeon& Dungeon : Dungeons)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a test world was created"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FArenaPlayer Player(World);
		FArenaScene Scene;
		if (!TestTrue(TEXT("a possessed player"), Player.IsUsable())
			|| !MakeScene(*this, World, ECataclysmDungeonType::Cataclysm, Scene, Dungeon.LastArena))
		{
			return false;
		}
		Scene.Run->CataclysmContributions.Reset();

		for (const int32 Tier : {1, 2, 4})
		{
			TierVariable->Set(Tier, ECVF_SetByConsole);
			if (!TestEqual(TEXT("set-up: the tier is the one set"), ACataclysmGameMode::DifficultyTierIn(Scene.Mode), Tier))
			{
				return false;
			}
			for (const FArenaFloor& Arena : Dungeon.Floors)
			{
				if (!TestTrue(*FString::Printf(TEXT("set-up: floor %d was reached at tier %d"), Arena.Floor, Tier),
						Scene.Mode->GoToFloor(Arena.Floor)))
				{
					return false;
				}
				const ACataclysmEnemyCharacter* Boss = Scene.Mode->CataclysmBossNow();
				if (!TestNotNull(*FString::Printf(TEXT("set-up: floor %d has its arena's boss"), Arena.Floor), Boss))
				{
					return false;
				}
				TestEqual(*FString::Printf(TEXT("set-up: floor %d's boss stands at rung %d"), Arena.Floor, Arena.Rung),
						  Boss->RarityStep, Arena.Rung);
				const bool bDeath = Boss->IsA<ACataclysmGraveGatekeeperCharacter>();
				const bool bDemonic = Boss->IsA<ACataclysmPsykerCharacter>();
				const FString Expected = Arena.Boss;
				TestTrue(*FString::Printf(TEXT("set-up: floor %d's boss is %s's"), Arena.Floor, Arena.Boss),
						 Expected == TEXT("Death") ? bDeath : Expected == TEXT("Demonic") ? bDemonic : !bDeath && !bDemonic);
				bDeathChecked |= bDeath;

				FCataclysmStartingFigures Built;
				if (!TestTrue(*FString::Printf(TEXT("set-up: floor %d's score gives its boss's row figures"), Arena.Floor),
						UCataclysmEnemyStrength::StartingFiguresFor(
							UCataclysmEnemyRarity::LoadEnemyRarityTable(), UCataclysmEnemyStrength::LoadEnemyArchetypeTable(),
							Boss->ArchetypeRow, UCataclysmEnemyScore::FloorFor(Scene.Mode, Tier), Boss->RarityStep, Built)))
				{
					return false;
				}
				const bool bWar = !bDeath && !bDemonic;
				const float WarShare = bWar && Tier >= 2 ? 0.6f : 1.0f;
				const float HealthMultiple = (Tier == 1 ? 1.75f : Tier == 2 ? 4.44f : 5.5f) * WarShare;
				const float DamageMultiple = Tier == 1 ? 0.053f : Tier == 2 ? 0.05f : 0.0191f;
				WarTiersChecked += bWar ? 1 : 0;
				Seen += FString::Printf(TEXT("%s%s's boss, tier %d, rung %d: built %.1f health and %.2f damage, holds %.1f and %.2f"),
										Seen.IsEmpty() ? TEXT("") : TEXT("; "), Arena.Boss, Tier, Boss->RarityStep,
										Built.Health, Built.AttackDamage, Boss->GetStartingMaxHealth(),
										Boss->GetStartingAttackDamage());
				TestEqual(*FString::Printf(TEXT("**%s's boss at tier %d holds %.3g times the health its rung gives**"),
										   Arena.Boss, Tier, HealthMultiple),
						  Boss->GetStartingMaxHealth(), Built.Health * HealthMultiple,
						  FMath::Max(0.5f, Built.Health * HealthMultiple * 1.0e-4f));
				TestEqual(*FString::Printf(TEXT("**%s's boss at tier %d strikes for %.3g times the damage its rung gives**"),
										   Arena.Boss, Tier, DamageMultiple),
						  Boss->GetStartingAttackDamage(), Built.AttackDamage * DamageMultiple,
						  FMath::Max(0.001f, Built.AttackDamage * DamageMultiple * 1.0e-4f));
				++Checked;
			}
		}
	}
	TestTrue(TEXT("the Death boss was among those checked"), bDeathChecked);
	TestEqual(TEXT("and War's at each of the three tiers, taking six tenths of the health at tiers 2 and 4"), WarTiersChecked, 3);
	TestEqual(TEXT("four arenas checked at each of three tiers"), Checked, 12);
	AddInfo(FString::Printf(TEXT("ARENA MULTIPLES: %s"), *Seen));
	return true;
}

// ---------------------------------------------------------------------------
// The ability level, and the Death boss's Horde, 2026-12-11
// ---------------------------------------------------------------------------

namespace CataclysmArenaAbilityLevelTest
{
	/** An arena holding `Count` of `SubType`. */
	FCataclysmArenaContributions Holding(ECataclysmDungeonSubType SubType, float Count)
	{
		FCataclysmArenaContributions Held;
		Held.BySubType.Add(SubType, Count);
		return Held;
	}

	int32 LevelOf(const FCataclysmArenaContributions& Held)
	{
		return FCataclysmArenaBossStrength::For(Held, /*bTheBossCalls=*/true).AbilityLevel;
	}
}

/**
 * EVERY FIVE CONTRIBUTIONS RAISE THE BOSS ONE ABILITY LEVEL, TO FOUR AT MOST: "Every 5 contributions to one boss, of any
 * sub-type, raise it one ability level, up to 4". 4.99 are level 0 and 5 are 1; twelve thirds summed as a share is (a
 * hair under 4) and one more are 1, by the whole-number tolerance; 19.9 are 3, 20 are 4, and 40 are still 4. EVERY
 * SUB-TYPE COUNTS: one each of five sub-types are level 1, as are 5 Cow Level and 5 whose kind was not recorded.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaAbilityLevelTest,
	"Cataclysm.ArenaContributions.EveryFiveContributionsRaiseTheBossOneAbilityLevelToFourAtMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaAbilityLevelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaAbilityLevelTest;
	using ESub = ECataclysmDungeonSubType;

	TestEqual(TEXT("**4.99 are level 0**"), LevelOf(Holding(ESub::Elite, 4.99f)), 0);
	TestEqual(TEXT("**5 are level 1**"), LevelOf(Holding(ESub::Elite, 5.0f)), 1);
	float Thirds = 0.0f;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Thirds += 1.0f / 3.0f;
	}
	FCataclysmArenaContributions Shared = Holding(ESub::None, Thirds);
	Shared.BySubType.Add(ESub::Elite, 1.0f);
	TestEqual(TEXT("**twelve thirds and one more are level 1, by the tolerance**"), LevelOf(Shared), 1);
	TestEqual(TEXT("**19.9 are level 3**"), LevelOf(Holding(ESub::Elite, 19.9f)), 3);
	TestEqual(TEXT("**20 are level 4**"), LevelOf(Holding(ESub::Elite, 20.0f)), 4);
	TestEqual(TEXT("**40 are still 4**"), LevelOf(Holding(ESub::Elite, 40.0f)), 4);
	TestEqual(TEXT("**and nothing is level 0**"), LevelOf(FCataclysmArenaContributions()), 0);

	FCataclysmArenaContributions Mixed;
	for (const ESub SubType : {ESub::Elite, ESub::Sacrificial, ESub::Timed, ESub::Siege, ESub::Horde})
	{
		Mixed.BySubType.Add(SubType, 1.0f);
	}
	TestEqual(TEXT("**one each of five sub-types are level 1**"), LevelOf(Mixed), 1);
	TestEqual(TEXT("**5 Cow Level are level 1**"), LevelOf(Holding(ESub::CowLevel, 5.0f)), 1);
	TestEqual(TEXT("**5 whose kind was not recorded are level 1**"), LevelOf(Holding(ESub::None, 5.0f)), 1);
	TestEqual(TEXT("**5 Volatile are level 1**"), LevelOf(Holding(ESub::Volatile, 5.0f)), 1);
	return true;
}

/**
 * HORDE CONTRIBUTIONS GIVE THE DEATH BOSS NO HEALTH AND COUNT AS ITS CALLS. 8 Horde to a boss that calls are 2 more
 * creatures per call and health x1.0. THE DEATH BOSS COUNTS AS CALLING because its Call the Damned, a Summon, is kept in
 * its list at a phase never reached, so that every other ability keeps the Gatekeeper's place: what its Horde gives is
 * read as headstones and Risen (`ACataclysmDungeonGameMode::StepTheHeadstones`). If that ability were taken out of its
 * list, its Horde would turn to health, and this test says so first. THE CONTROL: the Psyker calls nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmArenaDeathHordeTest,
	"Cataclysm.ArenaContributions.HordeContributionsGiveTheDeathBossNoHealthAndCountAsItsCalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmArenaDeathHordeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmArenaAbilityLevelTest;
	using Grave_t = ACataclysmGraveGatekeeperCharacter;

	const FCataclysmArenaBossStrength Calling =
		FCataclysmArenaBossStrength::For(Holding(ECataclysmDungeonSubType::Horde, 8.0f), /*bTheBossCalls=*/true);
	TestEqual(TEXT("**8 Horde to a boss that calls are 2 more per call**"), Calling.ExtraCreaturesPerCall, 2);
	TestEqual(TEXT("**and no health**"), Calling.HealthMultiplier, 1.0f);

	const TSubclassOf<ACataclysmEnemyCharacter> DeathClass = ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::Death);
	const ACataclysmEnemyCharacter* Death = DeathClass ? DeathClass->GetDefaultObject<ACataclysmEnemyCharacter>() : nullptr;
	if (!TestNotNull(TEXT("set-up: Death's arena places a boss"), Death)
		|| !TestTrue(TEXT("set-up: the Gatekeeper of the graveyard"), Death->IsA<Grave_t>()))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Kit = Death->EnemyAbilities();
	TestTrue(TEXT("**its Call the Damned is kept in its list, a Summon, at a phase never reached**"),
			 Kit.IsValidIndex(Grave_t::CallTheDamnedAbility)
				 && Kit[Grave_t::CallTheDamnedAbility].Shape == ECataclysmSkillShape::Summon
				 && Kit[Grave_t::CallTheDamnedAbility].Phase == Grave_t::PhaseNeverReached);
	TestTrue(TEXT("**so the Death boss counts as calling**"), FCataclysmArenaBossStrength::Calls(Kit));

	const TSubclassOf<ACataclysmEnemyCharacter> DemonicClass =
		ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::Demonic);
	const ACataclysmEnemyCharacter* Psyker = DemonicClass ? DemonicClass->GetDefaultObject<ACataclysmEnemyCharacter>() : nullptr;
	TestTrue(TEXT("**CONTROL: the Psyker calls nothing**"),
			 Psyker != nullptr && !FCataclysmArenaBossStrength::Calls(Psyker->EnemyAbilities()));
	return true;
}

#undef CATACLYSM_ARENA_BEFORE_AND_AFTER

#endif // WITH_AUTOMATION_TESTS
