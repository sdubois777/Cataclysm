// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmAbominationCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DayClock/CataclysmDayClock.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmAbominationSeen.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Death's quest: Abomination lairs. Issue #51 slice B5.
 *
 * THE DESIGN, Dead Rising: "Cursed Abominations spawn as cities fall, growing stronger with each subsequent loss.
 * Players must defeat Abominations in their quest dungeon lairs to collect 5 Seeds of Undeath ... Each fallen city adds
 * a more powerful Abomination." Accepted by the owner on 2026-11-24; L1 to L9 ruled by the coordinating session on
 * 2026-11-25.
 *
 * THE STEP IS `UCataclysmSurgeScheduler::AbominationStep`, sized by the simulation slice A2. Every strength check here is
 * written as the step to a power, so it holds at any step; at a step of 1 the strength checks cannot tell a scaled boss
 * from an unscaled one, which the decisions entry says.
 *
 * EVERY RULE HAS A CONTROL. The model's half is `sim/tests/test_an_abomination_lair.py`, and
 * `tools/tests/test_abomination_lairs_port.py` holds the two to the same rules.
 */
namespace CataclysmAbominationLairsTest
{
	/** A run begun on `Seed` facing `Facing`, a day passed, its board and timers cleared. */
	UCataclysmEmpireRun* MakeEmptyRun(ECataclysmType Facing, int32 Seed = 1)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		Run->ActiveCataclysms = { Facing };
		return Run;
	}

	/** A dungeon put down by hand on `City`, with its timer. */
	void Place(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type, ECataclysmType Sender,
			   const FCataclysmCity& City, float ResolveDays = 10000.0f)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = City.CityId;
		Dungeon.CityTier = City.Tier;
		Dungeon.Floors = 4;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	/** Fells `CityId` tomorrow with an ordinary dungeon `Sender` sent; the day's report. */
	FCataclysmDayReport FellTomorrow(UCataclysmEmpireRun& Run, int32 CityId, ECataclysmType Sender, int32 DungeonId)
	{
		FCataclysmCity* City = Run.Map->FindMutable(CityId);
		City->Defence = 1.0f;
		Place(Run, DungeonId, ECataclysmDungeonType::Basic, Sender, *City, 1.0f);
		Run.Dungeons.Last().DefenceDamage = 1000000.0f;
		return Run.AdvanceDay();
	}

	/** An ordinary dungeon that never runs out, on the Pillar, so no empty-board wave lands. */
	void HoldTheBoard(UCataclysmEmpireRun& Run)
	{
		Place(Run, 9999, ECataclysmDungeonType::Basic, ECataclysmType::None, *Run.Map->Find(Run.Map->PillarId));
	}

	/** An exposed city that is not the Pillar and has an exposed neighbour, or INDEX_NONE. */
	int32 AFrontCity(const UCataclysmEmpireRun& Run)
	{
		for (const int32 CityId : Run.Map->ExposedCities())
		{
			const FCataclysmCity* City = Run.Map->Find(CityId);
			for (const int32 Next : UCataclysmSurgeScheduler::AdjacentCities(*City))
			{
				if (Next != Run.Map->PillarId && Run.Map->IsExposed(Next))
				{
					return CityId;
				}
			}
		}
		return INDEX_NONE;
	}

	/** The lairs on the map. */
	TArray<const FCataclysmDungeon*> Lairs(const UCataclysmEmpireRun& Run)
	{
		TArray<const FCataclysmDungeon*> Found;
		for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
		{
			if (Dungeon.IsALair())
			{
				Found.Add(&Dungeon);
			}
		}
		return Found;
	}

	/** A player possessed by a controller, as the dungeon game mode finds one. */
	struct FLairPlayer
	{
		explicit FLairPlayer(UWorld* World)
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

	/**
	 * Enters a dungeon of `Floors` floors of this kind and sender, Horde, carrying no modifiers, counting `Fallen` cities,
	 * with only its boss on a floor, and walks to its last wave, `HordeWaves`, two for each floor. Answers that wave's boss, or null: The Cursed
	 * Abomination of a lair (2027-01-01), and the Abyssal Warden where Demonic sent it (2026-12-23).
	 */
	ACataclysmEnemyCharacter* TheLastWavesBoss(FAutomationTestBase& Test, UWorld* World, ECataclysmType Sender,
													  int32 Fallen, ACataclysmDungeonGameMode*& OutMode, int32 Killed = 0,
													  int32 Floors = 2)
	{
		OutMode = World->SpawnActor<ACataclysmDungeonGameMode>();
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		if (!OutMode || !Run)
		{
			return nullptr;
		}
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(1);
		Run->AdvanceDay();
		OutMode->SetEmpireRunForTests(Run);
		OutMode->EnemyScale = 0.0f; // The boss and nothing else on a floor.
		int32 Chosen = INDEX_NONE;
		for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
		{
			Chosen = Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel ? Index : INDEX_NONE;
		}
		if (!Test.TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
		{
			return nullptr;
		}
		FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
		Dungeon.Floors = Floors;
		Dungeon.Type = ECataclysmDungeonType::Quest;
		Dungeon.Cataclysm = Sender;
		Dungeon.SubType = ECataclysmDungeonSubType::Horde;
		Dungeon.CitiesFallenBefore = Fallen;
		Run->QuestObjectivesByCataclysm.FindOrAdd(ECataclysmType::Death) = Killed;
		Dungeon.Modifiers.Reset();
		Dungeon.ModifierScore = 0.0f;
		if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), OutMode->EnterEmpireDungeon(Dungeon.DungeonId))
			|| !Test.TestEqual(TEXT("set-up: it has two waves for each floor"), OutMode->ChooseTotalFloors(),
							   UCataclysmSurgeScheduler::HordeWavesAFloor * Floors)
			|| !Test.TestTrue(TEXT("set-up: the last wave was reached"), OutMode->GoToFloor(OutMode->ChooseTotalFloors())))
		{
			return nullptr;
		}
		for (ACataclysmEnemyCharacter* Enemy : OutMode->FloorEnemies)
		{
			if (IsValid(Enemy) && ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Enemy) && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				return Enemy;
			}
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// What a lair is, and its count
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsWhatTest,
	"Cataclysm.AbominationLairs.ALairIsAQuestDungeonDeathSentAndItsBossGrowsByTheStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsWhatTest::RunTest(const FString& Parameters)
{
	FCataclysmDungeon Dungeon;
	Dungeon.Type = ECataclysmDungeonType::Quest;
	Dungeon.Cataclysm = ECataclysmType::Death;
	Dungeon.CitiesFallenBefore = 3;
	TestTrue(TEXT("a Quest dungeon Death sent is a lair"), Dungeon.IsALair());
	TestEqual(TEXT("its boss grows by the step to the power of three"), Dungeon.AbominationMultiplier(0),
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f), 1e-5f);
	TestEqual(TEXT("and on top of that by the other step for each of two killed"), Dungeon.AbominationMultiplier(2),
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f)
				  * FMath::Pow(UCataclysmSurgeScheduler::AbominationStepPerKill, 2.0f), 1e-5f);
	Dungeon.Cataclysm = ECataclysmType::War;
	TestFalse(TEXT("CONTROL: War's is not"), Dungeon.IsALair());
	TestEqual(TEXT("CONTROL: and its multiplier is one, whatever was killed"), Dungeon.AbominationMultiplier(2), 1.0f);
	Dungeon.Cataclysm = ECataclysmType::Death;
	Dungeon.Type = ECataclysmDungeonType::Basic;
	TestFalse(TEXT("CONTROL: nor an ordinary dungeon Death sent"), Dungeon.IsALair());
	TestEqual(TEXT("Death's Quest dungeons are Hordes"),
			  static_cast<int32>(UCataclysmSurgeScheduler::QuestSubTypeFor(ECataclysmType::Death)),
			  static_cast<int32>(ECataclysmDungeonSubType::Horde));
	return true;
}

/**
 * A surge's lair counts the cities fallen as it lands. Two cities felled by hand; a wave Death sends counts two on
 * every lair. CONTROL: a wave War sends counts nought on its Quest dungeons. Over 200 seeds, since Quest dungeons are
 * 12 in 100. Prints "SURGE LAIRS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsSurgeCountTest,
	"Cataclysm.AbominationLairs.ASurgesLairCountsTheCitiesFallenAsItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsSurgeCountTest::RunTest(const FString& Parameters)
{
	UCataclysmSurgeScheduler* Scheduler = NewObject<UCataclysmSurgeScheduler>();
	UCataclysmEmpireMap* Map = NewObject<UCataclysmEmpireMap>();
	Map->Build();
	const TArray<int32> Exposed = Map->ExposedCities();
	if (!TestTrue(TEXT("set-up: three exposed cities"), Exposed.Num() >= 3))
	{
		return false;
	}
	Map->Fall(Exposed[0]);
	Map->Fall(Exposed[1]);
	if (!TestEqual(TEXT("set-up: two fallen"), Map->FallenCityCount(), 2))
	{
		return false;
	}
	int32 Lairs = 0;
	int32 WrongCount = 0;
	int32 WarQuests = 0;
	int32 WarCounted = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		FRandomStream Death(Seed);
		FRandomStream War(Seed);
		for (const FCataclysmDungeon& Made : Scheduler->RollWave(*Map, 1, 0, Death, {}, {},
																 []() { return ECataclysmType::Death; }))
		{
			if (Made.IsALair())
			{
				++Lairs;
				WrongCount += Made.CitiesFallenBefore == 2 ? 0 : 1;
			}
		}
		for (const FCataclysmDungeon& Made : Scheduler->RollWave(*Map, 1, 0, War, {}, {},
																 []() { return ECataclysmType::War; }))
		{
			if (Made.Type == ECataclysmDungeonType::Quest)
			{
				++WarQuests;
				WarCounted += Made.CitiesFallenBefore;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("SURGE LAIRS: %d lairs, %d with a count other than 2; %d War Quest dungeons counting %d"),
							Lairs, WrongCount, WarQuests, WarCounted));
	TestTrue(TEXT("set-up: lairs were made"), Lairs > 0 && WarQuests > 0);
	TestEqual(TEXT("every lair counts the two fallen"), WrongCount, 0);
	TestEqual(TEXT("CONTROL: War's Quest dungeons count nothing"), WarCounted, 0);
	return true;
}

// ---------------------------------------------------------------------------
// A fall while Death is active adds a lair
// ---------------------------------------------------------------------------

/**
 * A city's fall while Death is active makes one lair on a neighbour, counting the fall (L1). CONTROL: the same fall
 * with Death not active makes none. Prints "FALL LAIR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsFallTest,
	"Cataclysm.AbominationLairs.AFallWhileDeathIsActiveMakesALairThatCountsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsFallTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	UCataclysmEmpireRun* Control = MakeEmptyRun(ECataclysmType::War);
	HoldTheBoard(*Run);
	HoldTheBoard(*Control);
	const int32 Front = AFrontCity(*Run);
	if (!TestTrue(TEXT("set-up: a front city"), Front != INDEX_NONE))
	{
		return false;
	}
	const FCataclysmDayReport Report = FellTomorrow(*Run, Front, ECataclysmType::Demonic, 9001);
	const FCataclysmDayReport ControlReport = FellTomorrow(*Control, Front, ECataclysmType::Demonic, 9001);
	// THE FALL'S OWN LAIR, BY ITS NUMBER. It is not the only one on the map: the fall also brings a wave, and since
	// 2026-12-30 every wave holds a Quest dungeon that counts, which is a lair when Death sent it.
	const FCataclysmDungeon* Made = Report.LairOnAFall.Num() == 1 ? Run->FindDungeon(Report.LairOnAFall[0]) : nullptr;
	AddInfo(FString::Printf(TEXT("FALL LAIR: fell %s, %d lairs made on the fall, %d on the map; CONTROL %d"),
							Report.Fallen.Contains(Front) ? TEXT("yes") : TEXT("NO"), Report.LairOnAFall.Num(),
							Lairs(*Run).Num(), ControlReport.LairOnAFall.Num()));
	if (!TestTrue(TEXT("set-up: both fell"), Report.Fallen.Contains(Front) && ControlReport.Fallen.Contains(Front)))
	{
		return false;
	}
	TestEqual(TEXT("one lair made on the fall"), Report.LairOnAFall.Num(), 1);
	if (TestNotNull(TEXT("and it stands on the map"), Made))
	{
		TestTrue(TEXT("a lair"), Made->IsALair());
		TestTrue(TEXT("on a neighbour of the fallen city"),
				 UCataclysmSurgeScheduler::AdjacentCities(*Run->Map->Find(Front)).Contains(Made->CityId));
		TestEqual(TEXT("counting the fall that made it"), Made->CitiesFallenBefore, Run->Map->FallenCityCount());
		TestTrue(TEXT("at least one"), Made->CitiesFallenBefore >= 1);
		TestEqual(TEXT("a Horde"), static_cast<int32>(Made->SubType), static_cast<int32>(ECataclysmDungeonSubType::Horde));
		TestTrue(TEXT("listed among the day's new dungeons"), Report.Spawned.Contains(Made->DungeonId));
	}
	TestEqual(TEXT("CONTROL: with Death not active, none"), ControlReport.LairOnAFall.Num(), 0);
	TestEqual(TEXT("CONTROL: and no lair on its map"), Lairs(*Control).Num(), 0);
	return true;
}

/** Every fall makes one, with no cap (L2): two falls on two days, two lairs, counting one and two. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsNoCapTest,
	"Cataclysm.AbominationLairs.EveryFallMakesOneWithNoCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsNoCapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	HoldTheBoard(*Run);
	TArray<int32> Counts;
	TArray<int32> FallLairs;
	TArray<int32> SurgeLairs;
	for (int32 Fall = 0; Fall < 2; ++Fall)
	{
		const int32 Front = AFrontCity(*Run);
		if (!TestTrue(TEXT("set-up: a front city"), Front != INDEX_NONE))
		{
			return false;
		}
		const FCataclysmDayReport Report = FellTomorrow(*Run, Front, ECataclysmType::Demonic, 9001 + Fall);
		if (!TestEqual(TEXT("one lair made on each fall"), Report.LairOnAFall.Num(), 1))
		{
			return false;
		}
		FallLairs.Add(Report.LairOnAFall[0]);
		Counts.Add(Run->FindDungeon(Report.LairOnAFall[0])->CitiesFallenBefore);
		// A SURGE THAT DAY LANDS A LAIR OF ITS OWN while Death is active: Death's Quest dungeon is a lair. Window
		// b4-w1 counted three lairs after two falls; this says where any lair beyond the falls' came from.
		for (const int32 Spawned : Report.Spawned)
		{
			const FCataclysmDungeon* Dungeon = Run->FindDungeon(Spawned);
			if (Dungeon != nullptr && Dungeon->IsALair() && !Report.LairOnAFall.Contains(Spawned))
			{
				SurgeLairs.Add(Spawned);
			}
		}
	}
	AddInfo(FString::Printf(TEXT("LAIRS: %d on the map, %d from the falls, %d a surge landed"), Lairs(*Run).Num(),
							FallLairs.Num(), SurgeLairs.Num()));
	int32 FallLairsStanding = 0;
	for (const int32 Id : FallLairs)
	{
		const FCataclysmDungeon* Dungeon = Run->FindDungeon(Id);
		FallLairsStanding += Dungeon != nullptr && Dungeon->IsALair() ? 1 : 0;
	}
	TestEqual(TEXT("two lairs, one from each fall, both on the map"), FallLairsStanding, 2);
	TestNotEqual(TEXT("and they are two lairs, not one counted twice"), FallLairs[0], FallLairs[1]);
	TestEqual(TEXT("every other lair on the map is one a surge landed"), Lairs(*Run).Num(), 2 + SurgeLairs.Num());
	TestEqual(TEXT("the second counts one more than the first"), Counts[1], Counts[0] + 1);
	return true;
}

// ---------------------------------------------------------------------------
// The Cursed Abomination
// ---------------------------------------------------------------------------

/**
 * A lair's last wave holds its Cursed Abomination, in its own class since 2027-01-01: flagged, at the Boss rung (L3), named
 * "Cursed Abomination" under its bar (L5), its gear's step the lair's multiplier, 5% larger and a bell on it for each city. CONTROL: the same Horde Quest dungeon Demonic sent has a
 * Gatekeeper that is not flagged, not so named and without the lair's gear step. SENT BY DEMONIC, NOT WAR, since War
 * creature squads slice S2 (2026-12-12): a War floor's boss is the Champion, a Centurion, and no Gatekeeper. Since issue #3047 (2026-12-02) it stands
 * at the Boss rung too, as every floor's boss does, so the control asserts no rung. Prints "CURSED ABOMINATION".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsBossTest,
	"Cataclysm.AbominationLairs.ALairsLastWaveHoldsTheCursedAbominationAtTheBossRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsBossTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	if (!TestTrue(TEXT("a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmEnemyCharacter* Boss = TheLastWavesBoss(*this, World, ECataclysmType::Death, 3, Mode);
	ACataclysmDungeonGameMode* ControlMode = nullptr;
	ACataclysmEnemyCharacter* ControlBoss = TheLastWavesBoss(*this, World, ECataclysmType::Demonic, 3, ControlMode);
	if (!TestNotNull(TEXT("the lair's last wave holds its boss"), Boss)
		|| !TestNotNull(TEXT("and so does the control's"), ControlBoss))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CURSED ABOMINATION: flag %s, rung %d, text '%s', gear %.3f; CONTROL flag %s"),
							Boss->bIsTheCursedAbomination ? TEXT("yes") : TEXT("no"), Boss->RarityStep,
							*UCataclysmCombatOverlay::CursedAbominationTextFor(Boss), Boss->AbominationGearMore,
							ControlBoss->bIsTheCursedAbomination ? TEXT("YES") : TEXT("no")));
	TestTrue(TEXT("the walk is a lair"), Mode->IsALair());
	TestTrue(TEXT("its boss is the Cursed Abomination"), Boss->bIsTheCursedAbomination);
	const ACataclysmAbominationCharacter* Body = Cast<ACataclysmAbominationCharacter>(Boss);
	if (TestNotNull(TEXT("**in its own class**"), Body))
	{
		TestEqual(TEXT("**5% larger for each of the three cities**"), Body->GetItsSize(), 1.15f, 1e-4f);
		TestEqual(TEXT("**and a bell on it for each**"), Body->BellsHanging(), 3);
		TestTrue(TEXT("**it comes up out of a heap with its wave**"),
				 Body->LastMove() == &ACataclysmAbominationCharacter::Moves::HeapGetsUp && Body->IsChannellingItsOwnAttack());
	}
	TestEqual(TEXT("at the Boss rung"), Boss->RarityStep, ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestEqual(TEXT("named under its bar"), UCataclysmCombatOverlay::CursedAbominationTextFor(Boss),
			  FString(TEXT("Cursed Abomination")));
	TestEqual(TEXT("its gear's step is the lair's"), Boss->AbominationGearMore,
			  FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 3.0f), 1e-5f);
	TestFalse(TEXT("CONTROL: Demonic's Horde is no lair"), ControlMode->IsALair());
	TestFalse(TEXT("CONTROL: its boss is no Abomination"),
			  ControlBoss->bIsTheCursedAbomination || ControlBoss->IsA<ACataclysmAbominationCharacter>());
	TestEqual(TEXT("CONTROL: nor named one"), UCataclysmCombatOverlay::CursedAbominationTextFor(ControlBoss), FString());
	TestEqual(TEXT("CONTROL: and its gear is not stepped"), ControlBoss->AbominationGearMore, 1.0f);
	return true;
}

/**
 * The Cursed Abomination's health and damage are the step to the power of the lair's count times those of the same
 * boss counting nought. Prints "ABOMINATION STRENGTH". AT A STEP OF 1 THE TWO ARE EQUAL and this cannot tell a scaled
 * boss from an unscaled one; the decisions entry says so.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsStrengthTest,
	"Cataclysm.AbominationLairs.TheCursedAbominationGrowsByTheStepForEachFallenCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsStrengthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmDungeonGameMode* BaseMode = nullptr;
	ACataclysmEnemyCharacter* Grown = TheLastWavesBoss(*this, World, ECataclysmType::Death, 4, Mode);
	if (!TestNotNull(TEXT("the grown lair's boss"), Grown))
	{
		return false;
	}
	const float Step4 = FMath::Pow(UCataclysmSurgeScheduler::AbominationStep, 4.0f);
	// READ AS THE FLOOR LEAVES IT, BEFORE A SECOND GAME MODE IS MADE IN THIS WORLD: `GoToFloor` populates the floor and
	// then applies its rules, and until window b4-w1 that reset the Abomination's damage (it was on the placed key).
	const float GrownDamage = Grown->GetAbominationDamageMultiplier();
	ACataclysmEnemyCharacter* Base = TheLastWavesBoss(*this, World, ECataclysmType::Death, 0, BaseMode);
	if (!TestNotNull(TEXT("and the base lair's"), Base))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("ABOMINATION STRENGTH: step %.3f, x%.3f; health %.1f against %.1f; damage x%.3f"),
							UCataclysmSurgeScheduler::AbominationStep, Step4, Grown->GetStartingMaxHealth(),
							Base->GetStartingMaxHealth(), GrownDamage));
	TestEqual(TEXT("its health is the step to the fourth times the base boss's"), Grown->GetStartingMaxHealth(),
			  Base->GetStartingMaxHealth() * Step4, Base->GetStartingMaxHealth() * 1e-4f);
	TestEqual(TEXT("its damage multiplier is the same, once its floor's rules have been applied"), GrownDamage, Step4,
			  1e-4f);
	TestEqual(TEXT("and still is after another floor in the world applied its rules"),
			  Grown->GetAbominationDamageMultiplier(), Step4, 1e-4f);
	TestEqual(TEXT("CONTROL: the base boss's damage multiplier is one"), Base->GetAbominationDamageMultiplier(), 1.0f);
	return true;
}

/**
 * THE OWNER, 2026-12-24: "for each one you kill the next gets stronger." With two killed in this run the Abomination of a lair
 * that counts one city has 1.1 to the third times the health of one with neither, and its damage and gear as much. CONTROL:
 * a Demonic Horde's boss, with the same two killed, is not multiplied. Prints "ABOMINATION AFTER KILLS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsKillsStrengthTest,
	"Cataclysm.AbominationLairs.TheCursedAbominationGrowsWithEachOneKilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsKillsStrengthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* Mode = nullptr;
	ACataclysmDungeonGameMode* BaseMode = nullptr;
	ACataclysmDungeonGameMode* ControlMode = nullptr;
	ACataclysmEnemyCharacter* const Grown = TheLastWavesBoss(*this, World, ECataclysmType::Death, 1, Mode, /*Killed=*/2);
	ACataclysmEnemyCharacter* const Base = TheLastWavesBoss(*this, World, ECataclysmType::Death, 0, BaseMode);
	ACataclysmEnemyCharacter* const Control = TheLastWavesBoss(*this, World, ECataclysmType::Demonic, 1, ControlMode, /*Killed=*/2);
	if (!TestNotNull(TEXT("the grown lair's boss"), Grown) || !TestNotNull(TEXT("the base lair's"), Base)
		|| !TestNotNull(TEXT("and the control's"), Control))
	{
		return false;
	}
	const float Expected = UCataclysmSurgeScheduler::AbominationStep
		* FMath::Pow(UCataclysmSurgeScheduler::AbominationStepPerKill, 2.0f);
	AddInfo(FString::Printf(TEXT("ABOMINATION AFTER KILLS: x%.3f; health %.1f against %.1f; damage x%.3f; gear x%.3f"), Expected,
							Grown->GetStartingMaxHealth(), Base->GetStartingMaxHealth(), Grown->GetAbominationDamageMultiplier(),
							Grown->AbominationGearMore));
	TestTrue(TEXT("two kills and a city make it stronger than a city alone"), Expected > UCataclysmSurgeScheduler::AbominationStep);
	TestEqual(TEXT("its health"), Grown->GetStartingMaxHealth(), Base->GetStartingMaxHealth() * Expected,
			  Base->GetStartingMaxHealth() * 1e-4f);
	TestEqual(TEXT("its damage"), Grown->GetAbominationDamageMultiplier(), Expected, 1e-4f);
	TestEqual(TEXT("its gear"), Grown->AbominationGearMore, Expected, 1e-4f);
	TestEqual(TEXT("CONTROL: another Cataclysm's boss does not grow"), Control->GetAbominationDamageMultiplier(), 1.0f);
	TestEqual(TEXT("CONTROL: nor its gear"), Control->AbominationGearMore, 1.0f);
	return true;
}

/**
 * A LAIR OF ONE FLOOR, THE LEAST THERE CAN BE, IS TWO WAVES SINCE 2027-01-01, AND THE CURSED ABOMINATION WALKS IN WITH THE LAST
 * OF THEM. The owner, 2026-12-27: "If you reduce the number of floors in a dungeon to 1, they stop spawning bosses. Even the
 * abomination quests." Nothing takes floors any more; the rule that the last wave holds the boss is the same at every depth.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsOneFloorTest,
	"Cataclysm.AbominationLairs.ALairOfOneFloorHasTheCursedAbominationInItsLastWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsOneFloorTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FLairPlayer Player(World);
	ACataclysmDungeonGameMode* TwoMode = nullptr;
	const ACataclysmEnemyCharacter* const OfTwo = TheLastWavesBoss(*this, World, ECataclysmType::Death, 0, TwoMode);
	ACataclysmDungeonGameMode* Mode = nullptr;
	const ACataclysmEnemyCharacter* const OfOne =
		TheLastWavesBoss(*this, World, ECataclysmType::Death, 0, Mode, /*Killed=*/0, /*Floors=*/1);
	if (!TestNotNull(TEXT("CONTROL: a lair of two floors has its boss in its last wave"), OfTwo)
		|| !TestNotNull(TEXT("**a lair of one floor has its boss**"), OfOne))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it is one floor deep, which is two waves"), Mode->ChooseTotalFloors(),
			  UCataclysmSurgeScheduler::HordeWavesAFloor);
	TestEqual(TEXT("set-up: both of them one floor of the map"), Mode->FloorsDown(Mode->ChooseTotalFloors()), 1);
	TestTrue(TEXT("set-up: and its boss's floor is a wave"), Mode->FloorBrief.bWaveWalksIn);
	TestTrue(TEXT("and it is the same boss, the Cursed Abomination"), OfOne->GetClass() == OfTwo->GetClass());
	return true;
}

/**
 * A lair cleared makes the lair that stands already stronger at once, and the map and the city screen say why. CONTROLS: a
 * cleared Quest dungeon of War's and an ordinary dungeon of Death's change nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsKillCountsTest,
	"Cataclysm.AbominationLairs.AClearedLairMakesTheOneStandingStrongerAndBothScreensSayWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsKillCountsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 821, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().CitiesFallenBefore = 3;
	Place(*Run, 822, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Place(*Run, 823, ECataclysmDungeonType::Quest, ECataclysmType::War, City);
	Place(*Run, 824, ECataclysmDungeonType::Basic, ECataclysmType::Death, City);
	const float Before = Run->AbominationMultiplierFor(821);
	const auto OnTheMap = [Run] { return UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 821); };
	const FString MapBefore = OnTheMap();
	TestTrue(TEXT("before any kill the map names the cities alone"), MapBefore.EndsWith(TEXT("1.33 times as strong (3 cities lost)")));
	TestTrue(TEXT("set-up: two others were cleared"), Run->ClearDungeon(823) && Run->ClearDungeon(824));
	TestEqual(TEXT("CONTROL: neither counts as an Abomination killed"), Run->AbominationsKilled(), 0);
	TestEqual(TEXT("CONTROL: nor makes one stronger"), Run->AbominationMultiplierFor(821), Before);

	TestTrue(TEXT("set-up: the other lair was cleared"), Run->ClearDungeon(822));
	TestEqual(TEXT("one Abomination has been killed"), Run->AbominationsKilled(), 1);
	TestEqual(TEXT("the lair standing already is stronger by the step"), Run->AbominationMultiplierFor(821),
			  Before * UCataclysmSurgeScheduler::AbominationStepPerKill, 1e-5f);
	const TCHAR* const Says = TEXT("its Abomination 1.46 times as strong (3 cities lost, 1 Abomination killed)");
	const TArray<FString> OnTheCity = UCataclysmCityScreenLayout::DungeonLinesFor(Run, City.CityId);
	AddInfo(FString::Printf(TEXT("AFTER A KILL: '%s' | '%s'"), *OnTheMap(), OnTheCity.IsEmpty() ? TEXT("") : *OnTheCity[0]));
	TestTrue(TEXT("the map says so and why"), OnTheMap().EndsWith(Says));
	TestTrue(TEXT("and so does the city screen"), OnTheCity.Num() == 1 && OnTheCity[0].Contains(Says));
	return true;
}

// ---------------------------------------------------------------------------
// The map and the save
// ---------------------------------------------------------------------------

/** The capital map names a lair and how strong its Abomination is. CONTROL: War's Quest dungeon reads as before. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsMapTest,
	"Cataclysm.AbominationLairs.TheMapNamesALairAndItsAbominationsStrength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsMapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 801, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().SubType = ECataclysmDungeonSubType::Horde;
	Run->Dungeons.Last().CitiesFallenBefore = 2;
	Place(*Run, 802, ECataclysmDungeonType::Quest, ECataclysmType::War, City);
	Run->Dungeons.Last().SubType = ECataclysmDungeonSubType::Siege;
	const FString Lair = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 801);
	const FString War = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, 802);
	AddInfo(FString::Printf(TEXT("MAP: '%s' | '%s'"), *Lair, *War));
	TestTrue(TEXT("a lair is named as one"), Lair.StartsWith(TEXT("Abomination lair of 4 floors")));
	TestTrue(TEXT("with its Abomination's strength"), Lair.Contains(TEXT("its Abomination ")));
	TestFalse(TEXT("CONTROL: War's Quest dungeon is no lair"), War.Contains(TEXT("Abomination")));
	return true;
}

/** A gathered run record carries a lair's count, and a load reads it. CONTROL: a dungeon that is no lair, nought. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationLairsSaveTest,
	"Cataclysm.AbominationLairs.AGatheredRunRecordCarriesTheCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationLairsSaveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmAbominationLairsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(ECataclysmType::Death);
	const FCataclysmCity& City = *Run->Map->Find(Run->Map->ExposedCities()[0]);
	Place(*Run, 811, ECataclysmDungeonType::Quest, ECataclysmType::Death, City);
	Run->Dungeons.Last().CitiesFallenBefore = 5;
	Place(*Run, 812, ECataclysmDungeonType::Basic, ECataclysmType::Death, City);

	UCataclysmRunSave* Record = NewObject<UCataclysmRunSave>();
	FString Why;
	if (!TestTrue(TEXT("the dungeons are gathered"), FCataclysmSaveGather::DungeonsFrom(*Run, *Record, Why)))
	{
		AddError(Why);
		return false;
	}
	Record->SchemaVersion = UCataclysmRunSave::SchemaVersionNow;
	FString Text;
	FString Error;
	if (!TestTrue(TEXT("it is written"), FCataclysmSaveStorage::ToJson(Record, Text, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("and read back"), Read))
	{
		AddError(Message);
		return false;
	}
	const FCataclysmDungeon* Lair = Read->Dungeons.FindByPredicate(
		[](const FCataclysmDungeon& Dungeon) { return Dungeon.DungeonId == 811; });
	const FCataclysmDungeon* Other = Read->Dungeons.FindByPredicate(
		[](const FCataclysmDungeon& Dungeon) { return Dungeon.DungeonId == 812; });
	if (!TestNotNull(TEXT("the lair is read"), Lair) || !TestNotNull(TEXT("and the other"), Other))
	{
		return false;
	}
	TestEqual(TEXT("its count is carried"), Lair->CitiesFallenBefore, 5);
	TestEqual(TEXT("CONTROL: a dungeon that is no lair, nought"), Other->CitiesFallenBefore, 0);
	return true;
}

// ---------------------------------------------------------------------------
// The Cursed Abomination's own fight, 2027-01-01. Its form in the graveyard is tested in CataclysmBossFloorTests.cpp.
// ---------------------------------------------------------------------------

namespace CataclysmAbominationFightTest
{
	using namespace CataclysmAbominationLairsTest;
	using FBody = ACataclysmAbominationCharacter;
	using FMoves = FCataclysmAbominationMoves;
	using Vital = UCataclysmVitalAttributeSet;

	constexpr float Whole = 1000000.0f;

	float HealthOf(const ACataclysmCharacterBase* One)
	{
		return One->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
	}

	void HoldAt(ACataclysmCharacterBase* One, float Share)
	{
		One->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Whole);
		One->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), Whole * Share);
	}

	void PutAt(AActor* One, const FVector& Where)
	{
		One->SetActorLocation(FVector(Where.X, Where.Y, One->GetActorLocation().Z));
	}

	/** The world's clock moves on and the boss takes one step. */
	void Later(UWorld* World, FBody* Boss, float Seconds)
	{
		World->TimeSeconds += Seconds;
		Boss->Tick(Seconds);
	}

	/** A lair's last floor with its boss, which has got up from its heap and fights a player nothing kills. */
	struct FLairFight
	{
		explicit FLairFight(FAutomationTestBase& Test, int32 Fallen = 0)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!Test.TestNotNull(TEXT("set-up: a world"), World))
			{
				return;
			}
			Player = MakeUnique<FLairPlayer>(World);
			if (!Test.TestTrue(TEXT("set-up: a player"), Player->IsUsable()))
			{
				return;
			}
			FBody* One = Cast<FBody>(TheLastWavesBoss(Test, World, ECataclysmType::Death, Fallen, Mode));
			Brain = One ? Cast<ACataclysmEnemyController>(One->GetController()) : nullptr;
			if (!Test.TestNotNull(TEXT("set-up: a lair's boss with its brain"), Brain))
			{
				return;
			}
			HoldAt(Player->Character, 1.0f);
			Player->Character->GetAbilitySystemComponent()->SetNumericAttributeBase(
				UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			HoldAt(One, 1.0f);
			Later(World, One, FMoves::HeapGetsUp.Seconds + 0.01f);
			Boss = One;
		}
		~FLairFight()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FVector At(float ForwardCm) const { return Boss->GetActorLocation() + FVector(ForwardCm, 0.0, 0.0); }

		/** One of the dead, this far from the boss. */
		ACataclysmEnemyCharacter* ADeadOne(float ForwardCm) const
		{
			ACataclysmEnemyCharacter* One = Mode->RaiseACommon(ECataclysmDungeonCreature::Unburied, Boss->GetActorLocation());
			if (One)
			{
				PutAt(One, At(ForwardCm));
			}
			return One;
		}

		template <typename T>
		T* Stand(float ForwardCm) const
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* One = World->SpawnActor<T>(T::StaticClass(), At(ForwardCm), FRotator::ZeroRotator, Params);
			if (One)
			{
				HoldAt(One, 1.0f);
			}
			return One;
		}

		UWorld* World = nullptr;
		TUniquePtr<FLairPlayer> Player;
		ACataclysmDungeonGameMode* Mode = nullptr;
		FBody* Boss = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
	};
}

#define CATACLYSM_ABOMINATION_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** The table both its authors work to: each movement's name, length, blow, whether it loops and how far it goes. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationMovesTest, "Cataclysm.Abomination.EveryMovementIsInTheTableAndWhatIsNotMadeIsNamed")
{
	using namespace CataclysmAbominationFightTest;
	const TCHAR* Wanted[] = {
		TEXT("Creep_Stand 4.0 0.0 loops 0"), TEXT("Creep_Walk 1.6 0.0 loops 400"), TEXT("Creep_Run 0.8 0.0 loops 720"),
		TEXT("Creep_Sweep_Right 2.4 1.5 once 0"), TEXT("Creep_Sweep_Left 2.4 1.5 once 0"), TEXT("Creep_Fall 2.6 2.0 once 0"),
		TEXT("Lie 2.5 0.0 loops 0"), TEXT("Lie_GetsUp 1.0 0.0 once 0"), TEXT("Chest_Opens 0.5 0.0 once 0"),
		TEXT("Chest_Held 2.0 0.0 loops 0"), TEXT("Chest_Closes 0.6 0.0 once 0"), TEXT("Creep_ArmIn 2.2 1.1 once 0"),
		TEXT("Rises 2.0 0.0 once 0"), TEXT("Up_Stand 4.0 0.0 loops 0"), TEXT("Up_Walk 2.0 0.0 loops 400"),
		TEXT("Up_Sweep_Right 2.4 1.5 once 0"), TEXT("Up_Sweep_Left 2.4 1.5 once 0"), TEXT("Up_Fall 2.6 2.0 once 0"),
		TEXT("Up_Throw 2.0 1.1 once 0"), TEXT("Up_ArmIn 2.4 1.1 once 0"), TEXT("Up_GoesDown 0.5 0.0 once 0"),
		TEXT("Creep_GoesUp 0.8 0.0 once 0"), TEXT("Up_BeatsSteps 2.7 2.0 loops 0"), TEXT("Up_Roars 2.9 0.0 once 0"),
		TEXT("Heap_GetsUp 2.0 0.0 once 0"), TEXT("Dies 2.0 0.0 once 0")};
	TArray<FString> Said;
	for (const FCataclysmAbominationMove* Move : FMoves::All())
	{
		Said.Add(FString::Printf(TEXT("%s %.1f %.1f %s %.0f"), Move->Name, Move->Seconds, Move->BlowSeconds,
								 Move->bLoops ? TEXT("loops") : TEXT("once"), Move->GoesCm));
	}
	TestEqual(TEXT("as many movements as were agreed"), Said.Num(), static_cast<int32>(UE_ARRAY_COUNT(Wanted)));
	for (const TCHAR* One : Wanted)
	{
		TestTrue(FString::Printf(TEXT("**%s**"), One), Said.Contains(One));
	}
	TestEqual(TEXT("what it throws leaves its hand 0.7 s in"), FMoves::ThrownLeavesAtSeconds, 0.7f);
	TestEqual(TEXT("at most ten bells hang on it"), FMoves::MostBells, 10);

	// WHAT IS ON THIS MACHINE: each clip as long as the table says; what is not made yet is named.
	TArray<FString> Missing;
	for (const FString& File : FMoves::Files())
	{
		if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(File)))
		{
			Missing.Add(FPackageName::ObjectPathToObjectName(File));
		}
	}
	for (const FCataclysmAbominationMove* Move : FMoves::All())
	{
		if (!Missing.Contains(Move->Name))
		{
			const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *FMoves::ClipPath(*Move));
			if (TestNotNull(FString::Printf(TEXT("%s is a movement"), Move->Name), Clip))
			{
				TestEqual(FString::Printf(TEXT("**%s is as long as the table says**"), Move->Name), Clip->GetPlayLength(),
						  Move->Seconds, 0.02f);
			}
		}
	}
	if (!Missing.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("The Cursed Abomination stands in the Gatekeeper's body until these are made: %s"),
			*FString::Join(Missing, TEXT(", "))));
	}
	return true;
}

/** Its three attacks in its lair, and where its body reaches. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationKitTest, "Cataclysm.Abomination.InItsLairItFallsThrowsFromHalfHealthAndSweeps")
{
	using namespace CataclysmAbominationFightTest;
	const FBody* Plain = GetDefault<FBody>();
	const TArray<FCataclysmEnemyAbility> Kit = Plain->EnemyAbilities();
	if (!TestEqual(TEXT("three attacks"), Kit.Num(), 3))
	{
		return false;
	}
	const auto Says = [](const FCataclysmEnemyAbility& One)
	{
		return FString::Printf(TEXT("%s phase %d, %.0f to %.0f cm, every %.0f s, warns %.1f s, %.0f%%, circle %.0f cm, %.0f degrees"),
							   *One.Name.ToString(), One.Phase, One.MinRangeCm, One.MaxRangeCm, One.CooldownSeconds,
							   One.WindUpSeconds, One.DamagePercent, One.MarkerRadiusCm, One.ConeAngleDegrees);
	};
	TestEqual(TEXT("**its Fall**"), Says(Kit[FBody::FallAbility]),
			  FString(TEXT("Fall phase 1, 0 to 550 cm, every 14 s, warns 2.0 s, 400%, circle 550 cm, 0 degrees")));
	TestEqual(TEXT("**its Throw, from half its health on**"), Says(Kit[FBody::ThrowAbility]),
			  FString(TEXT("Throw phase 2, 0 to 1400 cm, every 8 s, warns 1.1 s, 150%, circle 250 cm, 0 degrees")));
	TestEqual(TEXT("**its Sweep**"), Says(Kit[FBody::SweepAbility]),
			  FString(TEXT("Sweep phase 1, 0 to 400 cm, every 0 s, warns 1.5 s, 200%, circle 400 cm, 180 degrees")));
	TestTrue(TEXT("its Sweep is its basic attack"), Kit[FBody::SweepAbility].bIsBasicAttack);
	TestEqual(TEXT("**3 s from one Sweep's blow to the next: 1.5 s of rest and 1.5 s of warning**"),
			  Plain->DesignedSecondsBetweenAttacks() + Kit[FBody::SweepAbility].WindUpSeconds, 3.0f, 1e-4f);
	TestTrue(TEXT("**it rises at half its health**"), Plain->PhaseHealthFractions == TArray<float>({0.5f}));
	TestEqual(TEXT("it has a name of its own"), Plain->NameInsteadOfItsRow(), FString(TEXT("The Cursed Abomination")));
	TestEqual(TEXT("**its figures are the Gatekeeper's row's, so a save of an older game finds it**"), Plain->FiguresRow(),
			  FName(TEXT("Gatekeeper")));
	TestEqual(TEXT("it walks 2.5 m a second"), Plain->GetCharacterMovement()->MaxWalkSpeed, 250.0f);
	TestEqual(TEXT("**15 m on its hands at 9 m a second**"), FBody::RunSecondsFor(1500.0, false), 1.6667f, 0.001f);
	TestEqual(TEXT("half a second more from its feet"), FBody::RunSecondsFor(1500.0, true), 2.1667f, 0.001f);
	TestEqual(TEXT("**and never in less than 1.2 s**"), FBody::RunSecondsFor(0.0, true), 1.2f, 0.001f);
	return true;
}

/** What made it stronger is seen on it. Its model grows; the body a blow finds and the way it needs do not. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationSizeTest, "Cataclysm.Abomination.ItsModelGrowsWithWhatMadeItStrongerAndItsCoreStays")
{
	using namespace CataclysmAbominationFightTest;
	TestEqual(TEXT("nothing has made it stronger"), FBody::SizeFor(0, 0), 1.0f);
	TestEqual(TEXT("**5% for each city and each one killed**"), FBody::SizeFor(2, 2), 1.2f, 1e-4f);
	TestEqual(TEXT("**at most 25%**"), FBody::SizeFor(9, 9), 1.25f);

	FLairFight Fight(*this, /*Fallen=*/2);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	TestEqual(TEXT("two cities fell"), Boss->GetItsSize(), 1.1f, 1e-4f);
	TestEqual(TEXT("**on the Boss rung the creature keeps its size**"), static_cast<float>(Boss->GetActorScale3D().X), 1.0f, 1e-4f);
	TestEqual(TEXT("**a core of 0.48 m**"), Boss->GetCapsuleComponent()->GetScaledCapsuleRadius(), 48.0f, 0.01f);
	const double Shown = Boss->GetMesh()->GetRelativeScale3D().Z;
	Boss->SetItsSize(1.0f);
	TestEqual(TEXT("**its model is the larger for them**"), Shown, Boss->GetMesh()->GetRelativeScale3D().Z * 1.1, 1e-3);
	Boss->HangItsBells(12);
	TestEqual(TEXT("no more than ten bells"), Boss->BellsHanging(), 10);

	// IN ITS FULL FORM.
	ACataclysmGraveGatekeeperCharacter* Full = Fight.Stand<ACataclysmGraveGatekeeperCharacter>(3000.0f);
	if (TestNotNull(TEXT("set-up: Death's last boss"), Full))
	{
		Full->SetRarityStep(ACataclysmDungeonGameMode::CataclysmBossRung);
		TestEqual(TEXT("**in its full form a quarter larger**"), Full->GetItsSize(), 1.25f);
		TestEqual(TEXT("its creature the same size"), static_cast<float>(Full->GetActorScale3D().X), 1.0f, 1e-4f);
		TestEqual(TEXT("**a face lit for each Soul**"), Full->FacesLit(), Full->SoulsHeld());
		Full->SetSouls(4);
		TestEqual(TEXT("**four for four**"), Full->FacesLit(), 4);
	}
	return true;
}

/** It eats: who is called, who never is, what each is worth, and when it ends. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationFeedsTest, "Cataclysm.Abomination.TheNearestDeadRunToItAndEachItEatsHealsTwoPercent")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	HoldAt(Boss, 0.8f);

	// NEVER ALONE, AND NOT BEFORE IT FIGHTS SOMEBODY.
	TestFalse(TEXT("**with nobody near it does not begin**"), Boss->BeginToFeed());
	Fight.Brain->CurrentTarget = nullptr;
	const float Left = Boss->SecondsToTheNextFeed();
	Boss->Tick(30.0f);
	TestEqual(TEXT("**its clock stands while it fights nobody**"), Boss->SecondsToTheNextFeed(), Left);

	// SIX OF THE DEAD WITHIN 15 M, ONE BEYOND, AND FOUR IT NEVER EATS, NEARER THAN ANY.
	TMap<int32, ACataclysmEnemyCharacter*> Dead;
	for (const int32 Cm : {900, 400, 600, 500, 700, 800, 1600})
	{
		Dead.Add(Cm, Fight.ADeadOne(static_cast<float>(Cm)));
		if (!TestNotNull(TEXT("set-up: one of the dead"), Dead[Cm]))
		{
			return false;
		}
	}
	ACataclysmEnemyCharacter* Minion = Fight.Stand<ACataclysmEnemyCharacter>(300.0f);
	ACataclysmEnemyCharacter* AnotherBoss = Fight.Stand<ACataclysmEnemyCharacter>(310.0f);
	ACataclysmEnemyCharacter* Unhurtable = Fight.Stand<ACataclysmEnemyCharacter>(320.0f);
	ACataclysmHeadstoneCharacter* Thing = Fight.Stand<ACataclysmHeadstoneCharacter>(330.0f);
	if (!TestTrue(TEXT("set-up: four it never eats"), Minion && AnotherBoss && Unhurtable && Thing))
	{
		return false;
	}
	Minion->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	AnotherBoss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	Unhurtable->bCannotBeHurt = true;
	TestTrue(TEXT("**the six within 15 m, the nearest first; no boss, no thing, no minion of the player's**"),
			 Boss->TheDeadNearIt()
				 == TArray<ACataclysmEnemyCharacter*>({Dead[400], Dead[500], Dead[600], Dead[700], Dead[800], Dead[900]}));

	// IT BEGINS BY ITSELF, 20 S INTO THE FIGHT.
	Fight.Brain->CurrentTarget = Fight.Player->Character;
	Boss->Tick(Boss->SecondsToTheNextFeed() - 0.1f);
	TestFalse(TEXT("not before its time"), Boss->IsFeeding());
	Boss->Tick(0.2f);
	TestTrue(TEXT("**20 s into the fight it feeds**"), Boss->IsFeeding());
	TestTrue(TEXT("**the three nearest run to it**"),
			 Boss->OnTheirWay() == TArray<ACataclysmEnemyCharacter*>({Dead[400], Dead[500], Dead[600]}));
	TestTrue(TEXT("its chest is open"), Boss->IsTheChestOpen());
	TestTrue(TEXT("**and it starts nothing else**"), Boss->IsChannellingItsOwnAttack());
	Boss->Tick(0.05f);
	TestTrue(TEXT("**a thread runs from its chest to each of the three**"), Boss->ThreadsRunTo() == TArray<AActor*>({Dead[400], Dead[500], Dead[600]}));
	TestTrue(TEXT("**and its light grows**"), Boss->GlowsNow() > 1.0f);
	const CataclysmAbominationSeen::FAnswer Shown(/*bEveryEffectLoads=*/true);
	if (ACataclysmEnemyController* Runner = Cast<ACataclysmEnemyController>(Dead[600]->GetController()))
	{
		TestTrue(TEXT("**one that is called does nothing but run to it**"), Runner->Think() == ECataclysmBrainAction::Guiding);
	}

	// ONE ARRIVES: EATEN, 2% OF ITS HEALTH, PAYING NOTHING.
	const float Before = HealthOf(Boss);
	PutAt(Dead[400], Fight.At(Boss->GetCapsuleComponent()->GetScaledCapsuleRadius()
							  + Dead[400]->GetCapsuleComponent()->GetScaledCapsuleRadius() + 30.0f));
	Boss->Tick(0.05f);
	TestTrue(TEXT("**the one that reached it is eaten**"), !IsValid(Dead[400]) || UCataclysmSkillEffects::IsDead(Dead[400]));
	TestEqual(TEXT("**for 2% of its health**"), HealthOf(Boss) - Before, Whole * 0.02f, 1.0f);
	TestEqual(TEXT("**it falls apart into the hole**"), CataclysmAbominationSeen::Of(Shown, FCataclysmAbominationLooks::Eaten).Num(), 1);
	TestTrue(TEXT("**and nothing of it is left lying**"), !IsValid(Dead[400]) || Dead[400]->IsHidden());
	TestEqual(TEXT("**the light flares**"), Boss->GlowsNow(), FBody::GlowAsItEats);

	// THE PLAYER KILLS ANOTHER: NOTHING HEALED. THE LAST IS STILL ON ITS WAY WHEN THE 5 S END.
	Dead[500]->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
	Dead[500]->HandleDeath();
	Boss->Tick(0.05f);
	TestEqual(TEXT("**one killed on its way heals nothing**"), HealthOf(Boss) - Before, Whole * 0.02f, 1.0f);
	TestTrue(TEXT("one is left running"), Boss->IsFeeding() && Boss->OnTheirWay().Num() == 1);
	Dead[600]->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	TestEqual(TEXT("**one gone over to the player comes no more**"), Boss->OnTheirWay().Num(), 0);
	Dead[600]->SetGenericTeamId(Boss->GetGenericTeamId());
	Boss->Tick(FBody::FeedSeconds);
	TestFalse(TEXT("**after 5 s it is over**"), Boss->IsFeeding());
	TestFalse(TEXT("its chest shut"), Boss->IsTheChestOpen());
	TestEqual(TEXT("**and no thread runs**"), Boss->ThreadsRunTo().Num(), 0);
	TestFalse(TEXT("**and the last is its own again**"), Dead[600]->RunsToItsEater.IsValid());
	TestEqual(TEXT("nothing more healed"), HealthOf(Boss) - Before, Whole * 0.02f, 1.0f);

	// FIVE FROM HALF ITS HEALTH ON, AND ALL KILLED ENDS IT AT ONCE.
	HoldAt(Boss, 0.49f);
	Later(Fight.World, Boss, 2.1f);
	Later(Fight.World, Boss, 2.1f);
	TestNotNull(TEXT("set-up: a fifth of the dead"), Fight.ADeadOne(950.0f));
	TestNotNull(TEXT("set-up: and a sixth"), Fight.ADeadOne(960.0f));
	TestTrue(TEXT("it feeds again"), Boss->BeginToFeed());
	TestEqual(TEXT("**five from half its health on**"), Boss->OnTheirWay().Num(), 5);
	for (ACataclysmEnemyCharacter* One : Boss->OnTheirWay())
	{
		One->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
		One->HandleDeath();
	}
	Boss->Tick(0.05f);
	TestFalse(TEXT("**with all of them killed it is over at once**"), Boss->IsFeeding());
	return true;
}

/** At half its health it rises, taking a tenth, and a rise that came due during a blow is made up after it. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationRisesTest, "Cataclysm.Abomination.AtHalfItsHealthItRisesAndTakesATenthWhileItDoes")
{
	using namespace CataclysmAbominationFightTest;
	{
		FLairFight Fight(*this);
		if (!Fight.Boss)
		{
			return false;
		}
		HoldAt(Fight.Boss, 0.51f);
		Later(Fight.World, Fight.Boss, 0.05f);
		TestFalse(TEXT("at 51% it still creeps"), Fight.Boss->StandsUpright());
		TestEqual(TEXT("and takes the whole of a blow"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f, 1e-4f);
		HoldAt(Fight.Boss, 0.49f);
		TestTrue(TEXT("**at 49% it rises**"), Fight.Boss->StandsUpright() && Fight.Boss->LastMove() == &FMoves::Rises);
		TestEqual(TEXT("**taking a tenth**"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 0.1f, 1e-4f);
		Later(Fight.World, Fight.Boss, 2.01f);
		TestEqual(TEXT("**2 s later the whole again**"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f, 1e-4f);
		TestFalse(TEXT("and it may act"), Fight.Boss->IsChannellingItsOwnAttack());
		HoldAt(Fight.Boss, 1.0f);
		Later(Fight.World, Fight.Boss, 0.05f);
		TestTrue(TEXT("healed, it stays upright"), Fight.Boss->StandsUpright());
	}
	{
		FLairFight Fight(*this);
		if (!Fight.Boss)
		{
			return false;
		}
		Fight.Brain->WindingUpAbility = FBody::FallAbility;
		Fight.Brain->WindUpLandsAt = static_cast<float>(Fight.World->GetTimeSeconds()) + 2.0f;
		Fight.Boss->BeginEnemyAbilityWindUp(FBody::FallAbility, Fight.Player->Character);
		HoldAt(Fight.Boss, 0.49f);
		TestFalse(TEXT("**in the middle of a blow it does not rise yet**"), Fight.Boss->HasRisen());
		TestEqual(TEXT("**and takes the whole of a blow until it does**"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f, 1e-4f);
		Later(Fight.World, Fight.Boss, 1.99f);
		TestFalse(TEXT("**nor just before it lands**"), Fight.Boss->HasRisen());
		Fight.World->TimeSeconds += 0.02;
		Fight.Brain->WindingUpAbility = INDEX_NONE;
		Fight.Boss->Tick(0.0f);
		TestTrue(TEXT("**it rises right after it**"), Fight.Boss->StandsUpright() && Fight.Boss->LastMove() == &FMoves::Rises);
		TestEqual(TEXT("**taking a tenth then too**"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 0.1f, 1e-4f);
		TestTrue(TEXT("and starts nothing meanwhile"), Fight.Boss->IsChannellingItsOwnAttack());
		Later(Fight.World, Fight.Boss, 2.01f);
		TestEqual(TEXT("and the whole when it stands"), Fight.Boss->DamageTakenShareFromItsOwnMechanics(), 1.0f, 1e-4f);
	}
	return true;
}

/** From the start of one Feed to the start of the next are 20 s, the 5 s it feeds among them. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationFeedEveryTest, "Cataclysm.Abomination.ItFeedsEveryTwentySecondsFromOneStartToTheNext")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss || !TestNotNull(TEXT("set-up: one of the dead"), Fight.ADeadOne(1200.0f)))
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	Fight.Brain->CurrentTarget = Fight.Player->Character;
	TestTrue(TEXT("set-up: it feeds"), Boss->BeginToFeed());
	float Ran = 0.0f;
	float OverAt = 0.0f;
	for (bool bOver = false; Ran < 40.0f && !(bOver && Boss->IsFeeding());)
	{
		Boss->Tick(0.1f);
		Ran += 0.1f;
		if (!bOver && !Boss->IsFeeding())
		{
			bOver = true;
			OverAt = Ran;
		}
	}
	TestEqual(FString::Printf(TEXT("it feeds for 5 s: %.1f"), OverAt), OverAt, FBody::FeedSeconds, 0.15f);
	TestEqual(FString::Printf(TEXT("**and again 20 s after it began: %.1f**"), Ran), Ran, FBody::FeedEverySeconds, 0.15f);
	return true;
}

/** A lair saved below half its boss's health and loaded. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationLoadedTest, "Cataclysm.Abomination.LoadedBelowHalfItsHealthItStandsAndDoesNotRiseAgain")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	FBody* Back = Fight.Boss ? Fight.Stand<FBody>(600.0f) : nullptr;
	if (!TestNotNull(TEXT("set-up: one put back"), Back))
	{
		return false;
	}
	Back->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	HoldAt(Back, 0.3f);
	FCataclysmSavedCreature Saved;
	Saved.RarityStep = Back->RarityStep;
	Fight.Mode->RestoreCreatureRoles(*Back, Saved);
	Back->Tick(0.0f);
	TestTrue(TEXT("**it stands on its feet**"), Back->StandsUpright());
	TestFalse(TEXT("**free to act**"), Back->IsChannellingItsOwnAttack());
	TestFalse(TEXT("**and changes no phase**"), Back->IsChangingPhase());
	TestEqual(TEXT("taking the whole of a blow"), Back->DamageTakenShareFromItsOwnMechanics(), 1.0f, 1e-4f);
	return true;
}

/** The brain lands a blow up to a thousandth of a second before its time. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationEarlyBlowTest, "Cataclysm.Abomination.ABlowThatLandsAHairEarlyIsNotTakenForABrokenOne")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	for (const bool bLands : {true, false})
	{
		const float Begins = static_cast<float>(Fight.World->GetTimeSeconds());
		Fight.Brain->WindingUpAbility = FBody::SweepAbility;
		Fight.Brain->WindUpLandsAt = Begins + FMoves::CreepSweepRight.BlowSeconds;
		Boss->BeginEnemyAbilityWindUp(FBody::SweepAbility, Fight.Player->Character);
		Later(Fight.World, Boss, FMoves::CreepSweepRight.BlowSeconds - 0.01f);
		TestTrue(TEXT("set-up: its clip plays"), Boss->bWindUpsClipPlays);
		Fight.Brain->WindingUpAbility = INDEX_NONE;
		if (bLands)
		{
			Boss->UseEnemyAbility(FBody::SweepAbility, Fight.Player->Character, Fight.At(100.0f));
		}
		Boss->Tick(0.0f);
		TestEqual(bLands ? TEXT("**landed, its clip goes on**") : TEXT("**CONTROL: broken off, it ends**"), Boss->bWindUpsClipPlays, bLands);
		Later(Fight.World, Boss, 3.0f);
	}
	return true;
}

/** Its blows: how far each reaches, and what it does after them. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationBlowsTest, "Cataclysm.Abomination.ItFallsSweepsAndThrowsACorpseThatGetsUp")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	ACataclysmPlayerCharacter* Target = Fight.Player->Character;
	const auto Takes = [&](int32 Ability, const FVector& Stands, const FVector& Aimed)
	{
		PutAt(Target, Stands);
		HoldAt(Target, 1.0f);
		Target->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
		Boss->UseEnemyAbility(Ability, Target, ACataclysmEnemyController::FloorUnder(Boss, Aimed));
		return Whole - HealthOf(Target);
	};

	// THE SWEEP: HALF A CIRCLE OF 4 M IN FRONT.
	TestTrue(TEXT("**its Sweep strikes at 3.5 m**"), Takes(FBody::SweepAbility, Fight.At(350.0f), Fight.At(100.0f)) > 0.0f);
	TestEqual(TEXT("**not behind it**"), Takes(FBody::SweepAbility, Fight.At(-200.0f), Fight.At(100.0f)), 0.0f);
	TestEqual(TEXT("**nor at 5.5 m**"), Takes(FBody::SweepAbility, Fight.At(550.0f), Fight.At(100.0f)), 0.0f);
	TestFalse(TEXT("nothing holds it after"), Boss->IsChannellingItsOwnAttack());

	// THE FALL: ALL ROUND IT, 5.5 M, AND IT LIES 0.6 S AND TAKES 1 S TO GET UP.
	TestTrue(TEXT("**its Fall strikes behind it at 5 m**"), Takes(FBody::FallAbility, Fight.At(-500.0f), Fight.At(0.0f)) > 0.0f);
	TestTrue(TEXT("**it lies**"), Boss->IsLying() && Boss->IsChannellingItsOwnAttack());
	Later(Fight.World, Boss, 0.61f);
	TestTrue(TEXT("**0.6 s, then it gets up**"), !Boss->IsLying() && Boss->LastMove() == &FMoves::LieGetsUp);
	TestTrue(TEXT("starting nothing"), Boss->IsChannellingItsOwnAttack());
	Later(Fight.World, Boss, 1.01f);
	TestFalse(TEXT("**and may act a second later**"), Boss->IsChannellingItsOwnAttack());
	TestEqual(TEXT("**not at 7 m**"), Takes(FBody::FallAbility, Fight.At(700.0f), Fight.At(0.0f)), 0.0f);
	Later(Fight.World, Boss, 0.61f);
	Later(Fight.World, Boss, 1.01f);

	// THE THROW: 2.5 M WHERE IT WAS AIMED, AND WHO WAS THROWN GETS UP, WORTH NOTHING, AT MOST SIX ALIVE.
	Fight.Brain->WindingUpAbility = FBody::ThrowAbility;
	Fight.Brain->WindUpAimedAt = ACataclysmEnemyController::FloorUnder(Boss, Fight.At(800.0f));
	Fight.Brain->WindUpLandsAt = static_cast<float>(Fight.World->GetTimeSeconds()) + 1.1f;
	Boss->BeginEnemyAbilityWindUp(FBody::ThrowAbility, Target);
	if (const ACataclysmTelegraphMarker* Mark = Boss->ThrowMarker(); TestNotNull(TEXT("**where it will land is marked**"), Mark))
	{
		TestEqual(TEXT("2.5 m round"), Mark->RadiusCm, 250.0f);
		TestTrue(TEXT("where the player stood"), FVector::Dist2D(Mark->GetActorLocation(), Fight.At(800.0f)) < 1.0);
	}
	Fight.Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.0f);
	TestNull(TEXT("**broken off, its mark goes**"), Boss->ThrowMarker());

	TestTrue(TEXT("**its Throw strikes 2 m from where it lands**"),
			 Takes(FBody::ThrowAbility, Fight.At(1000.0f), Fight.At(800.0f)) > 0.0f);
	if (TestEqual(TEXT("**and a corpse gets up there**"), Boss->ThrownAlive().Num(), 1))
	{
		const ACataclysmUnburiedCharacter* One = Boss->ThrownAlive()[0];
		TestTrue(TEXT("climbing out of the ground"), One->IsClimbing());
		TestTrue(TEXT("where it landed"), FVector::Dist2D(One->GetActorLocation(), Fight.At(800.0f)) < 1.0);
		TestTrue(TEXT("**worth nothing**"), One->bDiesUnpaid);
	}
	TestEqual(TEXT("**not at 4 m from it**"), Takes(FBody::ThrowAbility, Fight.At(1200.0f), Fight.At(800.0f)), 0.0f);
	for (int32 Index = 0; Index < 7; ++Index)
	{
		Takes(FBody::ThrowAbility, Fight.At(-900.0f), Fight.At(600.0f));
	}
	TestEqual(TEXT("**at most six of them alive**"), Boss->ThrownAlive().Num(), FBody::MostThrownAlive);
	return true;
}

/** Each of its attacks shows an effect of its own, where it strikes and as far as it strikes. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationShowsTest, "Cataclysm.Abomination.EachAttackShowsItsOwnEffectWhereItStrikes")
{
	using namespace CataclysmAbominationFightTest;
	using FLooks = FCataclysmAbominationLooks;
	namespace Seen = CataclysmAbominationSeen;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	ACataclysmPlayerCharacter* Target = Fight.Player->Character;
	const FVector Feet = ACataclysmEnemyController::FloorUnder(Boss, Boss->GetActorLocation());
	PutAt(Target, Fight.At(-900.0f));

	// THE SWEEP: TURNED TO WHERE IT WAS AIMED, AND THE OTHER ARM'S THE NEXT TIME.
	{
		const Seen::FAnswer Shown(/*bEveryEffectLoads=*/true);
		for (int32 Time = 0; Time < 2; ++Time)
		{
			Boss->BeginEnemyAbilityWindUp(FBody::SweepAbility, Target);
			Boss->UseEnemyAbility(FBody::SweepAbility, Target, Feet + FVector(0.0, 300.0, 0.0));
		}
		const auto Right = Seen::Of(Shown, FLooks::Sweep);
		const auto Left = Seen::Of(Shown, FLooks::SweepLeft);
		if (TestTrue(TEXT("**from the right once and from the left once**"), Right.Num() == 1 && Left.Num() == 1))
		{
			TestEqual(TEXT("**turned the way it strikes**"), Right[0].Yaw, 90.0f, 0.5f);
			TestTrue(TEXT("round itself"), FVector::Dist2D(Right[0].At, Feet) < 1.0);
			TestEqual(TEXT("as far as it strikes"), Right[0].Scale, 1.0f, 0.001f);
		}
	}
	// THE FALL AND THE THROW.
	{
		const Seen::FAnswer Shown(/*bEveryEffectLoads=*/true);
		Boss->UseEnemyAbility(FBody::FallAbility, Target, Feet);
		Boss->UseEnemyAbility(FBody::ThrowAbility, Target, Feet + FVector(800.0, 0.0, 0.0));
		const auto Falls = Seen::Of(Shown, FLooks::Fall);
		const auto Bursts = Seen::Of(Shown, FLooks::Burst);
		if (TestTrue(TEXT("**one for its Fall and one for its Throw**"), Falls.Num() == 1 && Bursts.Num() == 1))
		{
			TestTrue(TEXT("**the Fall's under it**"), FVector::Dist2D(Falls[0].At, Feet) < 1.0);
			TestTrue(TEXT("**the Throw's where it comes down**"), FVector::Dist2D(Bursts[0].At, Feet + FVector(800.0, 0.0, 0.0)) < 1.0);
		}
	}
	// WHOEVER THESE STRIKE SHOWS NO GENERAL BURST BESIDE THE LOOK: the look stands under the boss's own rows and is the blow's picture.
	{
		const Seen::FAnswer Shown(/*bEveryEffectLoads=*/true);
		const auto StrikesWithoutABurst = [&](const TCHAR* What, int32 Ability, const FVector& Stands, const FVector& Aimed)
		{
			PutAt(Target, Stands);
			HoldAt(Target, 1.0f);
			Target->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			const int32 Bursts = UCataclysmImpactEffect::TimesAsked;
			Boss->UseEnemyAbility(Ability, Target, ACataclysmEnemyController::FloorUnder(Boss, Aimed));
			TestTrue(FString::Printf(TEXT("**its %s strikes the one it is tried on**"), What), HealthOf(Target) < Whole);
			TestEqual(FString::Printf(TEXT("**and its %s draws no general burst on them**"), What), UCataclysmImpactEffect::TimesAsked, Bursts);
		};
		StrikesWithoutABurst(TEXT("Sweep"), FBody::SweepAbility, Fight.At(350.0f), Fight.At(100.0f));
		StrikesWithoutABurst(TEXT("Fall"), FBody::FallAbility, Fight.At(-500.0f), Fight.At(0.0f));
		StrikesWithoutABurst(TEXT("Throw"), FBody::ThrowAbility, Fight.At(800.0f), Fight.At(800.0f));
	}
	// A PLAIN GATEKEEPER SHOWS NONE OF THESE, though it has the same row in the creature table.
	TestTrue(TEXT("**none stands under the Gatekeeper's name**"), FCataclysmEnemyVisuals::FilesOf(Boss->ArchetypeRow).IsEmpty());
	return true;
}

/** The corpse it throws is in the air from its shoulder to the blow, and comes down without one where the throw is broken off. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationFliesTest, "Cataclysm.Abomination.ACorpseFliesFromItsShoulderAndLandsWithTheBlow")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	const FVector Aim = ACataclysmEnemyController::FloorUnder(Boss, Fight.At(800.0f));
	const float Takes = FMoves::UpThrow.BlowSeconds;
	const auto Begins = [&]
	{
		Fight.Brain->WindingUpAbility = FBody::ThrowAbility;
		Fight.Brain->WindUpAimedAt = Aim;
		Fight.Brain->WindUpLandsAt = static_cast<float>(Fight.World->GetTimeSeconds()) + Takes;
		Boss->BeginEnemyAbilityWindUp(FBody::ThrowAbility, Fight.Player->Character);
	};
	Begins();
	Later(Fight.World, Boss, Takes - FBody::ThrownFliesSeconds - 0.05f);
	TestEqual(TEXT("**nothing flies before it has torn it out**"), Boss->CorpsesInTheAir().Num(), 0);
	Later(Fight.World, Boss, 0.06f);
	if (!TestEqual(TEXT("**then one does**"), Boss->CorpsesInTheAir().Num(), 1))
	{
		return false;
	}
	ACataclysmAbominationCorpse* Corpse = Boss->CorpsesInTheAir()[0];
	TestTrue(TEXT("from up on its body"), Corpse->GetActorLocation().Z > Aim.Z + 100.0);
	TestTrue(TEXT("**to where it was aimed**"), FVector::Dist2D(Corpse->GoesTo(), Aim) < 1.0);
	// WHAT IS LEFT OF ITS FLIGHT IS WHAT IS LEFT TO THE BLOW.
	const float Left = Fight.Brain->WindUpLandsAt - static_cast<float>(Fight.World->GetTimeSeconds());
	Corpse->Tick(0.5f * Left);
	TestFalse(TEXT("**it is still in the air before the blow**"), Corpse->HasLanded());

	// STUNNED NOW: no blow will come, and the corpse comes down all the same.
	Fight.Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.0f);
	TestEqual(TEXT("**broken off, it is the boss's no longer**"), Boss->CorpsesInTheAir().Num(), 0);
	TestTrue(TEXT("and it still flies"), IsValid(Corpse) && !Corpse->HasLanded());
	Corpse->Tick(1.0f);
	TestTrue(TEXT("**and lands there**"), Corpse->HasLanded());
	return true;
}

/** It dies: single corpses fall off it, and its light goes out slowly. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationDiesTest, "Cataclysm.Abomination.AsItDiesCorpsesFallOffItAndItsLightGoesOut")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this);
	if (!Fight.Boss)
	{
		return false;
	}
	FBody* Boss = Fight.Boss;
	const auto Fallen = [&]
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmAbominationCorpse> It(Fight.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};
	const auto Passes = [&](float Seconds)
	{
		for (float Done = 0.0f; Done < Seconds - 0.001f; Done += 0.05f)
		{
			Boss->StepItsDeath(0.05f);
		}
	};
	const CataclysmAbominationSeen::FAnswer Shown(/*bEveryEffectLoads=*/true);
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(Vital::GetHealthAttribute(), 0.0f);
	Boss->HandleDeath();
	if (!TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss)))
	{
		return false;
	}
	TestEqual(TEXT("**what held it together runs out of it, once**"), CataclysmAbominationSeen::Of(Shown, FCataclysmAbominationLooks::Dies).Num(), 1);
	TestEqual(TEXT("no corpse yet"), Fallen(), 0);
	const float Bright = Boss->GlowsNow();
	TestTrue(TEXT("its light still burns"), Bright > 0.5f);
	Passes(1.0f);
	TestTrue(TEXT("**they fall one after another**"), Fallen() > 0 && Fallen() < FBody::FallOffAsItDies);
	TestTrue(TEXT("**the light is weaker and not out**"), Boss->GlowsNow() < Bright && Boss->GlowsNow() > 0.1f);
	Passes(2.5f);
	TestEqual(TEXT("**five in all**"), Fallen(), FBody::FallOffAsItDies);
	// NONE HANGS IN THE AIR. The first ones come off higher up than the search for a floor looks down, and hung where they came off.
	int32 Hanging = 0;
	for (TActorIterator<ACataclysmAbominationCorpse> It(Fight.World); It; ++It)
	{
		Hanging += It->GoesTo().Z > Boss->GetActorLocation().Z + 100.0 ? 1 : 0;
	}
	TestEqual(TEXT("**and every one goes down to the floor it stood on**"), Hanging, 0);
	TestEqual(TEXT("**and it is dark**"), Boss->GlowsNow(), 0.0f);
	return true;
}

/** A game saved before this fight was made holds a Gatekeeper on a lair's last floor. */
CATACLYSM_ABOMINATION_TEST(FCataclysmAbominationOldSaveTest, "Cataclysm.Abomination.AnOldSavesGatekeeperInALairComesBackAsIt")
{
	using namespace CataclysmAbominationFightTest;
	FLairFight Fight(*this, /*Fallen=*/2);
	if (!Fight.Boss)
	{
		return false;
	}
	const int32 Rung = ACataclysmEnemyCharacter::FirstBossRarityStep;
	FCataclysmSavedCreature Saved;
	Saved.ArchetypeRow = FName(TEXT("Gatekeeper"));
	Saved.RarityStep = Rung;
	TestTrue(TEXT("**a saved Gatekeeper comes back as The Cursed Abomination**"),
			 Fight.Mode->ClassToRestore(Saved) == FBody::StaticClass());
	Saved.bRisenFromTheDead = true;
	TestNull(TEXT("CONTROL: one that rose from the dead does not"), Fight.Mode->ClassToRestore(Saved).Get());
	Saved.bRisenFromTheDead = false;
	const TSubclassOf<ACataclysmEnemyCharacter> Kind = ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Gatekeeper);
	TestTrue(TEXT("CONTROL: nor one below the Boss rung"), Fight.Mode->ClassAtRungHere(Kind, Rung - 1) == Kind);

	FBody* Back = Fight.Stand<FBody>(600.0f);
	if (!TestNotNull(TEXT("set-up: it stands again"), Back))
	{
		return false;
	}
	Back->SetRarityStep(Rung);
	Fight.Mode->RestoreCreatureRoles(*Back, Saved);
	TestTrue(TEXT("**known for the lair's boss**"), Back->bIsTheCursedAbomination);
	TestEqual(TEXT("**as large as it was**"), Back->GetItsSize(), 1.1f, 1e-4f);
	TestEqual(TEXT("**with its bells**"), Back->BellsHanging(), 2);
	TestFalse(TEXT("**and on its feet, no heap**"), Back->IsAHeap() || Back->IsBusyWithItsBody());
	return true;
}

#undef CATACLYSM_ABOMINATION_TEST

#endif // WITH_AUTOMATION_TESTS
