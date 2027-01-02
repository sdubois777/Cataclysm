// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Dungeons of 5, 10 and 15 floors and 24 of them in a surge, the owner's order of 2027-01-01: "dungeons on the layer
 * closest to the center can get up to 15 floors, the next layer up to 10, and the next up to 5."
 *
 * The depths, the two waves of a Horde that are one floor, the most one surge brings, and what loading a run saved
 * before that day does to the dungeons standing in it. What a surge's sizes are at every difficulty is in
 * `CataclysmSurgeTests.cpp`, and the run time an invested player has in `CataclysmEmpireTreeWalkTests.cpp`.
 */
namespace CataclysmShortDungeonsTest
{
	using Scheduler = UCataclysmSurgeScheduler;

	/** A run a day old, its board and timers cleared. */
	UCataclysmEmpireRun* MakeEmptyRun()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten AsWritten;
		Run->Begin(1, ECataclysmSurgeMode::Static);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return Run;
	}

	const FCataclysmCity& FirstOf(const UCataclysmEmpireRun& Run, ECataclysmCityTier Tier)
	{
		return *Run.Map->Cities.FindByPredicate([Tier](const FCataclysmCity& City) { return City.Tier == Tier; });
	}

	/** A dungeon as a run saved before 2027-01-01 holds it, `Left` days from biting. */
	void PlaceAnOldOne(UCataclysmEmpireRun& Run, int32 Id, ECataclysmDungeonType Type, ECataclysmCityTier Tier,
					   int32 Floors, float Left, ECataclysmType Cataclysm = ECataclysmType::Death,
					   ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None, int32 UpgradeFloors = 0)
	{
		FCataclysmDungeon Old;
		Old.DungeonId = Id;
		Old.Type = Type;
		Old.SubType = SubType;
		Old.Cataclysm = Cataclysm;
		Old.CityTier = Tier;
		Old.CityId = FirstOf(Run, Tier).CityId;
		Old.Floors = Floors;
		Old.UpgradeFloors = UpgradeFloors;
		Old.WalkDays = static_cast<float>(Floors);
		Old.ResolveDays = UCataclysmDayClock::WholeDays(UCataclysmDayClock::ResolveDaysFor(Floors));
		Run.Dungeons.Add(Old);
		Run.Clock->AddDungeon(Id, Floors);
		FCataclysmDungeonTimer* Timer = Run.Clock->Timers.FindByPredicate(
			[Id](const FCataclysmDungeonTimer& Candidate) { return Candidate.DungeonId == Id; });
		Timer->ResolveDays = Old.ResolveDays;
		Timer->DaysUntilResolve = Left;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortDungeonsRowsTest,
	"Cataclysm.ShortDungeons.TheRingsHaveFiveTenAndFifteenFloorsAtTheMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortDungeonsRowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmShortDungeonsTest;

	struct FRow
	{
		ECataclysmDungeonType Type;
		ECataclysmCityTier Tier;
		int32 Least;
		int32 Most;
	};
	const FRow Rows[] = {
		{ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost, 3, 5},
		{ECataclysmDungeonType::Basic, ECataclysmCityTier::Bulwark, 6, 10},
		{ECataclysmDungeonType::Basic, ECataclysmCityTier::Sanctuary, 11, 15},
		{ECataclysmDungeonType::Basic, ECataclysmCityTier::Pillar, 15, 20},
		// DEATH'S QUEST DUNGEON, A HORDE: 20 to 24, 22 to 28, 26 to 30 and 30 waves.
		{ECataclysmDungeonType::Quest, ECataclysmCityTier::Outpost, 10, 12},
		{ECataclysmDungeonType::Quest, ECataclysmCityTier::Bulwark, 11, 14},
		{ECataclysmDungeonType::Quest, ECataclysmCityTier::Sanctuary, 13, 15},
		{ECataclysmDungeonType::Quest, ECataclysmCityTier::Pillar, 15, 15},
		{ECataclysmDungeonType::FallenCity, ECataclysmCityTier::Outpost, 8, 10},
		{ECataclysmDungeonType::FallenCity, ECataclysmCityTier::Bulwark, 12, 15},
		{ECataclysmDungeonType::FallenCity, ECataclysmCityTier::Sanctuary, 16, 20},
		{ECataclysmDungeonType::FallenCity, ECataclysmCityTier::Pillar, 16, 20},
	};
	for (const FRow& Row : Rows)
	{
		const FCataclysmDungeonSpec Spec = Scheduler::SpecFor(Row.Type, Row.Tier);
		const FString Name = FString::Printf(TEXT("type %d, tier %d"), static_cast<int32>(Row.Type), static_cast<int32>(Row.Tier));
		TestEqual(*(Name + TEXT(": fewest floors")), Spec.LeastFloors, Row.Least);
		TestEqual(*(Name + TEXT(": most floors")), Spec.MostFloors, Row.Most);
	}

	// WHAT A SURGE MAKES STAYS INSIDE ITS ROW, and every dungeon made now says it is of today's depths.
	UCataclysmEmpireRun* Run = MakeEmptyRun();
	for (const ECataclysmCityTier Tier :
		 {ECataclysmCityTier::Outpost, ECataclysmCityTier::Bulwark, ECataclysmCityTier::Sanctuary})
	{
		const FCataclysmDungeonSpec Spec = Scheduler::SpecFor(ECataclysmDungeonType::Basic, Tier);
		TSet<int32> Seen;
		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			FRandomStream Stream(Seed);
			const FCataclysmDungeon Made = Run->Surges->MakeDungeon(Seed, FirstOf(*Run, Tier), 1, Stream);
			TestTrue(TEXT("made with today's depth"), Made.bShortDepth);
			Seen.Add(Made.Floors);

			// THE SIEGE OF WAR, its Quest dungeon, has eight floors in every ring.
			FRandomStream Same(Seed);
			TestEqual(TEXT("War's Siege is eight floors"),
					  Run->Surges->MakeDungeon(1000 + Seed, FirstOf(*Run, Tier), 1, Same, true,
											   ECataclysmDungeonType::Quest, ECataclysmType::War).Floors, 8);
		}
		TestEqual(TEXT("every depth of the row comes up in 200 dungeons, and no other"), Seen.Num(),
				  Spec.MostFloors - Spec.LeastFloors + 1);
		TestTrue(TEXT("and the row's ends are among them"), Seen.Contains(Spec.LeastFloors) && Seen.Contains(Spec.MostFloors));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortDungeonsHordeTest,
	"Cataclysm.ShortDungeons.AHordeHasTwoWavesForEachFloorAndWalksADayForBoth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortDungeonsHordeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmShortDungeonsTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun();
	FRandomStream Stream(3);
	const FCataclysmDungeon Horde = Run->Surges->MakeDungeon(1, FirstOf(*Run, ECataclysmCityTier::Bulwark), 1, Stream, true,
															 ECataclysmDungeonType::Quest, ECataclysmType::Death);
	TestTrue(TEXT("set-up: Death's Quest dungeon is a Horde"), Horde.SubType == ECataclysmDungeonSubType::Horde);
	TestEqual(TEXT("two waves for each floor"), Horde.HordeWaves(), 2 * Horde.Floors);
	TestEqual(TEXT("and the player goes through one level floor for each wave"), Horde.FloorsWalked(), 2 * Horde.Floors);
	TestEqual(TEXT("but walks one day for each floor of the map"), Horde.WalkDays, static_cast<float>(Horde.Floors));
	TestTrue(TEXT("and its timer is that of its floors, not of its waves"),
			 Horde.ResolveDays <= UCataclysmDayClock::ResolveDaysFor(Horde.Floors) * (1.0f + Scheduler::ResolveJitter) + 0.5f);

	// CONTROL: a dungeon of no sub-type has no wave and walks its floors.
	FCataclysmDungeon Plain;
	Plain.bShortDepth = true;
	Plain.Floors = 8;
	TestEqual(TEXT("CONTROL: no wave in an ordinary dungeon"), Plain.HordeWaves(), 0);
	TestEqual(TEXT("CONTROL: which walks its eight floors"), Plain.FloorsWalked(), 8);

	// A HORDE OF A RUN SAVED BEFORE 2027-01-01 THAT IS BEING WALKED counts a wave as a floor until the walk ends.
	FCataclysmDungeon Old = Plain;
	Old.bShortDepth = false;
	Old.SubType = ECataclysmDungeonSubType::Horde;
	Old.Floors = 34;
	TestEqual(TEXT("an old Horde of 34 floors has 34 waves"), Old.HordeWaves(), 34);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortDungeonsLimitTest,
	"Cataclysm.ShortDungeons.NoSurgeBringsMoreThanThirtyAndTheCeilingOfAnEscalatingRunIsHigher",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShortDungeonsLimitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmShortDungeonsTest;

	TestEqual(TEXT("at most thirty new dungeons in one surge"), Scheduler::MostNewDungeonsInOneSurge, 30);
	TestTrue(TEXT("below what an escalating run's count grows to"),
			 Scheduler::MostNewDungeonsInOneSurge < Scheduler::MostDungeonsPerSurge);

	// EVERY SURGE OF A HUNDRED, OF EVERY KIND, IN EVERY MODE, AT EVERY DIFFICULTY.
	int32 Largest = 0;
	for (const ECataclysmSurgeMode Mode : {ECataclysmSurgeMode::Static, ECataclysmSurgeMode::Accelerating,
										   ECataclysmSurgeMode::Swelling, ECataclysmSurgeMode::Both})
	{
		for (int32 Rung = 0; Rung < 3; ++Rung)
		{
			Scheduler* Surges = NewObject<Scheduler>();
			Surges->Mode = Mode;
			Surges->LethalityRung = Rung;
			for (Surges->SurgeIndex = 0; Surges->SurgeIndex < 100; ++Surges->SurgeIndex)
			{
				Largest = FMath::Max(Largest, Surges->DungeonsInNextSurge());
				Largest = FMath::Max(Largest, Surges->DungeonsInNextSurge(/* bFromEmptyBoard */ true));
				Largest = FMath::Max(Largest, Surges->DungeonsInNextSurge(false, /* bFromCityFall */ true));
			}
		}
	}
	TestEqual(TEXT("the largest surge there is brings thirty"), Largest, 30);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShortDungeonsOldRunTest,
	"Cataclysm.ShortDungeons.ARunSavedBeforeIsGivenTodaysDepthsAtTheSamePlaceInTheRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What a load does to the dungeons of a run saved before 2027-01-01, and what it leaves.
 *
 * BY HAND: a Bulwark had 15 to 25 floors and has 6 to 10, so 20 floors, half way, are 8. Its timer was 42 days and 21
 * were left; eight floors have 22.8 days, 23 whole ones, and half of them, 11.5, are 12 left.
 */
bool FCataclysmShortDungeonsOldRunTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmShortDungeonsTest;
	using EType = ECataclysmDungeonType;
	using ETier = ECataclysmCityTier;

	// THE PLACE IN THE RANGE, at its ends and outside it.
	TestEqual(TEXT("an Outpost's 5 floors become 3"), Scheduler::TodaysFloorsFor(EType::Basic, ETier::Outpost, 5), 3);
	TestEqual(TEXT("its 10 become 5"), Scheduler::TodaysFloorsFor(EType::Basic, ETier::Outpost, 10), 5);
	TestEqual(TEXT("a Sanctuary's 40 become 15"), Scheduler::TodaysFloorsFor(EType::Basic, ETier::Sanctuary, 40), 15);
	TestEqual(TEXT("more than the old range had is the most of today's"),
			  Scheduler::TodaysFloorsFor(EType::Basic, ETier::Sanctuary, 60), 15);
	TestEqual(TEXT("and fewer the fewest"), Scheduler::TodaysFloorsFor(EType::Basic, ETier::Sanctuary, 4), 11);

	UCataclysmEmpireRun* Run = MakeEmptyRun();
	PlaceAnOldOne(*Run, 101, EType::Basic, ETier::Bulwark, 20, 21.0f);
	PlaceAnOldOne(*Run, 102, EType::Quest, ETier::Bulwark, 45, 30.0f, ECataclysmType::Death, ECataclysmDungeonSubType::Horde);
	PlaceAnOldOne(*Run, 103, EType::Quest, ETier::Outpost, 30, 30.0f, ECataclysmType::War);
	PlaceAnOldOne(*Run, 104, EType::Quest, ETier::Outpost, 4, 9.0f, ECataclysmType::Demonic,
				  ECataclysmDungeonSubType::Sacrificial);
	PlaceAnOldOne(*Run, 105, EType::FallenCity, ETier::Outpost, 20, 30.0f);
	PlaceAnOldOne(*Run, 106, EType::Basic, ETier::Bulwark, 20, 21.0f);
	PlaceAnOldOne(*Run, 107, EType::Basic, ETier::Bulwark, 30, 29.0f, ECataclysmType::Death, ECataclysmDungeonSubType::None,
				  /* UpgradeFloors */ 10);
	Run->Dungeons[4].Bosses = 9;
	Run->Clock->EnterDungeon(106);

	TestEqual(TEXT("five of the seven changed: not the Rift and not the one being walked"),
			  Run->GiveOldDungeonsTodaysDepth().Num(), 5);

	const FCataclysmDungeon* Ordinary = Run->FindDungeon(101);
	const FCataclysmDungeonSpec Row = Scheduler::SpecFor(EType::Basic, ETier::Bulwark);
	TestEqual(TEXT("20 floors of 15 to 25 are 8 of 6 to 10"), Ordinary->Floors, 8);
	TestEqual(TEXT("which are walked in eight days"), Ordinary->WalkDays, 8.0f);
	TestEqual(TEXT("its timer is that of eight floors"), Ordinary->ResolveDays, 23.0f);
	TestEqual(TEXT("and half of it is left, as half was"), Run->Clock->DaysUntilResolveFor(101), 12.0f);
	TestEqual(TEXT("and it hits the city as one made now"), Ordinary->DefenceDamage, Row.DefenceDamage);
	TestEqual(TEXT("its people too"), Ordinary->PopulationDamage, Row.PopulationDamage);

	TestEqual(TEXT("Death's Horde of 45 waves, the most there were, has 28"), Run->FindDungeon(102)->HordeWaves(), 28);
	TestEqual(TEXT("War's Siege has its eight floors"), Run->FindDungeon(103)->Floors, 8);
	TestEqual(TEXT("the Rift keeps its four"), Run->FindDungeon(104)->Floors, 4);
	TestEqual(TEXT("and its nine days"), Run->Clock->DaysUntilResolveFor(104), 9.0f);
	TestEqual(TEXT("a Dungeon City of nine bosses has nine floors"), Run->FindDungeon(105)->Floors, 9);
	TestEqual(TEXT("and five bosses"), Run->FindDungeon(105)->Bosses, 5);
	TestEqual(TEXT("30 floors of which the empire tree added 10 are measured by the 20 rolled"),
			  Run->FindDungeon(107)->Floors, 8);
	TestEqual(TEXT("the one being walked keeps its 20 floors"), Run->FindDungeon(106)->Floors, 20);
	TestEqual(TEXT("and its days"), Run->Clock->DaysUntilResolveFor(106), 21.0f);

	// A SECOND LOAD CHANGES NOTHING, and the one that was walked is cut when the walk is over.
	TestEqual(TEXT("a second call changes nothing"), Run->GiveOldDungeonsTodaysDepth().Num(), 0);
	Run->Clock->LeaveDungeon();
	TestTrue(TEXT("and after the walk the last one is cut"), Run->GiveOldDungeonsTodaysDepth() == TArray<int32>{106});
	TestEqual(TEXT("to eight floors as well"), Run->FindDungeon(106)->Floors, 8);

	// A DEATH IN THE OLD ONE BEING WALKED COSTS ITS CITY WHAT THE SAME ONE COSTS AFTER A LOAD GAVE IT TODAY'S DEPTH. Its old
	// floors measured by today's would take about 2.5 times what they took before.
	float Lost[2] = {0.0f, 0.0f};
	for (const bool bWalked : {false, true})
	{
		UCataclysmEmpireRun* Ends = MakeEmptyRun();
		PlaceAnOldOne(*Ends, 201, EType::Basic, ETier::Bulwark, 20, 21.0f);
		if (bWalked)
		{
			Ends->Clock->EnterDungeon(201);
		}
		Ends->GiveOldDungeonsTodaysDepth();
		TestEqual(TEXT("CONTROL: a load leaves the one being walked as deep as it was"), Ends->FindDungeon(201)->Floors, bWalked ? 20 : 8);
		const FCataclysmCity* City = Ends->Map->Find(Ends->FindDungeon(201)->CityId);
		if (!TestNotNull(TEXT("set-up: it stands on a city"), City))
		{
			return false;
		}
		const float Before = Ends->Map->DefenceOf(*City);
		Ends->ResolveDungeonOnDeath(201);
		Lost[bWalked ? 1 : 0] = Before - Ends->Map->DefenceOf(*City);
	}
	TestTrue(TEXT("CONTROL: the death costs the city defence"), Lost[0] > 1.0f);
	TestEqual(TEXT("**and no more when the dungeon was being walked at the load**"), Lost[1], Lost[0], 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
