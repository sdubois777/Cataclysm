// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Empire/CataclysmCityUpgrade.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Tests for the empire's day loop, issue #1084.
 *
 * WHAT THESE PIN THAT THE OTHER THREE FILES CANNOT.
 * `CataclysmDayClockTests.cpp`, `CataclysmEmpireMapTests.cpp` and
 * `CataclysmSurgeTests.cpp` each check one piece in isolation, and all three
 * passed while nothing joined them -- so an empire that never lost a city would
 * have looked exactly as healthy. These are the tests that can only be written
 * once something owns all three: that a wave lands, that its timers run out,
 * that a city takes the damage, that it falls, and that the fall opens the way
 * in.
 *
 * WHY SO MANY OF THEM MEASURE RATHER THAN ASSERT A FIGURE. A run is
 * deterministic from its seed but not predictable by hand: the wave sizes are
 * fixed, the cities they land on are not. So these check the rules that must
 * hold whatever the roll was -- a bite is exactly the share the dungeon's spec
 * says, an unattended empire always falls, two runs from one seed match step for
 * step -- rather than a day number that would only ever be true of one seed.
 */

namespace CataclysmEmpireRunTest
{
	UCataclysmEmpireRun* MakeRun(int32 Seed = 1,
								 ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static,
								 int32 LethalityRung = 0)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, Mode, LethalityRung);
		return Run;
	}

	/** Every city's defence, indexed by city identifier. */
	TArray<float> DefenceSnapshot(const UCataclysmEmpireRun& Run)
	{
		TArray<float> Defence;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			Defence.Add(City.Defence);
		}
		return Defence;
	}
}

// ---------------------------------------------------------------------------
// Starting
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunBeginTest,
	"Cataclysm.EmpireRun.ARunBeginsWithAnIntactEmpireAndASurgeDue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunBeginTest::RunTest(const FString& Parameters)
{
	// THE BUILT LIST THIS TEST WAS WRITTEN AGAINST, Demonic, Death and War: its fixed seed faced War, and since War left
	// the built list (2026-11-26) the same seed faces Demonic or Death, whose waves, Quest dungeons and modifiers follow
	// their own rules. See `FCataclysmBuiltCataclysmsForTests`.
	const FCataclysmBuiltCataclysmsForTests WarAsWhenWritten(
		{ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War});
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	if (!TestNotNull(TEXT("the run has a map"), Run->Map.Get())
		|| !TestNotNull(TEXT("a clock"), Run->Clock.Get())
		|| !TestNotNull(TEXT("and a surge schedule"), Run->Surges.Get()))
	{
		return false;
	}

	TestEqual(TEXT("the empire is whole"), Run->Map->FallenCityCount(), 0);
	TestEqual(TEXT("twenty-five cities stand"), Run->Map->Cities.Num(), 25);
	TestEqual(TEXT("three cities from defeat"), Run->Map->DistanceToDefeat(), 3);
	TestFalse(TEXT("and the run is not lost"), Run->IsLost());

	TestEqual(TEXT("no day has passed"), Run->Day(), 0);
	TestEqual(TEXT("nothing is standing on the map"), Run->DungeonCount(), 0);
	TestEqual(TEXT("and the clock is counting nothing down"),
			  Run->Clock->Timers.Num(), 0);

	// "A SURGE IS TRIGGERED AT RUN START", so the first day advanced brings one.
	// THIS IS A RUN BEGUN BY `Begin` ALONE, which keeps the model's timing: its
	// opening wave lands on day 1. The game fires it on day 0 instead, through
	// `FireOpeningSurge` (issue #2733);
	// `TheOpeningSurgeFiresOnDayZeroOnceWithTheWaveDayOneWouldHaveBrought` below
	// holds the two to the same wave.
	TestEqual(TEXT("no surge has fired yet"), Run->Surges->SurgesFired, 0);

	const FCataclysmDayReport First = Run->AdvanceDay();

	TestEqual(TEXT("the first day is day 1"), First.Day, 1);
	TestTrue(TEXT("and it surged"), First.bSurged);
	// THE OPENING WAVE, `OpeningDungeonsPerSurge`: 24 since 2027-01-01.
	TestEqual(TEXT("bringing twenty-four dungeons"), First.Spawned.Num(), 24);
	TestEqual(TEXT("which are now standing"), Run->DungeonCount(), 24);
	TestEqual(TEXT("and the clock is counting all twenty-four down"),
			  Run->Clock->Timers.Num(), 24);

	// AND THEY ALL LANDED ON THE FRONTIER, which on day 1 is the twelve rim
	// Outposts.
	for (const int32 DungeonId : First.Spawned)
	{
		const FCataclysmDungeon* Dungeon = Run->FindDungeon(DungeonId);
		if (!TestNotNull(TEXT("a spawned dungeon is on the map"), Dungeon))
		{
			return false;
		}

		TestTrue(FString::Printf(
			TEXT("dungeon %d landed on an Outpost"), DungeonId),
			Dungeon->CityTier == ECataclysmCityTier::Outpost);
		TestEqual(FString::Printf(TEXT("dungeon %d arrived on day 1"), DungeonId),
				  Dungeon->SpawnedDay, 1);
	}

	// A DUNGEON THAT ARRIVED TODAY LOSES A DAY TODAY, which is what the model
	// does: the surge lands and then every timer moves.
	const FCataclysmDungeon* Any = Run->FindDungeon(First.Spawned[0]);
	TestEqual(TEXT("and it has already lost a day off its timer"),
			  Run->Clock->DaysUntilResolveFor(Any->DungeonId),
			  Any->ResolveDays - 1.0f, 0.001f);

	// THE NEXT SURGE IS 90 DAYS OFF, not immediately again.
	TestFalse(TEXT("no surge is due tomorrow"), Run->Surges->IsDue(2));
	TestEqual(TEXT("the next is due on day 91"),
			  Run->Surges->NextSurgeDay, 91.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDayNumberTest,
	"Cataclysm.EmpireRun.TheReportedDayIsAlwaysTheClocksDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDayNumberTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	// THIS IS NOT A TRIVIAL CHECK. `AdvanceDay` has to know today's number
	// BEFORE it asks the clock to move, because a surge lands between the day
	// advancing and the timers moving -- so it computes the clock's day plus
	// one. If the clock ever advanced by anything other than exactly one, that
	// would be silently wrong and every other test here would still pass: the
	// wrong day number only shows up in a surge landing on the wrong day.
	int32 SurgeDays = 0;
	bool bSurgedOnDayOne = false;

	for (int32 Expected = 1; Expected <= 200; ++Expected)
	{
		const FCataclysmDayReport Report = Run->AdvanceDay();

		TestEqual(FString::Printf(TEXT("day %d reports itself"), Expected),
				  Report.Day, Expected);
		TestEqual(FString::Printf(TEXT("and the clock agrees on day %d"),
								  Expected),
				  Run->Clock->Day, Expected);

		if (!Report.bSurged)
		{
			continue;
		}

		++SurgeDays;
		bSurgedOnDayOne = bSurgedOnDayOne || Expected == 1;

		// AND THE SCHEDULE WAS SET FROM TODAY'S NUMBER. This is what the day
		// number being right actually buys: a surge that fired believing it was
		// a different day would push the next one to the wrong day, and nothing
		// else in this file would notice.
		//
		// MEASURED AGAINST THE DAY IT FIRED, NOT AGAINST A FIXED DAY. A city
		// falling fires a surge of its own and that resets the countdown too, so
		// "the next one is on day 91" is only true of a run in which nothing
		// was lost -- and this one loses two cities inside two hundred days.
		TestEqual(FString::Printf(
			TEXT("the surge on day %d puts the next one 90 days later"),
			Expected),
			Run->Surges->NextSurgeDay,
			static_cast<float>(Expected) + UCataclysmSurgeScheduler::IntervalDays,
			0.001f);
	}

	// "A SURGE IS TRIGGERED AT RUN START." On day 1 for a run begun by `Begin`
	// alone, as the model's is; on day 0 for a run the game begins (issue #2733).
	TestTrue(TEXT("a surge fired on the first day"), bSurgedOnDayOne);
	TestTrue(FString::Printf(
		TEXT("%d days of the two hundred surged"), SurgeDays),
		SurgeDays >= 2);

	return true;
}

/**
 * `FireOpeningSurge`: the first surge on day 0, before any day has passed, as
 * the game fires it for every run it begins. Issue #2733.
 *
 * AGAINST A RUN OF THE SAME SEED WHOSE OPENING WAVE LANDS ON DAY 1, as `Begin`
 * and `AdvanceDay` land it: the two waves are the same dungeons -- the same
 * numbers on the same cities, of the same kind, sub-type, depth, walk, damage,
 * sender and timer -- and differ only in the day they arrived. On day 1 the two
 * runs' timers and all three streams agree, so everything after day 1 is the
 * same draws. The next surge is due on day 90 rather than 91.
 *
 * AND IT FIRES ONCE: a second call, the first day advanced, a run already on
 * day 1 and a run never begun all fire nothing. Prints "OPENING SURGE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunOpeningSurgeTest,
	"Cataclysm.EmpireRun.TheOpeningSurgeFiresOnDayZeroOnceWithTheWaveDayOneWouldHaveBrought",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunOpeningSurgeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* OnDayZero = MakeRun(/* Seed */ 7);
	UCataclysmEmpireRun* OnDayOne = MakeRun(/* Seed */ 7);

	// SET-UP: both begun as `Begin` leaves a run, a surge due and none fired.
	if (!TestEqual(TEXT("set-up: day 0"), OnDayZero->Day(), 0)
		|| !TestEqual(TEXT("set-up: nothing standing"), OnDayZero->DungeonCount(), 0)
		|| !TestEqual(TEXT("set-up: no surge fired"), OnDayZero->Surges->SurgesFired, 0))
	{
		return false;
	}

	const FCataclysmDayReport Opening = OnDayZero->FireOpeningSurge();
	const FCataclysmDayReport DayOne = OnDayOne->AdvanceDay();

	AddInfo(FString::Printf(TEXT("OPENING SURGE: day %d, surged %s, %d dungeons, %d standing, the clock on day %d, "
								 "%d fired, the next due on day %.1f; the day-1 run: surged %s, %d dungeons, the next "
								 "due on day %.1f"),
							Opening.Day, Opening.bSurged ? TEXT("yes") : TEXT("no"), Opening.Spawned.Num(),
							OnDayZero->DungeonCount(), OnDayZero->Day(), OnDayZero->Surges->SurgesFired,
							OnDayZero->Surges->NextSurgeDay, DayOne.bSurged ? TEXT("yes") : TEXT("no"),
							DayOne.Spawned.Num(), OnDayOne->Surges->NextSurgeDay));

	// ON DAY 0, WITH THE CLOCK NOT MOVED.
	TestEqual(TEXT("the opening surge is reported on day 0"), Opening.Day, 0);
	TestTrue(TEXT("and it surged"), Opening.bSurged);
	TestEqual(TEXT("bringing the opening wave's twenty-four"), Opening.Spawned.Num(),
			  UCataclysmSurgeScheduler::OpeningDungeonsPerSurge);
	TestEqual(TEXT("which stand on the map"), OnDayZero->DungeonCount(), 24);
	TestEqual(TEXT("with a timer each"), OnDayZero->Clock->Timers.Num(), 24);
	TestEqual(TEXT("and the run is still on day 0"), OnDayZero->Day(), 0);
	TestEqual(TEXT("one surge has fired"), OnDayZero->Surges->SurgesFired, 1);
	TestEqual(TEXT("recorded on day 0"), OnDayZero->Surges->LastSurgeDay, 0);
	TestEqual(TEXT("so the next is due on day 90"), OnDayZero->Surges->NextSurgeDay,
			  UCataclysmSurgeScheduler::IntervalDays, 0.001f);

	// CONTROL: the run whose wave lands on day 1, as the model's does.
	TestTrue(TEXT("CONTROL: the day-1 run surged on day 1"), DayOne.bSurged);
	TestEqual(TEXT("CONTROL: with twenty-four"), DayOne.Spawned.Num(), 24);
	TestEqual(TEXT("CONTROL: and its next is due on day 91"), OnDayOne->Surges->NextSurgeDay,
			  1.0f + UCataclysmSurgeScheduler::IntervalDays, 0.001f);

	// THE SAME WAVE, DUNGEON BY DUNGEON, but for the day it arrived. Every timer
	// starts full on day 0: no day has passed to take one off.
	if (!TestEqual(TEXT("the two waves are the same size"), OnDayZero->Dungeons.Num(), OnDayOne->Dungeons.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < OnDayZero->Dungeons.Num(); ++Index)
	{
		const FCataclysmDungeon& Early = OnDayZero->Dungeons[Index];
		const FCataclysmDungeon& Late = OnDayOne->Dungeons[Index];
		const FString Which = FString::Printf(TEXT("dungeon %d"), Early.DungeonId);
		TestEqual(Which + TEXT(": the same number"), Early.DungeonId, Late.DungeonId);
		TestEqual(Which + TEXT(": on the same city"), Early.CityId, Late.CityId);
		TestTrue(Which + TEXT(": of the same kind"), Early.Type == Late.Type);
		TestTrue(Which + TEXT(": and sub-type"), Early.SubType == Late.SubType);
		TestTrue(Which + TEXT(": sent by the same Cataclysm"), Early.Cataclysm == Late.Cataclysm);
		TestEqual(Which + TEXT(": as deep"), Early.Floors, Late.Floors);
		TestEqual(Which + TEXT(": as long to walk"), Early.WalkDays, Late.WalkDays, 0.0001f);
		TestEqual(Which + TEXT(": with the same timer rolled"), Early.ResolveDays, Late.ResolveDays, 0.0001f);
		TestEqual(Which + TEXT(": and the same bite"), Early.DefenceDamage, Late.DefenceDamage, 0.0001f);
		TestEqual(Which + TEXT(": arrived on day 0"), Early.SpawnedDay, 0);
		TestEqual(Which + TEXT(": where the day-1 run's arrived on day 1"), Late.SpawnedDay, 1);
		TestEqual(Which + TEXT(": its timer full on day 0"),
				  OnDayZero->Clock->DaysUntilResolveFor(Early.DungeonId), Early.ResolveDays, 0.0001f);
	}

	// A SECOND CALL FIRES NOTHING.
	const FCataclysmDayReport Again = OnDayZero->FireOpeningSurge();
	TestFalse(TEXT("a second call does not surge"), Again.bSurged);
	TestEqual(TEXT("and lands nothing"), Again.Spawned.Num(), 0);
	TestEqual(TEXT("so twenty-four still stand"), OnDayZero->DungeonCount(), 24);
	TestEqual(TEXT("and one surge has fired"), OnDayZero->Surges->SurgesFired, 1);

	// DAY 1: NO SECOND OPENING WAVE FROM THE CLOCK, and the two runs agree.
	const FCataclysmDayReport AfterTheOpening = OnDayZero->AdvanceDay();
	TestEqual(TEXT("the first day advanced is day 1"), AfterTheOpening.Day, 1);
	TestFalse(TEXT("and does not surge again"), AfterTheOpening.bSurged);
	TestEqual(TEXT("so twenty-four stand on day 1"), OnDayZero->DungeonCount(), 24);
	for (const FCataclysmDungeon& Early : OnDayZero->Dungeons)
	{
		TestEqual(FString::Printf(TEXT("dungeon %d's timer on day 1 is the day-1 run's"), Early.DungeonId),
				  OnDayZero->Clock->DaysUntilResolveFor(Early.DungeonId),
				  OnDayOne->Clock->DaysUntilResolveFor(Early.DungeonId), 0.0001f);
	}
	TestEqual(TEXT("the run's stream has made the same draws by day 1"),
			  OnDayZero->Stream.GetCurrentSeed(), OnDayOne->Stream.GetCurrentSeed());
	TestEqual(TEXT("the Cataclysm stream too"),
			  OnDayZero->CataclysmStream.GetCurrentSeed(), OnDayOne->CataclysmStream.GetCurrentSeed());
	TestEqual(TEXT("and the modifier stream"),
			  OnDayZero->ModifierStream.GetCurrentSeed(), OnDayOne->ModifierStream.GetCurrentSeed());

	// NOTHING FOR A RUN PAST DAY 0, OR NEVER BEGUN.
	TestFalse(TEXT("a run on day 1 fires no opening surge"), OnDayOne->FireOpeningSurge().bSurged);
	UCataclysmEmpireRun* PastDayZero = MakeRun(/* Seed */ 7);
	PastDayZero->Clock->Day = 1;
	const FCataclysmDayReport PastReport = PastDayZero->FireOpeningSurge();
	TestFalse(TEXT("nor does one whose clock is past day 0 with none fired"), PastReport.bSurged);
	TestEqual(TEXT("which stands nothing"), PastDayZero->DungeonCount(), 0);
	UCataclysmEmpireRun* NotBegun = NewObject<UCataclysmEmpireRun>();
	TestFalse(TEXT("and a run never begun fires nothing"), NotBegun->FireOpeningSurge().bSurged);

	// HERETIC OPENS WITH trunc(24 x 1.25) = 30, WHICH IS ALSO THE MOST ONE SURGE BRINGS, AND ALL OF THEM LAND.
	UCataclysmEmpireRun* Heretic = MakeRun(/* Seed */ 7, ECataclysmSurgeMode::Accelerating, /* Heretic */ 2);
	const int32 HereticDue = Heretic->Surges->DungeonsInNextSurge();
	const FCataclysmDayReport HereticOpening = Heretic->FireOpeningSurge();
	TestEqual(TEXT("a Heretic run's opening wave is thirty"), HereticDue, 30);
	TestEqual(TEXT("and all thirty land on day 0"), HereticOpening.Spawned.Num(), 30);
	return true;
}

// ---------------------------------------------------------------------------
// What a dungeon costs a city
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunBiteTest,
	"Cataclysm.EmpireRun.ADungeonResolvingTakesExactlyItsPointsOfDefence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunBiteTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	int32 BitesChecked = 0;
	int32 BesiegedBitesChecked = 0;

	// TWO HUNDRED DAYS, WATCHING EVERY RESOLVE. Which dungeon resolves on which
	// day depends on the roll; what must hold whatever the roll was is that the
	// defence lost is exactly the dungeon's own damage in POINTS, scaled by how
	// deep it is. The city's own maximum is deliberately not in that expression
	// -- issue #1331 -- and this test was renamed when it left.
	for (int32 Days = 0; Days < 200; ++Days)
	{
		const TArray<float> Before = DefenceSnapshot(*Run);

		// Read the dungeons before the day, because a city falling absorbs them.
		TMap<int32, FCataclysmDungeon> Standing;
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			Standing.Add(Dungeon.DungeonId, Dungeon);
		}

		const FCataclysmDayReport Report = Run->AdvanceDay();

		// Gather what each city was bitten for today, so several dungeons
		// resolving on one city are added up rather than compared one at a time.
		TMap<int32, float> Expected;
		for (const int32 DungeonId : Report.Resolved)
		{
			const FCataclysmDungeon* Dungeon = Standing.Find(DungeonId);
			if (Dungeon == nullptr)
			{
				continue;
			}

			Expected.FindOrAdd(Dungeon->CityId) +=
				Dungeon->DefenceDamage * Dungeon->BiteScale();
		}

		// AND WHAT EACH QUEST TIMER HIT ITS HOST FOR. Since 2026-10-13 a Quest
		// dungeon's timer hits a standing host with the ORDINARY row of the
		// host's tier at a scale of one -- `SpecFor(Basic, Host->Tier)` in
		// `UCataclysmEmpireRun::ResolveDungeon` -- and not with its own row,
		// which is nought. The Quest dungeon's id is in `Resolved`, so the loop
		// above gives its city an entry of nought; this adds the hit to the
		// city it actually landed on. `QuestHits` holds one city id per hit, so
		// a city hit by two Quest timers is added twice, as the code takes it
		// twice. No city in this run has bought a resistance, so the row is
		// what `Map->Damage` takes, the same as for the ordinary bite above.
		// A host that fell is skipped below with every other fallen city.
		//
		// THIS WAS A FAULT IN THE TEST FROM 2026-10-13 UNTIL 2026-10-21. It
		// printed, on day 46, "Outpost (-1,-2) lost 70.00 defence, which is its
		// dungeons' damage in points" against an expected nought. It was
		// exposed by the larger waves of 2026-10-20, which moved the run's
		// random stream onto days with a Quest hit. Ruled by the coordinating
		// session, 2026-10-21; `docs/DECISIONS.md`, the entry of 2026-10-20.
		for (const int32 HostId : Report.QuestHits)
		{
			const FCataclysmCity* Host = Run->Map->Find(HostId);
			if (Host == nullptr)
			{
				continue;
			}

			Expected.FindOrAdd(HostId) += UCataclysmSurgeScheduler::SpecFor(
				ECataclysmDungeonType::Basic, Host->Tier).DefenceDamage;
		}

		for (const TPair<int32, float>& Pair : Expected)
		{
			const FCataclysmCity* City = Run->Map->Find(Pair.Key);
			if (City == nullptr)
			{
				continue;
			}

			if (City->bFallen)
			{
				// It fell today. Its defence is zeroed by the fall rather than
				// left at whatever the bite reduced it to, so the arithmetic
				// below does not apply. The fall itself is a separate test.
				continue;
			}

			const float Lost = Before[Pair.Key] - City->Defence;

			// THE CITY'S MAXIMUM IS NOT IN THIS EXPRESSION, and that absence is
			// the whole of issue #1331. It used to read
			// `City->MaxDefence * Pair.Value`.
			const float Points = Pair.Value;

			// A BESIEGED CITY LOSES MORE THAN THE RESOLVE, AND THAT IS CORRECT.
			// A Siege takes its own share of its host every day whether or not
			// anything resolved, so on a day that also carries a resolve the
			// city loses both. This test is about what a RESOLVE takes, so a
			// besieged city is checked for the weaker property instead: it lost
			// at least the resolve's points, and strictly more than them. How
			// much more is pinned by the Siege's own tests further down this
			// file, and writing that arithmetic out again here would only
			// duplicate the code under test.
			if (Report.Besieged.Contains(Pair.Key))
			{
				TestTrue(FString::Printf(
					TEXT("on day %d, besieged %s lost %.2f defence, more than "
						 "the %.2f its resolves alone would take"),
					Report.Day, *City->Name, Lost, Points),
					Lost > Points);

				++BesiegedBitesChecked;
				continue;
			}

			TestEqual(FString::Printf(
				TEXT("on day %d, %s lost %.2f defence, which is its dungeons' "
					 "damage in points"),
				Report.Day, *City->Name, Lost),
				Lost, Points, 0.01f);

			++BitesChecked;
		}
	}

	// AND SOMETHING ACTUALLY HAPPENED. Without this the loop above would pass
	// on a run where no dungeon ever resolved, which is the failure it exists to
	// catch.
	TestTrue(FString::Printf(
		TEXT("%d bites were checked over two hundred days"), BitesChecked),
		BitesChecked > 5);

	// THE SECOND CONTROL, ADDED WITH THE SIEGE. If every resolve in two hundred
	// days happened to land on a besieged city, the exact check above would have
	// been skipped every time and the count above would be the thing that
	// noticed. This says plainly how the two hundred days split, so a future
	// change that quietly moved every resolve into the besieged branch shows up
	// as a number rather than as silence.
	AddInfo(FString::Printf(
		TEXT("%d resolves on unbesieged cities, %d on besieged ones"),
		BitesChecked, BesiegedBitesChecked));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunPersistTest,
	"Cataclysm.EmpireRun.AnIgnoredDungeonBitesTheSameCityAgainAndAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunPersistTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	TMap<int32, int32> TimesResolved;

	for (int32 Days = 0; Days < 400; ++Days)
	{
		const FCataclysmDayReport Report = Run->AdvanceDay();

		for (const int32 DungeonId : Report.Resolved)
		{
			++TimesResolved.FindOrAdd(DungeonId);
		}
	}

	// A DUNGEON THAT RESOLVES DOES NOT GO AWAY. This is what lets an ignored
	// city actually die rather than being nibbled once and left alone, and it is
	// the reason `bDungeonPersistsAfterResolve` exists.
	int32 RepeatOffenders = 0;
	for (const TPair<int32, int32>& Pair : TimesResolved)
	{
		if (Pair.Value > 1)
		{
			++RepeatOffenders;
		}
	}

	TestTrue(FString::Printf(
		TEXT("%d of %d dungeons resolved more than once in four hundred days"),
		RepeatOffenders, TimesResolved.Num()),
		RepeatOffenders > 0);

	// AND CITIES ARE ACTUALLY DYING BY NOW.
	TestTrue(FString::Printf(
		TEXT("%d cities have been lost in four hundred unattended days"),
		Run->Map->FallenCityCount()),
		Run->Map->FallenCityCount() > 0);

	return true;
}

// ---------------------------------------------------------------------------
// A city falling
// ---------------------------------------------------------------------------

/**
 * A city falling opens the lane behind it, absorbs its dungeons, and may fire
 * a surge.
 *
 * AN UNATTENDED RUN FROM SEED 1, watched until a city has fallen on three
 * separate days or 600 days have passed.
 *
 * EVERY FALL OPENS THE LANE AND ABSORBS THE ORDINARY DUNGEONS. Those are
 * asserted on every city that falls. A QUEST DUNGEON IS NOT ABSORBED, since
 * 2026-10-21: it moves, or with nowhere to go stays, and what is asserted of
 * it is that it is still on the map and on the clock and was not counted.
 *
 * EVERY FALL FIRES A SURGE, ONE FOR EACH CITY LOST, since the owner's ruling
 * of 2026-11-24 on issue #2865, verbatim "surges from cities falling should
 * happen regardless". On every fall day this test asserts exactly that many
 * surges, and one more when the clock's was due at the top of the day. From
 * issue #2380 until then a fall fired one only when the last surge was at
 * least 25 days behind, and this test, then named
 * `ACityFallingOpensALaneAbsorbsItsDungeonsAndMayFireASurge`, asserted a surge
 * only on a fall day where one was due. Until 2026-10-13 it was named
 * `ACityFallingOpensALaneFiresASurgeAndAbsorbsItsDungeons`.
 *
 * ONE FALL IS CONSTRUCTED, since issue #2749 (B9). See the comment in the test.
 *
 * WHERE EVERYTHING STANDS: nowhere. No actor and no world; a run is an object.
 */
namespace CataclysmEmpireRunTest
{
	// DECLARED HERE AND DEFINED FURTHER DOWN THIS FILE, for the constructed fall in the test below (issue #2749, B9).
	void PlaceDungeon(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type,
					  ECataclysmDungeonSubType SubType, const FCataclysmCity& City, float ResolveDays);
	void GiveDamageAndDaysLeft(UCataclysmEmpireRun& Run, int32 DungeonId, float DefencePoints,
							   float PopulationPoints, float DaysLeft);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallMaySurgeTest,
	"Cataclysm.EmpireRun.ACityFallingOpensALaneAbsorbsItsDungeonsAndFiresOneSurgeForEachCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallMaySurgeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	int32 FallsSeen = 0;

	// A FALL WITH A FALL'S SURGE DUE, CONSTRUCTED, since issue #2749 (B9), as the coordinating session ruled on
	// 2026-11-19: "Rebuild the set-up so at least one fall happens with a fall's surge due ... a constructed state is
	// better". With an Outpost's ordinary dungeons 5 to 10 floors, their timers run out about 15 to 30 days after the
	// wave that brought them, so in window outpost-depth-w1 this seed's falls in six hundred days -- four -- all came
	// inside the 25 days after a surge, and it printed "0 of the 4 days a city fell had a fall's surge due and
	// surged". So at the start of day 2, after the opening wave of day 1, a feller is put on the first standing
	// Outpost, carrying five times an Outpost's whole defence (`FallSurgeFellingPoints`' figure, defined further down)
	// and a timer that runs out on day 30: 29 days after the last surge, with the clock's own next surge on day 91.
	// Its fall is checked as every other fall is. SINCE ISSUE #2865 EVERY FALL HAS ITS SURGE DUE, so the constructed
	// fall is no longer needed for that; it is kept so the run has a fall on a day written down, and the run up to it
	// is the one this test saw before.
	const int32 ConstructedFellerId = 9590;
	constexpr float ConstructedFellingPoints = 5000.0f;
	constexpr int32 ConstructedFallDay = 30;
	int32 ConstructedCityId = INDEX_NONE;
	int32 ConstructedCityFellOnDay = INDEX_NONE;

	// WATCHED UNTIL THREE FALL DAYS HAVE BEEN SEEN AND THE CONSTRUCTED FALL IS AMONG
	// THEM, still bounded at six hundred days. From 2026-10-21 until issue #2865
	// the loop also waited for a fall with a fall's surge due; every fall has one
	// now.
	for (int32 Days = 0;
		 Days < 600 && (FallsSeen < 3 || ConstructedCityFellOnDay == INDEX_NONE);
		 ++Days)
	{
		// THE CONSTRUCTED FELLER, at the start of day 2: see above.
		if (ConstructedCityId == INDEX_NONE && Run->Day() == 1)
		{
			if (!TestEqual(TEXT("set-up: the opening wave fired on day 1, so day 30 is 29 days after the last surge"),
						   Run->Surges->LastSurgeDay, 1))
			{
				return false;
			}
			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
				{
					ConstructedCityId = City.CityId;
					PlaceDungeon(*Run, ConstructedFellerId, ECataclysmDungeonType::Basic,
								 ECataclysmDungeonSubType::None, City, static_cast<float>(ConstructedFallDay - 1));
					GiveDamageAndDaysLeft(*Run, ConstructedFellerId, ConstructedFellingPoints, 0.0f,
										  static_cast<float>(ConstructedFallDay - 1));
					// AND AN ORDINARY DUNGEON ON THE PILLAR THAT NEVER RUNS OUT, so no empty-board wave lands on a day a
					// city falls (issue #2865: no least interval holds it back since 2026-11-23). It takes no random
					// draw and is never a target, so the run is the one this test saw before. The Pillar's own city
					// is never among the falls; `HoldTheBoard`, further down this file, does the same.
					PlaceDungeon(*Run, ConstructedFellerId + 1, ECataclysmDungeonType::Basic,
								 ECataclysmDungeonSubType::None, *Run->Map->Find(Run->Map->PillarId), 10000.0f);
					break;
				}
			}
			if (!TestNotEqual(TEXT("set-up: a standing Outpost took the constructed feller"), ConstructedCityId,
							  static_cast<int32>(INDEX_NONE)))
			{
				return false;
			}
		}

		// What was standing where, before the day, and which were Quest
		// dungeons.
		TMap<int32, TArray<int32>> StandingOn;
		TSet<int32> QuestDungeons;
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			StandingOn.FindOrAdd(Dungeon.CityId).Add(Dungeon.DungeonId);

			if (Dungeon.Type == ECataclysmDungeonType::Quest)
			{
				QuestDungeons.Add(Dungeon.DungeonId);
			}
		}

		const int32 SurgesBefore = Run->Surges->SurgesFired;

		// WHETHER THE CLOCK'S SURGE FIRES AT THE TOP OF THE DAY, ASKED BEFORE IT.
		// `AdvanceDay` asks `IsDue` about the clock's day plus one before anything
		// else, so the same question asked here gets the same answer.
		const int32 DayAboutToBegin = Run->Day() + 1;
		const bool bClockIsDue = Run->Surges->IsDue(DayAboutToBegin);

		const FCataclysmDayReport Report = Run->AdvanceDay();

		if (Report.Fallen.IsEmpty())
		{
			continue;
		}

		++FallsSeen;
		if (ConstructedCityId != INDEX_NONE && Report.Fallen.Contains(ConstructedCityId))
		{
			ConstructedCityFellOnDay = Report.Day;
		}

		for (const int32 CityId : Report.Fallen)
		{
			const FCataclysmCity* City = Run->Map->Find(CityId);
			if (!TestNotNull(TEXT("a fallen city exists"), City))
			{
				return false;
			}

			TestTrue(FString::Printf(TEXT("%s has fallen"), *City->Name),
					 City->bFallen);
			TestEqual(FString::Printf(
				TEXT("%s has nothing left defending it"), *City->Name),
				City->Defence, 0.0f);

			// THE LANE BEHIND IT IS OPEN. Every city it was shielding can now be
			// attacked, which is the whole consequence of losing one.
			for (const int32 Behind : City->Inward)
			{
				const FCataclysmCity* Sealed = Run->Map->Find(Behind);
				if (Sealed != nullptr && !Sealed->bFallen)
				{
					TestTrue(FString::Printf(
						TEXT("%s behind it is now exposed"), *Sealed->Name),
						Run->Map->IsExposed(Behind));
				}
			}

			// AND EVERY ORDINARY DUNGEON THAT WAS ON IT IS GONE, REPLACED BY THE
			// ONE THE CITY BECAME. Until issue #1324 this asserted that nothing
			// at all was left standing, which was true while a fall only
			// removed dungeons. A fallen city is now a Dungeon City standing on
			// itself, so the count is one rather than zero -- and it is checked
			// to BE that dungeon rather than merely counted, because a count of
			// one would also pass if an absorbed dungeon had been left behind.
			//
			// **AND A QUEST DUNGEON WITH NOWHERE TO GO MAY STAND THERE TOO**,
			// since 2026-10-21: a fall moves a Quest dungeon to the nearest city
			// that will take it, and one that finds none stays on the ruin.
			// Until then this asserted that exactly one dungeon stood there. It
			// now asserts exactly one Dungeon City and nothing else but Quest
			// dungeons.
			const TArray<int32> Standing = Run->DungeonsOn(CityId);

			int32 DungeonCitiesHere = 0;
			int32 NeitherHere = 0;

			for (const int32 StandingId : Standing)
			{
				const FCataclysmDungeon* Left = Run->FindDungeon(StandingId);
				if (!TestNotNull(TEXT("and it is on the map"), Left))
				{
					continue;
				}

				if (Left->Type == ECataclysmDungeonType::FallenCity)
				{
					++DungeonCitiesHere;
				}
				else if (Left->Type != ECataclysmDungeonType::Quest)
				{
					++NeitherHere;
				}
			}

			TestEqual(FString::Printf(
				TEXT("%s became one Fallen City standing on it"), *City->Name),
				DungeonCitiesHere, 1);
			TestEqual(FString::Printf(
				TEXT("and nothing but a Quest dungeon with nowhere to go stands on %s beside it"),
				*City->Name),
				NeitherHere, 0);

			if (const TArray<int32>* WasStanding = StandingOn.Find(CityId))
			{
				for (const int32 DungeonId : *WasStanding)
				{
					// A QUEST DUNGEON IS NOT ABSORBED, since 2026-10-21. It was
					// moved -- by this fall, or by its own timer earlier in the
					// day -- and every move is in `Relocated`; or it stayed on
					// the fallen city because nothing would take it. Either way
					// it is still on the map and on the clock.
					if (QuestDungeons.Contains(DungeonId))
					{
						TestFalse(FString::Printf(
							TEXT("quest dungeon %d was not recorded as absorbed"),
							DungeonId),
							Report.Absorbed.Contains(DungeonId));

						const FCataclysmDungeon* Quest = Run->FindDungeon(DungeonId);
						if (TestNotNull(FString::Printf(
								TEXT("and quest dungeon %d is still on the map"),
								DungeonId), Quest))
						{
							TestTrue(FString::Printf(
								TEXT("and quest dungeon %d either stayed on %s or is in the day's moves"),
								DungeonId, *City->Name),
								Quest->CityId == CityId
									|| Report.Relocated.Contains(DungeonId));
						}

						TestNotEqual(FString::Printf(
							TEXT("and quest dungeon %d is still on the clock"),
							DungeonId),
							Run->Clock->DaysUntilResolveFor(DungeonId), -1.0f);

						continue;
					}

					TestTrue(FString::Printf(
						TEXT("dungeon %d was recorded as absorbed"), DungeonId),
						Report.Absorbed.Contains(DungeonId));
					TestNull(FString::Printf(
						TEXT("and dungeon %d is off the map"), DungeonId),
						Run->FindDungeon(DungeonId));
					TestEqual(FString::Printf(
						TEXT("and dungeon %d is off the clock"), DungeonId),
						Run->Clock->DaysUntilResolveFor(DungeonId), -1.0f);
				}
			}
		}

		// EVERY CITY THAT FELL FIRED A SURGE OF ITS OWN, since the owner's ruling of
		// 2026-11-24 on issue #2865. So the day's surges are exactly one for each city
		// that fell, and one more when the clock's was due at the top of the day.
		// NOTHING ELSE CAN FIRE ONE HERE: the ordinary dungeon on the Pillar holds the
		// board from day 2, so no empty-board wave comes. From issue #2380 until then
		// a fall's surge waited 25 days on the last; this asserted a surge only on a
		// fall day where one was due, and one surge however many cities fell, because
		// a second fall the same day came nought days after the first's surge.
		const int32 SurgesExpected = Report.Fallen.Num() + (bClockIsDue ? 1 : 0);
		TestTrue(FString::Printf(TEXT("day %d, a day %d cities fell, surged"), Report.Day, Report.Fallen.Num()),
				 Report.bSurged);
		TestEqual(FString::Printf(TEXT("day %d: one surge for each city that fell, and the clock's when it was due"),
								  Report.Day),
				  Run->Surges->SurgesFired - SurgesBefore, SurgesExpected);
		TestEqual(FString::Printf(TEXT("day %d: and the day's report counts the same"), Report.Day),
				  Report.Surges, SurgesExpected);
	}

	TestTrue(FString::Printf(
		TEXT("%d cities fell within six hundred unattended days"), FallsSeen),
		FallsSeen >= 1);

	// AND THE CONSTRUCTED FALL CAME ON ITS DAY, so the set-up above did what it says.
	TestEqual(FString::Printf(TEXT("the constructed feller's city, %d, fell on day %d"), ConstructedCityId,
							  ConstructedFallDay),
			  ConstructedCityFellOnDay, ConstructedFallDay);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunLostTest,
	"Cataclysm.EmpireRun.AnUnattendedEmpireAlwaysLosesThePathToThePillar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunLostTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// THE WHOLE POINT OF THE LAYER, AND THE ONE THING NONE OF THE THREE PIECES
	// COULD SHOW ON ITS OWN. Nobody clears a dungeon, so the Cataclysm walks in.
	// If this ever stops happening the empire game is decoration.
	//
	// FIVE SEEDS, NOT ONE. A single seed could lose by luck; the claim is that
	// there is no run in which ignoring the empire is survivable.
	for (int32 Seed = 1; Seed <= 5; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		int32 LostOn = INDEX_NONE;

		for (int32 Days = 0; Days < 2000; ++Days)
		{
			const FCataclysmDayReport Report = Run->AdvanceDay();

			if (Report.bPillarExposed)
			{
				LostOn = Report.Day;
				break;
			}
		}

		if (!TestTrue(FString::Printf(
			TEXT("seed %d loses the path to the Pillar within 2000 days"), Seed),
			LostOn != INDEX_NONE))
		{
			continue;
		}

		TestTrue(TEXT("the run is lost"), Run->IsLost());
		TestEqual(TEXT("no cities stand between the Cataclysm and the Pillar"),
				  Run->Map->DistanceToDefeat(), 0);

		// AND IT GOT THERE BY LOSING A LANE, NOT BY LOSING EVERYTHING. A run
		// that had to lose all 24 cities first would mean the lane rule was
		// doing nothing.
		TestTrue(FString::Printf(
			TEXT("seed %d lost on day %d having lost %d of 24 cities"),
			Seed, LostOn, Run->Map->FallenCityCount()),
			Run->Map->FallenCityCount() < 24);

		// A SANCTUARY IS WHAT OPENS THE PILLAR. Nothing else can.
		bool bASanctuaryFell = false;
		for (const FCataclysmCity& City : Run->Map->Cities)
		{
			bASanctuaryFell = bASanctuaryFell
				|| (City.bFallen && City.Tier == ECataclysmCityTier::Sanctuary);
		}

		TestTrue(TEXT("and a Sanctuary is what fell to open it"), bASanctuaryFell);
	}

	return true;
}

// ---------------------------------------------------------------------------
// The run is one thing, and it is reproducible
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSeedTest,
	"Cataclysm.EmpireRun.TheSameSeedGivesTheSameRunAndADifferentOneDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSeedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* First = MakeRun(11);
	UCataclysmEmpireRun* Again = MakeRun(11);
	UCataclysmEmpireRun* Other = MakeRun(12);

	for (int32 Days = 0; Days < 300; ++Days)
	{
		const FCataclysmDayReport A = First->AdvanceDay();
		const FCataclysmDayReport B = Again->AdvanceDay();

		TestEqual(FString::Printf(TEXT("day %d spawns the same count"), A.Day),
				  B.Spawned.Num(), A.Spawned.Num());
		TestEqual(FString::Printf(TEXT("day %d resolves the same count"), A.Day),
				  B.Resolved.Num(), A.Resolved.Num());
		TestEqual(FString::Printf(TEXT("day %d loses the same cities"), A.Day),
				  B.Fallen.Num(), A.Fallen.Num());

		for (int32 Index = 0; Index < A.Fallen.Num(); ++Index)
		{
			TestEqual(TEXT("and the same city by number"),
					  B.Fallen[Index], A.Fallen[Index]);
		}

		Other->AdvanceDay();
	}

	TestEqual(TEXT("after three hundred days both runs stand where the other "
				   "does"),
			  Again->Map->FallenCityCount(), First->Map->FallenCityCount());
	TestEqual(TEXT("with the same number of dungeons on the map"),
			  Again->DungeonCount(), First->DungeonCount());
	TestEqual(TEXT("and the same distance from defeat"),
			  Again->Map->DistanceToDefeat(), First->Map->DistanceToDefeat());

	// AND THE MAPS THEMSELVES ARE THE SAME PICTURE.
	TestEqual(TEXT("the two empires look identical"),
			  Again->Map->Render(), First->Map->Render());

	// EVERY DUNGEON THAT STANDS, BY KIND, SUB-TYPE, FLOORS, CITY AND THE DAY IT CAME, since 2027-01-01: with 24 dungeons a
	// surge and nobody clearing one, every city but the Pillar has fallen after three hundred days for either seed, so
	// the map's picture is the same for both seeds and only what stands on it tells them apart.
	const auto StandingOn = [](const UCataclysmEmpireRun& Run)
	{
		FString Text;
		for (const FCataclysmDungeon& Each : Run.Dungeons)
		{
			Text += FString::Printf(TEXT("%d/%d, %d floors on %d since %d; "), static_cast<int32>(Each.Type),
									static_cast<int32>(Each.SubType), Each.Floors, Each.CityId, Each.SpawnedDay);
		}
		return Text;
	};
	TestEqual(TEXT("with the same dungeons on them"), StandingOn(*Again), StandingOn(*First));

	// A DIFFERENT SEED IS A DIFFERENT RUN. Without this the checks above would
	// pass on a run that ignored its seed entirely.
	TestNotEqual(TEXT("a different seed gives a different empire"), StandingOn(*Other), StandingOn(*First));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunManyDaysTest,
	"Cataclysm.EmpireRun.AdvancingManyDaysAtOnceIsTheSameAsOneAtATime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunManyDaysTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// WHAT THIS GUARDS AGAINST IS A CALLER SKIPPING TIME. Almost nothing in this
	// game costs one day -- walking a 40-floor dungeon costs 40, dying costs 5 to
	// 15 -- so a caller that added 40 to the day would skip 40 days of surges,
	// resolves and city falls.
	UCataclysmEmpireRun* OneAtATime = MakeRun(21);
	UCataclysmEmpireRun* AllAtOnce = MakeRun(21);

	for (int32 Days = 0; Days < 250; ++Days)
	{
		OneAtATime->AdvanceDay();
	}

	const TArray<FCataclysmDayReport> Reports = AllAtOnce->AdvanceDays(250);

	if (!TestEqual(TEXT("two hundred and fifty days give two hundred and fifty "
					   "reports"), Reports.Num(), 250))
	{
		return false;
	}

	TestEqual(TEXT("the last report is day 250"), Reports.Last().Day, 250);
	TestEqual(TEXT("both runs are on day 250"),
			  AllAtOnce->Day(), OneAtATime->Day());
	TestEqual(TEXT("both empires look the same"),
			  AllAtOnce->Map->Render(), OneAtATime->Map->Render());
	TestEqual(TEXT("with the same dungeons standing"),
			  AllAtOnce->DungeonCount(), OneAtATime->DungeonCount());
	TestEqual(TEXT("and the same number of surges behind them"),
			  AllAtOnce->Surges->SurgesFired, OneAtATime->Surges->SurgesFired);

	// AND ZERO OR FEWER DAYS PASSES NO TIME AT ALL.
	const int32 DayBefore = AllAtOnce->Day();
	TestEqual(TEXT("no days gives no reports"), AllAtOnce->AdvanceDays(0).Num(), 0);
	TestEqual(TEXT("a negative number gives none either"),
			  AllAtOnce->AdvanceDays(-5).Num(), 0);
	TestEqual(TEXT("and the day has not moved"), AllAtOnce->Day(), DayBefore);

	return true;
}

// ---------------------------------------------------------------------------
// Clearing a dungeon
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunClearTest,
	"Cataclysm.EmpireRun.ClearingADungeonTakesItOffTheMapAndOffTheClock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunClearTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	const FCataclysmDayReport First = Run->AdvanceDay();

	// THE OPENING WAVE.
	if (!TestEqual(TEXT("twenty-four dungeons are standing"), Run->DungeonCount(), 24))
	{
		return false;
	}

	const int32 DungeonId = First.Spawned[0];
	const FCataclysmDungeon* Dungeon = Run->FindDungeon(DungeonId);
	if (!TestNotNull(TEXT("the first one is on the map"), Dungeon))
	{
		return false;
	}

	// NOTHING IS COUNTED BEFORE ANYTHING IS BEATEN. Issue #1324 slice 5. A
	// counter that started at something would make every figure below wrong by
	// a constant and look right.
	TestEqual(TEXT("no dungeons are cleared yet"), Run->DungeonsCleared, 0);
	TestEqual(TEXT("nor ordinary ones"), Run->BasicDungeonsCleared, 0);
	TestEqual(TEXT("nor quest objectives"), Run->QuestObjectives, 0);

	const ECataclysmDungeonType Kind = Dungeon->Type;

	TestTrue(TEXT("it is cleared"), Run->ClearDungeon(DungeonId));

	// BOTH LISTS, WHICH IS THE WHOLE REASON THIS IS A METHOD RATHER THAN A
	// CALLER REACHING INTO TWO ARRAYS. A dungeon left on the clock would keep
	// biting a city that no longer has a dungeon on it.
	TestNull(TEXT("it is off the map"), Run->FindDungeon(DungeonId));
	TestEqual(TEXT("and off the clock"),
			  Run->Clock->DaysUntilResolveFor(DungeonId), -1.0f);
	TestEqual(TEXT("twenty-three are left"), Run->DungeonCount(), 23);
	TestEqual(TEXT("and the clock is counting twenty-three down"),
			  Run->Clock->Timers.Num(), 23);

	// AND THE RUN COUNTED IT. Which of the two other counters moved depends on
	// what a surge rolled, so the kind is read off the dungeon rather than
	// assumed: this test's seed landed a Basic dungeon first at waves of 5,
	// and a change to the roll must not turn that into a silent failure of
	// the wrong assertion. The opening wave of 12, since 2026-10-20, is such
	// a change: its seven extra target draws come before the first dungeon's
	// kind is drawn, and which kind that now is was not worked out here.
	TestEqual(TEXT("the run counted one dungeon cleared"),
			  Run->DungeonsCleared, 1);
	TestEqual(TEXT("and counted it as ordinary exactly when it was"),
			  Run->BasicDungeonsCleared,
			  Kind == ECataclysmDungeonType::Basic ? 1 : 0);
	TestEqual(TEXT("and as a quest objective exactly when it was"),
			  Run->QuestObjectives,
			  Kind == ECataclysmDungeonType::Quest ? 1 : 0);

	TestFalse(TEXT("clearing it twice does nothing"), Run->ClearDungeon(DungeonId));
	TestFalse(TEXT("nor does clearing one that never existed"),
			  Run->ClearDungeon(9999));

	// AND NEITHER OF THOSE IS COUNTED. A refused clear that still raised a
	// tally would let a caller earn quest objectives by asking twice.
	TestEqual(TEXT("a refused clear counts nothing"), Run->DungeonsCleared, 1);
	TestEqual(TEXT("nor as an ordinary one"), Run->BasicDungeonsCleared,
			  Kind == ECataclysmDungeonType::Basic ? 1 : 0);
	TestEqual(TEXT("nor as an objective"), Run->QuestObjectives,
			  Kind == ECataclysmDungeonType::Quest ? 1 : 0);

	// AND IT NEVER RESOLVES AGAIN. Two hundred days is long enough for its timer
	// to have run out several times over.
	//
	// MEASURED AS "THAT DUNGEON NEVER RESOLVES" RATHER THAN "THAT CITY LOSES NO
	// DEFENCE", because the surge on day 91 puts more dungeons on the map and
	// one of them may well land on the same city. A test written the second way
	// would fail for a reason that has nothing to do with clearing.
	bool bResolvedAgain = false;
	for (const FCataclysmDayReport& Report : Run->AdvanceDays(200))
	{
		bResolvedAgain = bResolvedAgain || Report.Resolved.Contains(DungeonId);
	}

	TestFalse(TEXT("the cleared dungeon never resolves again"), bResolvedAgain);

	return true;
}

// ---------------------------------------------------------------------------
// Spending part of a day
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunPartialDayTest,
	"Cataclysm.EmpireRun.PartsOfADayAddUpToWholeDaysAndNoMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunPartialDayTest::RunTest(const FString& Parameters)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 606, ECataclysmSurgeMode::Static);

	const int32 Started = Run->Day();

	// A FIFTY FLOOR DUNGEON COSTING TWO DAYS charges a twenty-fifth of a day a
	// floor. That is the case the whole feature exists for: an invested player
	// running a deep dungeon without paying its full time cost.
	const float PerFloor = 2.0f / 50.0f;

	// TWENTY-FOUR FLOORS IS UNDER A DAY, so no day passes at all.
	for (int32 Floor = 0; Floor < 24; ++Floor)
	{
		TestEqual(*FString::Printf(TEXT("floor %d passes no whole day"), Floor),
				  Run->SpendFloorTime(PerFloor).Num(), 0);
	}

	TestEqual(TEXT("after twenty-four floors the day has not moved"),
			  Run->Day(), Started);

	// THE TWENTY-FIFTH TIPS IT OVER, and the day that comes out is a real day:
	// its report is the same shape as one from `AdvanceDay`.
	const TArray<FCataclysmDayReport> Reports = Run->SpendFloorTime(PerFloor);

	if (!TestEqual(TEXT("the twenty-fifth floor spends one whole day"),
				   Reports.Num(), 1))
	{
		return false;
	}

	TestEqual(TEXT("and the day moved by exactly one"), Run->Day(),
			  Started + 1);
	TestEqual(TEXT("the report is for that day"), Reports[0].Day, Started + 1);

	// THE REST OF THE WALK COSTS THE SECOND DAY AND NOT A THIRD. Fifty floors at
	// a twenty-fifth of a day is two days, and a walk that quietly cost three
	// would be the upgrade failing to do what it says.
	int32 MoreDays = 0;
	for (int32 Floor = 25; Floor < 50; ++Floor)
	{
		MoreDays += Run->SpendFloorTime(PerFloor).Num();
	}

	TestEqual(TEXT("the whole fifty floor walk cost two days"), Run->Day(),
			  Started + 2);
	TestEqual(TEXT("one of which came from the second half"), MoreDays, 1);

	// A FLOOR COSTING MORE THAN A DAY SPENDS ALL OF IT AT ONCE, rather than
	// leaving the remainder to be paid by the next floor.
	const int32 BeforeBigStep = Run->Day();

	TestEqual(TEXT("a floor costing three days spends three"),
			  Run->SpendFloorTime(3.0f).Num(), 3);
	TestEqual(TEXT("and the day moved by three"), Run->Day(),
			  BeforeBigStep + 3);

	// NOTHING AND LESS THAN NOTHING PASS NO TIME. A caller with no rate should
	// pass zero, and a negative number can only be a mistake; winding the clock
	// back would give a player days they had already spent.
	const int32 BeforeNothing = Run->Day();

	TestEqual(TEXT("zero passes no time"), Run->SpendFloorTime(0.0f).Num(), 0);
	TestEqual(TEXT("and neither does a negative"),
			  Run->SpendFloorTime(-5.0f).Num(), 0);
	TestEqual(TEXT("so the day did not move"), Run->Day(), BeforeNothing);

	return true;
}

// ---------------------------------------------------------------------------
// A Siege costs its host something every day
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSiegeBitesDailyTest,
	"Cataclysm.EmpireRun.ASiegeTakesItsShareEveryDayAndOtherDungeonsTakeNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSiegeBitesDailyTest::RunTest(const FString& Parameters)
{
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWrittenWholeTest; // Issue #2928: this test reads the draw itself, so it holds the named list throughout.
	using namespace CataclysmEmpireRunTest;

	// THE CATACLYSM PINNED TO DEMONIC, whose Quest dungeons are Rifts and not Sieges, so every Siege here bites at the
	// full share this test states. Since the project owner's ruling of 2026-11-26 that a character draws the built
	// Cataclysms first (`UCataclysmRoster::OrderFor`), seed 1 faces War instead of Pestilence, and War's Quest dungeons
	// are Sieges that bite at `FCataclysmDungeon::QuestSiegeBiteShare`, a quarter: window dfb-w1 read exactly a quarter
	// of every figure below. The siege code is unchanged; the test had relied on which Cataclysm seed 1 happened to draw.
	int32 OrderSeed = INDEX_NONE;
	for (int32 Candidate = 1; Candidate <= 100 && OrderSeed == INDEX_NONE; ++Candidate)
	{
		if (UCataclysmRoster::OrderFor(Candidate)[0] == ECataclysmType::Demonic)
		{
			OrderSeed = Candidate;
		}
	}
	if (!TestTrue(TEXT("set-up: an order seed drawing Demonic first was found"), OrderSeed != INDEX_NONE))
	{
		return false;
	}
	const auto MakePinnedRun = [OrderSeed](int32 Seed)
	{
		UCataclysmEmpireRun* Pinned = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten3; // Issue #2928: the Cataclysms this run faces are named.
		Pinned->BeginForCharacter(Seed, OrderSeed);
		return Pinned;
	};

	// A SEED WHOSE FIRST WAVE CONTAINS A SIEGE, found by looking. Most seeds
	// have one, but not all: the first wave is 12 dungeons since 2026-10-20,
	// and this comment said "four" and "10 in 100" from earlier still.
	int32 SiegeSeed = INDEX_NONE;
	for (int32 Seed = 1; Seed <= 200 && SiegeSeed == INDEX_NONE; ++Seed)
	{
		UCataclysmEmpireRun* Trial = MakePinnedRun(Seed);
		Trial->AdvanceDay();

		for (const FCataclysmDungeon& Dungeon : Trial->Dungeons)
		{
			if (Dungeon.SubType == ECataclysmDungeonSubType::Siege)
			{
				SiegeSeed = Seed;
				break;
			}
		}
	}

	if (!TestTrue(TEXT("a seed whose first wave holds a Siege was found"),
				  SiegeSeed != INDEX_NONE))
	{
		return false;
	}

	UCataclysmEmpireRun* Run = MakePinnedRun(SiegeSeed);
	Run->AdvanceDay();

	// WHICH CITIES ARE BESIEGED, AND WHICH HOLD ONLY ORDINARY DUNGEONS. The
	// second list is the control: without it, a bite applied to every city with
	// any dungeon on it would pass every figure below.
	TSet<int32> Besieged;
	TSet<int32> Ordinary;

	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.SubType == ECataclysmDungeonSubType::Siege)
		{
			Besieged.Add(Dungeon.CityId);
		}
		else
		{
			Ordinary.Add(Dungeon.CityId);
		}
	}

	Ordinary = Ordinary.Difference(Besieged);

	if (!TestTrue(TEXT("at least one city is besieged"), Besieged.Num() > 0))
	{
		return false;
	}

	// A DAY WITH NO RESOLVES IN IT, so the only thing that can move a city's
	// defence is the Siege. Resolve timers are at least ten days plus the depth,
	// so the day after the first wave is safely clear of them.
	TMap<int32, float> DefenceBefore;
	TMap<int32, float> PopulationBefore;
	TMap<int32, float> MaxDefence;
	TMap<int32, float> MaxPopulation;

	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		DefenceBefore.Add(City.CityId, City.Defence);
		PopulationBefore.Add(City.CityId, City.Population);
		MaxDefence.Add(City.CityId, City.MaxDefence);
		MaxPopulation.Add(City.CityId, City.MaxPopulation);
	}

	const FCataclysmDayReport Report = Run->AdvanceDay();

	if (!TestEqual(TEXT("no dungeon resolved on the day measured"),
				   Report.Resolved.Num(), 0))
	{
		return false;
	}

	// THE FIGURE THE DESIGN DOCUMENT STATES: one per cent of the city's maximum
	// per day, plus 2.5 points for every day the Siege has already stood. The
	// day measured is the day after the wave landed, so exactly one day's growth
	// is in it. Written out from the constants rather than as 0.01 and 2.5, so a
	// change to either fails this rather than silently passing.
	const float Grown = UCataclysmEmpireRun::SiegeDamageGrowthPerDay * 1.0f;

	for (const int32 CityId : Besieged)
	{
		const FCataclysmCity* City = Run->Map->Find(CityId);
		if (!TestNotNull(TEXT("the besieged city is still on the map"), City))
		{
			continue;
		}

		TestEqual(*FString::Printf(
					  TEXT("city %d lost 1%% of its maximum defence plus a "
						   "day's growth"), CityId),
				  DefenceBefore[CityId] - City->Defence,
				  MaxDefence[CityId]
					  * UCataclysmEmpireRun::SiegeDefenceBitePerDay + Grown,
				  0.01f);

		TestEqual(*FString::Printf(
					  TEXT("city %d lost 1%% of its maximum population plus a "
						   "day's growth"), CityId),
				  PopulationBefore[CityId] - City->Population,
				  MaxPopulation[CityId]
					  * UCataclysmEmpireRun::SiegePopulationBitePerDay + Grown,
				  0.01f);

		TestTrue(*FString::Printf(TEXT("and the day's report names city %d"),
								  CityId),
				 Report.Besieged.Contains(CityId));
	}

	// THE CONTROL. A city carrying only ordinary dungeons loses nothing at all
	// on a day when nothing resolves. Every other dungeon is free until its
	// timer runs out, and that is what makes a Siege the one you cannot leave.
	for (const int32 CityId : Ordinary)
	{
		const FCataclysmCity* City = Run->Map->Find(CityId);
		if (City == nullptr)
		{
			continue;
		}

		TestEqual(*FString::Printf(
					  TEXT("city %d holds only ordinary dungeons and lost no "
						   "defence"), CityId),
				  City->Defence, DefenceBefore[CityId], 0.0001f);

		TestFalse(*FString::Printf(
					  TEXT("so the report does not name city %d"), CityId),
				  Report.Besieged.Contains(CityId));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSiegeAloneFellsACityTest,
	"Cataclysm.EmpireRun.ASiegesFlatShareIsOfTheMaximumAndNotTheRemainder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSiegeAloneFellsACityTest::RunTest(
	const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// WHY THIS TEST AND NOT ONLY THE ONE ABOVE. One per cent of what a city HAS
	// LEFT would never reach zero, and a test measuring a single day cannot tell
	// the two readings apart -- the first day's bite is the same either way.
	// This is the test that can: a hundred bites of one per cent of the maximum
	// empty a city, and a hundred bites of one per cent of the remainder leave
	// it at about 37% of where it started.
	UCataclysmEmpireRun* Run = MakeRun(1);

	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestNotNull(TEXT("the run has a map"), Map))
	{
		return false;
	}

	FCataclysmCity* City = nullptr;
	for (FCataclysmCity& Candidate : Map->Cities)
	{
		if (Candidate.Tier == ECataclysmCityTier::Outpost)
		{
			City = &Candidate;
			break;
		}
	}

	if (!TestNotNull(TEXT("an Outpost was found"), City))
	{
		return false;
	}

	const int32 CityId = City->CityId;
	const float StartingDefence = City->Defence;

	// BITTEN DIRECTLY, ONE DAY AT A TIME, rather than by standing a dungeon on
	// it and advancing a hundred days. Advancing days would fire surges, land
	// more dungeons and resolve timers, and the figure at the end would be the
	// sum of all of it rather than the Siege's own arithmetic.
	int32 DaysToEmpty = 0;
	for (int32 Day = 1; Day <= 200; ++Day)
	{
		const bool bFell = Map->Bite(
			CityId, UCataclysmEmpireRun::SiegeDefenceBitePerDay,
			UCataclysmEmpireRun::SiegePopulationBitePerDay);

		if (bFell)
		{
			DaysToEmpty = Day;
			break;
		}
	}

	// A RANGE AND NOT AN EXACT DAY, because a hundred subtractions of one per
	// cent of the maximum need not land exactly on zero in floating point, and a
	// test that demanded day 100 would be testing the rounding rather than the
	// rule. What discriminates the two readings is that it ENDS: one per cent of
	// the remainder would leave the city at about 37% after a hundred days and
	// above zero for ever, so any finite answer here rules that reading out.
	TestTrue(*FString::Printf(
				 TEXT("a Siege alone empties an untouched city, and did so on "
					  "day %d"), DaysToEmpty),
			 DaysToEmpty >= 100 && DaysToEmpty <= 101);

	TestTrue(TEXT("the city really did start full"),
			 StartingDefence > 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunOneSiegePerCityTest,
	"Cataclysm.EmpireRun.ACityNeverHoldsTwoSieges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunOneSiegePerCityTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// MANY RUNS, EACH WALKED FOR A LONG TIME. A single run rarely puts two
	// dungeons of any kind on one city early on; the rule only comes under
	// pressure once waves have been landing for a while, and the dungeon cap is
	// what stops it being impossible.
	int32 CitiesSeenWithASiege = 0;
	int32 RuledSecondSieges = 0;

	for (int32 Seed = 1; Seed <= 8; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		for (int32 Day = 0; Day < 500; ++Day)
		{
			Run->AdvanceDay();

			TMap<int32, int32> SiegesOn;

			for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.SubType == ECataclysmDungeonSubType::Siege)
				{
					++SiegesOn.FindOrAdd(Dungeon.CityId);
				}
			}

			for (const TPair<int32, int32>& Pair : SiegesOn)
			{
				++CitiesSeenWithASiege;

				if (Pair.Value > UCataclysmSurgeScheduler::SiegesPerCity)
				{
					// THE ONE WAY A CITY HOLDS TWO, RULED FOR WAR'S QUEST SIEGES (issue #51 slice B4): a War Quest
					// dungeon drawn onto a besieged city re-draws among the front's cities holding none, and with none
					// free it lands where it was drawn. So a second Siege is allowed only while every exposed city
					// holds one. Window b4-w1 (bundle 4) found seed 2 day 96 with two, which this test did not know.
					int32 FreeFrontCities = 0;
					for (const int32 Front : Run->Map->ExposedCities())
					{
						FreeFrontCities += SiegesOn.FindRef(Front) == 0 ? 1 : 0;
					}
					FString Which;
					for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
					{
						if (Dungeon.CityId == Pair.Key && Dungeon.SubType == ECataclysmDungeonSubType::Siege)
						{
							Which += FString::Printf(TEXT("dungeon %d (type %d, sent by %s, arrived day %d); "),
													 Dungeon.DungeonId, static_cast<int32>(Dungeon.Type),
													 *UCataclysmRoster::NameFor(Dungeon.Cataclysm).ToString(),
													 Dungeon.ArrivedDay);
						}
					}
					if (FreeFrontCities == 0)
					{
						++RuledSecondSieges;
						AddInfo(FString::Printf(TEXT("RULED SECOND SIEGE: seed %d day %d: city %d holds %d, every "
													 "exposed city besieged: %s"),
												Seed, Day, Pair.Key, Pair.Value, *Which));
						continue;
					}
					AddError(FString::Printf(
						TEXT("seed %d day %d: city %d holds %d Sieges with %d exposed cities holding none, and the "
							 "design allows %d: %s"),
						Seed, Day, Pair.Key, Pair.Value, FreeFrontCities,
						UCataclysmSurgeScheduler::SiegesPerCity, *Which));
					return false;
				}
			}
		}
	}

	// THE CONTROL. If no city ever held a Siege at all, the loop above would
	// have found no violation and proved nothing.
	TestTrue(TEXT("cities carrying a Siege were actually seen"),
			 CitiesSeenWithASiege > 0);
	AddInfo(FString::Printf(TEXT("SIEGES: %d city-days with a Siege, %d with a ruled second"), CitiesSeenWithASiege,
							RuledSecondSieges));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSiegeGrowsTest,
	"Cataclysm.EmpireRun.ASiegeHurtsMoreEachDayItIsLeftStanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSiegeGrowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// BUILT BY HAND RATHER THAN ROLLED. A run walked for many days would also be
	// taking resolve bites, landing new waves and losing cities, and the figure
	// at the end would be the sum of all of it. This stands one Siege on one
	// city and moves the clock, so the only thing that can change the damage is
	// the day count.
	UCataclysmEmpireRun* Run = MakeRun(1);

	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestNotNull(TEXT("the run has a map"), Map))
	{
		return false;
	}

	// THE PILLAR, WHICH IS THE DEEPEST POCKET ON THE MAP. Twenty thousand
	// defence takes 70 days of a growing Siege to empty, which leaves room to
	// measure several days without the city falling part way through.
	int32 CityId = INDEX_NONE;
	float MaxDefence = 0.0f;

	for (const FCataclysmCity& City : Map->Cities)
	{
		if (City.Tier == ECataclysmCityTier::Pillar)
		{
			CityId = City.CityId;
			MaxDefence = City.MaxDefence;
			break;
		}
	}

	if (!TestTrue(TEXT("the Pillar was found"), CityId != INDEX_NONE))
	{
		return false;
	}

	// EVERY OTHER DUNGEON REMOVED, so nothing else can bite anything. The wave
	// that lands on day one is not wanted here.
	Run->AdvanceDay();

	while (Run->DungeonCount() > 0)
	{
		Run->ClearDungeon(Run->Dungeons[0].DungeonId);
	}

	// ONE SIEGE, STANDING FROM TODAY. Its resolve timer is set far enough out
	// that it cannot run out during the days measured, so the only damage the
	// city takes is the daily one.
	FCataclysmDungeon Siege;
	Siege.DungeonId = 9000;
	Siege.SubType = ECataclysmDungeonSubType::Siege;
	Siege.CityId = CityId;
	Siege.Floors = 10;
	Siege.SpawnedDay = Run->Day();
	Siege.ResolveDays = 10000.0f;

	Run->Dungeons.Add(Siege);
	Run->Clock->AddDungeon(Siege.DungeonId, Siege.Floors);
	Run->Clock->SetResolveDays(Siege.DungeonId, Siege.ResolveDays);

	// FIVE DAYS, EACH MEASURED ON ITS OWN. The first day after it arrived is one
	// day's growth, and each later day is one more.
	TArray<float> Taken;

	for (int32 Step = 0; Step < 5; ++Step)
	{
		const FCataclysmCity* Before = Map->Find(CityId);
		const float DefenceBefore = Before ? Before->Defence : 0.0f;

		const FCataclysmDayReport Report = Run->AdvanceDay();

		if (!TestTrue(TEXT("nothing resolved on the day measured"),
					  Report.Resolved.IsEmpty()))
		{
			return false;
		}

		const FCataclysmCity* After = Map->Find(CityId);
		Taken.Add(DefenceBefore - (After ? After->Defence : 0.0f));
	}

	// TWO AND A HALF, WRITTEN OUT, BECAUSE THE DESIGN DOCUMENT SAYS 2.5. Every
	// other assertion in this test compares against
	// `UCataclysmEmpireRun::SiegeDamageGrowthPerDay`, and a test whose expected
	// value is read out of the same constant the code reads cannot notice that
	// the constant is wrong: setting it to zero would make this test expect no
	// growth, find no growth, and pass.
	//
	// FOUND BY BREAKING IT. A `prove_cpp_guard` run on 2026-09-05 set that
	// constant to zero and all fifteen tests in this file still passed. This
	// line and the strict comparison below are what that run was missing.
	//
	// IT WAS 10 UNTIL 2026-09-06, when the owner cut the growth on issue #1349.
	// This literal is the one that has to be edited by hand when it moves, and
	// that is the whole point of it being a literal.
	TestEqual(TEXT("the design's two and a half points a day"),
			  UCataclysmEmpireRun::SiegeDamageGrowthPerDay, 2.5f, 0.0001f);

	// EACH DAY TAKES EXACTLY THAT MUCH MORE THAN THE ONE BEFORE IT. Checked as
	// the difference between consecutive days rather than against an absolute
	// figure, so it does not depend on which day the Siege happened to arrive.
	for (int32 Step = 1; Step < Taken.Num(); ++Step)
	{
		// STRICTLY MORE, CHECKED SEPARATELY FROM HOW MUCH MORE. This one holds
		// whatever the constant is set to, so it fails for a Siege that stopped
		// growing even if somebody changed the number the line above pins.
		TestTrue(*FString::Printf(
					 TEXT("day %d took strictly more than day %d (%.1f against "
						  "%.1f)"),
					 Step + 1, Step, Taken[Step], Taken[Step - 1]),
				 Taken[Step] > Taken[Step - 1]);

		TestEqual(*FString::Printf(
					  TEXT("day %d took one growth step more defence than day "
						   "%d (%.1f against %.1f)"),
					  Step + 1, Step, Taken[Step], Taken[Step - 1]),
				  Taken[Step] - Taken[Step - 1],
				  UCataclysmEmpireRun::SiegeDamageGrowthPerDay, 0.01f);
	}

	// AND THE FIRST OF THEM IS THE FLAT SHARE PLUS ONE DAY'S GROWTH, which is
	// what pins where the counting starts. A Siege that grew from the day before
	// it arrived would take one growth step more on every one of these days and
	// the differences above would not notice.
	TestEqual(TEXT("the first day after it arrived is the flat share plus one "
				   "day's growth"),
			  Taken[0],
			  MaxDefence * UCataclysmEmpireRun::SiegeDefenceBitePerDay
				  + UCataclysmEmpireRun::SiegeDamageGrowthPerDay,
			  0.01f);

	return true;
}

/**
 * A Siege still takes a SHARE of the city's maximum, and that is a ruling.
 *
 * THE ONE THING ISSUE #1331 DELIBERATELY DID NOT CHANGE. Every dungeon resolve
 * became a number of points, because a share of the maximum divided out of how
 * long a city survived and made every city-health upgrade worthless. The project
 * owner was asked whether the Siege should follow and answered on 2026-09-05,
 * verbatim: "Keep it as a deliberate exception (Recommended)" -- a siege does
 * not care how thick your walls are.
 *
 * SO THIS TEST ASSERTS THE COST OF THAT RULING RATHER THAN ONLY EXPLAINING IT.
 * A city that bought `Architect_Increase_max_defense_by_20` loses a fifth MORE
 * defence to a Siege than one that did not, which reads exactly like the defect
 * #1331 was filed about and is the owner's decision.
 *
 * WITH THE CONTROL BESIDE IT: the same two cities lose identical points to an
 * ordinary dungeon resolving. Without the control this test would pass on an
 * implementation where nothing had changed at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSiegeIgnoresCityHealthTest,
	"Cataclysm.EmpireRun.CityHealthDoesNotProtectAgainstASiegeAndThatIsTheRuling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSiegeIgnoresCityHealthTest::RunTest(
	const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun(1);

	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestNotNull(TEXT("the run has a map"), Map))
	{
		return false;
	}

	// TWO OUTPOSTS, so the comparison is of the ceiling and not of the tier.
	TArray<int32> Outposts;
	for (const FCataclysmCity& City : Map->Cities)
	{
		if (City.Tier == ECataclysmCityTier::Outpost && Outposts.Num() < 2)
		{
			Outposts.Add(City.CityId);
		}
	}

	if (!TestEqual(TEXT("two Outposts were found"), Outposts.Num(), 2))
	{
		return false;
	}

	const int32 Plain = Outposts[0];
	const int32 Raised = Outposts[1];

	FCataclysmCityUpgrade Bigger;
	Bigger.RowName = FName(TEXT("Architect_Increase_max_defense_by_20"));
	Bigger.Effect = ECataclysmCityUpgradeEffect::MaxDefence;
	Bigger.Value = 0.2f;

	TestTrue(TEXT("the second Outpost buys a fifth more maximum defence"),
			 Map->AddUpgrade(Raised, Bigger));

	// EVERY ROLLED DUNGEON REMOVED, so nothing but the two hand-built Sieges can
	// touch either city. The wave that lands on day one is not wanted here.
	Run->AdvanceDay();

	while (Run->DungeonCount() > 0)
	{
		Run->ClearDungeon(Run->Dungeons[0].DungeonId);
	}

	// ONE SIEGE ON EACH, ARRIVING ON THE SAME DAY, so both carry exactly the
	// same growth and the only thing that can differ is the flat share.
	int32 NextId = 9100;
	for (const int32 CityId : { Plain, Raised })
	{
		FCataclysmDungeon Siege;
		Siege.DungeonId = NextId++;
		Siege.SubType = ECataclysmDungeonSubType::Siege;
		Siege.CityId = CityId;
		Siege.Floors = 10;
		Siege.SpawnedDay = Run->Day();
		Siege.ResolveDays = 10000.0f;

		Run->Dungeons.Add(Siege);
		Run->Clock->AddDungeon(Siege.DungeonId, Siege.Floors);
		Run->Clock->SetResolveDays(Siege.DungeonId, Siege.ResolveDays);
	}

	const float PlainBefore = Map->Find(Plain)->Defence;
	const float RaisedBefore = Map->Find(Raised)->Defence;
	const float PlainMax = Map->Find(Plain)->MaxDefence;
	const float RaisedMax = Map->Find(Raised)->MaxDefence;

	if (!TestEqual(TEXT("the raised city really is a fifth bigger"), RaisedMax,
				   PlainMax * 1.2f, 0.01f))
	{
		return false;
	}

	const FCataclysmDayReport Report = Run->AdvanceDay();

	if (!TestTrue(TEXT("nothing resolved on the day measured"),
				  Report.Resolved.IsEmpty()))
	{
		return false;
	}

	const float PlainLost = PlainBefore - Map->Find(Plain)->Defence;
	const float RaisedLost = RaisedBefore - Map->Find(Raised)->Defence;

	// ONE DAY'S GROWTH IN EACH, since both arrived on the same day.
	const float Grown = UCataclysmEmpireRun::SiegeDamageGrowthPerDay;

	TestEqual(TEXT("the plain city loses 1% of its own maximum plus the growth"),
			  PlainLost,
			  PlainMax * UCataclysmEmpireRun::SiegeDefenceBitePerDay + Grown,
			  0.01f);

	TestEqual(TEXT("and the raised city loses 1% of ITS larger maximum, which "
				   "is more"),
			  RaisedLost,
			  RaisedMax * UCataclysmEmpireRun::SiegeDefenceBitePerDay + Grown,
			  0.01f);

	// THE RULING, STATED AS A STRICT INEQUALITY. Buying city health makes a
	// Siege hurt MORE in absolute terms, not less. If this line ever fails, the
	// Siege has stopped being the exception and `docs/DECISIONS.md`, the owner's
	// 2026-09-05 ruling and `UCataclysmEmpireRun::ApplySiegeDamage` all need
	// revisiting -- it is not a test to relax.
	TestTrue(*FString::Printf(
				 TEXT("a Siege takes %.1f from the city with the bigger ceiling "
					  "and %.1f from the plain one"),
				 RaisedLost, PlainLost),
			 RaisedLost > PlainLost + 0.01f);

	// THE CONTROL: THE SAME TWO CITIES, HIT BY AN ORDINARY RESOLVE, LOSE THE
	// SAME POINTS. This is what changed in #1331, and without it the assertions
	// above would pass on the code as it was before.
	const FCataclysmDungeonSpec Spec = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);

	const float PlainBeforeResolve = Map->Find(Plain)->Defence;
	const float RaisedBeforeResolve = Map->Find(Raised)->Defence;

	Map->Damage(Plain, Spec.DefenceDamage, 0.0f);
	Map->Damage(Raised, Spec.DefenceDamage, 0.0f);

	TestEqual(TEXT("an ordinary resolve takes the same points from both"),
			  PlainBeforeResolve - Map->Find(Plain)->Defence,
			  RaisedBeforeResolve - Map->Find(Raised)->Defence, 0.01f);

	TestEqual(TEXT("which is the dungeon spec's own number"),
			  PlainBeforeResolve - Map->Find(Plain)->Defence,
			  Spec.DefenceDamage, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunBesiegedCityCannotBuyTest,
	"Cataclysm.EmpireRun.ABesiegedCityCannotBuyAnUpgradeButKeepsTheOnesItHas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunBesiegedCityCannotBuyTest::RunTest(
	const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun(1);

	UCataclysmEmpireMap* Map = Run->Map;
	if (!TestNotNull(TEXT("the run has a map"), Map))
	{
		return false;
	}

	int32 CityId = INDEX_NONE;
	for (const FCataclysmCity& City : Map->Cities)
	{
		if (City.Tier == ECataclysmCityTier::Outpost)
		{
			CityId = City.CityId;
			break;
		}
	}

	if (!TestTrue(TEXT("an Outpost was found"), CityId != INDEX_NONE))
	{
		return false;
	}

	FCataclysmCityUpgrade Upgrade;
	Upgrade.RowName = FName(TEXT("Architect_This_city_has_25_more_defense"));
	Upgrade.Effect = ECataclysmCityUpgradeEffect::MaxDefence;
	Upgrade.Value = 0.25f;

	// THE CONTROL FIRST. With no Siege standing, this city can buy it. Without
	// this the refusal below could be any of eight other reasons.
	if (!TestEqual(TEXT("an unbesieged city can buy the upgrade"),
				   static_cast<uint8>(
					   Run->WouldBuyCityUpgrade(CityId, Upgrade)),
				   static_cast<uint8>(ECataclysmCityUpgradeResult::Bought)))
	{
		return false;
	}

	// AND IT REALLY BOUGHT IT, so there is an existing upgrade to check keeps
	// working while the city is besieged.
	FCataclysmCityUpgrade Bought;
	Bought.RowName = FName(TEXT("Architect_This_city_repairs_5_defense_every_7_d"));
	Bought.Effect = ECataclysmCityUpgradeEffect::ResistDefenceLoss;
	Bought.Value = 0.25f;

	TestEqual(TEXT("and a second one goes through as well"),
			  static_cast<uint8>(Run->BuyCityUpgrade(CityId, Bought)),
			  static_cast<uint8>(ECataclysmCityUpgradeResult::Bought));

	const FCataclysmCity* City = Map->Find(CityId);
	if (!TestNotNull(TEXT("the city is still there"), City))
	{
		return false;
	}

	const float ResistedBefore =
		City->UpgradeValueFor(ECataclysmCityUpgradeEffect::ResistDefenceLoss);

	TestTrue(TEXT("the bought resistance is doing something"),
			 ResistedBefore > 0.0f);

	// NOW A SIEGE STANDS ON IT.
	FCataclysmDungeon Siege;
	Siege.DungeonId = 9100;
	Siege.SubType = ECataclysmDungeonSubType::Siege;
	Siege.CityId = CityId;
	Siege.Floors = 10;
	Siege.SpawnedDay = Run->Day();
	Siege.ResolveDays = 10000.0f;

	Run->Dungeons.Add(Siege);

	TestTrue(TEXT("the city reports itself besieged"), Run->IsBesieged(CityId));

	TestEqual(TEXT("and it can no longer buy an upgrade"),
			  static_cast<uint8>(Run->WouldBuyCityUpgrade(CityId, Upgrade)),
			  static_cast<uint8>(
				  ECataclysmCityUpgradeResult::CityIsBesieged));

	TestEqual(TEXT("nor actually buy one"),
			  static_cast<uint8>(Run->BuyCityUpgrade(CityId, Upgrade)),
			  static_cast<uint8>(
				  ECataclysmCityUpgradeResult::CityIsBesieged));

	// WHAT IT ALREADY BOUGHT STILL WORKS, which is the half of the design's
	// "pauses city upgrades" that a Siege does NOT do. The owner's answer stops
	// buying and stops building; it does not switch off what a city already has.
	const FCataclysmCity* Besieged = Map->Find(CityId);
	if (!TestNotNull(TEXT("the besieged city is still there"), Besieged))
	{
		return false;
	}

	TestEqual(TEXT("the resistance it bought before the Siege still applies"),
			  Besieged->UpgradeValueFor(
				  ECataclysmCityUpgradeEffect::ResistDefenceLoss),
			  ResistedBefore, 0.0001f);

	// AND ANOTHER CITY IS UNAFFECTED. The refusal is about this city, not about
	// there being a Siege anywhere on the map.
	int32 OtherId = INDEX_NONE;
	for (const FCataclysmCity& Other : Map->Cities)
	{
		if (Other.CityId != CityId
			&& Other.Tier == ECataclysmCityTier::Outpost)
		{
			OtherId = Other.CityId;
			break;
		}
	}

	if (TestTrue(TEXT("a second Outpost was found"), OtherId != INDEX_NONE))
	{
		TestFalse(TEXT("the other city is not besieged"),
				  Run->IsBesieged(OtherId));

		TestEqual(TEXT("and it can still buy"),
				  static_cast<uint8>(
					  Run->WouldBuyCityUpgrade(OtherId, Upgrade)),
				  static_cast<uint8>(ECataclysmCityUpgradeResult::Bought));
	}

	return true;
}


// ---------------------------------------------------------------------------
// What a city becomes when it falls
// ---------------------------------------------------------------------------

/**
 * Issue #1324 slice 2. A city that falls becomes a dungeon standing on itself.
 *
 * WHY IT DRIVES A REAL RUN RATHER THAN BUILDING THE STATE BY HAND. The
 * interesting quantity is how many dungeons the city was carrying when it fell,
 * and that is produced by surges landing over many days. A hand-built city with
 * three dungeons pushed onto it would test the maker, which
 * `Cataclysm.Surge.AFallenCityIsAsDeepAsTheSiegeThatTookIt` already does; this
 * tests that the run wires it up.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallenCityTest,
	"Cataclysm.EmpireRun.AFallenCityBecomesADungeonStandingOnItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallenCityTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	int32 FallsChecked = 0;
	int32 CountsChecked = 0;

	for (int32 Days = 0; Days < 600 && FallsChecked < 3; ++Days)
	{
		// HOW MANY WERE STANDING, READ BEFORE THE DAY. The fall absorbs them,
		// so afterwards the only record is the report.
		//
		// **QUEST DUNGEONS ARE NOT COUNTED**, since 2026-10-21. A fall moves a
		// Quest dungeon rather than absorbing it, and the Dungeon City counts
		// only what it absorbed. Until then every dungeon standing was counted.
		//
		// BY ID, since issue #2865, so the ones that hit and left before the fall can be taken off below.
		TMap<int32, TArray<int32>> StandingOn;
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			if (Dungeon.Type != ECataclysmDungeonType::Quest)
			{
				StandingOn.FindOrAdd(Dungeon.CityId).Add(Dungeon.DungeonId);
			}
		}

		const FCataclysmDayReport Report = Run->AdvanceDay();

		for (const int32 CityId : Report.Fallen)
		{
			const FCataclysmCity* City = Run->Map->Find(CityId);
			if (City == nullptr)
			{
				continue;
			}

			++FallsChecked;

			// AND WHAT ARRIVED EARLIER THE SAME DAY AND WAS ABSORBED WITH IT: a dungeon of a wave that landed on this
			// city before it fell -- the clock's, at the top of the day, or, since the owner's ruling of 2026-11-24 on
			// issue #2865, another city's fall's -- is in the day's `Spawned` and its `Absorbed` both. With one city
			// fallen that day each such dungeon is this city's. With more, which city took it cannot be read once the
			// day is over, so the two counts below are not checked for that day, and the run says so.
			int32 ArrivedAndAbsorbed = 0;
			for (const int32 ArrivedId : Report.Spawned)
			{
				ArrivedAndAbsorbed += Report.Absorbed.Contains(ArrivedId) ? 1 : 0;
			}
			const bool bCountsReadable = Report.Fallen.Num() == 1 || ArrivedAndAbsorbed == 0;
			if (!bCountsReadable)
			{
				AddInfo(FString::Printf(
					TEXT("day %d: %d cities fell and %d dungeons that arrived that day were absorbed, so %s's depth and "
						 "bosses are not checked"),
					Report.Day, Report.Fallen.Num(), ArrivedAndAbsorbed, *City->Name));
			}

			// LESS WHAT HIT AND LEFT BEFORE THE FALL. An ordinary dungeon whose hit does not fell its city leaves the map
			// (`ResolveDungeon`, "IT HIT ITS CITY, SO IT LEAVES THE MAP"), so when a second fells the city later the same
			// day the first is not there to be absorbed: it resolved today and is not in the day's `Absorbed`. Window
			// 2865-w1 failed here, expecting 2 bosses against 1: the surge rulings of issue #2865 bring more waves, and
			// this run then reaches a day with two resolves on one city. Until then this counted every dungeon that
			// stood on the city when the day began.
			int32 StoodBefore = 0;
			int32 HitAndLeft = 0;
			for (const int32 StoodId : StandingOn.FindRef(CityId))
			{
				++StoodBefore;
				HitAndLeft += (Report.Resolved.Contains(StoodId) && !Report.Absorbed.Contains(StoodId)) ? 1 : 0;
			}
			const int32 WasCarrying =
				StoodBefore - HitAndLeft + (Report.Fallen.Num() == 1 ? ArrivedAndAbsorbed : 0);

			// ONE DUNGEON CITY STANDS ON IT, AND NOTHING ELSE BUT A QUEST
			// DUNGEON THAT FOUND NOWHERE TO GO. Until 2026-10-21 this asserted
			// that exactly one dungeon stood there; a fall now leaves a Quest
			// dungeon on the ruin when no city anywhere will take it.
			const TArray<int32> Standing = Run->DungeonsOn(CityId);

			const FCataclysmDungeon* Left = nullptr;
			int32 DungeonCitiesHere = 0;
			int32 NeitherHere = 0;

			for (const int32 StandingId : Standing)
			{
				const FCataclysmDungeon* There = Run->FindDungeon(StandingId);
				if (There == nullptr)
				{
					continue;
				}

				if (There->Type == ECataclysmDungeonType::FallenCity)
				{
					Left = There;
					++DungeonCitiesHere;
				}
				else if (There->Type != ECataclysmDungeonType::Quest)
				{
					++NeitherHere;
				}
			}

			if (!TestEqual(TEXT("one Dungeon City stands on it"), DungeonCitiesHere, 1)
				|| !TestEqual(TEXT("and nothing but a Quest dungeon with nowhere to go stands beside it"),
							  NeitherHere, 0)
				|| !TestNotNull(TEXT("and it is on the map"), Left))
			{
				return false;
			}

			TestEqual(TEXT("it is a Fallen City"), Left->Type,
					  ECataclysmDungeonType::FallenCity);

			// AS DEEP AS WHAT THE CITY ABSORBED, WITHIN ITS TIER'S FEWEST AND
			// MOST FLOORS.
			const FCataclysmDungeonSpec Spec =
				UCataclysmSurgeScheduler::SpecFor(
					ECataclysmDungeonType::FallenCity, City->Tier);

			if (bCountsReadable)
			{
				++CountsChecked;
				const int32 Deep = FMath::Clamp(WasCarrying, Spec.LeastFloors, Spec.MostFloors);
				TestEqual(FString::Printf(
					TEXT("%s fell carrying %d, so its dungeon is %d deep"),
					*City->Name, WasCarrying, Deep),
					Left->Floors, Deep);
			}

			// ONE BOSS PER DUNGEON THAT WAS STANDING AND WAS ABSORBED. The
			// design's one stated exception to a boss on the final floor and
			// nowhere else. AT LEAST ONE, since 2026-10-21: a city whose own
			// Quest dungeon's hit felled it with nothing else standing absorbs
			// none and still holds one boss, ruled by the coordinating session
			// that day. Until then this read `WasCarrying` alone, which was
			// never nought while every dungeon on the city was absorbed.
			if (bCountsReadable)
			{
				AddInfo(FString::Printf(TEXT("FALL: day %d, %s: %d stood when the day began, %d hit and left before the "
											 "fall, %d arrived that day and were absorbed; %d bosses"),
										Report.Day, *City->Name, StoodBefore, HitAndLeft,
										Report.Fallen.Num() == 1 ? ArrivedAndAbsorbed : 0, Left->Bosses));
				TestEqual(TEXT("and one boss per dungeon that was standing and was absorbed, at least one and at most five"),
						  Left->Bosses, FMath::Clamp(WasCarrying, 1, UCataclysmSurgeScheduler::MostFallenCityBosses));
			}

			// AND IT TAKES NOTHING MORE FROM THE CITY, EVER.
			TestEqual(TEXT("it takes no defence"), Left->DefenceDamage, 0.0f);
			TestEqual(TEXT("and no population"), Left->PopulationDamage, 0.0f);

			// ITS TIMER IS PAST THE END OF ANY RUN, so it never appears in a
			// day report as having resolved.
			TestTrue(FString::Printf(
				TEXT("its timer is %.0f days, past any run"), Left->ResolveDays),
				Left->ResolveDays >= 999.0f);

			// AND THE TWO LISTS AGREE. Adding a dungeon without its timer is
			// the corruption `DungeonsAgreeWithTimers` exists to catch.
			FString Why;
			TestTrue(TEXT("the dungeons and the timers still agree"),
					 UCataclysmEmpireRun::DungeonsAgreeWithTimers(
						 Run->Dungeons, Run->Clock->Timers, Why));
		}
	}

	TestTrue(FString::Printf(TEXT("%d cities fell to check"), FallsChecked),
			 FallsChecked > 0);
	TestTrue(FString::Printf(TEXT("and %d of them had their depth and bosses checked"), CountsChecked),
			 CountsChecked > 0);

	return true;
}

/**
 * Issue #1324 slice 2. Beating the dungeon a city became takes the city back.
 *
 * UNTIL THIS, `UCataclysmEmpireMap::Retake` HAD NO CALLER AT ALL. Retaking a
 * city was implemented and unreachable: nothing in the game could restore one.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunRetakeTest,
	"Cataclysm.EmpireRun.ClearingAFallenCityTakesTheCityBackAtHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunRetakeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeRun();

	int32 Retaken = 0;

	for (int32 Days = 0; Days < 600 && Retaken < 2; ++Days)
	{
		const FCataclysmDayReport Report = Run->AdvanceDay();

		for (const int32 CityId : Report.Fallen)
		{
			const FCataclysmCity* Before = Run->Map->Find(CityId);
			if (Before == nullptr || !Before->bFallen)
			{
				continue;
			}

			const TArray<int32> Standing = Run->DungeonsOn(CityId);
			if (Standing.Num() != 1)
			{
				continue;
			}

			const float MaxDefence = Before->MaxDefence;
			const float MaxPopulation = Before->MaxPopulation;

			if (!TestTrue(TEXT("clearing it succeeds"),
						  Run->ClearDungeon(Standing[0])))
			{
				return false;
			}

			++Retaken;

			const FCataclysmCity* After = Run->Map->Find(CityId);
			if (!TestNotNull(TEXT("the city is still there"), After))
			{
				return false;
			}

			TestFalse(TEXT("it has been retaken"), After->bFallen);

			// HALF ITS MAXIMUM, NOT ALL OF IT. Decided by the project owner on
			// 2026-09-06, verbatim "Half its maximum, upgrades intact, can fall
			// again". `docs/Cataclysm_GDD_v2.md` section VIII now says so; before
			// issue #1324 the figure was inferable only from the Tier 4 keystone
			// that improves on it.
			//
			// AT LEAST HALF RATHER THAN EXACTLY HALF, because a city that bought
			// `RestoreDefenceOnClear` is repaired again by the same clear, on
			// top of the half. Asserting equality would fail for that city only,
			// which is a flake nobody would attribute to an upgrade.
			TestTrue(FString::Printf(
				TEXT("%s came back with %.0f of %.0f defence"),
				*After->Name, After->Defence, MaxDefence),
				After->Defence >= MaxDefence * 0.5f - 0.01f);

			TestEqual(FString::Printf(
				TEXT("%s came back with half its people"), *After->Name),
				After->Population, MaxPopulation * 0.5f, 0.01f);

			TestTrue(TEXT("and it is not restored to full"),
					 After->Defence < MaxDefence);

			// THE DUNGEON IS GONE WITH IT.
			TestEqual(TEXT("nothing stands on it any more"),
					  Run->DungeonsOn(CityId).Num(), 0);

			// AND IT CAN FALL AGAIN. The owner's answer says so in as many
			// words, and it follows from the flag being cleared rather than the
			// city being marked safe.
			TestTrue(TEXT("it is alive again"), After->IsAlive());
		}
	}

	TestTrue(FString::Printf(TEXT("%d cities were retaken"), Retaken),
			 Retaken > 0);

	return true;
}

// ---------------------------------------------------------------------------
// Quest dungeons -- issue #1324 slice 3
// ---------------------------------------------------------------------------

/**
 * A Quest dungeon's timer runs out, its host city takes an ordinary dungeon's
 * hit for that city's tier, and the timer is full again.
 *
 * UNTIL 2026-10-13 THIS TEST HELD THE OPPOSITE, under the name
 * `AQuestDungeonRefreshesInsteadOfBitingItsCity`: the city paid nothing. The
 * owner, 2026-10-08, verbatim: "Quest dungeons will do their city/population
 * damage, and either refresh their timer and stay on that city, or potentially
 * move to an adjacent city." `docs/DECISIONS.md`, 2026-10-13.
 *
 * WHAT THE CITY PAYS IS READ FROM THE TABLE AND NOT TYPED: the ordinary row of
 * `SpecFor` for the tier of the city the dungeon stood on that morning.
 *
 * THE PARAGRAPH AT THE END, ABOUT TWO BREAKS, DESCRIBES THE OLD RULE. With the
 * hit built it no longer describes what this test guards. It is kept because
 * it records a proof that was run.
 *
 * IT DRIVES REAL CAMPAIGNS RATHER THAN BUILDING A DUNGEON BY HAND, because the
 * thing that could go wrong is `UCataclysmEmpireRun::ResolveDungeon` taking the
 * wrong amount, and that is reached only through the day loop. A
 * hand-built dungeon inserted into the run's arrays would also have to be
 * inserted into the clock's, which is the corruption `DungeonsAgreeWithTimers`
 * exists to catch.
 *
 * THE CITY IS WATCHED ACROSS THE ONE DAY THE TIMER FIRES, not from the start of
 * the run. Other dungeons stand on the same city and bite it on their own
 * schedules, and a Siege bites it every day, so comparing the city's defence
 * against what it was fifty days ago would prove nothing. What is measured is
 * the day a Quest dungeon appears in `Report.Resolved` while nothing else that
 * could have hurt that city did.
 *
 * **WHAT THIS GUARDS IS AN OUTCOME WITH A SPARE, AND PROVING IT FIRES TOOK TWO
 * BREAKS RATHER THAN ONE.** Two independent things make a Quest dungeon
 * harmless today: `FCataclysmDungeon::Resolves` answers false for one, and every
 * Quest row of `SpecFor` carries zero damage. Break either alone and the other
 * still holds the line, so a single-edit `prove_cpp_guard` run reports this test
 * as noticing nothing -- which would read as a worthless guard when it is
 * actually a guarded outcome with a redundancy. Removing both together --
 * `Resolves` made to answer true for a Quest, and `MakeDungeon` made to read the
 * Basic row of the spec -- is what makes the claim false, and this test is the
 * only one of the nineteen under `Cataclysm.EmpireRun` that fails when it is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestRefreshTest,
	"Cataclysm.EmpireRun.AQuestDungeonHitsItsCityAndThenRefreshes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestRefreshTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	constexpr int32 Campaigns = 20;
	constexpr int32 MostDays = 600;

	int32 QuestsSeen = 0;
	int32 TimersChecked = 0;
	int32 CleanDaysChecked = 0;
	int32 MovedByAFall = 0;
	int32 HollowHitsChecked = 0;

	for (int32 Seed = 1; Seed <= Campaigns; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		if (!TestNotNull(TEXT("the run has a map"), Run->Map.Get()))
		{
			return false;
		}

		// EVERY QUEST DUNGEON THAT ARRIVED, counted once by identifier, and
		// identifiers are handed out in order and never reused. A census of the
		// board at the end would miss the ones the player clears, and until
		// 2026-10-21 the ones a city's fall absorbed.
		TSet<int32> QuestsHere;

		auto CountQuests = [&QuestsHere](const UCataclysmEmpireRun& Live)
		{
			for (const FCataclysmDungeon& Dungeon : Live.Dungeons)
			{
				if (Dungeon.Type == ECataclysmDungeonType::Quest)
				{
					QuestsHere.Add(Dungeon.DungeonId);
				}
			}
		};

		// THE FIRST WAVE FIRES AT RUN START, before any day has passed.
		CountQuests(*Run);

		int32 Advanced = 0;
		while (Advanced < MostDays && Run->Map->ExposedCities().Num() >= 2)
		{
			// READ BEFORE THE DAY. A city that falls today is gone from the
			// comparison afterwards, and a dungeon absorbed with it is gone
			// from `Dungeons`.
			TMap<int32, float> DefenceWas;
			TMap<int32, float> PopulationWas;
			TMap<int32, int32> StacksWas;
			TSet<int32> FallenWas;
			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				DefenceWas.Add(City.CityId, City.Defence);
				PopulationWas.Add(City.CityId, City.Population);
				StacksWas.Add(City.CityId, City.VoidStacks);
				if (City.bFallen)
				{
					FallenWas.Add(City.CityId);
				}
			}

			// WHICH CITIES COULD BE HURT BY SOMETHING THAT IS NOT A QUEST. Every
			// city carrying a dungeon that detonates, or a Siege, is excluded
			// below; what is left is a city whose only assailant today was the
			// Quest dungeon whose timer fired.
			TMap<int32, ECataclysmDungeonType> KindOf;
			TMap<int32, int32> CityOf;
			TSet<int32> CitiesWithABiter;
			TSet<int32> Hollows;
			for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				KindOf.Add(Dungeon.DungeonId, Dungeon.Type);
				CityOf.Add(Dungeon.DungeonId, Dungeon.CityId);

				// A HOLLOW'S TIMER ADDS VOID STACKS AND TAKES NOTHING, since
				// 2026-10-22, so its hit is checked by the stacks below.
				if (Dungeon.IsHollow())
				{
					Hollows.Add(Dungeon.DungeonId);
				}

				if (Dungeon.Resolves()
					|| Dungeon.SubType == ECataclysmDungeonSubType::Siege)
				{
					CitiesWithABiter.Add(Dungeon.CityId);
				}
			}

			const FCataclysmDayReport Report = Run->AdvanceDay();
			++Advanced;

			for (const int32 DungeonId : Report.Resolved)
			{
				if (KindOf.FindRef(DungeonId)
					!= ECataclysmDungeonType::Quest)
				{
					continue;
				}

				++TimersChecked;

				// ITS TIMER IS FULL AGAIN. The clock refreshes every timer that
				// runs out, and this is the half of "refreshes" the design names
				// -- so a Quest dungeon comes due again rather than going quiet.
				const FCataclysmDungeon* Still = Run->FindDungeon(DungeonId);

				if (Still == nullptr)
				{
					// A FALL NO LONGER TAKES A QUEST DUNGEON, since 2026-10-21:
					// it moves to the nearest city that will take it, or stays
					// on the ruin, so nothing in a day takes one off the map.
					// Until then this branch counted the ones whose city fell
					// underneath them -- measured at 5 of 832 timers over twenty
					// campaigns -- and asserted they were in `Absorbed`.
					AddError(FString::Printf(
						TEXT("quest dungeon %d whose timer ran out is gone from "
							 "the map. A fall moves a Quest dungeon rather than "
							 "absorbing it"), DungeonId));

					continue;
				}

				// MOVED BY A FALL TODAY, which is what the branch above used to
				// count as absorbed. Not absorbed, and in `Relocated`.
				const bool bMovedByAFall = Report.MovedByAFall.Contains(DungeonId);
				if (bMovedByAFall)
				{
					++MovedByAFall;

					TestFalse(FString::Printf(
						TEXT("quest dungeon %d a fall moved is not named as "
							 "absorbed"), DungeonId),
						Report.Absorbed.Contains(DungeonId));
					TestTrue(FString::Printf(
						TEXT("and quest dungeon %d a fall moved is in the day's "
							 "moves"), DungeonId),
						Report.Relocated.Contains(DungeonId));
				}

				const FCataclysmDungeonTimer* Timer =
					Run->Clock->FindTimer(DungeonId);

				if (TestNotNull(TEXT("and it still has a timer"), Timer))
				{
					TestEqual(FString::Printf(
						TEXT("quest dungeon %d refreshed to its full %.1f "
							 "days"), DungeonId, Timer->ResolveDays),
						Timer->DaysUntilResolve, Timer->ResolveDays, 0.001f);
				}

				// AND THE REPORT AGREES ABOUT WHETHER IT MOVED. Slice 4 of
				// issue #1324 made it move, so this used to assert it had NOT
				// -- with a note saying it should fail when the move landed,
				// which it did. What replaces it is the weaker claim this test
				// is entitled to make: `Relocated` and the dungeon's own city
				// say the same thing. Where it may move to is
				// `Cataclysm.EmpireRun.AQuestDungeonMovesToAnAdjacentCity`.
				//
				// NOT ASKED OF ONE A FALL MOVED, since 2026-10-21. A dungeon
				// that moved by its timer onto a city that then fell can be
				// moved back by the fall to the city it stood on this morning,
				// which the report rightly lists as two moves.
				const bool bMoved =
					Still->CityId != CityOf.FindRef(DungeonId);

				if (!bMovedByAFall)
				{
					TestEqual(FString::Printf(
						TEXT("the report says quest dungeon %d moved exactly when "
							 "it did"), DungeonId),
						Report.Relocated.Contains(DungeonId), bMoved);
				}

				// THE CITY IT WAS ON THIS MORNING, AND NOT THE ONE IT IS ON
				// NOW. What this test measures is that its host paid nothing
				// for the timer running out, and after a move the host is the
				// city it left. Reading the new one would compare a city the
				// dungeon only just arrived at against a snapshot taken while
				// it was somewhere else, which happens to be a fair comparison
				// and is not the claim being made.
				const int32 CityId = CityOf.FindRef(DungeonId);

				if (CitiesWithABiter.Contains(CityId)
					|| Report.Fallen.Contains(CityId)
					|| Report.Besieged.Contains(CityId)
					|| FallenWas.Contains(CityId)
					|| Report.MovedByAFallTo.Contains(CityId))
				{
					// SOMETHING ELSE COULD HAVE HURT THIS CITY TODAY, so it
					// says nothing about the quest dungeon. Skipped rather than
					// asserted loosely. `Besieged` covers a Siege that landed
					// today, which the morning's list cannot. A city that fell
					// today is skipped because its defence stops at the fall,
					// and one that had fallen before today is hit by nothing.
					//
					// AND A CITY A FALL MOVED A QUEST DUNGEON ONTO TODAY, since
					// 2026-10-21. That dungeon's timer may run out later the
					// same day and hit it, and it was not on the city this
					// morning, so the count below would not expect its hit.
					continue;
				}

				const FCataclysmCity* City = Run->Map->Find(CityId);
				if (City == nullptr)
				{
					continue;
				}

				++CleanDaysChecked;

				if (Hollows.Contains(DungeonId))
				{
					++HollowHitsChecked;
				}

				// HOW MANY QUEST TIMERS RAN OUT ON THIS CITY TODAY, counted
				// from the morning's positions and not from the report's own
				// `QuestHits`, so a hit the code failed to make is not also
				// missing from what is expected. Two on one city is two hits.
				//
				// A HOLLOW'S IS NOT COUNTED HERE, since 2026-10-22: it takes no
				// defence and no people and adds Void stacks instead, ruled by
				// the coordinating session that day. Its stacks are worked out
				// from `HollowStacksOnto`, in the order the timers ran out,
				// each against the running total, starting from the city's
				// stacks this morning. Which hit it was is the clock's own
				// count, which a move does not change. The clean-day filter above already keeps
				// out a city with an ordinary dungeon on it, so nothing else
				// adds stacks to a city checked here.
				int32 QuestTimersHere = 0;
				int32 StacksExpected = StacksWas.FindRef(CityId);
				for (const int32 OtherId : Report.Resolved)
				{
					if (KindOf.FindRef(OtherId) != ECataclysmDungeonType::Quest
						|| CityOf.FindRef(OtherId) != CityId)
					{
						continue;
					}

					if (!Hollows.Contains(OtherId))
					{
						++QuestTimersHere;
						continue;
					}

					const FCataclysmDungeon* Hollow = Run->FindDungeon(OtherId);
					if (Hollow == nullptr)
					{
						AddError(FString::Printf(
							TEXT("Hollow %d whose timer ran out is gone from the "
								 "map"), OtherId));
						continue;
					}

					const FCataclysmDungeonTimer* Counted = Run->Clock->FindTimer(OtherId);
					StacksExpected += Hollow->HollowStacksOnto(
						StacksExpected, Counted != nullptr ? Counted->TimesResolved : 0);
				}

				// THE ORDINARY ROW OF THE HOST'S TIER, READ FROM THE TABLE.
				// Population stops at nought, so a city with fewer people
				// left than the row takes loses what it had.
				const FCataclysmDungeonSpec OrdinaryRow =
					UCataclysmSurgeScheduler::SpecFor(
						ECataclysmDungeonType::Basic, City->Tier);
				const float DefenceExpected =
					OrdinaryRow.DefenceDamage * QuestTimersHere;
				const float PopulationExpected = FMath::Min(
					PopulationWas.FindRef(CityId),
					OrdinaryRow.PopulationDamage * QuestTimersHere);

				TestEqual(FString::Printf(
					TEXT("%s lost the defence an ordinary dungeon's hit takes "
						 "from a city of its tier, for each quest timer that "
						 "ran out on it"), *City->Name),
					DefenceWas.FindRef(CityId) - City->Defence,
					DefenceExpected, 0.01f);
				TestEqual(FString::Printf(
					TEXT("%s lost that hit's population as well"), *City->Name),
					PopulationWas.FindRef(CityId) - City->Population,
					PopulationExpected, 0.01f);
				TestEqual(FString::Printf(
					TEXT("%s gained exactly the stacks of each Hollow whose "
						 "timer ran out on it"), *City->Name),
					City->VoidStacks, StacksExpected);
			}

			CountQuests(*Run);
		}

		QuestsSeen += QuestsHere.Num();
	}

	AddInfo(FString::Printf(
		TEXT("%d campaigns: %d quest dungeons arrived, %d of their timers ran "
			 "out, %d of those on a day nothing else could have hurt the city, "
			 "%d of those a Hollow's, and %d were moved by the city falling "
			 "underneath them"),
		Campaigns, QuestsSeen, TimersChecked, CleanDaysChecked,
		HollowHitsChecked, MovedByAFall));

	// THE EVIDENCE HAS TO EXIST BEFORE IT CAN BE BELIEVED. A run that never
	// landed a quest dungeon, or never let one of their timers run out, would
	// pass every assertion above by never reaching one.
	TestTrue(TEXT("quest dungeons arrived at all"), QuestsSeen > 0);
	TestTrue(TEXT("and their timers actually ran out"), TimersChecked > 0);
	TestTrue(TEXT("and some did so on a day nothing else hurt the city"),
			 CleanDaysChecked > 0);

	// SET-UP FOR THE TWO AMOUNTS ABOVE: the ordinary row of an Outpost takes
	// something. A row of nought would make "lost the row" true of a city that
	// lost nothing.
	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	TestTrue(TEXT("set-up: the ordinary row of an Outpost takes defence and population"),
			 OutpostRow.DefenceDamage > 0.0f && OutpostRow.PopulationDamage > 0.0f);

	return true;
}

// ---------------------------------------------------------------------------
// Quest dungeons relocating -- issue #1324 slice 4
// ---------------------------------------------------------------------------

/**
 * A Quest dungeon whose timer runs out picks up and moves to an adjacent city.
 *
 * `docs/Cataclysm_GDD_v2.md` section VIII: a Quest dungeon "does not resolve --
 * refreshes and **may move to adjacent city**". The project owner ruled on
 * 2026-09-06, verbatim "Adjacent, and fix the simulation", so adjacency is the
 * rule and the simulation moving it anywhere on the map was the defect.
 *
 * WHY THIS DRIVES CAMPAIGNS RATHER THAN CALLING `PickRelocation`. That function
 * is checked directly by
 * `Cataclysm.Surge.AQuestDungeonRelocatesOnlyToAnAdjacentExposedCity`, over
 * every city of three map states. What that test cannot see is whether anything
 * CALLS it. `UCataclysmEmpireMap::Retake` was correct, complete and unreachable
 * for a whole slice, and only a test that ran the day loop would have found it.
 *
 * WHAT IS MEASURED, PER MOVE. Where the dungeon stood at the start of the day
 * is recorded before `AdvanceDay`, because a move is only visible against the
 * position it moved from; the day's `Relocated` list is compared against what
 * actually changed; and the destination is checked against the adjacency of the
 * city it left, read off the map rather than recomputed here.
 *
 * **A DUNGEON THAT STAYED IS NOT A FAILURE AND THERE ARE NOW TWO REASONS FOR
 * IT.** It was hemmed in -- every neighbour sealed, fallen, the Pillar, or
 * already besieged if it carries a Siege itself -- or it had somewhere to go and
 * the coin said no. The project owner ruled the coin on 2026-09-06, verbatim "A
 * chance each time", and then chose the number, verbatim "0.5";
 * `UCataclysmSurgeScheduler::QuestMoveChance` carries it. Issue #1324.
 *
 * **ALL THREE OUTCOMES ARE ASSERTED TO HAVE HAPPENED**, and the take-up rate is
 * checked against the constant over the timers that had a choice. A run that
 * only ever moved them would never exercise the empty case; a run that never
 * moved one would prove nothing at all; and a run where every stay was a hemmed
 * in dungeon would pass unchanged against a build with no chance in it, which is
 * the state this test was in until 2026-09-06.
 *
 * **AND WHAT IT CARRIES WITH IT IS CHECKED, NOT ONLY WHERE IT GOES.** The owner
 * ruled in the same breath, verbatim "Keeps everything, fix the size": the floor
 * count, the resolve timer and the sub-type survive a move, and `CityTier` --
 * which is the tier the DEPTH was rolled from and not the host's tier -- does
 * not move either. That last one is a fix; this test asserted its opposite until
 * 2026-09-06. `CrossedATierBoundary` is the control that keeps it meaningful.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestMovesTest,
	"Cataclysm.EmpireRun.AQuestDungeonMovesToAnAdjacentCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestMovesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// FORTY CAMPAIGNS, AND IT WAS TWENTY UNTIL 2026-10-19. Since then a Quest
	// dungeon's timer comes from its depth, as an ordinary dungeon's does,
	// which on an Outpost is about twice the old flat 25 days -- so about half
	// as many quest timers run out in a campaign, and the rate below needs more
	// than 200 of them that had a choice. The campaigns were doubled rather
	// than the 200 lowered, so the four-sigma band keeps the width it had;
	// ruled by the coordinating session, 2026-10-19.
	constexpr int32 Campaigns = 40;
	constexpr int32 MostDays = 600;

	int32 TimersFired = 0;
	int32 Moves = 0;
	int32 StayedPut = 0;
	int32 AlongTheRim = 0;

	// QUEST DUNGEONS WHOSE TIMER RAN OUT ON A DAY A FALL ALSO MOVED THEM, since
	// 2026-10-21. A fall's move is not the timer's -- it goes as far as it
	// must, and may be followed by the timer's own move the same day -- so
	// these are counted apart and left out of every check below, which are
	// about the timer's move. Until then a fall absorbed them, and two
	// counters here held the ones absorbed and the ones absorbed after moving.
	int32 MovedByAFall = 0;

	// **THE TWO REASONS A QUEST DUNGEON STAYS, COUNTED APART.** It was hemmed
	// in -- every neighbour sealed, fallen, the Pillar, or already besieged if
	// it carries a Siege -- or it had somewhere to go and the coin said no. The
	// project owner ruled the coin on 2026-09-06, verbatim "A chance each time",
	// and chose 0.5. Before that ruling the second of these was IMPOSSIBLE and
	// this test raised an error for it; both are now asserted to happen, because
	// a sample showing only one leaves half the rule untested.
	int32 StayedHemmedIn = 0;
	int32 Declined = 0;

	// MOVES THAT LANDED ON A CITY OF A DIFFERENT TIER. The control on the
	// "kept the tier its depth was rolled from" assertion: between two cities
	// of one tier that assertion holds under either rule.
	int32 CrossedATierBoundary = 0;

	// HOW OFTEN THE STAYED-PUT CHECK HAD TO EXEMPT A NEIGHBOUR because the
	// day's own falls opened it after the decision was taken. Counted so the
	// exemption cannot quietly grow until the check means nothing; it is
	// reported below beside the rest.
	int32 OpenedByTheDaysOwnFalls = 0;

	// AND A NEIGHBOUR BESIEGED BY A SIEGE THAT ARRIVED THE SAME DAY, exempt for the
	// same reason: a wave can land it after the decision was taken. Counted and
	// reported beside the other. Issue #2865.
	int32 BesiegedByTheDaysOwnWaves = 0;

	for (int32 Seed = 1; Seed <= Campaigns; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		if (!TestNotNull(TEXT("the run has a map"), Run->Map.Get()))
		{
			return false;
		}

		int32 Advanced = 0;
		while (Advanced < MostDays && Run->Map->ExposedCities().Num() >= 2)
		{
			// WHERE EVERY QUEST DUNGEON STOOD THIS MORNING. Read before the
			// day, because the whole measurement is a comparison against it.
			//
			// AND WHAT IT LOOKED LIKE, kept whole rather than field by field.
			// The project owner ruled on 2026-09-06, verbatim "Keeps
			// everything, fix the size", so the claim being checked is about
			// the dungeon and not about one property of it; a copy taken here
			// lets a later field be added to the comparison without another
			// map. See `WhatMovedThatShouldNotHave` below.
			TMap<int32, int32> StoodOn;
			TMap<int32, FCataclysmDungeon> WasLike;
			for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
			{
				if (Dungeon.Type == ECataclysmDungeonType::Quest)
				{
					StoodOn.Add(Dungeon.DungeonId, Dungeon.CityId);
					WasLike.Add(Dungeon.DungeonId, Dungeon);
				}
			}

			const FCataclysmDayReport Report = Run->AdvanceDay();
			++Advanced;

			// NOTHING BUT A QUEST DUNGEON MAY BE IN `Relocated`, and this is
			// the assertion that would catch a Fallen City drifting off the
			// ruin it is standing on.
			for (const int32 DungeonId : Report.Relocated)
			{
				// A FALL'S MOVE, since 2026-10-21. It need not be on a day its
				// timer ran out, and the dungeon may have arrived today, so
				// what is asked of it is only that it is a Quest dungeon.
				if (Report.MovedByAFall.Contains(DungeonId))
				{
					const FCataclysmDungeon* Moved = Run->FindDungeon(DungeonId);
					TestTrue(FString::Printf(
						TEXT("dungeon %d a fall moved is a quest dungeon"),
						DungeonId),
						Moved != nullptr
							&& Moved->Type == ECataclysmDungeonType::Quest);
					continue;
				}

				TestTrue(FString::Printf(
					TEXT("dungeon %d that moved was a quest dungeon this "
						 "morning"), DungeonId),
					StoodOn.Contains(DungeonId));

				TestTrue(FString::Printf(
					TEXT("dungeon %d moved on a day its timer ran out"),
					DungeonId),
					Report.Resolved.Contains(DungeonId));
			}

			for (const TPair<int32, int32>& Was : StoodOn)
			{
				const int32 DungeonId = Was.Key;
				const int32 From = Was.Value;

				if (!Report.Resolved.Contains(DungeonId))
				{
					// ITS TIMER DID NOT RUN OUT, so it had no reason to move
					// and must not have. A quest dungeon that wandered on an
					// ordinary day would be a different bug from any this test
					// is named for, and it would otherwise go unseen.
					//
					// A FALL MAY STILL HAVE MOVED IT, since 2026-10-21, and that
					// move is not the timer's.
					const FCataclysmDungeon* Idle = Run->FindDungeon(DungeonId);

					if (Idle != nullptr
						&& !Report.MovedByAFall.Contains(DungeonId))
					{
						TestEqual(FString::Printf(
							TEXT("quest dungeon %d stayed put on a day its "
								 "timer did not fire"), DungeonId),
							Idle->CityId, From);
					}

					continue;
				}

				++TimersFired;

				const FCataclysmDungeon* Still = Run->FindDungeon(DungeonId);

				if (Still == nullptr)
				{
					// A FALL NO LONGER TAKES A QUEST DUNGEON, since 2026-10-21,
					// so nothing in a day takes one off the map. Until then a
					// city that fell underneath one absorbed it -- the case
					// `AQuestDungeonRefreshesInsteadOfBitingItsCity` found and
					// measured at 5 of 832 timers -- and this branch checked
					// that the city that took it was the one it stood on or one
					// adjacent to it.
					AddError(FString::Printf(
						TEXT("quest dungeon %d whose timer ran out is gone from "
							 "the map. A fall moves a Quest dungeon rather than "
							 "absorbing it"), DungeonId));

					continue;
				}

				// A FALL MOVED IT TODAY, before or after its timer ran out.
				// That move goes as far as it must and is not the timer's, and
				// one a fall moved before its timer ran out may also have taken
				// the timer's own move -- the coordinating session ruled on
				// 2026-10-21 that both stand. So it is counted and left out of
				// the timer's checks below, which compare against where it
				// stood this morning.
				if (Report.MovedByAFall.Contains(DungeonId))
				{
					++MovedByAFall;
					continue;
				}

				if (Still->CityId == From)
				{
					++StayedPut;

					TestFalse(FString::Printf(
						TEXT("quest dungeon %d stayed and is not in the day's "
							 "relocated list"), DungeonId),
						Report.Relocated.Contains(DungeonId));

					// AND WHY IT STAYED, WHICH IS NOW TWO ANSWERS RATHER THAN
					// ONE. Every neighbour sealed, fallen, the Pillar or --
					// for a dungeon carrying a Siege -- already besieged; or a
					// legal neighbour and a coin that said no. **THIS BLOCK
					// USED TO RAISE AN ERROR FOR THE SECOND ONE**, because
					// before the owner's ruling of 2026-09-06, verbatim "A
					// chance each time", it could not happen. It counts them
					// apart instead, and the checks after the loop refuse to
					// pass unless BOTH occurred -- so the whole test is still
					// not satisfied by a `RelocateQuestDungeon` that never did
					// anything, which was this block's original job.
					//
					// **READ AT THE END OF THE DAY, WHILE THE DECISION WAS MADE
					// PART WAY THROUGH IT.** That is the in-day ordering the
					// absorbed branch above documented until 2026-10-21, when a
					// fall stopped taking Quest dungeons: a day resolves its
					// timers in order, so a city can fall AFTER
					// this dungeon declined to move and open a neighbour that
					// was sealed when `PickRelocation` looked at it. Reading
					// exposure afterwards then reports an open neighbour that
					// was not open at the time.
					//
					// SO THE EXEMPTION IS EXACTLY THE CITIES THE DAY'S OWN
					// FALLS COULD HAVE OPENED, AND NOTHING ELSE.
					// `UCataclysmEmpireMap::IsExposed` answers true only for a
					// rim city or one whose `Outward` shield has fallen, and
					// `Retake` -- the only thing that un-falls a city -- is
					// reached from clearing a Fallen City dungeon and never from
					// `AdvanceDay`. So within one day exposure can only be
					// turned ON, only by a fall, and only for a city one of
					// whose own shields fell. A neighbour open now whose
					// shields all still stand was open then too, and that is a
					// real relocation defect rather than an ordering artefact.
					//
					// FOUND BY THE SIEGE RETUNE OF 2026-09-06, issue #1349,
					// which moved when cities fall and so changed the order
					// inside a day. The assertion was too strong before that and
					// passed on the seed it was written against.
					const FCataclysmCity* Host = Run->Map->Find(From);
					bool bHadSomewhereToGo = false;

					if (Host != nullptr)
					{
						for (const int32 Neighbour :
							 UCataclysmSurgeScheduler::AdjacentCities(*Host))
						{
							if (Neighbour == Run->Map->PillarId
								|| !Run->Map->IsExposed(Neighbour))
							{
								continue;
							}

							// AND A BESIEGED ONE IS NOT A TARGET FOR A DUNGEON
							// CARRYING A SIEGE. The owner ruled it on
							// 2026-09-06, verbatim "Check the limit on arrival
							// too"; issue #1371. Counting such a neighbour as
							// somewhere to go would report the refusal as a
							// coin failure and hide the rule under the chance.
							//
							// READ AT THE END OF THE DAY, like everything else
							// in this block. A Siege standing now stood when the
							// move was decided UNLESS A WAVE LANDED IT THAT DAY:
							// the clock's at the top of the day, or, since the
							// owner's ruling of 2026-11-24 on issue #2865, a
							// city's fall's at the moment it falls, which can come
							// after the decision. Until then this said nothing in
							// `AdvanceDay` creates one. A neighbour besieged by a
							// Siege in the day's `Spawned` is exempt and counted,
							// as one the day's own falls opened is.
							if (Still->SubType
									== ECataclysmDungeonSubType::Siege
								&& Run->IsBesieged(Neighbour))
							{
								for (const int32 ThereId : Run->DungeonsOn(Neighbour))
								{
									const FCataclysmDungeon* Besieger = Run->FindDungeon(ThereId);
									if (Besieger != nullptr
										&& Besieger->SubType == ECataclysmDungeonSubType::Siege
										&& Report.Spawned.Contains(ThereId))
									{
										++BesiegedByTheDaysOwnWaves;
										break;
									}
								}
								continue;
							}

							// COULD THE DAY'S OWN FALLS HAVE OPENED IT? Only a
							// fall among this neighbour's own outward shields
							// can have.
							const FCataclysmCity* Open =
								Run->Map->Find(Neighbour);
							bool bOpenedToday = false;

							if (Open != nullptr)
							{
								for (const int32 Shield : Open->Outward)
								{
									bOpenedToday = bOpenedToday
										|| Report.Fallen.Contains(Shield);
								}
							}

							if (bOpenedToday)
							{
								++OpenedByTheDaysOwnFalls;
								continue;
							}

							// IT WAS OPEN WHEN `PickRelocation` LOOKED, so the
							// dungeon had a legal destination and declined it.
							bHadSomewhereToGo = true;
						}
					}

					if (bHadSomewhereToGo)
					{
						++Declined;
					}
					else
					{
						++StayedHemmedIn;
					}

					continue;
				}

				++Moves;

				TestTrue(FString::Printf(
					TEXT("quest dungeon %d appears in the day's relocated "
						 "list"), DungeonId),
					Report.Relocated.Contains(DungeonId));

				const FCataclysmCity* Left = Run->Map->Find(From);

				if (!TestNotNull(TEXT("the city it left is on the map"), Left))
				{
					continue;
				}

				// **THE RULE.** One counter-example is a failure; this is not a
				// rate.
				TestTrue(FString::Printf(
					TEXT("quest dungeon %d moved from %s to a city adjacent to "
						 "it"), DungeonId, *Left->Name),
					UCataclysmSurgeScheduler::AdjacentCities(*Left)
						.Contains(Still->CityId));

				const FCataclysmCity* Arrived =
					Run->Map->Find(Still->CityId);

				if (Arrived != nullptr)
				{
					TestTrue(FString::Printf(
						TEXT("and %s was exposed when it arrived"),
						*Arrived->Name),
						Run->Map->IsExposed(Arrived->CityId)
							|| Arrived->bFallen);

					// **AND IT KEPT EVERYTHING ELSE.** The owner ruled on
					// 2026-09-06, verbatim "Keeps everything, fix the size":
					// floor count, resolve timer and sub-type all survive the
					// move, and `docs/Cataclysm_GDD_v2.md` section VIII now
					// states it. Checked here rather than trusted, because
					// nothing else would notice a move that quietly rerolled
					// the depth.
					const FCataclysmDungeon& Before = WasLike[DungeonId];

					TestEqual(FString::Printf(
						TEXT("quest dungeon %d kept its floor count"),
						DungeonId), Still->Floors, Before.Floors);

					TestEqual(FString::Printf(
						TEXT("quest dungeon %d kept its resolve timer"),
						DungeonId), Still->ResolveDays, Before.ResolveDays);

					TestEqual(FString::Printf(
						TEXT("quest dungeon %d kept its sub-type"), DungeonId),
						static_cast<int32>(Still->SubType),
						static_cast<int32>(Before.SubType));

					// **AND `CityTier` DID NOT MOVE WITH IT.** THIS ASSERTION
					// USED TO BE ITS OWN OPPOSITE: it read "quest dungeon %d
					// carries the tier of the city it moved to", comparing
					// `Still->CityTier` against `Arrived->Tier`, which is the
					// defect the owner's "fix the size" names.
					//
					// `CityTier` is the tier the DEPTH was rolled from -- its
					// own comment on `FCataclysmDungeon` says so -- and
					// `BiteScale` divides `Floors` by the midpoint of
					// `SpecFor(Type, CityTier)`. `Floors` does not move, so
					// moving the tier made the two halves of that division name
					// different specification rows.
					//
					// IT IS UNREACHABLE TODAY AND THAT IS WHY IT NEEDS A TEST.
					// A Quest dungeon has zero city damage and answers false to
					// `Resolves`, so nothing ever calls `BiteScale` on one. The
					// wrong number would have appeared, silently and with no
					// test failing, on the day any non-Basic kind was given
					// city damage. `TestWhatARelocatedDungeonKeeps` in
					// `sim/tests/test_quest_relocation_is_adjacent.py` is the
					// model's half of this.
					TestEqual(FString::Printf(
						TEXT("quest dungeon %d kept the tier its depth was "
							 "rolled from"), DungeonId),
						static_cast<int32>(Still->CityTier),
						static_cast<int32>(Before.CityTier));

					// SO ITS BITE SCALE IS UNCHANGED BY THE MOVE, which is the
					// consequence that matters and the only one a reader of
					// `BiteScale` would look for. Asserted separately because
					// the two fields agreeing is the mechanism and this is the
					// outcome; a future third input to the scale would break
					// this and not the assertions above.
					TestEqual(FString::Printf(
						TEXT("quest dungeon %d bites at the same scale after "
							 "moving"), DungeonId),
						Still->BiteScale(), Before.BiteScale());

					// **THE CONTROL ON ALL FIVE.** A move between two cities of
					// the SAME tier satisfies every assertion above whichever
					// rule is in force, so a run whose moves never crossed a
					// tier boundary would prove nothing at all. This counts the
					// ones that did and the check below refuses to pass on
					// zero.
					if (Arrived->Tier != Left->Tier)
					{
						++CrossedATierBoundary;
					}

					if (Left->Perimeter.Contains(Still->CityId))
					{
						++AlongTheRim;
					}
				}

				TestNotEqual(FString::Printf(
					TEXT("quest dungeon %d did not move onto the Pillar"),
					DungeonId),
					Still->CityId, Run->Map->PillarId);
			}
		}
	}

	AddInfo(FString::Printf(
		TEXT("%d campaigns: %d quest timers ran out, %d moved, %d stayed -- %d "
			 "with nowhere adjacent to go and %d declining a move they could "
			 "have taken. %d of the moves were along the rim's perimeter, "
			 "%d of the moves crossed a tier boundary, and %d were moved by "
			 "a city falling underneath them the same day and left out. %d "
			 "neighbours were open by nightfall having been sealed when the "
			 "dungeon declined to move, opened by the same day's falls; %d "
			 "neighbours refused a Siege-carrying dungeon for a Siege that "
			 "arrived the same day"),
		Campaigns, TimersFired, Moves, StayedPut, StayedHemmedIn, Declined,
		AlongTheRim, CrossedATierBoundary, MovedByAFall,
		OpenedByTheDaysOwnFalls, BesiegedByTheDaysOwnWaves));

	// THE EVIDENCE HAS TO EXIST BEFORE IT CAN BE BELIEVED.
	TestTrue(TEXT("quest dungeon timers actually ran out"), TimersFired > 0);
	TestTrue(TEXT("and quest dungeons actually moved"), Moves > 0);

	// BOTH OUTCOMES, and the second is the design's "MAY move". A run in which
	// every quest dungeon always had somewhere to go would never exercise the
	// empty case, which is exactly the state the old move-anywhere rule was in:
	// some exposed city always existed.
	TestTrue(TEXT("and some had nowhere adjacent to go and stayed"),
			 StayedHemmedIn > 0);

	// **AND THE OTHER HALF OF THE "MAY", WHICH IS THE RULING.** Before
	// 2026-09-06 this was zero by construction and the loop above raised an
	// error for it. The owner ruled, verbatim "A chance each time", and chose
	// 0.5; `UCataclysmSurgeScheduler::QuestMoveChance` carries the number.
	TestTrue(TEXT("and some declined a move they could have taken, which is "
				  "the owner's \"a chance each time\""),
			 Declined > 0);

	// **THE RATE ITSELF, AND THE BAND IS COMPUTED RATHER THAN CHOSEN.** Take-up
	// is a binomial proportion over the timers that had a choice, so its
	// standard deviation is sqrt(p(1-p)/n) and four of those either side is the
	// band. Writing it this way is what stops the tolerance being widened until
	// whatever the code does passes; it still fails by tens of standard
	// deviations at the two settings that matter, because a chance of 0 gives a
	// take-up of 0% and a chance of 1 gives 100%.
	const int32 Chose = Moves + Declined;

	if (TestTrue(TEXT("enough quest timers had a choice to measure the rate"),
				 Chose > 200))
	{
		const float Wanted = UCataclysmSurgeScheduler::QuestMoveChance;
		const float Spread =
			4.0f * FMath::Sqrt(Wanted * (1.0f - Wanted) / Chose);
		const float Rate = static_cast<float>(Moves) / Chose;

		TestTrue(FString::Printf(
			TEXT("a quest dungeon with somewhere to go took it %.1f%% of the "
				 "time over %d timers, against the configured %.0f%% and a "
				 "four-sigma band of %.1f%% to %.1f%%"),
			100.0f * Rate, Chose, 100.0f * Wanted,
			100.0f * (Wanted - Spread), 100.0f * (Wanted + Spread)),
			FMath::Abs(Rate - Wanted) <= Spread);
	}

	// AND THE PERIMETER LINKS ARE ACTUALLY BEING USED. If this were zero the
	// adjacency decision recorded in docs/DECISIONS.md would be doing nothing
	// in play, and the whole argument for it would be untested.
	TestTrue(TEXT("and some moves were along the rim's perimeter links"),
			 AlongTheRim > 0);

	// **AND SOME MOVE CROSSED A TIER BOUNDARY.** Without this the assertion
	// that a relocated dungeon keeps the tier its depth was rolled from is
	// satisfied by every move being between two Outposts, and it would pass
	// unchanged against the defect it exists to catch.
	TestTrue(TEXT("and some moves crossed a tier boundary, so the tier check "
				  "is not vacuous"),
			 CrossedATierBoundary > 0);

	return true;
}

// ---------------------------------------------------------------------------
// Counting what the player achieved -- issue #1324 slice 5
// ---------------------------------------------------------------------------

/**
 * A campaign played to the end, with every clear counted twice: once by the run
 * and once here.
 *
 * WHAT THIS EXISTS TO CATCH. `UCataclysmEmpireRun` now carries three tallies of
 * what the player beat, and the win condition slice 6 builds reads one of them.
 * A tally that counted the wrong thing would be invisible: there is nothing to
 * compare it against in play, and it is a plain integer that no other rule
 * disagrees with.
 *
 * SO IT IS COUNTED INDEPENDENTLY HERE AND THE TWO ARE COMPARED EVERY DAY. This
 * test walks a campaign, clears one dungeon a day, keeps its own three numbers
 * from the kind it read off the dungeon BEFORE clearing it, and asserts the run
 * agrees at the end of every day rather than only at the end of the run -- so a
 * failure names the day and the campaign rather than a total.
 *
 * **THE HARD PART IS WHAT MUST *NOT* BE COUNTED**, and there are three:
 *
 *   - A dungeon a falling city ABSORBED. Nobody walked it. It goes through
 *     `RemoveDungeon`, which is the whole reason that function is separate from
 *     `ClearDungeon`, and this asserts the run's total never moved on a day
 *     whose only losses were absorptions.
 *   - A QUEST dungeon cleared must not deepen the Cataclysm boss dungeon.
 *     `docs/Cataclysm_GDD_v2.md` section VIII: "Quest dungeons and retaken
 *     Dungeon Cities do not" add a floor, so pursuing the win condition never
 *     makes the final fight harder.
 *   - A FALLEN CITY retaken must not either, by the same sentence, and must not
 *     be a quest objective. It is still a dungeon cleared.
 *
 * ALL THREE KINDS HAVE TO ACTUALLY HAPPEN, and the counts are reported. A run
 * that never cleared a Quest dungeon would satisfy every objective assertion
 * above by never reaching one, which is the failure mode this issue has already
 * recorded twice.
 *
 * **THE FIRST VERSION OF THIS TEST FAILED ON EXACTLY THOSE CONTROLS AND WAS
 * RIGHT TO.** It cleared one dungeon a day, which is a player nothing can hurt:
 * 20 campaigns of 600 days, 400 dungeons cleared, and **not one city fell** --
 * so no Fallen City dungeon was ever built, nothing was ever absorbed, and two
 * of the three rules this test exists for were being asserted against evidence
 * that did not exist. It now spends the days a walk costs, which is what the
 * game charges. See the walk loop below.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunCountsProgressTest,
	"Cataclysm.EmpireRun.ClearingADungeonCountsItAndOnlyTheRightKindsCountTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunCountsProgressTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	constexpr int32 Campaigns = 20;

	// LONGER THAN THE OTHER CAMPAIGN TESTS IN THIS FILE, because this one is
	// the only one in which the player spends days. A dungeon takes its floor
	// count in days to walk, so six hundred days buys about twenty clears a
	// campaign and the later ones -- the retaken cities -- come late.
	constexpr int32 MostDays = 900;

	int32 ClearedInAll = 0;
	int32 OrdinaryInAll = 0;
	int32 ObjectivesInAll = 0;
	int32 FallenCitiesRetaken = 0;
	int32 AbsorbedInAll = 0;
	int32 DaysWhereOnlyAnAbsorptionRemovedOne = 0;

	for (int32 Seed = 1; Seed <= Campaigns; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		if (!TestNotNull(TEXT("the run has a map"), Run->Map.Get()))
		{
			return false;
		}

		// A FRESH RUN HAS ACHIEVED NOTHING.
		if (!TestEqual(TEXT("a fresh run has cleared nothing"),
					   Run->DungeonsCleared, 0))
		{
			return false;
		}

		int32 Cleared = 0;
		int32 Ordinary = 0;
		int32 Objectives = 0;

		// ONE DAY OF THE EMPIRE'S CLOCK. Returns the day's report and records
		// what a falling city took with it, which must never be counted as
		// something the player beat.
		auto PassADay = [&]() -> FCataclysmDayReport
		{
			const int32 ClearedBefore = Run->DungeonsCleared;

			const FCataclysmDayReport Report = Run->AdvanceDay();

			if (!Report.Absorbed.IsEmpty())
			{
				AbsorbedInAll += Report.Absorbed.Num();
				++DaysWhereOnlyAnAbsorptionRemovedOne;

				TestEqual(FString::Printf(
					TEXT("seed %d day %d: %d dungeons were absorbed by a "
						 "falling city and none of them was counted as "
						 "cleared"), Seed, Report.Day, Report.Absorbed.Num()),
					Run->DungeonsCleared, ClearedBefore);
			}

			return Report;
		};

		int32 Advanced = 0;
		while (Advanced < MostDays && Run->Map->ExposedCities().Num() >= 2)
		{
			// WHICH DUNGEON THE PLAYER GOES TO. A Quest dungeon first, then a
			// Fallen City, then whatever is oldest.
			//
			// THIS IS THE TEST'S POLICY AND NOT A RULE OF THE GAME, and it is
			// this order so that all three kinds are actually beaten. A player
			// who only ever took the first dungeon on the list would leave the
			// quest objectives and the retaken cities to chance, and every
			// assertion about them would be satisfied by never reaching one.
			const FCataclysmDungeon* Target = nullptr;
			for (const ECataclysmDungeonType Wanted :
					{ ECataclysmDungeonType::Quest,
					  ECataclysmDungeonType::FallenCity })
			{
				for (const FCataclysmDungeon& Standing : Run->Dungeons)
				{
					if (Standing.Type == Wanted)
					{
						Target = &Standing;
						break;
					}
				}

				if (Target != nullptr)
				{
					break;
				}
			}

			if (Target == nullptr && !Run->Dungeons.IsEmpty())
			{
				Target = &Run->Dungeons[0];
			}

			if (Target == nullptr)
			{
				// NOTHING TO WALK. The day passes anyway. Since issue #2865
				// a board with no ordinary dungeon brings the next wave at the
				// end of the next day; from issue #1414 until then it waited
				// for the last surge to be 25 days behind, and before #1414
				// the wait was for the clock.
				PassADay();
				++Advanced;
				continue;
			}

			// READ BEFORE ANY TIME PASSES. `Target` points into `Dungeons` and
			// a day can add to that array, move it, or take this dungeon out of
			// it altogether.
			const int32 TargetId = Target->DungeonId;
			const ECataclysmDungeonType Kind = Target->Type;
			const int32 WalkDays =
				FMath::Max(1, FMath::CeilToInt(Target->WalkDays));

			// **WALKING A DUNGEON COSTS DAYS, AND THAT IS WHY THIS TEST DRIVES
			// THE CLOCK RATHER THAN CLEARING ONE A DAY.** The first version of
			// this test cleared a dungeon every day, which is a player nothing
			// can hurt: over twenty campaigns of six hundred days **not one
			// city fell**, so no Fallen City dungeon was ever created, nothing
			// was ever absorbed, and the two rules about those were asserted
			// against evidence that did not exist. It failed on exactly those
			// two controls, which is what they are for.
			for (int32 Spent = 0; Spent < WalkDays && Advanced < MostDays;
				 ++Spent)
			{
				PassADay();
				++Advanced;
			}

			if (Run->FindDungeon(TargetId) == nullptr)
			{
				// ITS CITY FELL WHILE THE PLAYER WAS INSIDE. The dungeon was
				// absorbed and there is nothing left to beat, which is a real
				// outcome rather than a case carved out to make this pass. Only
				// an ordinary dungeon, since 2026-10-21: a fall moves a Quest
				// dungeon, which is still here to be beaten.
				continue;
			}

			if (!Run->ClearDungeon(TargetId))
			{
				continue;
			}

			++Cleared;

			if (Kind == ECataclysmDungeonType::Basic)
			{
				++Ordinary;
			}
			else if (Kind == ECataclysmDungeonType::Quest)
			{
				++Objectives;
			}
			else if (Kind == ECataclysmDungeonType::FallenCity)
			{
				++FallenCitiesRetaken;
			}

			// AFTER EVERY CLEAR, NOT ONLY AT THE END OF THE CAMPAIGN. A total
			// compared once names neither the campaign nor the day it went
			// wrong.
			if (!TestEqual(FString::Printf(
					TEXT("seed %d day %d: the run counted the same dungeons "
						 "cleared as this test did"), Seed, Run->Day()),
					Run->DungeonsCleared, Cleared))
			{
				return false;
			}

			if (!TestEqual(FString::Printf(
					TEXT("seed %d day %d: and the same ordinary ones"),
					Seed, Run->Day()),
					Run->BasicDungeonsCleared, Ordinary))
			{
				return false;
			}

			if (!TestEqual(FString::Printf(
					TEXT("seed %d day %d: and the same quest objectives"),
					Seed, Run->Day()),
					Run->QuestObjectives, Objectives))
			{
				return false;
			}

			// AND THE ONE THAT WAS WALKED REALLY LEFT THE BOARD. Without this
			// the comparison above could be satisfied by a counter that moved
			// while the dungeon stayed where it was.
			TestNull(*FString::Printf(
				TEXT("seed %d day %d: dungeon %d really left the board"),
				Seed, Run->Day(), TargetId),
				Run->FindDungeon(TargetId));
		}

		ClearedInAll += Cleared;
		OrdinaryInAll += Ordinary;
		ObjectivesInAll += Objectives;

		// THE THREE ARE NOT INDEPENDENT AND THE RELATIONSHIP IS THE RULE. Every
		// ordinary dungeon and every quest objective is also a dungeon cleared,
		// and a Fallen City is a dungeon cleared that is neither.
		TestTrue(FString::Printf(
			TEXT("seed %d: ordinary and quest clears never exceed the total"),
			Seed),
			Run->BasicDungeonsCleared + Run->QuestObjectives
				<= Run->DungeonsCleared);

		// AND A SECOND `Begin` IS A FRESH CAMPAIGN. Carrying one run's quest
		// objectives into the next would hand slice 6's win condition a head
		// start that no player earned.
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten4; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static);

		TestEqual(TEXT("beginning again forgets the dungeons cleared"),
				  Run->DungeonsCleared, 0);
		TestEqual(TEXT("and the ordinary ones"), Run->BasicDungeonsCleared, 0);
		TestEqual(TEXT("and the quest objectives"), Run->QuestObjectives, 0);
		TestEqual(TEXT("and the resolves that cost a city"),
				  Run->DungeonsDetonated, 0);
	}

	AddInfo(FString::Printf(
		TEXT("%d campaigns: %d dungeons cleared, of which %d ordinary, %d "
			 "quest objectives and %d retaken fallen cities. %d dungeons were "
			 "absorbed by a falling city on %d days and none was counted"),
		Campaigns, ClearedInAll, OrdinaryInAll, ObjectivesInAll,
		FallenCitiesRetaken, AbsorbedInAll,
		DaysWhereOnlyAnAbsorptionRemovedOne));

	// THE EVIDENCE HAS TO EXIST BEFORE IT CAN BE BELIEVED. Each of these makes
	// one of the assertions above non-vacuous.
	TestTrue(TEXT("dungeons were actually cleared"), ClearedInAll > 0);
	TestTrue(TEXT("and ordinary ones among them"), OrdinaryInAll > 0);
	TestTrue(TEXT("and quest objectives were actually earned"),
			 ObjectivesInAll > 0);
	TestTrue(TEXT("and a fallen city was actually retaken, so the rule that a "
				  "retake is not an ordinary clear was actually exercised"),
			 FallenCitiesRetaken > 0);
	TestTrue(TEXT("and dungeons were actually absorbed by a falling city"),
			 AbsorbedInAll > 0);

	// AND THE THREE COUNTERS ARE NOT THE SAME NUMBER. If every clear were a
	// Basic one the separation the design asks for would be untested, and a
	// build that counted every kind as ordinary would pass everything above.
	TestTrue(TEXT("the ordinary count is strictly below the total, so the "
				  "three tallies are genuinely different numbers"),
			 OrdinaryInAll < ClearedInAll);

	return true;
}

/**
 * How often a dungeon's timer running out actually cost the empire something.
 *
 * `FCataclysmDayReport::Resolved` IS NOT THAT NUMBER and its own comment said
 * so: since slice 3 of issue #1324 a Quest dungeon's timer running out costs
 * its city nothing, and a Fallen City and a Cataclysm stand on a city whose
 * damage is already done. `UCataclysmEmpireRun::DungeonsDetonated` is the count
 * a caller asking "how often was the empire hurt" needs, and this is what makes
 * it more than a second name for the length of that list.
 *
 * THE TWO ASSERTIONS THAT MATTER ARE AN INEQUALITY AND AN EQUALITY.
 *
 *   - **Never more than the timers that could detonate.** A day cannot hurt the
 *     empire more times than it ran timers out on kinds that bite.
 *   - **Exactly that many on a day where no city fell.** A city falling
 *     mid-day changes which hosts are alive part way through, so those days are
 *     excluded rather than approximated -- and there are plenty left.
 *
 * AND IT HAS TO BE STRICTLY NARROWER THAN `Resolved` SOMEWHERE, or a counter
 * that simply added one per entry in that list would pass both. The gap is
 * reported.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDetonationCountTest,
	"Cataclysm.EmpireRun.OnlyAResolveThatCostACitySomethingIsCounted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDetonationCountTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	constexpr int32 Campaigns = 20;
	constexpr int32 MostDays = 600;

	int32 ResolvedInAll = 0;
	int32 DetonationsInAll = 0;
	int32 QuietResolves = 0;
	int32 QuietDaysChecked = 0;
	int32 ExactDaysChecked = 0;

	for (int32 Seed = 1; Seed <= Campaigns; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);

		if (!TestNotNull(TEXT("the run has a map"), Run->Map.Get()))
		{
			return false;
		}

		int32 Advanced = 0;
		while (Advanced < MostDays && Run->Map->ExposedCities().Num() >= 2)
		{
			// READ BEFORE THE DAY. A dungeon that is absorbed is gone from
			// `Dungeons` afterwards, and a city that falls is marked afterwards.
			//
			// `Resolves()` AND NOT THE KIND, so this test asks the same
			// question the empire run asks rather than repeating its answer.
			TMap<int32, bool> BitesOf;
			TMap<int32, bool> HostWasAlive;
			for (const FCataclysmDungeon& Standing : Run->Dungeons)
			{
				BitesOf.Add(Standing.DungeonId, Standing.Resolves());

				const FCataclysmCity* Host = Run->Map->Find(Standing.CityId);
				HostWasAlive.Add(Standing.DungeonId,
								 Host != nullptr && !Host->bFallen);
			}

			const int32 DetonatedBefore = Run->DungeonsDetonated;

			const FCataclysmDayReport Report = Run->AdvanceDay();
			++Advanced;

			const int32 DetonatedToday =
				Run->DungeonsDetonated - DetonatedBefore;

			ResolvedInAll += Report.Resolved.Num();
			DetonationsInAll += DetonatedToday;

			// HOW MANY OF TODAY'S TIMERS BELONGED TO A KIND THAT BITES AT ALL.
			// `FCataclysmDungeon::Resolves` is the rule and it is read off the
			// kind, which is what the empire run reads too.
			int32 CouldBite = 0;
			int32 CouldBiteALivingCity = 0;
			int32 UnknownResolves = 0;
			for (const int32 DungeonId : Report.Resolved)
			{
				const bool* Bites = BitesOf.Find(DungeonId);

				if (Bites == nullptr)
				{
					// A TIMER THAT RAN OUT FOR A DUNGEON THAT WAS NOT STANDING
					// THIS MORNING. Nothing should be able to arrive and run
					// out on the same day, so this is not expected -- but a day
					// containing one says nothing about the count either way,
					// and guessing would be worse than skipping it.
					++UnknownResolves;
					continue;
				}

				if (!*Bites)
				{
					++QuietResolves;
					continue;
				}

				++CouldBite;

				if (HostWasAlive.FindRef(DungeonId))
				{
					++CouldBiteALivingCity;
				}
			}

			if (!TestTrue(FString::Printf(
					TEXT("seed %d day %d: %d detonations against %d timers on "
						 "a kind that bites"),
					Seed, Report.Day, DetonatedToday, CouldBite),
					DetonatedToday <= CouldBite))
			{
				return false;
			}

			// A DAY WHOSE TIMERS ALL BELONGED TO A KIND THAT IS NOT ORDINARY
			// MUST NOT HAVE MOVED `DungeonsDetonated`. This is the assertion a
			// counter that just followed `Resolved` would fail. THE EMPIRE MAY
			// STILL HAVE PAID THAT DAY, since 2026-10-13: a Quest dungeon's
			// timer hits its host, and that is counted in `QuestHits` and not
			// here. The label used to say "so the empire paid nothing".
			if (CouldBite == 0 && UnknownResolves == 0
				&& !Report.Resolved.IsEmpty())
			{
				++QuietDaysChecked;

				TestEqual(FString::Printf(
					TEXT("seed %d day %d: %d timers ran out and none was an "
						 "ordinary dungeon's, so the count of ordinary "
						 "dungeons that hit a city did not move"),
					Seed, Report.Day, Report.Resolved.Num()),
					DetonatedToday, 0);
			}

			// AND ON A DAY WHERE NOTHING FELL, THE COUNT IS EXACT. A fall
			// part way through a day changes which hosts are alive after this
			// snapshot was taken, so those days are skipped rather than
			// guessed at.
			if (Report.Fallen.IsEmpty() && UnknownResolves == 0
				&& !Report.Resolved.IsEmpty())
			{
				++ExactDaysChecked;

				TestEqual(FString::Printf(
					TEXT("seed %d day %d: every biting timer on a living city "
						 "cost that city something"), Seed, Report.Day),
					DetonatedToday, CouldBiteALivingCity);
			}
		}
	}

	AddInfo(FString::Printf(
		TEXT("%d campaigns: %d timers ran out, %d of them cost a city "
			 "something, and %d belonged to a kind that never bites. Checked "
			 "exactly on %d days where nothing fell and %d days where every "
			 "timer was a quiet one"),
		Campaigns, ResolvedInAll, DetonationsInAll, QuietResolves,
		ExactDaysChecked, QuietDaysChecked));

	TestTrue(TEXT("timers actually ran out"), ResolvedInAll > 0);
	TestTrue(TEXT("and the empire actually paid for some of them"),
			 DetonationsInAll > 0);

	// **AND THE TWO NUMBERS ARE NOT THE SAME NUMBER.** Without this a counter
	// raised once per entry in `Resolved` would satisfy everything above, which
	// is exactly the arithmetic the model uses and issue #1373 records.
	TestTrue(TEXT("and strictly fewer resolves cost a city than ran out, so "
				  "this is not a second name for the report's list"),
			 DetonationsInAll < ResolvedInAll);

	TestTrue(TEXT("and days on which every timer was a quiet one were actually "
				  "reached"), QuietDaysChecked > 0);
	TestTrue(TEXT("and the exact comparison was actually made"),
			 ExactDaysChecked > 0);

	return true;
}

/**
 * `Describe` says what the player has achieved, and which dungeon is which kind.
 *
 * WHY THIS IS WORTH A TEST. `Describe` is what `Cataclysm.ShowEmpire` and
 * `Cataclysm.EmpireAdvance` print, so it is the only way anybody outside a
 * screen looks at a run -- and until issue #1324 slice 5 it had no test at all
 * while three sessions had edited it. It also said nothing about a dungeon's
 * KIND, so a Quest dungeon and an ordinary one read identically, which is
 * useless beside a count of quest objectives.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDescribesProgressTest,
	"Cataclysm.EmpireRun.DescribeSaysWhatWasClearedAndWhichDungeonIsAQuest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDescribesProgressTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Fresh = NewObject<UCataclysmEmpireRun>();

	TestEqual(TEXT("a run that has not begun says so"), Fresh->Describe(),
			  FString(TEXT("The run has not begun.")));

	// A CAMPAIGN WALKED UNTIL A QUEST DUNGEON IS STANDING, searched for rather
	// than assumed. The first wave always brings one since 2026-12-30.
	UCataclysmEmpireRun* Run = MakeRun(1);

	int32 QuestId = INDEX_NONE;
	int32 Advanced = 0;
	while (QuestId == INDEX_NONE && Advanced < 200)
	{
		for (const FCataclysmDungeon& Standing : Run->Dungeons)
		{
			if (Standing.Type == ECataclysmDungeonType::Quest)
			{
				QuestId = Standing.DungeonId;
				break;
			}
		}

		if (QuestId != INDEX_NONE)
		{
			break;
		}

		Run->AdvanceDay();
		++Advanced;
	}

	if (!TestTrue(TEXT("a quest dungeon was found to describe"),
				  QuestId != INDEX_NONE))
	{
		return false;
	}

	const FString WithAQuest = Run->Describe();

	TestTrue(TEXT("the quest dungeon is named as one"),
			 WithAQuest.Contains(TEXT("(Quest"), ESearchCase::CaseSensitive));

	// AND NOT THE ORDINARY ONES. "Basic" must never appear, or every line
	// carries a word that distinguishes the common case from itself.
	TestFalse(TEXT("and an ordinary dungeon is not labelled Basic"),
			  WithAQuest.Contains(TEXT("Basic"), ESearchCase::CaseSensitive));

	// NOTHING CLEARED YET SAYS SO, WITH THE NUMBERS. This is the line a person
	// running `Cataclysm.ShowEmpire` reads.
	TestTrue(TEXT("it reports nothing cleared before anything is"),
			 WithAQuest.Contains(
				 TEXT("0 dungeons cleared, 0 of them ordinary. 0 quest "
					  "objectives earned."), ESearchCase::CaseSensitive));

	TestTrue(TEXT("and it clears"), Run->ClearDungeon(QuestId));

	const FString AfterAClear = Run->Describe();

	TestTrue(TEXT("and the objective is reported"),
			 AfterAClear.Contains(
				 TEXT("1 dungeons cleared, 0 of them ordinary. 1 quest "
					  "objectives earned."), ESearchCase::CaseSensitive));

	// AND THE DUNGEON IS GONE FROM THE LISTING, so the line above is describing
	// a board that really changed rather than a counter that moved on its own.
	TestFalse(TEXT("the cleared dungeon is no longer listed"),
			  AfterAClear.Contains(
				  *FString::Printf(TEXT("dungeon %d "), QuestId),
				  ESearchCase::CaseSensitive));

	return true;
}

// ---------------------------------------------------------------------------
// A relocating Siege and the one-per-city cap -- issue #1371
// ---------------------------------------------------------------------------

namespace CataclysmEmpireRunTest
{
	/**
	 * A run with the opening surge cleared away and nothing standing.
	 *
	 * WHY A DAY IS SPENT RATHER THAN THE SCHEDULE BEING REACHED INTO. "A surge
	 * is triggered at run start", so day 1 lands a wave whatever else is done.
	 * Spending the day and then emptying both lists leaves the map intact -- no
	 * city falls in one day -- and the clock's next surge 90 days off.
	 *
	 * THE BOARD IT LEAVES IS EMPTY AND THE LAST SURGE WAS DAY 1, so a run left
	 * with no ORDINARY dungeon standing is sent a wave of 30 at the end of the
	 * next day it advances: since issue #2865 (the owner's rulings of 2026-11-23
	 * and 2026-11-24) a Quest dungeon, a Fallen City and a Cataclysm dungeon do
	 * not count and no least interval holds it back. From issue #1414 until then
	 * the wave waited for day 26. A test that must stay quiet puts an ordinary
	 * dungeon down, or calls `HoldTheBoard`, AND FELLS NO CITY THROUGH THE RUN:
	 * since the owner's ruling of 2026-11-24 every fall brings a wave of its own,
	 * whatever stands on the board.
	 */
	UCataclysmEmpireRun* MakeEmptyRun(int32 Seed)
	{
		UCataclysmEmpireRun* Run = MakeRun(Seed);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return Run;
	}

	void PlaceDungeon(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type,
					  ECataclysmDungeonSubType SubType, const FCataclysmCity& City, float ResolveDays);

	/**
	 * Puts down one ordinary dungeon whose timer never runs out ON THE PILLAR, so the board always holds an ordinary
	 * dungeon and no empty-board wave lands. Issue #2865: until the owner's ruling of 2026-11-23 the least interval of
	 * 25 days kept an empty board quiet after a surge, and each test that calls this relied on that.
	 *
	 * THE PILLAR BECAUSE NOTHING ELSE TOUCHES IT: a wave never targets it (`UCataclysmEmpireMap::ExposedCities` leaves it
	 * out, and `PickTargets` asks that) and it does not fall in these tests. It takes no random draw. So the one thing
	 * that moves is a count of every dungeon on the map, by one, which each caller says.
	 *
	 * CALLED BEFORE ANY POINTER INTO `Run.Dungeons` IS TAKEN: it adds to that array, which can move it.
	 *
	 * IT DOES NOT STOP A CITY'S FALL FROM BRINGING A WAVE. Every fall does since the owner's ruling of 2026-11-24.
	 */
	void HoldTheBoard(UCataclysmEmpireRun& Run, int32 DungeonId)
	{
		PlaceDungeon(Run, DungeonId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
					 *Run.Map->Find(Run.Map->PillarId), 10000.0f);
	}

	/**
	 * Puts a dungeon on a city with a timer, exactly as a surge would, `bShortDepth` included, so that a death in it does
	 * not cut it. Its twenty floors are five times an Outpost's usual four, and so is what it hits with.
	 */
	void PlaceDungeon(UCataclysmEmpireRun& Run, int32 DungeonId,
					  ECataclysmDungeonType Type,
					  ECataclysmDungeonSubType SubType,
					  const FCataclysmCity& City, float ResolveDays)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.SubType = SubType;
		Dungeon.CityId = City.CityId;
		Dungeon.CityTier = City.Tier;
		Dungeon.Floors = 20;
		Dungeon.bShortDepth = true;
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();

		Run.Dungeons.Add(Dungeon);

		// THE CLOCK IS WHAT MAKES THE TIMER FIRE, and `AdvanceDay` reads the
		// clock rather than the dungeon. A dungeon added to one and not the
		// other never resolves, which would make every test below vacuous.
		Run.Clock->AddDungeon(DungeonId, Dungeon.Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	/** A rim Outpost with exactly two perimeter links, and those two links.
	 *
	 * ON AN INTACT MAP A RIM OUTPOST'S EXPOSED NEIGHBOURS ARE ITS PERIMETER
	 * LINKS AND NOTHING ELSE: it has no cities further out, and the ring inside
	 * it is sealed precisely because the rim still stands. So a scenario built
	 * on one has a known target set of exactly two cities, and a dungeon that
	 * ends up anywhere else is a defect rather than an option nobody thought
	 * about.
	 */
	bool FindRimPair(const UCataclysmEmpireRun& Run, int32& OutHome,
					 int32& OutFirst, int32& OutSecond)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Ring() == 3 && City.Perimeter.Num() == 2)
			{
				OutHome = City.CityId;
				OutFirst = City.Perimeter[0];
				OutSecond = City.Perimeter[1];
				return true;
			}
		}

		return false;
	}
}

/**
 * A Quest dungeon carrying a Siege refuses a city that already has one.
 *
 * **THE OWNER'S RULING OF 2026-09-06, VERBATIM: "Check the limit on arrival
 * too".** Issue #1371. The design's Siege row says "Max 1 per city".
 * `UCataclysmSurgeScheduler::RollSubType` enforced that when a dungeon was
 * created and nothing enforced it when one moved, so a Quest dungeon that had
 * rolled Siege could walk onto a besieged city and the city would take the daily
 * bite twice. Two alternatives were offered and rejected: letting two Sieges
 * share a city, and barring a Quest dungeon from carrying a Siege at all.
 *
 * **THE SITUATION IS BUILT BY HAND, AND THAT IS THE WHOLE POINT OF THIS TEST.**
 * Issue #1371 measured it over 40 campaigns of the model: **2** Siege-carrying
 * Quest dungeons moved and **0** landings would have broken the cap. So a test
 * that ran campaigns and found no violation would pass, unchanged, against a
 * build with no check in it -- it would be reporting the rarity of the situation
 * and calling it a rule. Everything below places the dungeons itself.
 *
 * WHAT EACH PART DOES.
 *
 *   1. `Redirected` -- a besieged neighbour and a free one. The only legal
 *      answer is the free one, and it has to actually be reached: refusing the
 *      move altogether would satisfy "it did not land on the besieged city"
 *      while breaking the owner's "pick another adjacent city".
 *   2. `Stayed` -- the same scenario when the coin says no. Counted rather than
 *      forbidden, because `QuestMoveChance` is 0.5 and about half of these do
 *      exactly that; both are asserted to happen so neither can be the whole
 *      sample.
 *   3. Every neighbour besieged -- the owner's other outcome, "or stay where it
 *      is if there is none". Asserted on every seed, not as a rate.
 *   4. **A dungeon carrying no Siege is not refused.** The control that keeps
 *      the rule narrow: the cap is "max 1 Siege per city", not "one dungeon per
 *      besieged city", and a check written against the destination alone would
 *      pass part 1 and fail this.
 *   5. **The besieged city is a legal target when nothing carries a Siege.**
 *      The control that makes the refusal mean something: if that city were
 *      sealed or not adjacent, the ordinary filter would already exclude it and
 *      parts 1 to 3 would pass with no Siege rule present at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunSiegeArrivalTest,
	"Cataclysm.EmpireRun.ARelocatingSiegeRefusesACityThatAlreadyHasOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunSiegeArrivalTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	constexpr int32 Seeds = 60;
	constexpr int32 Wanderer = 9000;
	constexpr int32 Sitting = 9001;
	constexpr int32 SecondSitting = 9002;

	// LONG ENOUGH THAT THE SITTING SIEGE NEVER RESOLVES while the wandering
	// dungeon's one-day timer does. A Siege whose own timer fired would move
	// nothing -- a Basic dungeon bites -- but it would take draws off the
	// stream and muddle what the run did.
	constexpr float Never = 900.0f;

	int32 Redirected = 0;
	int32 Stayed = 0;
	int32 LandedOnTheBesiegedCity = 0;
	int32 PlainDungeonReachedTheBesiegedCity = 0;

	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		// -- 1 and 2: one neighbour besieged, one free ----------------------
		{
			UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);

			int32 Home = INDEX_NONE;
			int32 Blocked = INDEX_NONE;
			int32 Free = INDEX_NONE;

			if (!TestTrue(TEXT("the map has a rim Outpost with two perimeter "
							   "links"),
						  FindRimPair(*Run, Home, Blocked, Free)))
			{
				return false;
			}

			PlaceDungeon(*Run, Sitting, ECataclysmDungeonType::Basic,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(Blocked), Never);
			PlaceDungeon(*Run, Wanderer, ECataclysmDungeonType::Quest,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(Home), 1.0f);

			// THE CONTROL, AND IT IS CHECKED BEFORE THE DAY RATHER THAN
			// ASSUMED. `PickRelocation` asked with no Siege information offers
			// both neighbours; if it did not, the refusal below would be the
			// ordinary adjacency filter doing the work and this test would
			// prove nothing about issue #1371.
			{
				FRandomStream Probe(Seed);
				TSet<int32> Offered;
				for (int32 Draw = 0; Draw < 40; ++Draw)
				{
					Offered.Add(UCataclysmSurgeScheduler::PickRelocation(
						*Run->Map, *Run->Map->Find(Home), Probe));
				}

				TestTrue(TEXT("the besieged city is an ordinary legal target "
							  "when nothing carries a Siege"),
						 Offered.Contains(Blocked));
				TestTrue(TEXT("and so is the free one"),
						 Offered.Contains(Free));
			}

			const FCataclysmDayReport Report = Run->AdvanceDay();

			if (!TestTrue(TEXT("the wandering dungeon's timer ran out"),
						  Report.Resolved.Contains(Wanderer)))
			{
				return false;
			}

			const FCataclysmDungeon* Moved = Run->FindDungeon(Wanderer);

			if (!TestNotNull(TEXT("and it is still standing"), Moved))
			{
				return false;
			}

			if (Moved->CityId == Blocked)
			{
				++LandedOnTheBesiegedCity;

				AddError(FString::Printf(
					TEXT("seed %d: a Quest dungeon carrying a Siege moved onto "
						 "%s, which already holds one. The owner ruled on "
						 "2026-09-06, verbatim \"Check the limit on arrival "
						 "too\"; issue #1371"),
					Seed, *Run->Map->Find(Blocked)->Name));
			}
			else if (Moved->CityId == Free)
			{
				++Redirected;
			}
			else if (Moved->CityId == Home)
			{
				++Stayed;
			}
			else
			{
				AddError(FString::Printf(
					TEXT("seed %d: the dungeon reached city %d, which is "
						 "neither of its two rim neighbours nor the city it "
						 "stood on"),
					Seed, Moved->CityId));
			}

			// AND THE CAP HELD ON EVERY CITY, read off the run rather than
			// inferred from where this one dungeon went.
			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				int32 Sieges = 0;
				for (const FCataclysmDungeon& Standing : Run->Dungeons)
				{
					if (Standing.SubType == ECataclysmDungeonSubType::Siege
						&& Standing.CityId == City.CityId)
					{
						++Sieges;
					}
				}

				TestTrue(FString::Printf(
					TEXT("%s holds no more than %d Siege"), *City.Name,
					UCataclysmSurgeScheduler::SiegesPerCity),
					Sieges <= UCataclysmSurgeScheduler::SiegesPerCity);
			}
		}

		// -- 3: every neighbour besieged, so it stays ------------------------
		{
			UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);

			int32 Home = INDEX_NONE;
			int32 First = INDEX_NONE;
			int32 Second = INDEX_NONE;
			FindRimPair(*Run, Home, First, Second);

			PlaceDungeon(*Run, Sitting, ECataclysmDungeonType::Basic,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(First), Never);
			PlaceDungeon(*Run, SecondSitting, ECataclysmDungeonType::Basic,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(Second), Never);
			PlaceDungeon(*Run, Wanderer, ECataclysmDungeonType::Quest,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(Home), 1.0f);

			const FCataclysmDayReport Report = Run->AdvanceDay();
			const FCataclysmDungeon* Moved = Run->FindDungeon(Wanderer);

			if (Moved != nullptr)
			{
				TestEqual(FString::Printf(
					TEXT("seed %d: every neighbour is besieged, so the dungeon "
						 "stays where it is"), Seed),
					Moved->CityId, Home);

				TestFalse(FString::Printf(
					TEXT("seed %d: and it is not in the day's relocated list"),
					Seed),
					Report.Relocated.Contains(Wanderer));
			}
		}

		// -- 4: a dungeon carrying no Siege is not refused -------------------
		{
			UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);

			int32 Home = INDEX_NONE;
			int32 Blocked = INDEX_NONE;
			int32 Free = INDEX_NONE;
			FindRimPair(*Run, Home, Blocked, Free);

			PlaceDungeon(*Run, Sitting, ECataclysmDungeonType::Basic,
						 ECataclysmDungeonSubType::Siege,
						 *Run->Map->Find(Blocked), Never);
			PlaceDungeon(*Run, Wanderer, ECataclysmDungeonType::Quest,
						 ECataclysmDungeonSubType::Horde,
						 *Run->Map->Find(Home), 1.0f);

			Run->AdvanceDay();

			const FCataclysmDungeon* Moved = Run->FindDungeon(Wanderer);

			if (Moved != nullptr && Moved->CityId == Blocked)
			{
				++PlainDungeonReachedTheBesiegedCity;
			}
		}
	}

	AddInfo(FString::Printf(
		TEXT("%d seeds: a Siege-carrying Quest dungeon was redirected to the "
			 "free neighbour %d times, stayed %d times because the coin said "
			 "no, and landed on the besieged city %d times. A Horde-carrying "
			 "one reached the besieged city %d times"),
		Seeds, Redirected, Stayed, LandedOnTheBesiegedCity,
		PlainDungeonReachedTheBesiegedCity));

	// **THE RULE.** One counter-example is a failure; this is not a rate.
	TestEqual(TEXT("no Siege-carrying dungeon ever landed on a besieged city"),
			  LandedOnTheBesiegedCity, 0);

	// **AND IT WAS REDIRECTED RATHER THAN STOPPED.** The owner ruled it must
	// "pick another adjacent city"; a check that simply cancelled the move
	// would pass the assertion above and fail the ruling.
	TestTrue(TEXT("and it reached the free neighbour instead, at least once"),
			 Redirected > 0);

	// BOTH OUTCOMES OF THE COIN OCCURRED, so neither half of the sample is the
	// whole of it. `QuestMoveChance` is 0.5 and these are 60 independent seeds.
	TestTrue(TEXT("and some of the seeds declined the move, which is the "
				  "chance rather than the cap"),
			 Stayed > 0);

	// **THE CONTROL THAT KEEPS THE RULE NARROW.** Without this, a
	// `PickRelocation` that refused every besieged city to every dungeon would
	// pass everything above -- and that is a different, much larger rule than
	// the one the owner ruled.
	TestTrue(TEXT("a dungeon carrying no Siege still reached the besieged "
				  "city"),
			 PlainDungeonReachedTheBesiegedCity > 0);

	return true;
}

// ---------------------------------------------------------------------------
// A death inside a dungeon -- issue #41
// ---------------------------------------------------------------------------
//
// `ResolveDungeonOnDeath` and `DeathDayCost` on their own: a run, a map and a
// clock, and no game mode, no world and no character. What the game does with
// them is `ACataclysmDungeonGameMode::EndTheDungeonForADeath`, tested in the
// `Cataclysm` module's `CataclysmDungeonCostsDaysTests.cpp`.

namespace CataclysmEmpireRunTest
{
	/** The first Outpost of the map that has not fallen, or `INDEX_NONE`. */
	int32 FirstStandingOutpost(const UCataclysmEmpireRun& Run)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
			{
				return City.CityId;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Gives a dungeon `PlaceDungeon` put down the points it takes when it
	 * resolves, and writes how many days its timer has left.
	 *
	 * `PlaceDungeon` LEAVES THE DAMAGE AT NOUGHT, which the relocation tests it
	 * was written for do not read. A death's resolve is measured by what the
	 * city pays, so these tests give every kind some, the kinds that never
	 * resolve included: if one of those were resolved by mistake it would show.
	 */
	void GiveDamageAndDaysLeft(UCataclysmEmpireRun& Run, int32 DungeonId,
							   float DefencePoints, float PopulationPoints,
							   float DaysLeft)
	{
		for (FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.DungeonId == DungeonId)
			{
				Standing.DefenceDamage = DefencePoints;
				Standing.PopulationDamage = PopulationPoints;
			}
		}

		for (FCataclysmDungeonTimer& Counting : Run.Clock->Timers)
		{
			if (Counting.DungeonId == DungeonId)
			{
				Counting.DaysUntilResolve = DaysLeft;
			}
		}
	}

	/** Every city's population, indexed by city identifier. */
	TArray<float> PopulationSnapshot(const UCataclysmEmpireRun& Run)
	{
		TArray<float> Population;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			Population.Add(City.Population);
		}
		return Population;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDeathResolvesTest,
	"Cataclysm.EmpireRun.ADeathMakesAnOrdinaryDungeonHitItsCityOnceAndLeaveTheMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDeathResolvesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 DiedIn = 9001;

	// A FULL TIMER OF THIRTY DAYS WITH TWO LEFT, on an ordinary dungeon that
	// takes 100 points of defence and 40 of population before scaling.
	const float FullTimer = 30.0f;
	const float DaysLeft = 2.0f;

	// -- THE CONTROL: no death, and five days pass -------------------------
	//
	// The two days run out and the timer resolves the dungeon. This is what the
	// last check below is measured against: without it, "no second resolve in
	// five days" would be true of a dungeon whose timer could not have run out.
	// Since 2026-10-13 that dungeon then leaves the map, so one is also the
	// most it can ever be.
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(1);
		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the control's map has an Outpost"),
					  CityId != INDEX_NONE))
		{
			return false;
		}

		PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 FullTimer);
		GiveDamageAndDaysLeft(*Run, DiedIn, 100.0f, 40.0f, DaysLeft);

		Run->AdvanceDays(5);

		TestEqual(TEXT("CONTROL: with no death the two days run out and the timer resolves it once"),
				  Run->DungeonsDetonated, 1);
	}

	// -- THE DEATH --------------------------------------------------------
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost"), CityId != INDEX_NONE))
	{
		return false;
	}

	PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId), FullTimer);
	// 50 POINTS BEFORE SCALING, so 250 of the Outpost's 1,000: a hit it can pay twice.
	GiveDamageAndDaysLeft(*Run, DiedIn, 50.0f, 20.0f, DaysLeft);

	// THE PLAYER IS INSIDE IT, which is what the game mode tells the clock.
	Run->Clock->EnterDungeon(DiedIn);

	const FCataclysmDungeon* Placed = Run->FindDungeon(DiedIn);
	const FCataclysmCity* City = Run->Map->Find(CityId);
	if (!TestNotNull(TEXT("set-up: the dungeon is on the map"), Placed)
		|| !TestNotNull(TEXT("set-up: and so is its city"), City))
	{
		return false;
	}

	// WHAT ONE RESOLVE TAKES, worked out the way `ResolveDungeon` does.
	const float DefenceBite = Placed->DefenceDamage * Placed->BiteScale();
	const float PopulationBite = Placed->PopulationDamage * Placed->BiteScale();

	const float DefenceBefore = City->Defence;
	const float PopulationBefore = City->Population;
	const int32 DayBefore = Run->Day();

	if (!TestTrue(TEXT("set-up: one resolve is a real amount the city can pay twice"),
				  DefenceBite > 1.0f && PopulationBite > 1.0f
					  && DefenceBefore > 2.0f * DefenceBite
					  && PopulationBefore > 2.0f * PopulationBite)
		|| !TestEqual(TEXT("set-up: before the death no resolve has cost a city"),
					  Run->DungeonsDetonated, 0))
	{
		return false;
	}

	const FCataclysmDayReport Report = Run->ResolveDungeonOnDeath(DiedIn);

	// THE CONSEQUENCE LANDED ON ITS CITY, ONCE.
	TestEqual(TEXT("the city lost one resolve's worth of defence"),
			  DefenceBefore - City->Defence, DefenceBite, 0.01f);
	TestEqual(TEXT("and one resolve's worth of population"),
			  PopulationBefore - City->Population, PopulationBite, 0.01f);
	TestEqual(TEXT("one resolve has cost a city"), Run->DungeonsDetonated, 1);

	// THE REPORT SAYS SO, AND NO DAY PASSED.
	TestEqual(TEXT("the report names one dungeon as resolved"),
			  Report.Resolved.Num(), 1);
	TestTrue(TEXT("and it is this one"), Report.Resolved.Contains(DiedIn));
	TestEqual(TEXT("no city fell"), Report.Fallen.Num(), 0);
	TestEqual(TEXT("the report carries the day it already was"),
			  Report.Day, DayBefore);
	TestEqual(TEXT("and the run's day did not move"), Run->Day(), DayBefore);

	// IT HIT ITS CITY, SO IT IS OFF THE MAP AND OFF THE CLOCK. Until 2026-10-13
	// this test held the opposite: the dungeon stayed with its timer back at
	// thirty days. The owner's rule of 2026-10-08, verbatim: "Ordinary dungeons
	// will do their city/population damage, and then despawn."
	TestNull(TEXT("the dungeon has no timer"), Run->Clock->FindTimer(DiedIn));
	TestNull(TEXT("the dungeon is off the map"), Run->FindDungeon(DiedIn));

	// THE COUNT OF THAT DUNGEON'S RESOLVES IS NOT KEPT ANYWHERE NOW. It lived on
	// the dungeon's timer, `FCataclysmDungeonTimer::TimesResolved`, and the
	// timer left with the dungeon. This was the one dungeon on the board, so
	// the clock holds no timer at all. The run's own count, one, is asserted
	// above.
	TestEqual(TEXT("the clock keeps no count of that dungeon's resolves: no timer is left on it"),
			  Run->Clock->Timers.Num(), 0);

	// THE REPORT NAMES THE CITY IT HIT AND LEFT, AND NOTHING AS ABSORBED.
	TestEqual(TEXT("the report names one city as hit by a dungeon that left"),
			  Report.HitAndLeft.Num(), 1);
	TestTrue(TEXT("and it is this dungeon's city"),
			 Report.HitAndLeft.Contains(CityId));

	// THE CLOCK NO LONGER HOLDS THE PLAYER INSIDE IT. Removing the dungeon tells
	// the clock so; the caller still leaves, which then changes nothing here.
	TestEqual(TEXT("the clock does not hold the player inside it"),
			  Run->Clock->CurrentDungeonId, static_cast<int32>(INDEX_NONE));

	// AND NOTHING MORE LANDS. The caller leaves, and five days pass, as a
	// Standard death charges. An ordinary dungeon on the Pillar holds the board
	// for them, so no empty-board wave lands: since issue #2865 one would land at
	// the end of the next day, and a Siege in it could bite this city. Until then
	// none was due before day 26.
	Run->Clock->LeaveDungeon();
	HoldTheBoard(*Run, 9003);
	Run->AdvanceDays(5);

	TestEqual(TEXT("five days later still only the one resolve has cost a city"),
			  Run->DungeonsDetonated, 1);
	TestEqual(TEXT("and the city has lost nothing more"),
			  DefenceBefore - City->Defence, DefenceBite, 0.01f);
	TestEqual(TEXT("five days later no timer counts down for it"),
			  Run->Clock->DaysUntilResolveFor(DiedIn), -1.0f, 0.001f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDeathSparesOtherKindsTest,
	"Cataclysm.EmpireRun.ADeathResolvesNothingInADungeonCityOrADungeonThatIsNotThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDeathSparesOtherKindsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 DiedIn = 9001;

	// EACH KIND A DEATH DOES NOT RESOLVE, ON A STANDING CITY, CARRYING DAMAGE. A
	// Dungeon City and the Cataclysm's own dungeon carry none in the game; here
	// each is given 100 and 40 so a mistaken resolve shows. A Quest dungeon was
	// the third until 2026-12-23; the next test is its own.
	//
	// THREE DAYS LEFT ON A TIMER OF TWENTY-FIVE. Each kind is run on for five
	// days twice, once after the call and once without it, and the two must
	// agree: the call moved no timer and drew nothing from the run's chance.
	const ECataclysmDungeonType Kinds[2] = {
		ECataclysmDungeonType::FallenCity,
		ECataclysmDungeonType::Cataclysm};
	const TCHAR* const KindNames[2] = {TEXT("Dungeon City"), TEXT("Cataclysm dungeon")};

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const TCHAR* const Kind = KindNames[Index];

		float TimerAfterTheDays[2] = {0.0f, 0.0f};
		int32 CityAfterTheDays[2] = {INDEX_NONE, INDEX_NONE};
		int32 ResolvesAfterTheDays[2] = {-1, -1};

		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const bool bThePlayerDied = Pass == 0;

			UCataclysmEmpireRun* Run = MakeEmptyRun(1);
			const int32 CityId = FirstStandingOutpost(*Run);
			if (!TestTrue(TEXT("set-up: the map has an Outpost"),
						  CityId != INDEX_NONE))
			{
				return false;
			}

			PlaceDungeon(*Run, DiedIn, Kinds[Index], ECataclysmDungeonSubType::None,
						 *Run->Map->Find(CityId), 25.0f);
			GiveDamageAndDaysLeft(*Run, DiedIn, 100.0f, 40.0f, 3.0f);

			if (bThePlayerDied)
			{
				const TArray<float> DefenceBefore = DefenceSnapshot(*Run);
				const TArray<float> PopulationBefore = PopulationSnapshot(*Run);
				const int32 DayBefore = Run->Day();

				const FCataclysmDayReport Report = Run->ResolveDungeonOnDeath(DiedIn);

				TestEqual(FString::Printf(TEXT("%s: the report names nothing as resolved"), Kind),
						  Report.Resolved.Num(), 0);
				TestEqual(FString::Printf(TEXT("%s: and nothing as moved"), Kind),
						  Report.Relocated.Num(), 0);
				TestEqual(FString::Printf(TEXT("%s: no resolve cost a city"), Kind),
						  Run->DungeonsDetonated, 0);
				TestTrue(FString::Printf(TEXT("%s: no city's defence changed"), Kind),
						 DefenceSnapshot(*Run) == DefenceBefore);
				TestTrue(FString::Printf(TEXT("%s: nor any city's population"), Kind),
						 PopulationSnapshot(*Run) == PopulationBefore);
				TestEqual(FString::Printf(TEXT("%s: its timer still has its three days"), Kind),
						  Run->Clock->DaysUntilResolveFor(DiedIn), 3.0f, 0.001f);
				TestEqual(FString::Printf(TEXT("%s: no day passed"), Kind),
						  Run->Day(), DayBefore);

				const FCataclysmDungeon* Still = Run->FindDungeon(DiedIn);
				if (!TestNotNull(*FString::Printf(TEXT("%s: it is still on the map"), Kind),
								 Still))
				{
					return false;
				}
				TestEqual(FString::Printf(TEXT("%s: on the city it was on"), Kind),
						  Still->CityId, CityId);
			}

			Run->AdvanceDays(5);

			const FCataclysmDungeon* Later = Run->FindDungeon(DiedIn);
			const FCataclysmDungeonTimer* Counting = Run->Clock->FindTimer(DiedIn);
			TimerAfterTheDays[Pass] = Run->Clock->DaysUntilResolveFor(DiedIn);
			CityAfterTheDays[Pass] = Later ? Later->CityId : INDEX_NONE;
			ResolvesAfterTheDays[Pass] = Counting ? Counting->TimesResolved : -1;
		}

		// THE CONTROL IS THE SECOND PASS, the same five days with no death.
		TestEqual(FString::Printf(
					  TEXT("CONTROL, %s: with no death its clock ran out on the third day and has run two since"),
					  Kind),
				  TimerAfterTheDays[1], 23.0f, 0.001f);
		TestEqual(FString::Printf(
					  TEXT("%s: five days after the death its timer is what the days alone make it"),
					  Kind),
				  TimerAfterTheDays[0], TimerAfterTheDays[1], 0.001f);
		TestEqual(FString::Printf(
					  TEXT("%s: it stands on the city the days alone leave it on"), Kind),
				  CityAfterTheDays[0], CityAfterTheDays[1]);
		TestEqual(FString::Printf(
					  TEXT("%s: its timer has run out as often as the days alone make it"),
					  Kind),
				  ResolvesAfterTheDays[0], ResolvesAfterTheDays[1]);
	}

	// A DUNGEON THAT IS NOT THERE, AND A RUN THAT HAS NOT BEGUN. Neither is an
	// error and neither does anything.
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(1);
		const TArray<float> DefenceBefore = DefenceSnapshot(*Run);

		const FCataclysmDayReport Report = Run->ResolveDungeonOnDeath(DiedIn);

		TestEqual(TEXT("no such dungeon: the report names nothing as resolved"),
				  Report.Resolved.Num(), 0);
		TestEqual(TEXT("no such dungeon: no resolve cost a city"),
				  Run->DungeonsDetonated, 0);
		TestTrue(TEXT("no such dungeon: no city's defence changed"),
				 DefenceSnapshot(*Run) == DefenceBefore);

		UCataclysmEmpireRun* NotBegun = NewObject<UCataclysmEmpireRun>();
		const FCataclysmDayReport Nothing = NotBegun->ResolveDungeonOnDeath(DiedIn);
		TestEqual(TEXT("a run that has not begun: the report names nothing as resolved"),
				  Nothing.Resolved.Num(), 0);
		TestEqual(TEXT("a run that has not begun: and carries no day"), Nothing.Day, 0);
	}

	// THE CONTROL THAT THE DAMAGE WAS REAL. The same dungeon as an ordinary one
	// does cost its city, so the two kinds above were spared by their kind.
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(1);
		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the control's map has an Outpost"),
					  CityId != INDEX_NONE))
		{
			return false;
		}

		PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId), 25.0f);
		GiveDamageAndDaysLeft(*Run, DiedIn, 100.0f, 40.0f, 3.0f);

		const float DefenceBefore = Run->Map->Find(CityId)->Defence;
		Run->ResolveDungeonOnDeath(DiedIn);

		TestTrue(FString::Printf(
					 TEXT("CONTROL: an ordinary dungeon carrying the same damage took %.1f defence"),
					 DefenceBefore - Run->Map->Find(CityId)->Defence),
				 DefenceBefore - Run->Map->Find(CityId)->Defence > 100.0f);
		TestEqual(TEXT("CONTROL: and one resolve cost a city"),
				  Run->DungeonsDetonated, 1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDeathInAQuestDungeonTest,
	"Cataclysm.EmpireRun.ADeathInAQuestDungeonIsItsTimerRunningOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-23: "also, dying causes the dungeon to resolve". A Hollow's first death adds one Void stack and its
 * second two, as its timer's hits do; a Horde's takes defence and people; the timer is full again each time, the dungeon
 * stays on the map, and over forty runs it sometimes moves and sometimes does not. One whose hit fells its city moves on.
 * CONTROL: an ordinary dungeon, after the same death, is off the map.
 */
bool FCataclysmEmpireRunDeathInAQuestDungeonTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 DiedIn = 9001;
	int32 Moved = 0;
	int32 Stayed = 0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		for (const bool bHollow : { true, false })
		{
			UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);
			const int32 CityId = FirstStandingOutpost(*Run);
			if (CityId == INDEX_NONE)
			{
				AddError(TEXT("set-up: the map has no Outpost"));
				return false;
			}
			PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Quest,
						 bHollow ? ECataclysmDungeonSubType::Hollow : ECataclysmDungeonSubType::Horde,
						 *Run->Map->Find(CityId), 25.0f);
			for (int32 Death = 1; Death <= 2; ++Death)
			{
				Run->Clock->EnterDungeon(DiedIn);
				GiveDamageAndDaysLeft(*Run, DiedIn, 0.0f, 0.0f, 3.0f);
				const int32 Host = Run->FindDungeon(DiedIn)->CityId;
				const FCataclysmCity Before = *Run->Map->Find(Host);
				const int32 DayBefore = Run->Day();
				const FCataclysmDayReport Report = Run->ResolveDungeonOnDeath(DiedIn);
				const FCataclysmCity& After = *Run->Map->Find(Host);
				const FCataclysmDungeon* Still = Run->FindDungeon(DiedIn);
				const FCataclysmDungeonTimer* Timer = Run->Clock->FindTimer(DiedIn);
				if (Still == nullptr || Timer == nullptr)
				{
					AddError(TEXT("a Quest dungeon left the map at a death"));
					return false;
				}
				const FString Which = FString::Printf(TEXT("seed %d, %s, death %d: "), Seed,
													  bHollow ? TEXT("Hollow") : TEXT("Horde"), Death);
				TestEqual(*(Which + TEXT("**Void stacks added**")), After.VoidStacks - Before.VoidStacks,
						  bHollow ? Death : 0);
				TestTrue(*(Which + TEXT("**defence and people taken**")),
						 bHollow ? After.Defence == Before.Defence && After.Population == Before.Population
								 : After.Defence < Before.Defence && After.Population < Before.Population);
				TestEqual(*(Which + TEXT("**its timer is full**")), Timer->DaysUntilResolve, 25.0f, 0.001f);
				TestEqual(*(Which + TEXT("counted once more")), Timer->TimesResolved, Death);
				TestTrue(*(Which + TEXT("the report names it")), Report.Resolved.Contains(DiedIn));
				TestEqual(*(Which + TEXT("no day passed")), Run->Day(), DayBefore);
				++(Still->CityId == Host ? Stayed : Moved);
			}
			TestEqual(TEXT("two deaths are two hits"), Run->QuestHits, 2);
			TestEqual(TEXT("and none is an ordinary dungeon's"), Run->DungeonsDetonated, 0);
		}
	}
	AddInfo(FString::Printf(TEXT("QUEST DEATHS: moved %d, stayed %d"), Moved, Stayed));
	TestTrue(TEXT("**it sometimes moves**"), Moved > 0);
	TestTrue(TEXT("**and sometimes stays**"), Stayed > 0);

	// THE HIT THAT FELLS ITS CITY: the same fall a timer's hit brings, and the dungeon moves on.
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const int32 CityId = FirstStandingOutpost(*Run);
	Run->Map->FindMutable(CityId)->Defence = 1.0f;
	PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Horde, *Run->Map->Find(CityId), 25.0f);
	const FCataclysmDayReport Fell = Run->ResolveDungeonOnDeath(DiedIn);
	TestTrue(TEXT("**the city fell**"), Run->Map->Find(CityId)->bFallen && Fell.Fallen.Contains(CityId));
	const FCataclysmDungeon* MovedOn = Run->FindDungeon(DiedIn);
	if (TestNotNull(TEXT("the Quest dungeon stands"), MovedOn))
	{
		TestNotEqual(TEXT("**on another city**"), MovedOn->CityId, CityId);
	}

	UCataclysmEmpireRun* Ordinary = MakeEmptyRun(1);
	PlaceDungeon(*Ordinary, DiedIn, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Ordinary->Map->Find(FirstStandingOutpost(*Ordinary)), 25.0f);
	Ordinary->ResolveDungeonOnDeath(DiedIn);
	TestNull(TEXT("CONTROL: an ordinary dungeon has left the map"), Ordinary->FindDungeon(DiedIn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDeathFellsTheCityTest,
	"Cataclysm.EmpireRun.ADeathWhoseResolveFellsTheCityAbsorbsTheDungeonAndLeavesNoTimerBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDeathFellsTheCityTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 DiedIn = 9001;
	const int32 Beside = 9002;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const int32 CityId = FirstStandingOutpost(*Run);
	FCataclysmCity* Weakened =
		CityId != INDEX_NONE ? Run->Map->FindMutable(CityId) : nullptr;
	if (!TestNotNull(TEXT("set-up: the map has an Outpost"), Weakened))
	{
		return false;
	}

	// TEN POINTS OF DEFENCE LEFT, and two ordinary dungeons on the city that
	// each take far more than ten. The player is inside the first.
	Weakened->Defence = 10.0f;

	PlaceDungeon(*Run, DiedIn, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Weakened, 30.0f);
	PlaceDungeon(*Run, Beside, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Weakened, 30.0f);
	GiveDamageAndDaysLeft(*Run, DiedIn, 100.0f, 40.0f, 30.0f);
	GiveDamageAndDaysLeft(*Run, Beside, 100.0f, 40.0f, 30.0f);
	Run->Clock->EnterDungeon(DiedIn);

	const int32 FallenBefore = Run->Map->FallenCityCount();
	const int32 DayBefore = Run->Day();

	// THE CONTROL: before the death the city stands and so do both dungeons.
	if (!TestFalse(TEXT("CONTROL: before the death the city has not fallen"),
				   Weakened->bFallen)
		|| !TestNotNull(TEXT("CONTROL: and the dungeon the player is in is on the map"),
						Run->FindDungeon(DiedIn))
		|| !TestNotNull(TEXT("CONTROL: and so is the one beside it"),
						Run->FindDungeon(Beside)))
	{
		return false;
	}

	// ASKED BEFORE THE FALL, because the fall's own surge moves the counts. This death is on day 1, the day of the
	// opening wave, and since the owner's ruling of 2026-11-24 on issue #2865, verbatim "surges from cities falling should happen regardless",
	// its fall fires a surge all the same: the run's second, twelve dungeons, where the
	// clock's second wave would be twenty-four. From issue #2380 until 2026-11-24 a fall's surge waited 25 days on the last,
	// none was due here, and this test asserted that none came.
	const int32 SurgesBefore = Run->Surges->SurgesFired;
	const int32 WaveDue = Run->Surges->DungeonsInNextSurge(/* bFromEmptyBoard */ false, /* bFromCityFall */ true);
	TestTrue(TEXT("set-up: a fall's surge is due on day 1, the day of the opening wave"),
			 Run->Surges->IsDueOnCityFall(Run->Day()));
	TestEqual(TEXT("set-up: and a fall's wave would be twelve"), WaveDue, 12);
	TestEqual(TEXT("CONTROL: where the clock's second wave would be twenty-four"), Run->Surges->DungeonsInNextSurge(), 24);
	const FCataclysmDayReport Report = Run->ResolveDungeonOnDeath(DiedIn);

	// THE CITY FELL TO THE RESOLVE.
	TestTrue(TEXT("the city fell"), Run->Map->Find(CityId)->bFallen);
	TestEqual(TEXT("and it is the one city that fell"),
			  Run->Map->FallenCityCount(), FallenBefore + 1);
	TestTrue(TEXT("the report names the city as fallen"),
			 Report.Fallen.Contains(CityId));
	TestEqual(TEXT("one resolve cost a city"), Run->DungeonsDetonated, 1);
	TestEqual(TEXT("no day passed"), Run->Day(), DayBefore);

	// AND TOOK BOTH DUNGEONS WITH IT.
	TestTrue(TEXT("the report names the dungeon the player died in as absorbed"),
			 Report.Absorbed.Contains(DiedIn));
	TestTrue(TEXT("and the one beside it"), Report.Absorbed.Contains(Beside));
	TestNull(TEXT("the dungeon the player died in is off the map"),
			 Run->FindDungeon(DiedIn));
	TestNull(TEXT("and so is the one beside it"), Run->FindDungeon(Beside));

	// NOTHING WAS DONE TO THE DUNGEON THAT IS GONE. No timer was put back for
	// it, the clock holds nobody inside it, and the two lists still agree.
	TestNull(TEXT("no timer counts down for the dungeon that is gone"),
			 Run->Clock->FindTimer(DiedIn));
	TestEqual(TEXT("the clock holds nobody inside a dungeon"),
			  Run->Clock->CurrentDungeonId, INDEX_NONE);

	FString WhyNot;
	const bool bListsAgree = UCataclysmEmpireRun::DungeonsAgreeWithTimers(
		Run->Dungeons, Run->Clock->Timers, WhyNot);
	TestTrue(FString::Printf(
				 TEXT("every dungeon still has one timer and every timer a dungeon: %s"),
				 *WhyNot),
			 bListsAgree);

	// AND WHAT A CITY FALLING DOES STILL HAPPENED: it became a Dungeon City, and
	// its fall fired a surge, as every fall does since issue #2865.
	bool bDungeonCityStands = false;
	for (const FCataclysmDungeon& Standing : Run->Dungeons)
	{
		bDungeonCityStands = bDungeonCityStands
			|| (Standing.Type == ECataclysmDungeonType::FallenCity
				&& Standing.CityId == CityId);
	}
	TestTrue(TEXT("a Dungeon City stands where the city fell"), bDungeonCityStands);
	TestTrue(TEXT("the fall fired a surge, though the opening wave came the same day"), Report.bSurged);
	TestEqual(TEXT("one surge, recorded on the scheduler"), Run->Surges->SurgesFired, SurgesBefore + 1);
	TestEqual(TEXT("and one on the report"), Report.Surges, 1);
	TestEqual(TEXT("of a fall's size, four"), Report.SurgeDungeons, WaveDue);
	TestEqual(TEXT("the report names the wave and the Dungeon City as arrived"), Report.Spawned.Num(), WaveDue + 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDeathDayCostTest,
	"Cataclysm.EmpireRun.TheDaysADeathCostsAreTheRunsLethalityModes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDeathDayCostTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// THE DESIGNED FIGURES, WRITTEN OUT: `docs/Cataclysm_GDD_v2.md` section II,
	// 5 days in Standard, 10 in Hardcore, 15 in Heretic. Each run is the control
	// for the other two: one answer for every rung would fail two of the three.
	const int32 DesignedCost[3] = {5, 10, 15};
	const TCHAR* const ModeName[3] =
		{TEXT("Standard"), TEXT("Hardcore"), TEXT("Heretic")};

	for (int32 Rung = 0; Rung < 3; ++Rung)
	{
		const UCataclysmEmpireRun* Run =
			MakeRun(1, ECataclysmSurgeMode::Static, Rung);

		TestEqual(FString::Printf(TEXT("a %s run charges %d days for a death"),
								  ModeName[Rung], DesignedCost[Rung]),
				  Run->DeathDayCost(), DesignedCost[Rung]);
	}

	// A RUN THAT HAS NOT BEGUN HAS NO MODE, and answers the gentlest.
	const UCataclysmEmpireRun* NotBegun = NewObject<UCataclysmEmpireRun>();
	TestEqual(TEXT("a run that has not begun answers Standard's 5"),
			  NotBegun->DeathDayCost(), 5);

	return true;
}

// ---------------------------------------------------------------------------
// A surge when the board empties -- issue #1414
// ---------------------------------------------------------------------------

namespace CataclysmEmpireRunTest
{
	/** A timer none of the empty-board tests lives long enough to see run out. */
	const float EmptyBoardNeverDays = 10000.0f;

	/**
	 * Advances a run a day at a time until its clock reads `Day`.
	 *
	 * @return how many of those days reported a surge of any cause.
	 */
	int32 SurgesWhileAdvancingTo(UCataclysmEmpireRun& Run, int32 Day)
	{
		int32 Surged = 0;

		while (Run.Day() < Day)
		{
			if (Run.AdvanceDay().bSurged)
			{
				++Surged;
			}
		}

		return Surged;
	}

	/** Clears every dungeon standing, as a player who beat them all would. */
	void ClearTheWholeBoard(UCataclysmEmpireRun& Run)
	{
		while (Run.DungeonCount() > 0)
		{
			if (!Run.ClearDungeon(Run.Dungeons[0].DungeonId))
			{
				return;
			}
		}
	}
}

/**
 * The scheduler's own answer, with no run and no map. Issue #2865, the owner's rulings of 2026-11-23 and 2026-11-24.
 *
 * `IsDueOnEmptyBoard` is two conditions since 2026-11-23: the rule is on, and no ordinary dungeon stands. The least
 * interval of 25 days no longer applies, so day 1, the day of a surge and the day after it all answer yes with nothing
 * standing. CONTROL: one ordinary dungeon standing answers no on the same days. Until then each of those days answered
 * no until 25 days after the last surge.
 *
 * AND ITS WAVE IS LARGER, the ruling of 2026-11-24, no stacking: `DungeonsInNextSurge(true)` adds
 * `ExtraDungeonsOnEmptyBoard` before the cap and the lethality multiplier (the coordinating session's judgement that
 * day). Since 2027-01-01 it is twelve, and every such surge is held at the 30 that is the most one brings. CONTROL: each
 * from the clock.
 *
 * NO ACTOR AND NO WORLD. Every figure is a day number or a count written by hand.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardIsDueTest,
	"Cataclysm.EmpireRun.TheSchedulerAnswersAnEmptyBoardWithNoLeastIntervalAndThirtyDungeons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardIsDueTest::RunTest(const FString& Parameters)
{
	UCataclysmSurgeScheduler* Scheduler = NewObject<UCataclysmSurgeScheduler>();

	TestTrue(TEXT("day 1 with no ordinary dungeon standing and no surge yet is due"),
			 Scheduler->IsDueOnEmptyBoard(1, 0));
	TestFalse(TEXT("CONTROL: day 1 with one ordinary dungeon standing is not"),
			  Scheduler->IsDueOnEmptyBoard(1, 1));
	TestEqual(TEXT("the opening wave from an empty board: 24 + 12, held at the limit of 30"),
			  Scheduler->DungeonsInNextSurge(/* bFromEmptyBoard */ true), 30);
	TestEqual(TEXT("CONTROL: the opening wave from the clock: 24"), Scheduler->DungeonsInNextSurge(), 24);

	Scheduler->RecordSurge(100);

	TestTrue(TEXT("the very day of a surge, day 100, with nothing ordinary standing is due"),
			 Scheduler->IsDueOnEmptyBoard(100, 0));
	TestTrue(TEXT("and day 101, one day after it"), Scheduler->IsDueOnEmptyBoard(101, 0));
	TestFalse(TEXT("CONTROL: day 101 with one ordinary dungeon standing is not"),
			  Scheduler->IsDueOnEmptyBoard(101, 1));
	TestFalse(TEXT("day 1000 with three standing is not"), Scheduler->IsDueOnEmptyBoard(1000, 3));
	TestEqual(TEXT("a later wave from an empty board: 24 + 12, held at 30"),
			  Scheduler->DungeonsInNextSurge(/* bFromEmptyBoard */ true), 30);
	TestEqual(TEXT("CONTROL: a later wave from the clock: 24"), Scheduler->DungeonsInNextSurge(), 24);

	UCataclysmSurgeScheduler* Heretic = NewObject<UCataclysmSurgeScheduler>();
	Heretic->LethalityRung = 2;
	Heretic->RecordSurge(100);
	TestEqual(TEXT("at Heretic too: (24 + 12) x 1.25 held at 30"),
			  Heretic->DungeonsInNextSurge(/* bFromEmptyBoard */ true), 30);
	TestEqual(TEXT("CONTROL: at Heretic from the clock, 24 x 1.25 = 30"), Heretic->DungeonsInNextSurge(), 30);

	return true;
}

/**
 * The player clears the last dungeon and the next wave lands the next day.
 *
 * TWO RUNS FROM ONE SEED, ALIKE UNTIL DAY 30. Each has the opening wave of day
 * 1 taken off and one hand-placed ordinary dungeon on the first Outpost, with a
 * timer that never runs out. On day 30 one run clears that dungeon and the
 * other does not. Nothing else differs, so the other run is the control.
 *
 * THE DAYS, BY HAND. The last surge was day 1 and the clock's next is day 91.
 * A clear made after day 30 is seen at the end of day 31, so the wave lands on
 * day 31 -- 60 days before the clock would have sent it. Since issue #2865 no
 * least interval applies, so day 31 would be the day whatever day the clear.
 *
 * NO ACTOR IS SPAWNED. A run is an object with no world.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardSurgeTest,
	"Cataclysm.EmpireRun.ClearingTheLastDungeonBringsTheNextSurgeTheNextDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardSurgeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 LastOne = 9200;

	UCataclysmEmpireRun* Cleared = MakeEmptyRun(1);
	UCataclysmEmpireRun* Standing = MakeEmptyRun(1);

	for (UCataclysmEmpireRun* Run : { Cleared, Standing })
	{
		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
					  CityId != INDEX_NONE))
		{
			return false;
		}

		PlaceDungeon(*Run, LastOne, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 EmptyBoardNeverDays);

		TestEqual(TEXT("set-up: the opening wave fired on day 1"),
				  Run->Surges->LastSurgeDay, 1);
		TestEqual(TEXT("set-up: the clock's next surge is day 91"),
				  Run->Surges->NextSurgeDay, 91.0f, 0.001f);
		TestEqual(TEXT("set-up: no surge on days 2 to 30 while one dungeon stands"),
				  SurgesWhileAdvancingTo(*Run, 30), 0);
		TestEqual(TEXT("set-up: one dungeon stands on day 30"),
				  Run->DungeonCount(), 1);
	}

	if (!TestTrue(TEXT("the player clears the last dungeon on day 30"),
				  Cleared->ClearDungeon(LastOne)))
	{
		return false;
	}

	TestEqual(TEXT("set-up: the board is empty after the clear"),
			  Cleared->DungeonCount(), 0);
	TestEqual(TEXT("the clear itself fires nothing"),
			  Cleared->Surges->SurgesFired, 1);

	const FCataclysmDayReport After = Cleared->AdvanceDay();
	const FCataclysmDayReport Control = Standing->AdvanceDay();

	TestEqual(TEXT("the day after the clear is day 31"), After.Day, 31);
	TestTrue(TEXT("day 31 surged on the emptied board"), After.bSurged);
	TestTrue(TEXT("and the report says the empty board caused it"),
			 After.bSurgedOnEmptyBoard);
	// THE RUN'S SECOND WAVE, AT `SurgeIndex` 1, SO `DungeonsPerSurge` 24 AND TWELVE MORE BECAUSE THE BOARD EMPTIED,
	// HELD AT THIRTY: the owner's "Flat +4, no stacking" of 2026-11-24, issue #2865, tripled on 2027-01-01. The board was empty, so all of it stands.
	TestEqual(TEXT("the wave brought thirty dungeons, twenty-four and more for the empty board"), After.Spawned.Num(), 30);
	TestEqual(TEXT("thirty dungeons stand after it"), Cleared->DungeonCount(), 30);
	TestEqual(TEXT("the run counts one surge from an empty board"),
			  Cleared->SurgesFromEmptyBoard, 1);
	TestEqual(TEXT("and two surges in all"), Cleared->Surges->SurgesFired, 2);

	TestFalse(TEXT("CONTROL: with the dungeon still standing day 31 does not surge"),
			  Control.bSurged);
	TestFalse(TEXT("CONTROL: nor report an empty board"),
			  Control.bSurgedOnEmptyBoard);
	TestEqual(TEXT("CONTROL: nothing arrived"), Control.Spawned.Num(), 0);
	TestEqual(TEXT("CONTROL: one dungeon stands"), Standing->DungeonCount(), 1);
	TestEqual(TEXT("CONTROL: no surge is counted from an empty board"),
			  Standing->SurgesFromEmptyBoard, 0);
	TestEqual(TEXT("CONTROL: one surge in all"),
			  Standing->Surges->SurgesFired, 1);

	// A WAVE THE EMPTY BOARD BRINGS DOES NOT LOSE A DAY ON THE DAY IT LANDS.
	// The model asks below its timer loop, so its dungeons are first counted
	// down the day after. A wave the clock sends loses a day at once, which
	// `Cataclysm.EmpireRun.ARunBeginsWithAnIntactEmpireAndASurgeDue` holds.
	for (const int32 DungeonId : After.Spawned)
	{
		const FCataclysmDungeon* Dungeon = Cleared->FindDungeon(DungeonId);
		if (!TestNotNull(TEXT("a dungeon of the wave is on the map"), Dungeon))
		{
			return false;
		}

		TestEqual(FString::Printf(TEXT("dungeon %d arrived on day 31"), DungeonId),
				  Dungeon->SpawnedDay, 31);
		TestEqual(FString::Printf(
					  TEXT("dungeon %d has its whole timer left on day 31"),
					  DungeonId),
				  Cleared->Clock->DaysUntilResolveFor(DungeonId),
				  Dungeon->ResolveDays, 0.001f);
	}

	return true;
}

/**
 * A board emptied the day after a surge brings the next wave at once. Issue #2865, the owner's ruling of 2026-11-23:
 * "The 25-day minimum gap (LeastIntervalDays) does not apply to a surge fired by an empty board."
 *
 * THE DAYS, BY HAND. The opening wave fires on day 1 and is taken off the same day (`MakeEmptyRun`), so the board is
 * empty from day 1 and the last surge is day 1. Day 2 is one day after it, and surges with the larger wave: the
 * run's second, 24 + 12 held at 30. Until the ruling days 2 to 25 waited, and this test was named
 * `ABoardEmptiedInsideTheLeastIntervalWaitsUntilItHasPassed`.
 *
 * CONTROL: a run from the same seed with one ordinary dungeon standing, with a timer that never runs out, brings
 * nothing on day 2.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardWaitsTest,
	"Cataclysm.EmpireRun.ABoardEmptiedTheDayAfterASurgeBringsTheNextWaveAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardWaitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	UCataclysmEmpireRun* Held = MakeEmptyRun(1);
	const int32 CityId = FirstStandingOutpost(*Held);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
	{
		return false;
	}
	PlaceDungeon(*Held, 9250, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Held->Map->Find(CityId),
				 EmptyBoardNeverDays);

	TestEqual(TEXT("set-up: the last surge was day 1"), Run->Surges->LastSurgeDay, 1);
	TestEqual(TEXT("set-up: nothing stands on day 1"), Run->DungeonCount(), 0);

	const FCataclysmDayReport Report = Run->AdvanceDay();
	const FCataclysmDayReport Control = Held->AdvanceDay();

	TestEqual(TEXT("the next day is day 2"), Report.Day, 2);
	TestTrue(TEXT("day 2, one day after the last surge, surges on the empty board"), Report.bSurgedOnEmptyBoard);
	TestEqual(TEXT("bringing thirty dungeons, twenty-four and more for the empty board"), Report.Spawned.Num(), 30);
	TestEqual(TEXT("and the run counts one surge from an empty board"), Run->SurgesFromEmptyBoard, 1);
	TestEqual(TEXT("the last surge is now day 2"), Run->Surges->LastSurgeDay, 2);

	TestFalse(TEXT("CONTROL: with one ordinary dungeon standing day 2 does not surge"), Control.bSurged);
	TestEqual(TEXT("CONTROL: no surge is counted from an empty board"), Held->SurgesFromEmptyBoard, 0);

	return true;
}

/**
 * The clock after an empty-board surge, and a run against days written by hand.
 *
 * `Simulation.trigger_surge` sets `next_surge_day` to today plus the gap for every surge whatever caused it, and an
 * empty-board surge advances the escalation counter as the clock's does. So one wave replaces one wave.
 *
 * THE RUN, BY HAND, static surges of 90 days, no least interval for an empty board since issue #2865 (2026-11-23):
 *
 *   day 1    the opening wave, from the clock. Taken off at once. Clock: 91.
 *   day 2    the empty board brings a wave of 30. Clock moves to 92. The player clears all of it.
 *   day 3    the empty board again. Clock moves to 93. The player clears all of it and one ORDINARY dungeon that never
 *            runs out is put down.
 *   day 93   the clock's surge, 24 dungeons. Nothing came on days 4 to 92 because an ordinary dungeon stood. Clock moves
 *            to 183.
 *
 * UNTIL ISSUE #2865 the dungeon put down was a Quest dungeon, and the waves came on days 26 and 51. A Quest dungeon no
 * longer keeps the board from being empty (`OnlyAnOrdinaryDungeonKeepsTheBoardFromBeingEmpty`).
 *
 * WHY THE WAVES ARE CLEARED THE DAY THEY LAND. A rolled wave left standing resolves and can fell a city, and a city's
 * fall fires a surge of its own on a day no hand can write down in advance.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardClockTest,
	"Cataclysm.EmpireRun.AnEmptyBoardSurgeMovesTheClockOnAndTheClockStillComes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardClockTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	TestEqual(TEXT("set-up: before any empty-board surge the clock's next is day 91"),
			  Run->Surges->NextSurgeDay, 91.0f, 0.001f);
	TestEqual(TEXT("set-up: one surge has advanced the escalation counter"), Run->Surges->SurgeIndex, 1);

	// DAY 2.
	const FCataclysmDayReport First = Run->AdvanceDay();
	TestEqual(TEXT("the next day is day 2"), First.Day, 2);
	TestTrue(TEXT("day 2 surges on the empty board"), First.bSurgedOnEmptyBoard);
	TestEqual(TEXT("with thirty dungeons"), First.Spawned.Num(), 30);
	TestEqual(TEXT("the clock's next surge moved from day 91 to day 92"), Run->Surges->NextSurgeDay, 92.0f, 0.001f);
	TestEqual(TEXT("the escalation counter advanced to 2"), Run->Surges->SurgeIndex, 2);

	ClearTheWholeBoard(*Run);
	TestEqual(TEXT("set-up: the player cleared the whole wave on day 2"), Run->DungeonCount(), 0);

	// DAY 3.
	const FCataclysmDayReport Second = Run->AdvanceDay();
	TestEqual(TEXT("the next day is day 3"), Second.Day, 3);
	TestTrue(TEXT("day 3 surges on the empty board, one day after day 2"), Second.bSurgedOnEmptyBoard);
	TestEqual(TEXT("the clock's next surge moved to day 93"), Run->Surges->NextSurgeDay, 93.0f, 0.001f);
	TestEqual(TEXT("two surges from an empty board"), Run->SurgesFromEmptyBoard, 2);

	// ONE ORDINARY DUNGEON THAT NEVER RUNS OUT, AND NOTHING ELSE.
	ClearTheWholeBoard(*Run);
	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing on day 3"), CityId != INDEX_NONE))
	{
		return false;
	}
	PlaceDungeon(*Run, 9300, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
				 EmptyBoardNeverDays);

	TestEqual(TEXT("no surge on days 4 to 92 while the ordinary dungeon stands"), SurgesWhileAdvancingTo(*Run, 92), 0);
	TestEqual(TEXT("set-up: the ordinary dungeon is the one thing standing on day 92"), Run->DungeonCount(), 1);

	const FCataclysmDayReport Scheduled = Run->AdvanceDay();

	TestEqual(TEXT("the next day is day 93"), Scheduled.Day, 93);
	TestTrue(TEXT("day 93 surges, from the clock"), Scheduled.bSurged);
	TestFalse(TEXT("and not from an empty board"), Scheduled.bSurgedOnEmptyBoard);
	// THE RUN'S FOURTH WAVE, AT `SurgeIndex` 3 IN A STATIC RUN: the clock's 24, with nothing added.
	TestEqual(TEXT("the clock's wave brought twenty-four dungeons"), Scheduled.Spawned.Num(), 24);
	TestEqual(TEXT("still two surges from an empty board"), Run->SurgesFromEmptyBoard, 2);
	TestEqual(TEXT("four surges in all: days 1, 2, 3 and 93"), Run->Surges->SurgesFired, 4);
	TestEqual(TEXT("and the clock's next surge is day 183"), Run->Surges->NextSurgeDay, 183.0f, 0.001f);

	return true;
}

/**
 * Only an ordinary dungeon keeps the board from being empty. Issue #2865, the owner's ruling of 2026-11-23, verbatim
 * "yes, your rec": "The board counts as empty when no ordinary dungeon stands. Quest dungeons, the Cataclysm boss
 * dungeon and Fallen City dungeons do not count." A Scout Parties bonus dungeon was already not counted (slice 9, V16).
 * `Simulation.board_is_empty` counts `DungeonType.BASIC`, and
 * `sim/tests/test_the_empty_board_ruling_of_2026_11_23.py` holds it.
 *
 * SIX RUNS FROM ONE SEED TO DAY 2. Five have one dungeon on the first Outpost with a timer that never runs out: an
 * ordinary one, which holds the board, and a Quest dungeon, a Fallen City, a Cataclysm dungeon and a bonus dungeon,
 * each of which leaves it empty, so day 2 surges with the empty board's 30. The sixth has nothing and is the control.
 * Until the ruling every kind held the board and this test was named
 * `EveryKindOfDungeonKeepsTheBoardFromBeingEmpty`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardKindsTest,
	"Cataclysm.EmpireRun.OnlyAnOrdinaryDungeonKeepsTheBoardFromBeingEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardKindsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const ECataclysmDungeonType Kinds[5] = {
		ECataclysmDungeonType::Basic, ECataclysmDungeonType::Quest, ECataclysmDungeonType::FallenCity,
		ECataclysmDungeonType::Cataclysm, ECataclysmDungeonType::Basic };
	const bool bBonus[5] = { false, false, false, false, true };
	const bool bHoldsTheBoard[5] = { true, false, false, false, false };
	const TCHAR* const KindNames[5] = {
		TEXT("an ordinary dungeon"), TEXT("a Quest dungeon"), TEXT("a Fallen City"), TEXT("a Cataclysm dungeon"),
		TEXT("a Scout Parties bonus dungeon") };

	for (int32 Index = 0; Index < 5; ++Index)
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(1);

		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
		{
			return false;
		}

		PlaceDungeon(*Run, 9400, Kinds[Index], ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 EmptyBoardNeverDays);
		Run->Dungeons.Last().bBonus = bBonus[Index];

		const FCataclysmDayReport Report = Run->AdvanceDay();

		if (bHoldsTheBoard[Index])
		{
			TestFalse(FString::Printf(TEXT("%s standing: day 2 does not surge"), KindNames[Index]), Report.bSurged);
			TestEqual(FString::Printf(TEXT("%s standing: it is still the one thing on the board"), KindNames[Index]),
					  Run->DungeonCount(), 1);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("**%s alone: the board counts as empty and day 2 surges**"), KindNames[Index]),
					 Report.bSurgedOnEmptyBoard);
			TestEqual(FString::Printf(TEXT("%s alone: the empty board's thirty dungeons"), KindNames[Index]),
					  Report.Spawned.Num(), 30);
		}
	}

	UCataclysmEmpireRun* Empty = MakeEmptyRun(1);
	const FCataclysmDayReport Control = Empty->AdvanceDay();
	TestTrue(TEXT("CONTROL: with nothing standing, day 2 surges on the empty board"), Control.bSurgedOnEmptyBoard);
	TestEqual(TEXT("CONTROL: with thirty dungeons"), Control.Spawned.Num(), 30);

	return true;
}

/**
 * Once the Pillar can be reached an empty board fires nothing.
 *
 * WHY. In the model a reachable Pillar opens the Last Stand, which is a dungeon
 * standing on the board, so its board is never empty from that day and its
 * rule never fires. The Last Stand is not built in the game (issue #43), so
 * `AdvanceDay` asks the condition directly. That is a judgement by the writing
 * session and `docs/DECISIONS.md` says so.
 *
 * TWO RUNS FROM ONE SEED TO DAY 15, both with nothing standing. In one,
 * Sanctuaries are felled by hand through the map until the Pillar is exposed;
 * felling through the map and not the run leaves no Fallen City dungeon and
 * fires no surge, so the board stays empty. The other is the control.
 *
 * THE RIM STILL STANDS, so a wave would have had somewhere to land; that is
 * asserted as set-up, or "no surge" could mean "no target".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunEmptyBoardPillarTest,
	"Cataclysm.EmpireRun.AnEmptyBoardFiresNothingOnceThePillarCanBeReached",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunEmptyBoardPillarTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Lost = MakeEmptyRun(1);
	UCataclysmEmpireRun* Intact = MakeEmptyRun(1);

	TArray<int32> Sanctuaries;
	for (const FCataclysmCity& City : Lost->Map->Cities)
	{
		if (City.Tier == ECataclysmCityTier::Sanctuary)
		{
			Sanctuaries.Add(City.CityId);
		}
	}

	for (const int32 CityId : Sanctuaries)
	{
		if (!Lost->Map->IsPillarExposed())
		{
			Lost->Map->Fall(CityId);
		}
	}

	if (!TestTrue(TEXT("set-up: felling Sanctuaries exposed the Pillar"),
				  Lost->Map->IsPillarExposed()))
	{
		return false;
	}

	TestTrue(TEXT("set-up: a wave would still have a city to land on"),
			 Lost->Map->ExposedCities().Num() > 0);
	TestEqual(TEXT("set-up: nothing stands on the lost run's board"),
			  Lost->DungeonCount(), 0);
	TestFalse(TEXT("set-up: the control's Pillar is not exposed"),
			  Intact->Map->IsPillarExposed());

	// DAY 15 AND NO LATER, since issue #2865 removed the least interval: the control's wave lands at the end of day 2,
	// and the shortest timer a rolled dungeon can have is 15.3 days (an Outpost's 5 floors, (10 + 1.6 x 5) x 0.85,
	// counted down from day 3), so none runs out before day 18 and no Siege's daily share fells a city by day 15. It
	// was day 40 while that wave came on day 26.
	TestEqual(TEXT("with the Pillar exposed, no surge on days 2 to 15"),
			  SurgesWhileAdvancingTo(*Lost, 15), 0);
	TestEqual(TEXT("and no surge counted from an empty board"),
			  Lost->SurgesFromEmptyBoard, 0);
	TestEqual(TEXT("and the board is still empty on day 15"),
			  Lost->DungeonCount(), 0);

	TestEqual(TEXT("CONTROL: with the Pillar shielded, one surge on days 2 to 15"),
			  SurgesWhileAdvancingTo(*Intact, 15), 1);
	TestEqual(TEXT("CONTROL: and it was the empty board's"),
			  Intact->SurgesFromEmptyBoard, 1);
	TestEqual(TEXT("CONTROL: on day 2"), Intact->Surges->LastSurgeDay, 2);

	return true;
}

// ---------------------------------------------------------------------------
// A city's fall and its surge -- issues #2380 and #2865
// ---------------------------------------------------------------------------
//
// EVERY FALL FIRES A SURGE since the owner's ruling of 2026-11-24 on issue #2865,
// verbatim "surges from cities falling should happen regardless". From issue #2380 (2026-10-12)
// until then a fall inside 25 days of the last surge fired none, and these tests
// held that.
//
// NO ACTOR IS SPAWNED IN ANY TEST BELOW. A run is an object with no world, so
// nothing stands anywhere and nothing waits: every day is a call.
//
// EVERY FALL IS MADE BY HAND, on a run whose opening wave has been taken off.
// A campaign's falls come on days no hand can write down, and the whole of
// this rule is a count of days.

namespace CataclysmEmpireRunTest
{
	/**
	 * Points of defence five times an Outpost's whole 1000, so a dungeon
	 * carrying them fells a full Outpost when it resolves whatever `BiteScale`
	 * makes of them. `Cataclysm.CityUpgrade.ClearingADungeonRepairsTheCityBut
	 * AbsorbingOneDoesNot` fells its city with the same figure.
	 */
	const float FallSurgeFellingPoints = 5000.0f;

	/**
	 * The lowest dungeon number these tests place by hand. A surge numbers its
	 * dungeons upwards from nought and no run here lands more than a hundred or
	 * so -- the opening wave of 24 and two or three after it -- so a dungeon numbered below this that is not a Dungeon
	 * City was rolled by a surge.
	 */
	const int32 FallSurgeFirstHandId = 9500;

	/** The first `Count` Outposts that have not fallen, in the map's order. */
	TArray<int32> StandingOutposts(const UCataclysmEmpireRun& Run, int32 Count)
	{
		TArray<int32> Found;

		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (Found.Num() < Count
				&& City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
			{
				Found.Add(City.CityId);
			}
		}

		return Found;
	}

	/**
	 * Puts two ordinary dungeons on one city, neither with a timer that runs
	 * out on its own.
	 *
	 * THE FELLER carries `FallSurgeFellingPoints`, so the city falls on the day
	 * it resolves; `ResolveOnTheNextDay` chooses that day. THE BYSTANDER takes
	 * nothing. It is there so the city falls carrying two dungeons and not
	 * one, which is what its Dungeon City's boss count is read against.
	 *
	 * NOTHING BITES UNTIL THE FELLER RESOLVES. Neither is a Siege, and an
	 * ordinary dungeon costs its city nothing until its timer runs out.
	 */
	void PlaceAFellerAndABystander(UCataclysmEmpireRun& Run, int32 CityId,
								   int32 FellerId, int32 BystanderId)
	{
		const FCataclysmCity* Host = Run.Map->Find(CityId);
		if (Host == nullptr)
		{
			return;
		}

		PlaceDungeon(Run, FellerId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Host, EmptyBoardNeverDays);
		PlaceDungeon(Run, BystanderId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Host, EmptyBoardNeverDays);

		GiveDamageAndDaysLeft(Run, FellerId, FallSurgeFellingPoints, 0.0f,
							  EmptyBoardNeverDays);
	}

	/** Leaves one day on a dungeon's timer, so the next day advanced resolves it. */
	void ResolveOnTheNextDay(UCataclysmEmpireRun& Run, int32 DungeonId)
	{
		for (FCataclysmDungeonTimer& Counting : Run.Clock->Timers)
		{
			if (Counting.DungeonId == DungeonId)
			{
				Counting.DaysUntilResolve = 1.0f;
			}
		}
	}

	/** The Dungeon City standing on a city, or null when none does. */
	const FCataclysmDungeon* DungeonCityOn(const UCataclysmEmpireRun& Run,
										   int32 CityId)
	{
		for (const FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.Type == ECataclysmDungeonType::FallenCity
				&& Standing.CityId == CityId)
			{
				return &Standing;
			}
		}

		return nullptr;
	}

	/**
	 * Clears every dungeon a surge rolled, as a player who beat the wave the
	 * day it landed would, and answers how many that was.
	 *
	 * A DUNGEON CITY AND A HAND-PLACED DUNGEON ARE LEFT. Clearing a Dungeon
	 * City retakes its city, which is not wanted here.
	 *
	 * WHY A WAVE IS CLEARED AT ALL. A rolled wave left standing can hold a
	 * Siege, which bites every day, and its timers run out from about day 19.
	 * Either can fell a city on a day no hand can write down.
	 */
	int32 ClearWhatASurgeRolled(UCataclysmEmpireRun& Run)
	{
		TArray<int32> Rolled;

		for (const FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.Type != ECataclysmDungeonType::FallenCity
				&& Standing.DungeonId < FallSurgeFirstHandId)
			{
				Rolled.Add(Standing.DungeonId);
			}
		}

		int32 Cleared = 0;

		for (const int32 DungeonId : Rolled)
		{
			Cleared += Run.ClearDungeon(DungeonId) ? 1 : 0;
		}

		return Cleared;
	}

	/** What one hand-made fall left, read straight after the day it fell on. */
	struct FFallSurgeOutcome
	{
		FCataclysmDayReport Report;
		int32 CityId = INDEX_NONE;
		int32 FellerId = INDEX_NONE;
		int32 BystanderId = INDEX_NONE;
		int32 SurgesFiredBefore = 0;
		int32 SurgesFiredAfter = 0;
		int32 SurgeIndexBefore = 0;
		int32 SurgeIndexAfter = 0;
		int32 LastSurgeDayAfter = 0;
		float NextSurgeDayAfter = 0.0f;
		int32 DungeonsStandingAfter = 0;
		int32 DungeonCityBosses = INDEX_NONE;
		float FellerTimerAfter = 0.0f;
		float BystanderTimerAfter = 0.0f;
		bool bCityFell = false;
		bool bFellerStands = true;
		bool bBystanderStands = true;
		bool bListsAgree = false;
		int32 SurgesInTheFourDaysAfter = 0;
	};

	/**
	 * One run from seed 1 in which the first Outpost falls on `FallDay`.
	 *
	 * THE DAYS, BY HAND. The opening wave fires on day 1 and is taken off the
	 * same day, so the last surge is day 1 and the clock's next is day 91. Two
	 * dungeons are put on the first Outpost on day 1. On days 2 to
	 * `FallDay - 1` nothing resolves and nothing bites; the board is not empty,
	 * and an ordinary dungeon on the Pillar keeps it so through the fall
	 * (`HoldTheBoard`, issue #2865), so the empty-board rule fires nothing. That is asserted as set-up. The
	 * feller is then given one day and the next day advanced is `FallDay`: it
	 * resolves, and the city falls `FallDay - 1` days after the last surge.
	 *
	 * AND FOUR DAYS MORE, counted, so a test can say nothing fired after the
	 * fall's own wave. In four days no city can fall: the wave is at most four
	 * days old, and its shortest timer is 15.3 days.
	 *
	 * @return false when the set-up did not hold, having said so.
	 */
	bool FellTheFirstOutpostOn(FAutomationTestBase& Test, int32 FallDay,
							   FFallSurgeOutcome& Out)
	{
		Out.FellerId = FallSurgeFirstHandId;
		Out.BystanderId = FallSurgeFirstHandId + 1;

		UCataclysmEmpireRun* Run = MakeEmptyRun(1);

		const TArray<int32> Outposts = StandingOutposts(*Run, 1);
		if (!Test.TestEqual(TEXT("set-up: the map has an Outpost standing"),
							Outposts.Num(), 1))
		{
			return false;
		}

		Out.CityId = Outposts[0];
		PlaceAFellerAndABystander(*Run, Out.CityId, Out.FellerId,
								  Out.BystanderId);
		// AND THE BOARD HELD, so the fall is the only thing that can bring a wave: since issue #2865 a day that ends
		// with no ordinary dungeon brings an empty-board wave, with no least interval, and before `FallDay` this
		// run has only the feller and the bystander. It adds one to `DungeonsStandingAfter`.
		HoldTheBoard(*Run, FallSurgeFirstHandId + 2);

		if (!Test.TestEqual(TEXT("set-up: the opening wave fired on day 1"),
							Run->Surges->LastSurgeDay, 1)
			|| !Test.TestEqual(FString::Printf(
								   TEXT("set-up: no surge on days 2 to %d"),
								   FallDay - 1),
							   SurgesWhileAdvancingTo(*Run, FallDay - 1), 0)
			|| !Test.TestEqual(FString::Printf(
								   TEXT("set-up: on day %d the city carries its two dungeons"),
								   FallDay - 1),
							   Run->DungeonsOn(Out.CityId).Num(), 2)
			|| !Test.TestFalse(FString::Printf(
								   TEXT("set-up: and on day %d it has not fallen"),
								   FallDay - 1),
							   Run->Map->Find(Out.CityId)->bFallen))
		{
			return false;
		}

		Out.SurgesFiredBefore = Run->Surges->SurgesFired;
		Out.SurgeIndexBefore = Run->Surges->SurgeIndex;

		ResolveOnTheNextDay(*Run, Out.FellerId);
		Out.Report = Run->AdvanceDay();

		Out.SurgesFiredAfter = Run->Surges->SurgesFired;
		Out.SurgeIndexAfter = Run->Surges->SurgeIndex;
		Out.LastSurgeDayAfter = Run->Surges->LastSurgeDay;
		Out.NextSurgeDayAfter = Run->Surges->NextSurgeDay;
		Out.DungeonsStandingAfter = Run->DungeonCount();

		const FCataclysmCity* Fell = Run->Map->Find(Out.CityId);
		Out.bCityFell = Fell != nullptr && Fell->bFallen;

		const FCataclysmDungeon* Became = DungeonCityOn(*Run, Out.CityId);
		Out.DungeonCityBosses = Became != nullptr ? Became->Bosses : INDEX_NONE;

		Out.bFellerStands = Run->FindDungeon(Out.FellerId) != nullptr;
		Out.bBystanderStands = Run->FindDungeon(Out.BystanderId) != nullptr;
		Out.FellerTimerAfter = Run->Clock->DaysUntilResolveFor(Out.FellerId);
		Out.BystanderTimerAfter =
			Run->Clock->DaysUntilResolveFor(Out.BystanderId);

		FString WhyNot;
		Out.bListsAgree = UCataclysmEmpireRun::DungeonsAgreeWithTimers(
			Run->Dungeons, Run->Clock->Timers, WhyNot);

		Out.SurgesInTheFourDaysAfter =
			SurgesWhileAdvancingTo(*Run, FallDay + 4);

		return true;
	}
}

/**
 * The scheduler's own answer about a city's fall, with no run and no map.
 *
 * `IsDueOnCityFall` IS THE FLAG ALONE since the owner's ruling of 2026-11-24 on issue #2865, verbatim
 * "surges from cities falling should happen regardless". So every row below answers yes, at 24 days, at nought days and at one day after
 * a surge, the day of a surge included. Until then it also asked that the last surge was at least `LeastIntervalDays`
 * (25) behind, and this test was named `TheSchedulerAnswersACitysFallOnlyOnceTheLeastIntervalHasPassed`.
 *
 * THE DAYS SINCE THE LAST SURGE ARE ASSERTED BESIDE EACH ROW, so each row shows how short a gap it answers yes to.
 *
 * THE FLAG IS A CONSTANT and cannot be turned off from a test. `tools/tests/test_surge_port.py` holds it equal to the
 * model's and holds that the function asks nothing else in its code.
 *
 * CONTROL: the empty-board rule on the same day with one ordinary dungeon standing answers no, so a scheduler that
 * answered yes to every question would fail here.
 *
 * NO ACTOR AND NO WORLD. Every figure is a day number written by hand.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallSurgeIsDueTest,
	"Cataclysm.EmpireRun.TheSchedulerAnswersEveryCitysFallWhateverTheDaysSinceTheLastSurge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallSurgeIsDueTest::RunTest(const FString& Parameters)
{
	UCataclysmSurgeScheduler* Scheduler = NewObject<UCataclysmSurgeScheduler>();

	TestTrue(TEXT("the rule is on"), UCataclysmSurgeScheduler::bSurgeOnCityFall);

	// BEFORE ANY SURGE THE START OF THE RUN IS DAY 0.
	TestEqual(TEXT("before any surge, day 24 is 24 days since the last one"),
			  Scheduler->DaysSinceLastSurge(24), 24.0f, 0.001f);
	TestTrue(TEXT("a city falling on day 24 with no surge yet fires one"), Scheduler->IsDueOnCityFall(24));
	TestTrue(TEXT("and on day 1"), Scheduler->IsDueOnCityFall(1));

	// CONTROL: A QUESTION THAT STILL ANSWERS NO.
	TestFalse(TEXT("CONTROL: the empty-board rule on day 24 with one dungeon standing is not due"),
			  Scheduler->IsDueOnEmptyBoard(24, 1));

	// A SURGE ON DAY 100.
	Scheduler->RecordSurge(100);

	TestEqual(TEXT("day 100 is nought days after the surge of day 100"),
			  Scheduler->DaysSinceLastSurge(100), 0.0f, 0.001f);
	TestTrue(TEXT("a city falling on day 100, the day of a surge, fires one"), Scheduler->IsDueOnCityFall(100));
	TestTrue(TEXT("and on day 101"), Scheduler->IsDueOnCityFall(101));
	TestTrue(TEXT("and on day 124, 24 days after it"), Scheduler->IsDueOnCityFall(124));

	// AND A SURGE A FALL FIRED.
	Scheduler->RecordSurge(110, /* bFromCityFall */ true);

	TestEqual(TEXT("day 110 is nought days after the fall's surge of day 110"),
			  Scheduler->DaysSinceLastSurge(110), 0.0f, 0.001f);
	TestTrue(TEXT("a second city falling on day 110 fires one too"), Scheduler->IsDueOnCityFall(110));
	TestTrue(TEXT("and a city falling on day 134 fires one"), Scheduler->IsDueOnCityFall(134));

	return true;
}

/**
 * A city that falls 24 days after the last surge brings a wave.
 *
 * The owner's ruling of 2026-11-24 on issue #2865, verbatim "surges from cities falling should happen regardless". The owner's case was
 * an Outpost that fell at most 24 days after the previous surge and brought none (issue #2866). Until then this test
 * was named `ACityFallingInsideTheLeastIntervalStillFallsAndBringsNoWave` and asserted that no wave came.
 *
 * THE RUN, BY HAND, from `FellTheFirstOutpostOn`: the last surge is day 1, an ordinary dungeon on the Pillar holds
 * the board, and the first Outpost falls on day 25, 24 days after it. The wave is the run's second, twelve dungeons (a
 * fall's wave, issue #3018). It
 * moves the clock's next surge from day 91 to day 115 and advances the escalation counter.
 *
 * CONTROL: THE SAME RUN TO THE SAME DAY WITH NO FALL. The feller is not given its last day, so nothing falls on day 25
 * and nothing surges. So the wave is the fall's.
 *
 * WHAT THE FALL STILL DOES. The city is down, the two dungeons it carried are absorbed and off the clock, and a
 * Dungeon City with two bosses stands on it.
 *
 * WHERE EVERYTHING STANDS: nowhere. See the note at the head of this section.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallSurgeInsideTest,
	"Cataclysm.EmpireRun.ACityFallingTwentyFourDaysAfterASurgeStillBringsAWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallSurgeInsideTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	FFallSurgeOutcome Inside;

	if (!FellTheFirstOutpostOn(*this, 25, Inside))
	{
		return false;
	}

	const int32 EscalatedBy = UCataclysmSurgeScheduler::bCityFallAdvancesEscalation ? 1 : 0;

	// THE FALL ON DAY 25 FIRED ONE WAVE.
	TestEqual(TEXT("the city fell on day 25"), Inside.Report.Day, 25);
	TestTrue(TEXT("day 25, 24 days after the last surge, surged"), Inside.Report.bSurged);
	TestFalse(TEXT("and not as an empty board's surge"), Inside.Report.bSurgedOnEmptyBoard);
	TestEqual(TEXT("one surge was recorded for that fall"),
			  Inside.SurgesFiredAfter, Inside.SurgesFiredBefore + 1);
	TestEqual(TEXT("and one on the day's report"), Inside.Report.Surges, 1);
	TestEqual(TEXT("the escalation counter advanced exactly as the flag says a fall's surge does"),
			  Inside.SurgeIndexAfter, Inside.SurgeIndexBefore + EscalatedBy);
	TestEqual(TEXT("the last surge is now day 25"), Inside.LastSurgeDayAfter, 25);
	TestEqual(TEXT("the clock's next surge moved from day 91 to day 115"),
			  Inside.NextSurgeDayAfter, 115.0f, 0.001f);
	// THE RUN'S SECOND WAVE, AT `SurgeIndex` 1: twelve, a fall's wave (issue #3018). It lands
	// after the fall, so none of it on the fallen city.
	TestEqual(TEXT("the wave brought twelve dungeons"), Inside.Report.SurgeDungeons, 12);
	TestEqual(TEXT("thirteen arrived on day 25, the wave and the Dungeon City"), Inside.Report.Spawned.Num(), 13);
	TestEqual(TEXT("fourteen stand after it, with the dungeon holding the board on the Pillar"),
			  Inside.DungeonsStandingAfter, 14);

	// AND THE CITY STILL FELL, WITH EVERYTHING A FALL DOES.
	TestTrue(TEXT("the city has fallen"), Inside.bCityFell);
	TestEqual(TEXT("the report names one fallen city"),
			  Inside.Report.Fallen.Num(), 1);
	TestTrue(TEXT("and it is this one"),
			 Inside.Report.Fallen.Contains(Inside.CityId));
	TestEqual(TEXT("a Dungeon City stands on it with one boss for each of the two dungeons it carried"),
			  Inside.DungeonCityBosses, 2);
	TestEqual(TEXT("the report names two dungeons as absorbed"),
			  Inside.Report.Absorbed.Num(), 2);
	TestTrue(TEXT("the one that felled the city"),
			 Inside.Report.Absorbed.Contains(Inside.FellerId));
	TestTrue(TEXT("and the one beside it"),
			 Inside.Report.Absorbed.Contains(Inside.BystanderId));
	TestFalse(TEXT("the dungeon that felled the city is off the map"),
			  Inside.bFellerStands);
	TestFalse(TEXT("and so is the one beside it"), Inside.bBystanderStands);
	TestEqual(TEXT("no timer counts down for the dungeon that felled it"),
			  Inside.FellerTimerAfter, -1.0f, 0.001f);
	TestEqual(TEXT("nor for the one beside it"),
			  Inside.BystanderTimerAfter, -1.0f, 0.001f);
	TestTrue(TEXT("every dungeon still has one timer and every timer a dungeon"),
			 Inside.bListsAgree);
	TestEqual(TEXT("and nothing more fired on days 26 to 29"), Inside.SurgesInTheFourDaysAfter, 0);

	// THE CONTROL: THE SAME RUN TO DAY 25 WITH NO FALL.
	{
		UCataclysmEmpireRun* NoFall = MakeEmptyRun(1);
		const TArray<int32> Outposts = StandingOutposts(*NoFall, 1);
		if (!TestEqual(TEXT("CONTROL: set-up: the map has an Outpost standing"), Outposts.Num(), 1))
		{
			return false;
		}
		PlaceAFellerAndABystander(*NoFall, Outposts[0], Inside.FellerId, Inside.BystanderId);
		HoldTheBoard(*NoFall, FallSurgeFirstHandId + 2);

		TestEqual(TEXT("CONTROL: with no fall, no surge on days 2 to 25"), SurgesWhileAdvancingTo(*NoFall, 25), 0);
		TestEqual(TEXT("CONTROL: the last surge is still day 1"), NoFall->Surges->LastSurgeDay, 1);
		TestFalse(TEXT("CONTROL: and the Outpost stands"), NoFall->Map->Find(Outposts[0])->bFallen);
	}

	return true;
}

/**
 * A city that falls 25 days after the last surge brings one wave.
 *
 * TWO RUNS FROM ONE SEED, A DAY APART. The fall on day 26 is the 25th day after
 * the opening wave; the fall on day 25 is the 24th. Since the owner's ruling of
 * 2026-11-24 on issue #2865 each brings the same one wave, and the day-25 run is
 * asserted to agree. Until then the day-25 fall was the control that brought
 * none.
 *
 * ONE WAVE, AS A FALL'S SURGE. It moves the clock's next surge on from the day
 * it fired, and it advances the escalation counter exactly when
 * `bCityFallAdvancesEscalation` says a fall's surge does. That flag is true
 * today, so the counter is the only thing that could tell a fall's surge from
 * the clock's, and while the flag is true it cannot. The report's
 * `bSurgedOnEmptyBoard` is read as well: the board is not empty on day 26, and
 * this wave must not be counted as the empty board's.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallSurgeAtIntervalTest,
	"Cataclysm.EmpireRun.ACityFallingTwentyFiveDaysAfterTheLastSurgeBringsOneWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallSurgeAtIntervalTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	FFallSurgeOutcome Inside;
	FFallSurgeOutcome AtTheInterval;

	if (!FellTheFirstOutpostOn(*this, 25, Inside)
		|| !FellTheFirstOutpostOn(*this, 26, AtTheInterval))
	{
		return false;
	}

	const int32 EscalatedBy =
		UCataclysmSurgeScheduler::bCityFallAdvancesEscalation ? 1 : 0;

	TestEqual(TEXT("the city fell on day 26"), AtTheInterval.Report.Day, 26);
	TestTrue(TEXT("the city has fallen"), AtTheInterval.bCityFell);
	TestTrue(TEXT("the report names it as fallen"),
			 AtTheInterval.Report.Fallen.Contains(AtTheInterval.CityId));
	TestTrue(TEXT("day 26, 25 days after the last surge, surged"),
			 AtTheInterval.Report.bSurged);
	TestFalse(TEXT("and not as an empty board's surge"),
			  AtTheInterval.Report.bSurgedOnEmptyBoard);
	TestEqual(TEXT("the fall fired one surge and not two"),
			  AtTheInterval.SurgesFiredAfter - AtTheInterval.SurgesFiredBefore,
			  1);
	TestEqual(TEXT("the escalation counter advanced exactly as the flag says a fall's surge does"),
			  AtTheInterval.SurgeIndexAfter - AtTheInterval.SurgeIndexBefore,
			  EscalatedBy);
	TestEqual(TEXT("the last surge is now day 26"),
			  AtTheInterval.LastSurgeDayAfter, 26);
	TestEqual(TEXT("the clock's next surge moved from day 91 to day 116"),
			  AtTheInterval.NextSurgeDayAfter, 116.0f, 0.001f);
	// THE RUN'S SECOND WAVE, at `SurgeIndex` 1, and a fall's, 12.
	// The wave lands after the fall, so none of it lands on the fallen city and
	// all of it stands beside the Dungeon City.
	TestEqual(TEXT("thirteen dungeons arrived on day 26, a wave of twelve and the Dungeon City"),
			  AtTheInterval.Report.Spawned.Num(), 13);
	TestEqual(TEXT("and fourteen stand after it, with the dungeon holding the board on the Pillar"),
			  AtTheInterval.DungeonsStandingAfter, 14);
	TestEqual(TEXT("the Dungeon City has one boss for each of the two dungeons the city carried"),
			  AtTheInterval.DungeonCityBosses, 2);
	TestEqual(TEXT("no further surge on days 27 to 30"),
			  AtTheInterval.SurgesInTheFourDaysAfter, 0);

	// THE SAME FALL ONE DAY SOONER BRINGS THE SAME ONE WAVE, since issue #2865.
	TestEqual(TEXT("the same fall on day 25"), Inside.Report.Day, 25);
	TestTrue(TEXT("day 25, 24 days after the last surge, surged as well"),
			 Inside.Report.bSurged);
	TestEqual(TEXT("one surge was recorded for that fall too"),
			  Inside.SurgesFiredAfter - Inside.SurgesFiredBefore, 1);
	TestEqual(TEXT("the escalation counter moved by the same"),
			  Inside.SurgeIndexAfter - Inside.SurgeIndexBefore, EscalatedBy);
	TestEqual(TEXT("the clock's next surge moved to day 115, 90 days after it"),
			  Inside.NextSurgeDayAfter, 115.0f, 0.001f);
	TestEqual(TEXT("and as many dungeons arrived"),
			  Inside.Report.Spawned.Num(), AtTheInterval.Report.Spawned.Num());

	return true;
}

/**
 * Two cities falling on one day bring two waves.
 *
 * The owner's ruling of 2026-11-24 on issue #2865, verbatim "surges from cities falling should happen regardless".
 * Until then the second fall came nought days after the first fall's surge and
 * brought none, and this test was named `TwoCitiesFallingOnOneDayBringOneWave`.
 *
 * TWO RUNS FROM ONE SEED, ALIKE UNTIL DAY 25. Each has the opening wave taken
 * off and a feller and a bystander on each of the first two Outposts.
 *
 *   SameDay    both fellers resolve on day 26. Each city's fall fires a wave:
 *              the run's second and third, twelve dungeons each (a fall's
 *              wave, issue #3018).
 *   DaysApart  the control. The first city falls on day 26 and fires a wave,
 *              which the player clears that day. The second falls on day 51
 *              and fires a second.
 *
 * So the same two falls bring two waves, on one day or 25 days apart.
 *
 * WHICH CITY FALLS FIRST ON DAY 26 is the order the timers were added in: the
 * first Outpost's feller, then the second's. The assertions do not depend on
 * it.
 *
 * A DUNGEON OF THE WAVE MAY LAND ON THE SECOND CITY before it falls, and is
 * then absorbed with it. So the wave is counted from the report's `Spawned`,
 * which lists what arrived, and not from what is left standing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallSurgeTwoCitiesTest,
	"Cataclysm.EmpireRun.TwoCitiesFallingOnOneDayBringTwoWaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallSurgeTwoCitiesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 FirstFeller = FallSurgeFirstHandId + 10;
	const int32 FirstBystander = FallSurgeFirstHandId + 11;
	const int32 SecondFeller = FallSurgeFirstHandId + 12;
	const int32 SecondBystander = FallSurgeFirstHandId + 13;

	const int32 EscalatedBy =
		UCataclysmSurgeScheduler::bCityFallAdvancesEscalation ? 1 : 0;

	UCataclysmEmpireRun* SameDay = MakeEmptyRun(1);
	UCataclysmEmpireRun* DaysApart = MakeEmptyRun(1);

	int32 FirstCity = INDEX_NONE;
	int32 SecondCity = INDEX_NONE;

	for (UCataclysmEmpireRun* Run : { SameDay, DaysApart })
	{
		const TArray<int32> Outposts = StandingOutposts(*Run, 2);
		if (!TestEqual(TEXT("set-up: the map has two Outposts standing"),
					   Outposts.Num(), 2))
		{
			return false;
		}

		FirstCity = Outposts[0];
		SecondCity = Outposts[1];

		PlaceAFellerAndABystander(*Run, FirstCity, FirstFeller, FirstBystander);
		PlaceAFellerAndABystander(*Run, SecondCity, SecondFeller,
								  SecondBystander);

		if (!TestEqual(TEXT("set-up: the opening wave fired on day 1"),
					   Run->Surges->LastSurgeDay, 1)
			|| !TestEqual(TEXT("set-up: no surge on days 2 to 25"),
						  SurgesWhileAdvancingTo(*Run, 25), 0)
			|| !TestEqual(TEXT("set-up: one surge has fired by day 25"),
						  Run->Surges->SurgesFired, 1)
			|| !TestEqual(TEXT("set-up: the four hand-placed dungeons stand on day 25"),
						  Run->DungeonCount(), 4))
		{
			return false;
		}
	}

	const int32 IndexOnDay25 = SameDay->Surges->SurgeIndex;

	// -- BOTH CITIES FALL ON DAY 26 ----------------------------------------
	ResolveOnTheNextDay(*SameDay, FirstFeller);
	ResolveOnTheNextDay(*SameDay, SecondFeller);

	const FCataclysmDayReport Both = SameDay->AdvanceDay();

	TestEqual(TEXT("the day both fellers resolved is day 26"), Both.Day, 26);
	TestEqual(TEXT("two cities fell on day 26"), Both.Fallen.Num(), 2);
	TestTrue(TEXT("the first Outpost is one of them"),
			 Both.Fallen.Contains(FirstCity));
	TestTrue(TEXT("and the second Outpost is the other"),
			 Both.Fallen.Contains(SecondCity));
	TestNotNull(TEXT("a Dungeon City stands on the first"),
				DungeonCityOn(*SameDay, FirstCity));
	TestNotNull(TEXT("and one on the second"),
				DungeonCityOn(*SameDay, SecondCity));
	TestTrue(TEXT("day 26 surged"), Both.bSurged);
	TestEqual(TEXT("two cities falling on day 26 fired two surges, three in the run"),
			  SameDay->Surges->SurgesFired, 3);
	TestEqual(TEXT("and the day's report counts two"), Both.Surges, 2);
	TestEqual(TEXT("the escalation counter advanced for each fall's surge"),
			  SameDay->Surges->SurgeIndex - IndexOnDay25, 2 * EscalatedBy);
	// THE RUN'S SECOND AND THIRD WAVES, at `SurgeIndex` 1 and 2 in a static run, both a fall's: twelve each (issue #3018).
	TestEqual(TEXT("the two waves brought twenty-four dungeons"), Both.SurgeDungeons, 24);
	TestEqual(TEXT("twenty-six arrived on day 26: two waves of twelve and the two Dungeon Cities"),
			  Both.Spawned.Num(), 26);
	TestEqual(TEXT("the last surge is day 26"),
			  SameDay->Surges->LastSurgeDay, 26);
	TestEqual(TEXT("and the clock's next surge is day 116"),
			  SameDay->Surges->NextSurgeDay, 116.0f, 0.001f);

	// -- THE CONTROL: THE SAME TWO FALLS, 25 DAYS APART --------------------
	ResolveOnTheNextDay(*DaysApart, FirstFeller);

	const FCataclysmDayReport FirstFall = DaysApart->AdvanceDay();

	if (!TestEqual(TEXT("CONTROL: one city fell on day 26"),
				   FirstFall.Fallen.Num(), 1)
		|| !TestEqual(TEXT("CONTROL: and its fall fired a surge, the second of the run"),
					  DaysApart->Surges->SurgesFired, 2)
		|| !TestEqual(TEXT("CONTROL: set-up: the player cleared the twelve dungeons of that wave on day 26"),
					  ClearWhatASurgeRolled(*DaysApart), 12)
		|| !TestEqual(TEXT("CONTROL: set-up: no surge on days 27 to 50"),
					  SurgesWhileAdvancingTo(*DaysApart, 50), 0))
	{
		return false;
	}

	ResolveOnTheNextDay(*DaysApart, SecondFeller);

	const FCataclysmDayReport SecondFall = DaysApart->AdvanceDay();

	TestEqual(TEXT("CONTROL: the second city fell on day 51"),
			  SecondFall.Day, 51);
	TestEqual(TEXT("CONTROL: one city fell that day"),
			  SecondFall.Fallen.Num(), 1);
	TestTrue(TEXT("CONTROL: and it is the second Outpost"),
			 SecondFall.Fallen.Contains(SecondCity));
	TestTrue(TEXT("CONTROL: day 51, 25 days after the surge of day 26, surged"),
			 SecondFall.bSurged);
	TestEqual(TEXT("CONTROL: the same two falls 25 days apart fired two surges, three in all"),
			  DaysApart->Surges->SurgesFired, 3);
	// THE RUN'S THIRD WAVE, at `SurgeIndex` 2 in a static run, and a fall's, 12.
	TestEqual(TEXT("CONTROL: thirteen dungeons arrived on day 51, a wave of twelve and the Dungeon City"),
			  SecondFall.Spawned.Num(), 13);
	TestEqual(TEXT("so the same two falls fired as many surges on one day as 25 days apart"),
			  SameDay->Surges->SurgesFired, DaysApart->Surges->SurgesFired);

	return true;
}

// ---------------------------------------------------------------------------
// An ordinary dungeon leaves after it hits, and a Quest dungeon's timer hits
// ---------------------------------------------------------------------------
//
// The two rules of 2026-10-13, `docs/DECISIONS.md`. The owner, 2026-10-08,
// verbatim: "Ordinary dungeons will do their city/population damage, and then
// despawn. Quest dungeons will do their city/population damage, and either
// refresh their timer and stay on that city, or potentially move to an adjacent
// city."
//
// EVERY TEST BELOW IS HEADLESS: a run, a map and a clock. No world and no
// actor, so nothing stands anywhere.
//
// EVERY ONE STARTS FROM `MakeEmptyRun`, so the last surge was day 1 and the day
// advanced is day 2. Since issue #2865 two things can bring a wave on that day.
// A CITY'S FALL brings one of 8 the moment it falls, after the fall's own
// absorbing, Quest moves and Dungeon City (the owner's ruling of 2026-11-24);
// until then the least interval of 25 days stopped it. AN EMPTY BOARD brings
// one of 12 at the end of the day when no ordinary dungeon stands. A wave's
// dungeons do nothing on the day they land. Nothing these tests read is changed
// by either wave; the one that counts the dungeons on the map and then passes
// more days holds the board instead (`HoldTheBoard`). Swept on 2026-11-24.

namespace CataclysmEmpireRunTest
{
	/** The first Bulwark of the map that has not fallen, or `INDEX_NONE`. */
	int32 FirstStandingBulwark(const UCataclysmEmpireRun& Run)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Bulwark && !City.bFallen)
			{
				return City.CityId;
			}
		}
		return INDEX_NONE;
	}

	/** Every city's defence added up. */
	float DefenceOfTheWholeMap(const UCataclysmEmpireRun& Run)
	{
		float Total = 0.0f;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			Total += City.Defence;
		}
		return Total;
	}

	/** Every city's population added up. */
	float PopulationOfTheWholeMap(const UCataclysmEmpireRun& Run)
	{
		float Total = 0.0f;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			Total += City.Population;
		}
		return Total;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHitsOnceAndLeavesTest,
	"Cataclysm.EmpireRun.AnOrdinaryDungeonHitsItsCityOnceAndIsGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunHitsOnceAndLeavesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 OrdinaryId = 9701;
	const int32 QuestId = 9702;
	const int32 DungeonCityId = 9703;
	const float FullTimer = 30.0f;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	// THREE OUTPOSTS, ONE DUNGEON ON EACH, EVERY TIMER WITH ONE DAY LEFT. The
	// ordinary dungeon is the case. The Quest dungeon and the dungeon of the
	// Fallen City kind are the controls: their timers run out on the same day
	// and they stay. The Fallen City kind is put on a standing city by hand so
	// that a mistaken hit from it would show on that city.
	const TArray<int32> Outposts = StandingOutposts(*Run, 3);
	if (!TestEqual(TEXT("set-up: the map has three Outposts standing"),
				   Outposts.Num(), 3))
	{
		return false;
	}

	PlaceDungeon(*Run, OrdinaryId, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[0]),
				 FullTimer);
	// 50 POINTS BEFORE SCALING, so 250 of the Outpost's 1,000: a hit it can pay three times.
	GiveDamageAndDaysLeft(*Run, OrdinaryId, 50.0f, 20.0f, 1.0f);

	PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[1]),
				 FullTimer);
	GiveDamageAndDaysLeft(*Run, QuestId, 0.0f, 0.0f, 1.0f);

	PlaceDungeon(*Run, DungeonCityId, ECataclysmDungeonType::FallenCity,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[2]),
				 FullTimer);
	GiveDamageAndDaysLeft(*Run, DungeonCityId, 100.0f, 40.0f, 1.0f);

	// THE BOARD HELD: the ordinary dungeon hits and leaves on day 2, which since issue #2865 would leave only the Quest
	// and the Dungeon City standing and bring a wave of 30 that day. Before any pointer into the dungeons is taken.
	HoldTheBoard(*Run, 9704);

	const FCataclysmDungeon* Placed = Run->FindDungeon(OrdinaryId);
	const FCataclysmCity* HitCity = Run->Map->Find(Outposts[0]);
	const FCataclysmCity* DungeonCityHost = Run->Map->Find(Outposts[2]);
	if (!TestNotNull(TEXT("set-up: the ordinary dungeon is on the map"), Placed)
		|| !TestNotNull(TEXT("set-up: and so is its city"), HitCity)
		|| !TestNotNull(TEXT("set-up: and the third Outpost"), DungeonCityHost))
	{
		return false;
	}

	// WHAT ONE HIT TAKES, worked out the way `ResolveDungeon` does.
	const float OneHit = Placed->DefenceDamage * Placed->BiteScale();
	const float DefenceBefore = HitCity->Defence;
	const float ThirdDefenceBefore = DungeonCityHost->Defence;

	if (!TestTrue(TEXT("set-up: one hit is a real amount the city can pay several times"),
				  OneHit > 1.0f && DefenceBefore > 3.0f * OneHit)
		|| !TestEqual(TEXT("set-up: no ordinary dungeon has hit a city yet"),
					  Run->DungeonsDetonated, 0))
	{
		return false;
	}

	const FCataclysmDayReport Report = Run->AdvanceDay();

	TestEqual(TEXT("set-up: the day advanced is day 2"), Report.Day, 2);
	TestFalse(TEXT("set-up: and it brought no wave"), Report.bSurged);
	TestTrue(TEXT("the ordinary dungeon's timer ran out"),
			 Report.Resolved.Contains(OrdinaryId));

	// IT HIT, ONCE.
	TestEqual(TEXT("its city lost one hit's defence"),
			  DefenceBefore - HitCity->Defence, OneHit, 0.01f);
	TestEqual(TEXT("one ordinary dungeon has hit a city"),
			  Run->DungeonsDetonated, 1);

	// AND IT IS GONE.
	TestNull(TEXT("the ordinary dungeon is off the map"),
			 Run->FindDungeon(OrdinaryId));
	TestNull(TEXT("and off the clock"), Run->Clock->FindTimer(OrdinaryId));
	TestEqual(TEXT("the report names one city as hit by a dungeon that left"),
			  Report.HitAndLeft.Num(), 1);
	TestTrue(TEXT("and it is that dungeon's city"),
			 Report.HitAndLeft.Contains(Outposts[0]));

	// IT LEFT; NOBODY BEAT IT AND NO CITY ABSORBED IT.
	TestFalse(TEXT("the report does not name it as absorbed"),
			  Report.Absorbed.Contains(OrdinaryId));
	TestEqual(TEXT("no city fell"), Report.Fallen.Num(), 0);
	TestEqual(TEXT("no dungeon is counted as cleared"), Run->DungeonsCleared, 0);
	TestEqual(TEXT("nor an ordinary one"), Run->BasicDungeonsCleared, 0);

	// THE CONTROLS: THE SAME DAY, THE SAME ONE DAY LEFT, AND THEY STAY.
	TestTrue(TEXT("CONTROL: the Quest dungeon's timer ran out the same day"),
			 Report.Resolved.Contains(QuestId));
	TestNotNull(TEXT("CONTROL: the Quest dungeon is still on the map"),
				Run->FindDungeon(QuestId));
	TestEqual(TEXT("CONTROL: and its timer is full again"),
			  Run->Clock->DaysUntilResolveFor(QuestId), FullTimer, 0.001f);
	TestTrue(TEXT("CONTROL: the Dungeon City's timer ran out the same day"),
			 Report.Resolved.Contains(DungeonCityId));
	TestNotNull(TEXT("CONTROL: the Dungeon City is still on the map"),
				Run->FindDungeon(DungeonCityId));
	TestEqual(TEXT("CONTROL: and its timer is full again"),
			  Run->Clock->DaysUntilResolveFor(DungeonCityId), FullTimer, 0.001f);
	TestEqual(TEXT("CONTROL: the Dungeon City took nothing from the city it was put on"),
			  DungeonCityHost->Defence, ThirdDefenceBefore, 0.001f);
	TestEqual(TEXT("CONTROL: three dungeons stand where four did, the one on the Pillar among them"),
			  Run->DungeonCount(), 3);

	// AND NOTHING MORE LANDS ON THAT CITY. Five more days; the two timers that
	// were refilled have thirty days and cannot run out in them.
	Run->AdvanceDays(5);

	TestEqual(TEXT("five days later the city has lost nothing more"),
			  DefenceBefore - HitCity->Defence, OneHit, 0.01f);
	TestEqual(TEXT("and still one ordinary dungeon has hit a city"),
			  Run->DungeonsDetonated, 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFellerIsAbsorbedTest,
	"Cataclysm.EmpireRun.TheDungeonWhoseHitFellsItsCityIsAbsorbedAndNotReportedAsLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFellerIsAbsorbedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 FellerId = 9711;
	const int32 BystanderId = 9712;

	// TWO RUNS FROM ONE SEED. In each the first Outpost carries two ordinary
	// dungeons and one of them resolves on day 2. In `Felled` its hit is 5,000
	// points, five times an Outpost's whole defence. In `Stood`, the control,
	// the same dungeon takes 100 before scaling and the city stands.
	UCataclysmEmpireRun* Felled = MakeEmptyRun(1);
	UCataclysmEmpireRun* Stood = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Felled);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Stood), CityId))
	{
		return false;
	}

	PlaceAFellerAndABystander(*Felled, CityId, FellerId, BystanderId);
	ResolveOnTheNextDay(*Felled, FellerId);

	PlaceAFellerAndABystander(*Stood, CityId, FellerId, BystanderId);
	GiveDamageAndDaysLeft(*Stood, FellerId, 100.0f, 0.0f, 1.0f);

	const FCataclysmDayReport FellReport = Felled->AdvanceDay();
	const FCataclysmDayReport StoodReport = Stood->AdvanceDay();

	// THE FALL ABSORBED IT.
	TestTrue(TEXT("the city fell"), FellReport.Fallen.Contains(CityId));
	TestTrue(TEXT("the dungeon that felled it is named as absorbed"),
			 FellReport.Absorbed.Contains(FellerId));
	TestTrue(TEXT("and so is the one beside it"),
			 FellReport.Absorbed.Contains(BystanderId));
	TestNull(TEXT("the dungeon that felled it is off the map"),
			 Felled->FindDungeon(FellerId));
	TestEqual(TEXT("the report names no city as hit by a dungeon that left"),
			  FellReport.HitAndLeft.Num(), 0);
	TestEqual(TEXT("and the run keeps no last hit for the empire screen"),
			  Felled->LastHitDay, 0);
	TestEqual(TEXT("its hit is still counted as one ordinary dungeon hitting a city"),
			  Felled->DungeonsDetonated, 1);
	TestNotNull(TEXT("a Dungeon City stands on the fallen city"),
				DungeonCityOn(*Felled, CityId));

	// THE CONTROL: THE SAME DUNGEON WITH A HIT THE CITY SURVIVES LEAVES.
	TestEqual(TEXT("CONTROL: no city fell"), StoodReport.Fallen.Num(), 0);
	TestEqual(TEXT("CONTROL: the report names one city as hit by a dungeon that left"),
			  StoodReport.HitAndLeft.Num(), 1);
	TestTrue(TEXT("CONTROL: and it is this city"),
			 StoodReport.HitAndLeft.Contains(CityId));
	TestFalse(TEXT("CONTROL: the dungeon is not named as absorbed"),
			  StoodReport.Absorbed.Contains(FellerId));
	TestNull(TEXT("CONTROL: it is off the map all the same"),
			 Stood->FindDungeon(FellerId));
	TestNotNull(TEXT("CONTROL: the dungeon beside it still stands"),
				Stood->FindDungeon(BystanderId));
	TestEqual(TEXT("CONTROL: and the run keeps day 2 as the last hit"),
			  Stood->LastHitDay, 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestHitRowTest,
	"Cataclysm.EmpireRun.AQuestDungeonsTimerTakesTheOrdinaryRowOfTheCityItStandsOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestHitRowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 OnTheBulwarkId = 9721;
	const int32 OnTheOutpostId = 9722;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	const int32 OutpostId = FirstStandingOutpost(*Run);
	const int32 BulwarkId = FirstStandingBulwark(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  OutpostId != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: and a Bulwark"), BulwarkId != INDEX_NONE))
	{
		return false;
	}

	// THE TWO ROWS, READ FROM THE TABLE AND NOT TYPED.
	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const FCataclysmDungeonSpec BulwarkRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Bulwark);

	// TWO QUEST DUNGEONS, BOTH ROLLED ON AN OUTPOST. `PlaceDungeon` writes the
	// tier of the city it is given into `CityTier`, so both carry Outpost
	// there. One is then moved by hand to stand on a Bulwark, as a relocation
	// leaves a dungeon: `CityId` moves and `CityTier` does not. The other stays
	// on the Outpost and is the control.
	PlaceDungeon(*Run, OnTheBulwarkId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(OutpostId), 25.0f);
	PlaceDungeon(*Run, OnTheOutpostId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(OutpostId), 25.0f);

	for (FCataclysmDungeon& Standing : Run->Dungeons)
	{
		if (Standing.DungeonId == OnTheBulwarkId)
		{
			Standing.CityId = BulwarkId;
		}
	}

	ResolveOnTheNextDay(*Run, OnTheBulwarkId);
	ResolveOnTheNextDay(*Run, OnTheOutpostId);

	const FCataclysmDungeon* Moved = Run->FindDungeon(OnTheBulwarkId);
	const FCataclysmCity* Outpost = Run->Map->Find(OutpostId);
	const FCataclysmCity* Bulwark = Run->Map->Find(BulwarkId);
	if (!TestNotNull(TEXT("set-up: the moved Quest dungeon is on the map"), Moved)
		|| !TestNotNull(TEXT("set-up: the Outpost is on the map"), Outpost)
		|| !TestNotNull(TEXT("set-up: the Bulwark is on the map"), Bulwark))
	{
		return false;
	}

	const float OutpostDefenceBefore = Outpost->Defence;
	const float OutpostPopulationBefore = Outpost->Population;
	const float BulwarkDefenceBefore = Bulwark->Defence;
	const float BulwarkPopulationBefore = Bulwark->Population;

	if (!TestEqual(TEXT("set-up: the moved dungeon stands on the Bulwark"),
				   Moved->CityId, BulwarkId)
		|| !TestTrue(TEXT("set-up: and still carries the Outpost tier its depth was rolled on"),
					 Moved->CityTier == ECataclysmCityTier::Outpost)
		|| !TestTrue(TEXT("set-up: the two ordinary rows take something and differ in defence and in population"),
					 OutpostRow.DefenceDamage > 0.0f
						 && OutpostRow.PopulationDamage > 0.0f
						 && BulwarkRow.DefenceDamage != OutpostRow.DefenceDamage
						 && BulwarkRow.PopulationDamage != OutpostRow.PopulationDamage)
		|| !TestTrue(TEXT("set-up: each city can pay its row and stand"),
					 OutpostDefenceBefore > OutpostRow.DefenceDamage
						 && OutpostPopulationBefore > OutpostRow.PopulationDamage
						 && BulwarkDefenceBefore > BulwarkRow.DefenceDamage
						 && BulwarkPopulationBefore > BulwarkRow.PopulationDamage)
		|| !TestTrue(TEXT("set-up: the Quest dungeon's own row carries no damage"),
					 Moved->DefenceDamage == 0.0f && Moved->PopulationDamage == 0.0f))
	{
		return false;
	}

	const FCataclysmDayReport Report = Run->AdvanceDay();

	TestTrue(TEXT("set-up: both Quest timers ran out on day 2"),
			 Report.Resolved.Contains(OnTheBulwarkId)
				 && Report.Resolved.Contains(OnTheOutpostId));
	TestEqual(TEXT("set-up: no city fell"), Report.Fallen.Num(), 0);

	// THE BULWARK PAID THE BULWARK'S ROW, THOUGH THE DUNGEON WAS ROLLED ON AN
	// OUTPOST, AND AT A SCALE OF ONE WHATEVER THE DUNGEON'S TWENTY FLOORS.
	TestEqual(TEXT("the Bulwark lost exactly the defence of the ordinary row of a Bulwark"),
			  BulwarkDefenceBefore - Bulwark->Defence,
			  BulwarkRow.DefenceDamage, 0.01f);
	TestEqual(TEXT("and exactly that row's population"),
			  BulwarkPopulationBefore - Bulwark->Population,
			  BulwarkRow.PopulationDamage, 0.01f);

	// THE CONTROL: THE SAME KIND OF DUNGEON ON AN OUTPOST TAKES THE OUTPOST'S.
	TestEqual(TEXT("CONTROL: the Outpost lost exactly the defence of the ordinary row of an Outpost"),
			  OutpostDefenceBefore - Outpost->Defence,
			  OutpostRow.DefenceDamage, 0.01f);
	TestEqual(TEXT("CONTROL: and exactly that row's population"),
			  OutpostPopulationBefore - Outpost->Population,
			  OutpostRow.PopulationDamage, 0.01f);

	// AND EACH DUNGEON IS STILL ON THE MAP WITH A FULL TIMER. Where each stands
	// now is not asserted: a Quest dungeon may move after it hits.
	TestNotNull(TEXT("the Quest dungeon that hit the Bulwark is still on the map"),
				Run->FindDungeon(OnTheBulwarkId));
	TestEqual(TEXT("and its timer is full again"),
			  Run->Clock->DaysUntilResolveFor(OnTheBulwarkId), 25.0f, 0.001f);
	TestNotNull(TEXT("CONTROL: and so is the one that hit the Outpost"),
				Run->FindDungeon(OnTheOutpostId));

	return true;
}

/**
 * A Quest dungeon whose own hit fells its city moves to a neighbour, with its
 * timer full, and the dungeon beside it is absorbed.
 *
 * UNTIL 2026-10-21 THIS TEST HELD THE OPPOSITE, under the name
 * `AQuestHitThatFellsItsCityAbsorbsTheQuestDungeonWithNoRefreshAndNoMove`: the
 * fall absorbed the Quest dungeon, so it had no timer and was not in
 * `Relocated`. The owner, 2026-10-16, verbatim: "Quest dungeons don't go away
 * when a city falls. They just move to an adjacent city." The simulation's
 * `_resolve` refreshes such a dungeon and gives it no second move that day,
 * and that is what is asserted here: it is in `Relocated` once.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestHitFellsTest,
	"Cataclysm.EmpireRun.AQuestHitThatFellsItsCityMovesTheQuestDungeonWithItsTimerFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestHitFellsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9731;
	const int32 BystanderId = 9732;

	// TWO RUNS FROM ONE SEED. In each a Quest dungeon with one day left stands
	// on the first Outpost beside an ordinary dungeon whose timer never runs
	// out. In `Felled` the Outpost is first taken down to half of what an
	// ordinary hit takes, so the Quest dungeon's hit fells it. In `Stood`, the
	// control, the Outpost is at full defence.
	UCataclysmEmpireRun* Felled = MakeEmptyRun(1);
	UCataclysmEmpireRun* Stood = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Felled);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Stood), CityId))
	{
		return false;
	}

	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const float FullDefence = Felled->Map->Find(CityId)->Defence;

	if (!TestTrue(TEXT("set-up: an ordinary hit takes less than an Outpost's whole defence"),
				  OutpostRow.DefenceDamage > 1.0f
					  && FullDefence > 2.0f * OutpostRow.DefenceDamage))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { Felled, Stood })
	{
		PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 25.0f);
		PlaceDungeon(*Run, BystanderId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 EmptyBoardNeverDays);
		ResolveOnTheNextDay(*Run, QuestId);
	}

	// HALF AN ORDINARY HIT IS LEFT ON THE ONE CITY.
	const bool bFellEarly = Felled->Map->Damage(
		CityId, FullDefence - 0.5f * OutpostRow.DefenceDamage, 0.0f);
	if (!TestFalse(TEXT("set-up: taking the Outpost down did not fell it"),
				   bFellEarly)
		|| !TestEqual(TEXT("set-up: it has half an ordinary hit's defence left"),
					  Felled->Map->Find(CityId)->Defence,
					  0.5f * OutpostRow.DefenceDamage, 0.01f))
	{
		return false;
	}

	const FCataclysmDayReport FellReport = Felled->AdvanceDay();
	const FCataclysmDayReport StoodReport = Stood->AdvanceDay();

	// THE HIT FELLED THE CITY AND THE FALL MOVED THE QUEST DUNGEON. The
	// dungeon beside it, an ordinary one, was absorbed.
	TestTrue(TEXT("the Quest dungeon's timer ran out"),
			 FellReport.Resolved.Contains(QuestId));
	TestTrue(TEXT("the city fell to its hit"),
			 FellReport.Fallen.Contains(CityId));
	TestFalse(TEXT("the Quest dungeon is not named as absorbed"),
			  FellReport.Absorbed.Contains(QuestId));
	TestTrue(TEXT("and the dungeon beside it is"),
			 FellReport.Absorbed.Contains(BystanderId));

	const FCataclysmDungeon* Moved = Felled->FindDungeon(QuestId);
	if (TestNotNull(TEXT("the Quest dungeon is still on the map"), Moved))
	{
		const FCataclysmCity* Fallen = Felled->Map->Find(CityId);

		TestNotEqual(TEXT("and no longer on the city that fell"),
					 Moved->CityId, CityId);
		TestTrue(TEXT("it moved to a neighbour of the city that fell, which on an intact map always has one to take it"),
				 Fallen != nullptr
					 && UCataclysmSurgeScheduler::AdjacentCities(*Fallen)
							.Contains(Moved->CityId));
		TestTrue(TEXT("and that neighbour is exposed and standing"),
				 Felled->Map->IsExposed(Moved->CityId));
	}

	TestNotNull(TEXT("its timer is still on the clock"),
				Felled->Clock->FindTimer(QuestId));
	TestEqual(TEXT("and full: the clock refilled it when it ran out"),
			  Felled->Clock->DaysUntilResolveFor(QuestId), 25.0f, 0.001f);
	TestEqual(TEXT("the report names it as moved once, by the fall, and not by its timer as well"),
			  FellReport.Relocated.FilterByPredicate(
				  [QuestId](int32 Id) { return Id == QuestId; }).Num(), 1);
	TestTrue(TEXT("and names that move as a fall's"),
			 FellReport.MovedByAFall.Contains(QuestId));

	const FCataclysmDungeon* DungeonCity = DungeonCityOn(*Felled, CityId);
	if (TestNotNull(TEXT("a Dungeon City stands on the fallen city"), DungeonCity))
	{
		TestEqual(TEXT("and it holds one boss, for the one dungeon it absorbed"),
				  DungeonCity->Bosses, 1);
	}
	TestEqual(TEXT("the hit is counted as one Quest hit"), Felled->QuestHits, 1);

	// THE CONTROL: AT FULL DEFENCE THE SAME TIMER LEAVES THE DUNGEON STANDING.
	TestTrue(TEXT("CONTROL: the Quest dungeon's timer ran out"),
			 StoodReport.Resolved.Contains(QuestId));
	TestEqual(TEXT("CONTROL: no city fell"), StoodReport.Fallen.Num(), 0);
	TestEqual(TEXT("CONTROL: the Outpost lost one ordinary hit's defence"),
			  FullDefence - Stood->Map->Find(CityId)->Defence,
			  OutpostRow.DefenceDamage, 0.01f);
	TestNotNull(TEXT("CONTROL: the Quest dungeon is still on the map"),
				Stood->FindDungeon(QuestId));
	TestEqual(TEXT("CONTROL: and its timer is full again"),
			  Stood->Clock->DaysUntilResolveFor(QuestId), 25.0f, 0.001f);
	TestFalse(TEXT("CONTROL: and nothing was absorbed"),
			  StoodReport.Absorbed.Contains(QuestId));
	TestFalse(TEXT("CONTROL: and no fall moved it"),
			  StoodReport.MovedByAFall.Contains(QuestId));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestOnAFallenCityTest,
	"Cataclysm.EmpireRun.AQuestDungeonOnAFallenCityHitsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestOnAFallenCityTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9741;

	// TWO RUNS FROM ONE SEED. In `OnAFallen` the first Outpost is felled through
	// the map before anything stands on it, and a Quest dungeon with one day
	// left is then put on it by hand. In `OnAStanding`, the control, the same
	// dungeon is put on the same Outpost standing.
	UCataclysmEmpireRun* OnAFallen = MakeEmptyRun(1);
	UCataclysmEmpireRun* OnAStanding = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*OnAFallen);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*OnAStanding), CityId))
	{
		return false;
	}

	const bool bFell = OnAFallen->Map->Damage(CityId, 100000.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: the Outpost was felled through the map"), bFell)
		|| !TestTrue(TEXT("set-up: and reads as fallen"),
					 OnAFallen->Map->Find(CityId)->bFallen))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { OnAFallen, OnAStanding })
	{
		PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 25.0f);
		ResolveOnTheNextDay(*Run, QuestId);
	}

	const float DefenceBefore = DefenceOfTheWholeMap(*OnAFallen);
	const float PopulationBefore = PopulationOfTheWholeMap(*OnAFallen);
	const float ControlDefenceBefore = DefenceOfTheWholeMap(*OnAStanding);

	const FCataclysmDayReport Report = OnAFallen->AdvanceDay();
	const FCataclysmDayReport ControlReport = OnAStanding->AdvanceDay();

	TestTrue(TEXT("the Quest dungeon's timer ran out on the fallen city"),
			 Report.Resolved.Contains(QuestId));
	TestEqual(TEXT("the report names no city as hit by a Quest timer"),
			  Report.QuestHits.Num(), 0);
	TestEqual(TEXT("no Quest hit is counted"), OnAFallen->QuestHits, 0);
	TestEqual(TEXT("no city anywhere lost defence that day"),
			  DefenceOfTheWholeMap(*OnAFallen), DefenceBefore, 0.01f);
	TestEqual(TEXT("nor population"),
			  PopulationOfTheWholeMap(*OnAFallen), PopulationBefore, 0.01f);
	TestNotNull(TEXT("the Quest dungeon is still on the map"),
				OnAFallen->FindDungeon(QuestId));

	// THE CONTROL: ON THE SAME CITY STANDING, THE SAME TIMER HITS.
	TestEqual(TEXT("CONTROL: on the standing Outpost the report names one city as hit by a Quest timer"),
			  ControlReport.QuestHits.Num(), 1);
	TestEqual(TEXT("CONTROL: and one Quest hit is counted"),
			  OnAStanding->QuestHits, 1);
	TestTrue(TEXT("CONTROL: and the map lost defence that day"),
			 ControlDefenceBefore - DefenceOfTheWholeMap(*OnAStanding) > 1.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestHitsCountedApartTest,
	"Cataclysm.EmpireRun.AQuestHitIsCountedInQuestHitsAndNotInDungeonsDetonated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestHitsCountedApartTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9751;
	const int32 OrdinaryId = 9752;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	// A QUEST DUNGEON ON ONE OUTPOST WITH ONE DAY LEFT, AND AN ORDINARY ONE ON
	// ANOTHER WITH TWO. So day 2 holds a Quest hit alone and day 3 an ordinary
	// hit alone, and the ordinary dungeon is the control on both counters.
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"),
				   Outposts.Num(), 2))
	{
		return false;
	}

	PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[0]),
				 25.0f);
	ResolveOnTheNextDay(*Run, QuestId);

	PlaceDungeon(*Run, OrdinaryId, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[1]),
				 30.0f);
	GiveDamageAndDaysLeft(*Run, OrdinaryId, 100.0f, 40.0f, 2.0f);

	if (!TestEqual(TEXT("set-up: no Quest hit is counted before the day"),
				   Run->QuestHits, 0)
		|| !TestEqual(TEXT("set-up: nor an ordinary dungeon's"),
					  Run->DungeonsDetonated, 0))
	{
		return false;
	}

	const float FirstDefenceBefore = Run->Map->Find(Outposts[0])->Defence;

	const FCataclysmDayReport QuestDay = Run->AdvanceDay();

	TestTrue(TEXT("set-up: the Quest hit took defence from its city"),
			 FirstDefenceBefore - Run->Map->Find(Outposts[0])->Defence > 1.0f);
	TestEqual(TEXT("the Quest hit is counted in QuestHits"), Run->QuestHits, 1);
	TestEqual(TEXT("and not in DungeonsDetonated"), Run->DungeonsDetonated, 0);
	TestEqual(TEXT("the day's report names one city as hit by a Quest timer"),
			  QuestDay.QuestHits.Num(), 1);
	TestTrue(TEXT("and it is the Quest dungeon's city"),
			 QuestDay.QuestHits.Contains(Outposts[0]));
	TestEqual(TEXT("and names none as hit by a dungeon that left"),
			  QuestDay.HitAndLeft.Num(), 0);
	TestEqual(TEXT("the run keeps day 2 as the last hit"), Run->LastHitDay, 2);
	TestTrue(TEXT("and keeps it as a Quest timer's"), Run->bLastHitWasAQuestTimer);

	// THE CONTROL: AN ORDINARY DUNGEON'S HIT MOVES THE OTHER COUNTER.
	const FCataclysmDayReport OrdinaryDay = Run->AdvanceDay();

	TestEqual(TEXT("CONTROL: the ordinary hit is counted in DungeonsDetonated"),
			  Run->DungeonsDetonated, 1);
	TestEqual(TEXT("CONTROL: and QuestHits did not move"), Run->QuestHits, 1);
	TestEqual(TEXT("CONTROL: that day's report names no city as hit by a Quest timer"),
			  OrdinaryDay.QuestHits.Num(), 0);
	TestTrue(TEXT("CONTROL: and names the ordinary dungeon's city as hit by a dungeon that left"),
			 OrdinaryDay.HitAndLeft.Contains(Outposts[1]));
	TestEqual(TEXT("CONTROL: the run keeps day 3 as the last hit"),
			  Run->LastHitDay, 3);
	TestFalse(TEXT("CONTROL: and no longer as a Quest timer's"),
			  Run->bLastHitWasAQuestTimer);

	// AND `Describe` SAYS BOTH COUNTS.
	TestTrue(TEXT("Describe says one ordinary dungeon has hit a city and one Quest timer has"),
			 Run->Describe().Contains(
				 TEXT("1 ordinary dungeons have hit a city. 1 Quest dungeon "
					  "timers have hit one.")));

	return true;
}

/**
 * A Quest dungeon's hit on a city that bought the two resistances takes the reduced amount. Written 2026-10-16.
 *
 * WHERE THE REDUCTION IS. Not in `ResolveDungeon`, which hands the Outpost's ordinary row to `Map->Damage` whole,
 * but inside `UCataclysmEmpireMap::Damage`, which takes `ResistDefenceLoss` off the defence and
 * `ResistPopulationLoss` off the population. So a Quest hit is resisted as an ordinary dungeon's is, and this pins
 * it for the Quest hit, which came to exist on 2026-10-13.
 *
 * TWO RUNS FROM ONE SEED. In `Resisting` the first Outpost buys both resistances at a quarter each, the way
 * `Cataclysm.CityUpgrade.AResistantCityLosesLessToTheSameDungeon` buys them; in `Plain`, the control, it buys
 * nothing. In each a Quest dungeon with one day left stands on that Outpost.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestHitResistedTest,
	"Cataclysm.EmpireRun.AQuestHitOnAResistingCityTakesTheReducedAmount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestHitResistedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9761;
	const float Quarter = 0.25f;

	UCataclysmEmpireRun* Resisting = MakeEmptyRun(1);
	UCataclysmEmpireRun* Plain = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Resisting);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Plain), CityId))
	{
		return false;
	}

	FCataclysmCityUpgrade ResistDefence;
	ResistDefence.RowName = TEXT("ResistDef");
	ResistDefence.Effect = ECataclysmCityUpgradeEffect::ResistDefenceLoss;
	ResistDefence.Value = Quarter;

	FCataclysmCityUpgrade ResistPopulation;
	ResistPopulation.RowName = TEXT("ResistPop");
	ResistPopulation.Effect = ECataclysmCityUpgradeEffect::ResistPopulationLoss;
	ResistPopulation.Value = Quarter;

	if (!TestTrue(TEXT("set-up: the city bought resistance to defence loss"),
				  Resisting->BuyCityUpgrade(CityId, ResistDefence) == ECataclysmCityUpgradeResult::Bought)
		|| !TestTrue(TEXT("set-up: and to population loss"),
					 Resisting->BuyCityUpgrade(CityId, ResistPopulation) == ECataclysmCityUpgradeResult::Bought))
	{
		return false;
	}

	const FCataclysmCity* Resistant = Resisting->Map->Find(CityId);
	const FCataclysmCity* Unresisting = Plain->Map->Find(CityId);

	// THE ROW, READ FROM THE TABLE AND NOT TYPED.
	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);

	if (!TestTrue(TEXT("set-up: the city holds a quarter against each loss"),
				  FMath::IsNearlyEqual(Resistant->UpgradeValueFor(ECataclysmCityUpgradeEffect::ResistDefenceLoss),
									   Quarter)
					  && FMath::IsNearlyEqual(
						  Resistant->UpgradeValueFor(ECataclysmCityUpgradeEffect::ResistPopulationLoss), Quarter))
		|| !TestTrue(TEXT("set-up: the control's city holds nothing against either"),
					 Unresisting->UpgradeValueFor(ECataclysmCityUpgradeEffect::ResistDefenceLoss) == 0.0f
						 && Unresisting->UpgradeValueFor(ECataclysmCityUpgradeEffect::ResistPopulationLoss) == 0.0f)
		|| !TestTrue(TEXT("set-up: the ordinary row takes something and each city can pay it and stand"),
					 OutpostRow.DefenceDamage > 1.0f && OutpostRow.PopulationDamage > 1.0f
						 && Resistant->Defence > OutpostRow.DefenceDamage
						 && Unresisting->Defence > OutpostRow.DefenceDamage
						 && Resistant->Population > OutpostRow.PopulationDamage
						 && Unresisting->Population > OutpostRow.PopulationDamage))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { Resisting, Plain })
	{
		PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId), 25.0f);
		ResolveOnTheNextDay(*Run, QuestId);
	}

	const float DefenceBefore = Resistant->Defence;
	const float PopulationBefore = Resistant->Population;
	const float ControlDefenceBefore = Unresisting->Defence;
	const float ControlPopulationBefore = Unresisting->Population;

	const FCataclysmDayReport Report = Resisting->AdvanceDay();
	const FCataclysmDayReport ControlReport = Plain->AdvanceDay();

	if (!TestTrue(TEXT("set-up: the Quest timer ran out on the resisting city"),
				  Report.Resolved.Contains(QuestId))
		|| !TestTrue(TEXT("set-up: and on the control's"), ControlReport.Resolved.Contains(QuestId)))
	{
		return false;
	}

	TestEqual(TEXT("no city fell"), Report.Fallen.Num(), 0);
	TestEqual(TEXT("the resisting city lost three quarters of the ordinary row's defence"),
			  DefenceBefore - Resistant->Defence, OutpostRow.DefenceDamage * (1.0f - Quarter), 0.01f);
	TestEqual(TEXT("and three quarters of its population"),
			  PopulationBefore - Resistant->Population, OutpostRow.PopulationDamage * (1.0f - Quarter), 0.01f);
	TestEqual(TEXT("one Quest hit is counted"), Resisting->QuestHits, 1);

	// THE CONTROL: THE SAME HIT ON THE SAME OUTPOST WITH NOTHING BOUGHT TAKES THE WHOLE ROW.
	TestEqual(TEXT("CONTROL: no city fell"), ControlReport.Fallen.Num(), 0);
	TestEqual(TEXT("CONTROL: the plain city lost the ordinary row's whole defence"),
			  ControlDefenceBefore - Unresisting->Defence, OutpostRow.DefenceDamage, 0.01f);
	TestEqual(TEXT("CONTROL: and its whole population"),
			  ControlPopulationBefore - Unresisting->Population, OutpostRow.PopulationDamage, 0.01f);
	TestEqual(TEXT("CONTROL: one Quest hit is counted"), Plain->QuestHits, 1);

	TestTrue(TEXT("the resisting city lost less defence than the control"),
			 DefenceBefore - Resistant->Defence < ControlDefenceBefore - Unresisting->Defence - 0.01f);

	return true;
}

/**
 * An ordinary dungeon whose timer runs out on a city that has already fallen hits nothing and stays. Written
 * 2026-10-16; the twin of `Cataclysm.EmpireRun.AQuestDungeonOnAFallenCityHitsNothing`.
 *
 * PLAY CANNOT REACH THIS STATE TODAY. A city falls only through `Map->Damage`; every call that can fell a city goes
 * on to `CityFell`, which removes every dungeon standing on it; a surge lands only on exposed cities, which are
 * standing ones; and a Quest dungeon's relocation skips cities that are not exposed. So no ordinary dungeon is ever
 * left on a fallen city. This test pins the guard in `ResolveDungeon` that says "THE DUNGEON STAYS: it did not hit"
 * for a future path that could, such as loading a save.
 *
 * TWO RUNS FROM ONE SEED. In `OnAFallen` the first Outpost is felled through the map before anything stands on it,
 * so no `CityFell` runs and nothing removes what is put there next; an ordinary dungeon with one day left is then
 * put on it by hand. In `OnAStanding`, the control, the same dungeon is put on the same Outpost standing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunOrdinaryOnAFallenCityTest,
	"Cataclysm.EmpireRun.AnOrdinaryDungeonOnAFallenCityHitsNothingAndStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunOrdinaryOnAFallenCityTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 OrdinaryId = 9771;
	const float FullTimer = 30.0f;

	UCataclysmEmpireRun* OnAFallen = MakeEmptyRun(1);
	UCataclysmEmpireRun* OnAStanding = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*OnAFallen);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*OnAStanding), CityId))
	{
		return false;
	}

	const bool bFell = OnAFallen->Map->Damage(CityId, 100000.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: the Outpost was felled through the map"), bFell)
		|| !TestTrue(TEXT("set-up: and reads as fallen"),
					 OnAFallen->Map->Find(CityId)->bFallen))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { OnAFallen, OnAStanding })
	{
		PlaceDungeon(*Run, OrdinaryId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId),
					 FullTimer);
		GiveDamageAndDaysLeft(*Run, OrdinaryId, 100.0f, 40.0f, 1.0f);
	}

	const FCataclysmCity* Fallen = OnAFallen->Map->Find(CityId);
	const float DefenceBefore = Fallen->Defence;
	const float PopulationBefore = Fallen->Population;
	const int32 DetonatedBefore = OnAFallen->DungeonsDetonated;
	const int32 LastHitDayBefore = OnAFallen->LastHitDay;
	const int32 ControlDetonatedBefore = OnAStanding->DungeonsDetonated;

	const FCataclysmDayReport Report = OnAFallen->AdvanceDay();
	const FCataclysmDayReport ControlReport = OnAStanding->AdvanceDay();

	TestTrue(TEXT("the ordinary dungeon's timer ran out on the fallen city"),
			 Report.Resolved.Contains(OrdinaryId));
	TestEqual(TEXT("it is not counted as a dungeon hitting a city"),
			  OnAFallen->DungeonsDetonated, DetonatedBefore);
	TestFalse(TEXT("the report does not name the city as hit by a dungeon that left"),
			  Report.HitAndLeft.Contains(CityId));
	TestEqual(TEXT("the run keeps no new last hit"), OnAFallen->LastHitDay, LastHitDayBefore);
	TestEqual(TEXT("the fallen city's defence is unchanged"), Fallen->Defence, DefenceBefore, 0.01f);
	TestEqual(TEXT("nor its population"), Fallen->Population, PopulationBefore, 0.01f);
	TestNotNull(TEXT("the ordinary dungeon is still on the map"), OnAFallen->FindDungeon(OrdinaryId));
	TestEqual(TEXT("and its timer is full again"),
			  OnAFallen->Clock->DaysUntilResolveFor(OrdinaryId), FullTimer, 0.001f);

	// THE CONTROL: ON THE SAME CITY STANDING, THE SAME TIMER HITS AND THE DUNGEON LEAVES.
	TestTrue(TEXT("CONTROL: on the standing Outpost the timer ran out"),
			 ControlReport.Resolved.Contains(OrdinaryId));
	TestEqual(TEXT("CONTROL: one ordinary dungeon is counted as hitting a city"),
			  OnAStanding->DungeonsDetonated, ControlDetonatedBefore + 1);
	TestTrue(TEXT("CONTROL: the report names that city as hit by a dungeon that left"),
			 ControlReport.HitAndLeft.Contains(CityId));
	TestNull(TEXT("CONTROL: and the dungeon is off the map"), OnAStanding->FindDungeon(OrdinaryId));

	return true;
}

// ---------------------------------------------------------------------------
// A Quest dungeon whose city falls moves -- 2026-10-21
// ---------------------------------------------------------------------------
//
// The owner, 2026-10-16, verbatim: "Quest dungeons don't go away when a city
// falls. They just move to an adjacent city. So eventually they should be
// hitting something." The simulation took it that day; `CityFell` does it in
// the game since 2026-10-21, through `UCataclysmSurgeScheduler::PickRefuge`,
// whose own tests are in `CataclysmSurgeTests.cpp`. These ask whether the run
// calls it, and what the run does around it.

namespace CataclysmEmpireRunTest
{
	/** How many times a dungeon is named in one of a report's lists. */
	int32 TimesNamed(const TArray<int32>& List, int32 DungeonId)
	{
		int32 Times = 0;
		for (const int32 Named : List)
		{
			if (Named == DungeonId)
			{
				++Times;
			}
		}
		return Times;
	}
}

/**
 * A city that falls moves the Quest dungeon standing on it to a neighbour,
 * keeping everything it carries, and its Dungeon City counts only the
 * ordinary dungeons it absorbed.
 *
 * TWO RUNS FROM ONE SEED. In each the first Outpost carries a feller and a
 * bystander, two ordinary dungeons, and the feller's hit fells it on day 2.
 * In `Moved` a Quest dungeon carrying a Horde stands there too, with twenty
 * of its twenty-five days left. In `Control` a third ordinary dungeon stands
 * in its place.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunFallMovesQuestTest,
	"Cataclysm.EmpireRun.AFallMovesItsQuestDungeonAndItsDungeonCityCountsOnlyWhatItAbsorbed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunFallMovesQuestTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 FellerId = 9781;
	const int32 BystanderId = 9782;
	const int32 ThirdId = 9783;
	const float QuestTimer = 25.0f;
	const float QuestDaysLeft = 20.0f;

	UCataclysmEmpireRun* Moved = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Moved);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { Moved, Control })
	{
		PlaceAFellerAndABystander(*Run, CityId, FellerId, BystanderId);
		ResolveOnTheNextDay(*Run, FellerId);
	}

	PlaceDungeon(*Moved, ThirdId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::Horde, *Moved->Map->Find(CityId),
				 QuestTimer);
	GiveDamageAndDaysLeft(*Moved, ThirdId, 0.0f, 0.0f, QuestDaysLeft);

	PlaceDungeon(*Control, ThirdId, ECataclysmDungeonType::Basic,
				 ECataclysmDungeonSubType::None, *Control->Map->Find(CityId),
				 EmptyBoardNeverDays);

	const FCataclysmDayReport Report = Moved->AdvanceDay();
	const FCataclysmDayReport ControlReport = Control->AdvanceDay();

	if (!TestEqual(TEXT("set-up: the day advanced is day 2"), Report.Day, 2)
		|| !TestTrue(TEXT("set-up: the Outpost fell"), Report.Fallen.Contains(CityId))
		|| !TestTrue(TEXT("set-up: and in the control"), ControlReport.Fallen.Contains(CityId))
		|| !TestFalse(TEXT("set-up: the Quest dungeon's own timer did not run out"),
					  Report.Resolved.Contains(ThirdId)))
	{
		return false;
	}

	// NOT ABSORBED.
	TestFalse(TEXT("the Quest dungeon is not named as absorbed"),
			  Report.Absorbed.Contains(ThirdId));
	TestEqual(TEXT("the two ordinary dungeons are, and nothing else"),
			  Report.Absorbed.Num(), 2);
	TestTrue(TEXT("the feller and the bystander are the two"),
			 Report.Absorbed.Contains(FellerId) && Report.Absorbed.Contains(BystanderId));

	// MOVED, TO A NEIGHBOUR THAT WILL TAKE IT. On an intact map a rim
	// Outpost's perimeter links stand and are exposed, so a neighbour always
	// qualifies and the outward search is not reached.
	const FCataclysmDungeon* Quest = Moved->FindDungeon(ThirdId);
	const FCataclysmCity* Fallen = Moved->Map->Find(CityId);
	if (!TestNotNull(TEXT("the Quest dungeon is still on the map"), Quest)
		|| !TestNotNull(TEXT("set-up: the fallen city is on the map"), Fallen))
	{
		return false;
	}

	const int32 Refuge = Quest->CityId;

	TestNotEqual(TEXT("it is no longer on the city that fell"), Refuge, CityId);
	TestTrue(TEXT("it is on a city adjacent to the one that fell"),
			 UCataclysmSurgeScheduler::AdjacentCities(*Fallen).Contains(Refuge));
	TestTrue(TEXT("and that city is exposed and standing"),
			 Moved->Map->IsExposed(Refuge));
	TestNotEqual(TEXT("and is not the Pillar"), Refuge, Moved->Map->PillarId);

	// NAMED AS A FALL'S MOVE, ONCE, WITH ITS TWO CITIES.
	TestEqual(TEXT("the report names it in Relocated once"),
			  TimesNamed(Report.Relocated, ThirdId), 1);
	if (TestEqual(TEXT("and one move by a fall today"), Report.MovedByAFall.Num(), 1)
		&& TestEqual(TEXT("with one city it left"), Report.MovedByAFallFrom.Num(), 1)
		&& TestEqual(TEXT("and one city it went to"), Report.MovedByAFallTo.Num(), 1))
	{
		TestEqual(TEXT("the move is the Quest dungeon's"), Report.MovedByAFall[0], ThirdId);
		TestEqual(TEXT("it left the city that fell"), Report.MovedByAFallFrom[0], CityId);
		TestEqual(TEXT("and went to the city it stands on"), Report.MovedByAFallTo[0], Refuge);
	}

	// IT KEPT EVERYTHING ELSE: floors, sub-type, the tier its depth was rolled
	// on, its timer's length, and what was left of its timer.
	TestEqual(TEXT("it kept its floors"), Quest->Floors, 20);
	TestTrue(TEXT("and its sub-type"),
			 Quest->SubType == ECataclysmDungeonSubType::Horde);
	TestTrue(TEXT("and the tier its depth was rolled on"),
			 Quest->CityTier == ECataclysmCityTier::Outpost);
	TestEqual(TEXT("and its timer's length"), Quest->ResolveDays, QuestTimer, 0.001f);
	TestEqual(TEXT("and what was left of its timer, one day less for the day that passed and not refilled"),
			  Moved->Clock->DaysUntilResolveFor(ThirdId), QuestDaysLeft - 1.0f, 0.001f);

	// THE DUNGEON CITY COUNTS THE TWO IT ABSORBED.
	const FCataclysmDungeonSpec Spec = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::FallenCity, ECataclysmCityTier::Outpost);
	const FCataclysmDungeon* DungeonCity = DungeonCityOn(*Moved, CityId);
	if (TestNotNull(TEXT("a Dungeon City stands on the fallen city"), DungeonCity))
	{
		TestEqual(TEXT("it holds two bosses, for the two dungeons it absorbed"),
				  DungeonCity->Bosses, 2);
		TestEqual(TEXT("and is as deep as its tier's least"),
				  DungeonCity->Floors, FMath::Max(2, Spec.LeastFloors));
	}

	// THE EMPIRE SCREEN'S RECORD OF THE MOVE.
	TestEqual(TEXT("the run keeps day 2 as the last move"), Moved->LastMoveDay, 2);
	TestEqual(TEXT("from the city that fell"), Moved->LastMoveFromCityId, CityId);
	TestEqual(TEXT("to the city it went to"), Moved->LastMoveToCityId, Refuge);

	FString Why;
	TestTrue(TEXT("the dungeons and the timers still agree"),
			 UCataclysmEmpireRun::DungeonsAgreeWithTimers(
				 Moved->Dungeons, Moved->Clock->Timers, Why));

	// THE CONTROL: A THIRD ORDINARY DUNGEON IN ITS PLACE IS ABSORBED AND
	// COUNTED, so the two bosses above are the Quest dungeon left out and not
	// a count that never reached three.
	TestEqual(TEXT("CONTROL: the report names three dungeons as absorbed"),
			  ControlReport.Absorbed.Num(), 3);
	TestTrue(TEXT("CONTROL: the third among them"),
			 ControlReport.Absorbed.Contains(ThirdId));
	TestEqual(TEXT("CONTROL: and no fall moved anything"),
			  ControlReport.MovedByAFall.Num(), 0);
	TestEqual(TEXT("CONTROL: nor did anything else"), ControlReport.Relocated.Num(), 0);
	const FCataclysmDungeon* ControlCity = DungeonCityOn(*Control, CityId);
	if (TestNotNull(TEXT("CONTROL: a Dungeon City stands on the fallen city"), ControlCity))
	{
		TestEqual(TEXT("CONTROL: it holds three bosses"), ControlCity->Bosses, 3);
	}
	TestEqual(TEXT("CONTROL: the run keeps no last move"), Control->LastMoveDay, 0);

	return true;
}

/**
 * A Quest dungeon left on a city that has fallen moves by its timer from
 * there. Ruled by the coordinating session on 2026-10-21.
 *
 * THE STATE IS BUILT BY HAND. In play a fall leaves a Quest dungeon on the
 * ruin only when no exposed city but the Pillar is left anywhere. Here the
 * first Outpost is felled through the map, so no `CityFell` runs, and two
 * Quest dungeons are put on it: one whose timer runs out the next day, and
 * the control, whose timer does not.
 *
 * TWENTY SEEDS, BECAUSE THE TIMER'S MOVE IS A COIN. Each seed's run has drawn
 * a different opening wave, so the coin is a different draw in each. Before
 * 2026-10-21 `RelocateQuestDungeon` returned at once for a fallen city and no
 * seed could move it; with a chance of one half, twenty seeds all declining
 * is about one in a million.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunQuestLeftOnARuinTest,
	"Cataclysm.EmpireRun.AQuestDungeonLeftOnAFallenCityLaterMovesByItsTimer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunQuestLeftOnARuinTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 DueId = 9791;
	const int32 NotDueId = 9792;
	constexpr int32 Seeds = 20;

	int32 Moves = 0;
	int32 Stays = 0;

	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);

		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
					  CityId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: the Outpost was felled through the map"),
						 Run->Map->Damage(CityId, 100000.0f, 0.0f)))
		{
			return false;
		}

		const FCataclysmCity* Ruin = Run->Map->Find(CityId);
		PlaceDungeon(*Run, DueId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Ruin, 25.0f);
		PlaceDungeon(*Run, NotDueId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Ruin, 25.0f);
		ResolveOnTheNextDay(*Run, DueId);
		GiveDamageAndDaysLeft(*Run, NotDueId, 0.0f, 0.0f, 5.0f);

		const FCataclysmDayReport Report = Run->AdvanceDay();

		if (!TestTrue(FString::Printf(
				TEXT("set-up: seed %d: the due Quest dungeon's timer ran out"), Seed),
				Report.Resolved.Contains(DueId)))
		{
			return false;
		}

		TestEqual(FString::Printf(
			TEXT("seed %d: a Quest timer on a fallen city hits nothing"), Seed),
			Report.QuestHits.Num(), 0);
		TestFalse(FString::Printf(
			TEXT("seed %d: and no fall moved it today"), Seed),
			Report.MovedByAFall.Contains(DueId));

		const FCataclysmDungeon* Due = Run->FindDungeon(DueId);
		if (!TestNotNull(TEXT("the due Quest dungeon is still on the map"), Due))
		{
			return false;
		}

		if (Due->CityId == CityId)
		{
			++Stays;
			TestFalse(FString::Printf(
				TEXT("seed %d: it stayed and is not named as moved"), Seed),
				Report.Relocated.Contains(DueId));
		}
		else
		{
			++Moves;
			TestTrue(FString::Printf(
				TEXT("seed %d: it moved and is named as moved"), Seed),
				Report.Relocated.Contains(DueId));
			TestTrue(FString::Printf(
				TEXT("seed %d: to a city adjacent to the ruin"), Seed),
				UCataclysmSurgeScheduler::AdjacentCities(*Ruin).Contains(Due->CityId));
			TestTrue(FString::Printf(
				TEXT("seed %d: that is exposed and standing"), Seed),
				Run->Map->IsExposed(Due->CityId));
		}

		// THE CONTROL: THE SAME RUIN, A TIMER THAT DID NOT RUN OUT, NO MOVE.
		const FCataclysmDungeon* NotDue = Run->FindDungeon(NotDueId);
		if (TestNotNull(TEXT("CONTROL: the Quest dungeon not due is on the map"), NotDue))
		{
			TestEqual(FString::Printf(
				TEXT("CONTROL: seed %d: the one whose timer did not run out is still on the ruin"), Seed),
				NotDue->CityId, CityId);
		}
		TestFalse(FString::Printf(
			TEXT("CONTROL: seed %d: and is not named as moved"), Seed),
			Report.Relocated.Contains(NotDueId));
	}

	AddInfo(FString::Printf(
		TEXT("%d seeds: the Quest dungeon on the ruin moved by its timer in %d and stayed in %d"),
		Seeds, Moves, Stays));

	TestTrue(TEXT("a Quest dungeon on a fallen city moved by its timer in some seed"),
			 Moves > 0);

	return true;
}

/**
 * A Quest dungeon a fall moved can take its own timer's move later the same
 * day. Ruled by the coordinating session on 2026-10-21: both moves stand.
 *
 * THE ORDER IS THE CLOCK'S. Its timers run out in the order the dungeons were
 * put on it, so the feller, put down first, fells the city before the Quest
 * dungeon's timer is reached, and that timer then runs out on the city the
 * fall moved it to: it hits that city, and may move on.
 *
 * TWENTY SEEDS, because the timer's move is a coin; the second move is
 * asserted to happen in some seed and never to be other than adjacent.
 *
 * THE CONTROL is a second Quest dungeon on the same city whose timer does not
 * run out: the fall moves it once and nothing moves it again.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunTwoMovesOneDayTest,
	"Cataclysm.EmpireRun.AQuestDungeonAFallMovedMayTakeItsOwnTimersMoveTheSameDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunTwoMovesOneDayTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 FellerId = 9801;
	const int32 BystanderId = 9802;
	const int32 DueId = 9803;
	const int32 NotDueId = 9804;
	constexpr int32 Seeds = 20;

	int32 TwoMoves = 0;
	int32 OneMove = 0;

	for (int32 Seed = 1; Seed <= Seeds; ++Seed)
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(Seed);

		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
					  CityId != INDEX_NONE))
		{
			return false;
		}

		PlaceAFellerAndABystander(*Run, CityId, FellerId, BystanderId);
		ResolveOnTheNextDay(*Run, FellerId);

		PlaceDungeon(*Run, DueId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId), 25.0f);
		ResolveOnTheNextDay(*Run, DueId);

		PlaceDungeon(*Run, NotDueId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(CityId), 25.0f);
		GiveDamageAndDaysLeft(*Run, NotDueId, 0.0f, 0.0f, 5.0f);

		const FCataclysmDayReport Report = Run->AdvanceDay();

		const int32 FellerAt = Report.Resolved.IndexOfByKey(FellerId);
		const int32 DueAt = Report.Resolved.IndexOfByKey(DueId);
		const int32 DueMove = Report.MovedByAFall.IndexOfByKey(DueId);
		const int32 NotDueMove = Report.MovedByAFall.IndexOfByKey(NotDueId);

		if (!TestTrue(FString::Printf(TEXT("set-up: seed %d: the Outpost fell"), Seed),
					  Report.Fallen.Contains(CityId))
			|| !TestTrue(FString::Printf(
					TEXT("set-up: seed %d: the feller's timer ran out before the Quest dungeon's"), Seed),
					FellerAt != INDEX_NONE && DueAt != INDEX_NONE && FellerAt < DueAt)
			|| !TestTrue(FString::Printf(
					TEXT("set-up: seed %d: the fall moved both Quest dungeons"), Seed),
					Report.MovedByAFallTo.IsValidIndex(DueMove)
						&& Report.MovedByAFallTo.IsValidIndex(NotDueMove)))
		{
			return false;
		}

		const int32 Refuge = Report.MovedByAFallTo[DueMove];

		// ITS TIMER RAN OUT ON THE CITY THE FALL MOVED IT TO, AND HIT IT.
		TestTrue(FString::Printf(
			TEXT("seed %d: the Quest dungeon's timer hit the city the fall moved it to"), Seed),
			Report.QuestHits.Contains(Refuge));

		const FCataclysmDungeon* Due = Run->FindDungeon(DueId);
		if (!TestNotNull(TEXT("the due Quest dungeon is on the map"), Due))
		{
			return false;
		}

		const int32 Times = TimesNamed(Report.Relocated, DueId);

		if (Times == 2)
		{
			++TwoMoves;
			TestNotEqual(FString::Printf(
				TEXT("seed %d: moved twice, it is no longer where the fall put it"), Seed),
				Due->CityId, Refuge);
			TestTrue(FString::Printf(
				TEXT("seed %d: and its second move was to a city adjacent to where the fall put it"), Seed),
				UCataclysmSurgeScheduler::AdjacentCities(*Run->Map->Find(Refuge))
					.Contains(Due->CityId));
		}
		else
		{
			++OneMove;
			TestEqual(FString::Printf(
				TEXT("seed %d: moved once or twice, and here once"), Seed), Times, 1);
			TestEqual(FString::Printf(
				TEXT("seed %d: moved once, it is where the fall put it"), Seed),
				Due->CityId, Refuge);
		}

		// THE CONTROL: MOVED BY THE FALL, AND NOTHING MORE.
		const FCataclysmDungeon* NotDue = Run->FindDungeon(NotDueId);
		TestEqual(FString::Printf(
			TEXT("CONTROL: seed %d: the Quest dungeon whose timer did not run out moved once"), Seed),
			TimesNamed(Report.Relocated, NotDueId), 1);
		if (TestNotNull(TEXT("CONTROL: it is on the map"), NotDue))
		{
			TestEqual(FString::Printf(
				TEXT("CONTROL: seed %d: and is where the fall put it"), Seed),
				NotDue->CityId, Report.MovedByAFallTo[NotDueMove]);
		}
	}

	AddInfo(FString::Printf(
		TEXT("%d seeds: the Quest dungeon a fall moved took its timer's move as well in %d and did not in %d"),
		Seeds, TwoMoves, OneMove));

	TestTrue(TEXT("a Quest dungeon moved twice in one day, by a fall and by its own timer, in some seed"),
			 TwoMoves > 0);

	return true;
}

/**
 * The Quest dungeon the player is walking moves when its city falls, the
 * walk goes on, and reaching its bottom still clears it. Ruled by the
 * coordinating session on 2026-10-21.
 *
 * WHAT THE GAME MODE READS IS WHAT THIS ASKS. `ACataclysmDungeonGameMode`
 * finds the walked dungeon by its number through `FindDungeon` and clears it
 * through `ClearDungeon`, and the clock's `CurrentDungeonId` is what stops its
 * timer while it is walked. The dungeon's number and those three are all this
 * module holds, so they are asked here, headless.
 *
 * THE CONTROL is the recorded difference from the model, issue #2399: an
 * ordinary dungeon being walked on the same city is still absorbed, the clock
 * forgets it, and its clear counts for nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunWalkedQuestMovesTest,
	"Cataclysm.EmpireRun.AWalkedQuestDungeonWhoseCityFallsMovesAndItsClearStillCounts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunWalkedQuestMovesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 FellerId = 9821;
	const int32 BystanderId = 9822;
	const int32 WalkedId = 9823;

	UCataclysmEmpireRun* Walked = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Walked);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"),
				  CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Run : { Walked, Control })
	{
		PlaceAFellerAndABystander(*Run, CityId, FellerId, BystanderId);
		ResolveOnTheNextDay(*Run, FellerId);
	}

	// THE PLAYER IS INSIDE THE QUEST DUNGEON IN `Walked`, AND INSIDE THE
	// ORDINARY BYSTANDER IN `Control`.
	PlaceDungeon(*Walked, WalkedId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::None, *Walked->Map->Find(CityId), 25.0f);
	Walked->Clock->EnterDungeon(WalkedId);
	Control->Clock->EnterDungeon(BystanderId);

	const FCataclysmDayReport Report = Walked->AdvanceDay();
	const FCataclysmDayReport ControlReport = Control->AdvanceDay();

	if (!TestTrue(TEXT("set-up: the Outpost fell"), Report.Fallen.Contains(CityId))
		|| !TestTrue(TEXT("set-up: and in the control"), ControlReport.Fallen.Contains(CityId)))
	{
		return false;
	}

	// IT MOVED.
	TestTrue(TEXT("the fall moved the walked Quest dungeon"),
			 Report.MovedByAFall.Contains(WalkedId));
	const FCataclysmDungeon* Dungeon = Walked->FindDungeon(WalkedId);
	if (TestNotNull(TEXT("the run still has the walked Quest dungeon, so the game mode still finds it by its number"),
					Dungeon))
	{
		TestNotEqual(TEXT("and it is no longer on the city that fell"),
					 Dungeon->CityId, CityId);
	}

	// AND THE WALK GOES ON.
	TestEqual(TEXT("the clock still has the player inside it"),
			  Walked->Clock->CurrentDungeonId, WalkedId);
	TestNotNull(TEXT("and its timer is still on the clock"),
				Walked->Clock->FindTimer(WalkedId));

	// REACHING ITS BOTTOM CLEARS IT, AND IT COUNTS.
	const int32 ObjectivesBefore = Walked->QuestObjectives;
	TestTrue(TEXT("clearing it succeeds"), Walked->ClearDungeon(WalkedId));
	TestEqual(TEXT("and earns one quest objective"),
			  Walked->QuestObjectives, ObjectivesBefore + 1);
	TestEqual(TEXT("and the player has left it"),
			  Walked->Clock->CurrentDungeonId, static_cast<int32>(INDEX_NONE));

	// THE CONTROL: AN ORDINARY WALKED DUNGEON IS STILL TAKEN WITH ITS CITY.
	TestTrue(TEXT("CONTROL: the walked ordinary dungeon is absorbed"),
			 ControlReport.Absorbed.Contains(BystanderId));
	TestNull(TEXT("CONTROL: the run no longer has it"),
			 Control->FindDungeon(BystanderId));
	TestEqual(TEXT("CONTROL: the clock no longer has the player inside anything"),
			  Control->Clock->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("CONTROL: and reaching its bottom clears nothing"),
			  Control->ClearDungeon(BystanderId));
	TestEqual(TEXT("CONTROL: so nothing is counted as cleared"),
			  Control->DungeonsCleared, 0);

	return true;
}

// ---------------------------------------------------------------------------
// An ordinary Void dungeon adds Void stacks instead of damage -- 2026-10-22
// ---------------------------------------------------------------------------
//
// The owner, 2026-10-16, verbatim: "All void dungeons when they resolve add 1-3
// void stacks to a city instead of doing damage to the city or population and
// at 10 stacks the city is erased." Ruled by the coordinating session the same
// day: the stacks go by the third of the row's depth, a Void Siege's daily bite
// stays damage, and a city that falls with fewer than ten can be retaken.
//
// EVERY TEST BELOW STARTS FROM `MakeEmptyRun` AND STOPS BY DAY 2. Since issue
// #2865 a day that ends with no ordinary dungeon standing brings a wave of 30 at
// its end, after the day's hits and stacks, which nothing these tests read is
// changed by. AN ERASURE IS A FALL, and since the owner's ruling of 2026-11-24
// every fall brings a wave at the moment it falls; the erasure test counts
// that wave in the map's dungeons and holds the board as well
// (`HoldTheBoard`). Swept on 2026-11-24. Each has a control: the same dungeon
// sent by nobody.

namespace CataclysmEmpireRunTest
{
	/**
	 * Names who sent a dungeon `PlaceDungeon` put down and, when `Floors` is
	 * more than nought, how deep it is, with no floors added by an upgrade.
	 */
	void SendFrom(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmType Sender,
				  int32 Floors)
	{
		for (FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.DungeonId == DungeonId)
			{
				Standing.Cataclysm = Sender;
				if (Floors > 0)
				{
					Standing.Floors = Floors;
					Standing.UpgradeFloors = 0;
				}
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunVoidAddsStacksTest,
	"Cataclysm.EmpireRun.AnOrdinaryVoidDungeonAddsItsStacksInsteadOfDamageAndStillLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunVoidAddsStacksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 VoidId = 9901;

	// TWO RUNS FROM ONE SEED, THE SAME DUNGEON ON THE SAME OUTPOST, IN THE MIDDLE
	// THIRD OF THE OUTPOST ROW'S DEPTH, ITS TIMER ONE DAY FROM RUNNING OUT. In
	// `Run` the Void sent it; in `Control` nobody did. THE DEPTH IS READ FROM
	// `SpecFor` AND NOT WRITTEN: least plus half the span, which is 4 of 3 to 5
	// (3 x 1 / 2 is 1). It was the literal
	// 11 until issue #2749 (B9) moved the row and left 11 above it, adding 3;
	// ruled by the coordinating session on 2026-11-19 so the next range does
	// not break it the same way.
	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const int32 MiddleThirdFloors =
		OutpostRow.LeastFloors + (OutpostRow.MostFloors - OutpostRow.LeastFloors) / 2;
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Each : { Run, Control })
	{
		PlaceDungeon(*Each, VoidId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Each->Map->Find(CityId), 30.0f);
		GiveDamageAndDaysLeft(*Each, VoidId, 100.0f, 40.0f, 1.0f);
	}

	SendFrom(*Run, VoidId, ECataclysmType::Void, MiddleThirdFloors);
	SendFrom(*Control, VoidId, ECataclysmType::None, MiddleThirdFloors);

	const FCataclysmDungeon* Placed = Run->FindDungeon(VoidId);
	const FCataclysmDungeon* ControlPlaced = Control->FindDungeon(VoidId);
	const FCataclysmCity* City = Run->Map->Find(CityId);
	const FCataclysmCity* ControlCity = Control->Map->Find(CityId);
	if (!TestNotNull(TEXT("set-up: the Void dungeon is on the map"), Placed)
		|| !TestNotNull(TEXT("set-up: and the control's"), ControlPlaced)
		|| !TestNotNull(TEXT("set-up: and the city"), City)
		|| !TestNotNull(TEXT("set-up: and the control's city"), ControlCity)
		|| !TestEqual(FString::Printf(TEXT("set-up: a %d floor Outpost dungeon, the middle third of %d to %d, adds 2"),
								  MiddleThirdFloors, OutpostRow.LeastFloors, OutpostRow.MostFloors),
					  Placed->VoidStacksItAdds(), 2))
	{
		return false;
	}

	const float DefenceBefore = City->Defence;
	const float PopulationBefore = City->Population;
	const float ControlDefenceBefore = ControlCity->Defence;
	const float ControlHit = ControlPlaced->DefenceDamage * ControlPlaced->BiteScale();

	const FCataclysmDayReport Report = Run->AdvanceDay();
	const FCataclysmDayReport ControlReport = Control->AdvanceDay();

	TestTrue(TEXT("the Void dungeon's timer ran out"), Report.Resolved.Contains(VoidId));

	// STACKS, AND NOTHING ELSE.
	TestEqual(TEXT("its city carries the 2 stacks it adds"), City->VoidStacks, 2);
	TestTrue(TEXT("and lost no defence"), City->Defence == DefenceBefore);
	TestTrue(TEXT("and no people"), City->Population == PopulationBefore);
	TestFalse(TEXT("and stands"), City->bFallen);

	// AND OTHERWISE EXACTLY AN ORDINARY DUNGEON THAT HIT.
	TestEqual(TEXT("it counts as one ordinary dungeon hitting a city"),
			  Run->DungeonsDetonated, 1);
	TestNull(TEXT("it is off the map"), Run->FindDungeon(VoidId));
	TestNull(TEXT("and off the clock"), Run->Clock->FindTimer(VoidId));
	TestEqual(TEXT("the report names one city as hit by a dungeon that left"),
			  Report.HitAndLeft.Num(), 1);
	TestTrue(TEXT("and it is this city"), Report.HitAndLeft.Contains(CityId));
	TestEqual(TEXT("no city fell"), Report.Fallen.Num(), 0);
	TestEqual(TEXT("and the run keeps day 2 as the last hit"), Run->LastHitDay, 2);

	// THE CONTROL: THE SAME DUNGEON SENT BY NOBODY TAKES ITS POINTS.
	TestEqual(TEXT("CONTROL: the city carries no stacks"), ControlCity->VoidStacks, 0);
	TestEqual(TEXT("CONTROL: and lost one hit's defence"),
			  ControlDefenceBefore - ControlCity->Defence, ControlHit, 0.01f);
	TestTrue(TEXT("CONTROL: which is a real amount"), ControlHit > 1.0f);
	TestEqual(TEXT("CONTROL: it counts as one hit too"), Control->DungeonsDetonated, 1);
	TestTrue(TEXT("CONTROL: and left"), ControlReport.HitAndLeft.Contains(CityId));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunVoidThirdsTest,
	"Cataclysm.EmpireRun.AShallowAMiddleAndADeepVoidDungeonAddOneTwoAndThreeStacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunVoidThirdsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	const TArray<int32> Outposts = StandingOutposts(*Run, 3);
	const FCataclysmDungeonSpec Row = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);

	if (!TestEqual(TEXT("set-up: the map has three Outposts standing"), Outposts.Num(), 3)
		|| !TestEqual(TEXT("set-up: an ordinary Outpost dungeon is 3 floors at least"), Row.LeastFloors, 3)
		|| !TestEqual(TEXT("set-up: and 5 at most"), Row.MostFloors, 5))
	{
		return false;
	}

	// THE SHALLOWEST, ONE IN THE MIDDLE THIRD, AND THE DEEPEST, of the Outpost row of 3 to 5. 4 floors is in the
	// middle third: 3 x 1 / 2 is 1.
	const int32 Floors[] = { 3, 4, 5 };
	const int32 Expected[] = { 1, 2, 3 };

	for (int32 Index = 0; Index < 3; ++Index)
	{
		const int32 DungeonId = 9911 + Index;
		PlaceDungeon(*Run, DungeonId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, *Run->Map->Find(Outposts[Index]), 30.0f);
		GiveDamageAndDaysLeft(*Run, DungeonId, 100.0f, 40.0f, 1.0f);
		SendFrom(*Run, DungeonId, ECataclysmType::Void, Floors[Index]);
	}

	const FCataclysmDayReport Report = Run->AdvanceDay();

	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FCataclysmCity* City = Run->Map->Find(Outposts[Index]);
		if (!TestNotNull(TEXT("the city is on the map"), City))
		{
			return false;
		}

		TestEqual(FString::Printf(TEXT("a %d floor Void dungeon added %d"), Floors[Index],
								  Expected[Index]),
				  City->VoidStacks, Expected[Index]);
		TestTrue(FString::Printf(TEXT("and the city it hit, %d, stands at full defence"),
								 Outposts[Index]),
				 !City->bFallen && City->Defence == City->MaxDefence);
	}

	TestEqual(TEXT("all three count as hits"), Run->DungeonsDetonated, 3);
	TestEqual(TEXT("and all three left"), Report.HitAndLeft.Num(), 3);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunVoidErasesTest,
	"Cataclysm.EmpireRun.AVoidDungeonThatBringsItsCityToTenStacksErasesItAndTheFallAbsorbsTheRest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunVoidErasesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 VoidId = 9921;
	const int32 BystanderId = 9922;

	// TWO RUNS FROM ONE SEED. The same Outpost carries a 15 floor Void dungeon,
	// which adds 3, and an ordinary one beside it that never resolves. In
	// `Erased` the city already carries 7, so the hit brings it to exactly ten;
	// in `Stood`, the control, it carries 6 and reaches nine.
	UCataclysmEmpireRun* Erased = MakeEmptyRun(1);
	UCataclysmEmpireRun* Stood = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Erased);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Stood), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Each : { Erased, Stood })
	{
		const FCataclysmCity& Host = *Each->Map->Find(CityId);
		PlaceDungeon(*Each, VoidId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, Host, EmptyBoardNeverDays);
		GiveDamageAndDaysLeft(*Each, VoidId, 100.0f, 40.0f, 1.0f);
		SendFrom(*Each, VoidId, ECataclysmType::Void, 15);

		PlaceDungeon(*Each, BystanderId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::None, Host, EmptyBoardNeverDays);
		GiveDamageAndDaysLeft(*Each, BystanderId, 100.0f, 40.0f, EmptyBoardNeverDays);
		// THE BOARD HELD: the erasure absorbs both dungeons and leaves no Dungeon City. The erasure is a fall, so it
		// brings its own wave (the owner's ruling of 2026-11-24), which holds the board too; the dungeon on the
		// Pillar keeps an empty-board wave out even if that wave were all Quest dungeons.
		HoldTheBoard(*Each, 9923);
	}

	Erased->Map->FindMutable(CityId)->VoidStacks = 7;
	Stood->Map->FindMutable(CityId)->VoidStacks = 6;

	const FCataclysmDayReport Report = Erased->AdvanceDay();
	const FCataclysmDayReport StoodReport = Stood->AdvanceDay();

	const FCataclysmCity* City = Erased->Map->Find(CityId);
	const FCataclysmCity* StoodCity = Stood->Map->Find(CityId);
	if (!TestNotNull(TEXT("the city is still on the map"), City)
		|| !TestNotNull(TEXT("and the control's"), StoodCity))
	{
		return false;
	}

	// TEN STACKS: FALLEN AND ERASED.
	TestTrue(TEXT("the city fell"), Report.Fallen.Contains(CityId));
	TestEqual(TEXT("carrying ten stacks"), City->VoidStacks, 10);
	TestTrue(TEXT("and it is erased"), City->bErased);
	TestFalse(TEXT("so it cannot be retaken"), Erased->Map->Retake(CityId));

	// THE FALL ABSORBED BOTH DUNGEONS, the Void one that felled it included, and
	// left no Dungeon City on a city there is nothing left of.
	TestTrue(TEXT("the Void dungeon that erased it is named as absorbed"),
			 Report.Absorbed.Contains(VoidId));
	TestTrue(TEXT("and so is the ordinary one beside it"),
			 Report.Absorbed.Contains(BystanderId));
	TestNull(TEXT("the Void dungeon is off the map"), Erased->FindDungeon(VoidId));
	TestNull(TEXT("and so is the one beside it"), Erased->FindDungeon(BystanderId));
	TestEqual(TEXT("the report names no city as hit by a dungeon that left"),
			  Report.HitAndLeft.Num(), 0);
	TestEqual(TEXT("its hit is still counted as one ordinary dungeon hitting a city"),
			  Erased->DungeonsDetonated, 1);
	TestNull(TEXT("no Dungeon City stands on an erased city"), DungeonCityOn(*Erased, CityId));
	TestEqual(TEXT("so nothing is left on the erased city"), Erased->DungeonsOn(CityId).Num(), 0);
	// AND THE ERASURE IS A FALL, SO IT BRINGS ITS WAVE: since the owner's ruling of 2026-11-24 on issue #2865 every
	// fall through `CityFell` fires one, of 12. None of it lands on the erased city (asserted above), and no empty-board
	// wave follows it.
	TestTrue(TEXT("the erasure brought a wave, as every fall does"), Report.bSurged);
	TestEqual(TEXT("of twelve"), Report.SurgeDungeons, 12);
	TestFalse(TEXT("and no empty-board wave followed it"), Report.bSurgedOnEmptyBoard);
	TestEqual(TEXT("so the map holds the dungeon holding the board on the Pillar and that wave"),
			  Erased->DungeonCount(), 1 + Report.SurgeDungeons);

	// THE CONTROL: NINE STACKS, AND THE CITY STANDS.
	TestEqual(TEXT("CONTROL: no city fell"), StoodReport.Fallen.Num(), 0);
	TestEqual(TEXT("CONTROL: the city carries nine"), StoodCity->VoidStacks, 9);
	TestFalse(TEXT("CONTROL: and is not erased"), StoodCity->bErased);
	TestTrue(TEXT("CONTROL: the Void dungeon hit and left"),
			 StoodReport.HitAndLeft.Contains(CityId));
	TestNotNull(TEXT("CONTROL: the dungeon beside it still stands"),
				Stood->FindDungeon(BystanderId));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunVoidSiegeBitesTest,
	"Cataclysm.EmpireRun.AVoidSiegesDailyBiteStillTakesDefenceAndAddsNoStacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunVoidSiegeBitesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 SiegeId = 9931;

	// TWO RUNS FROM ONE SEED, A SIEGE ON THE SAME OUTPOST WHOSE TIMER CANNOT RUN
	// OUT. In `Run` the Void sent it; in `Control` nobody did. Ruled by the
	// coordinating session on 2026-10-16: a Void Siege's daily bite stays damage.
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Each : { Run, Control })
	{
		PlaceDungeon(*Each, SiegeId, ECataclysmDungeonType::Basic,
					 ECataclysmDungeonSubType::Siege, *Each->Map->Find(CityId),
					 EmptyBoardNeverDays);
		GiveDamageAndDaysLeft(*Each, SiegeId, 100.0f, 40.0f, EmptyBoardNeverDays);
	}

	SendFrom(*Run, SiegeId, ECataclysmType::Void, 0);

	const FCataclysmCity* City = Run->Map->Find(CityId);
	const FCataclysmCity* ControlCity = Control->Map->Find(CityId);
	if (!TestNotNull(TEXT("set-up: the city is on the map"), City)
		|| !TestNotNull(TEXT("set-up: and the control's"), ControlCity))
	{
		return false;
	}

	const float DefenceBefore = City->Defence;
	const float PopulationBefore = City->Population;
	const float ControlDefenceBefore = ControlCity->Defence;
	const float ControlPopulationBefore = ControlCity->Population;

	const FCataclysmDayReport Report = Run->AdvanceDay();
	Control->AdvanceDay();

	TestEqual(TEXT("set-up: no timer ran out"), Report.Resolved.Num(), 0);
	TestTrue(TEXT("the Void Siege bit its city"), Report.Besieged.Contains(CityId));
	TestTrue(TEXT("taking defence"), City->Defence < DefenceBefore);
	TestEqual(TEXT("and adding no stacks"), City->VoidStacks, 0);

	// THE CONTROL: EXACTLY WHAT A SIEGE NOBODY SENT TAKES.
	TestEqual(TEXT("CONTROL: the same defence a Siege nobody sent takes"),
			  DefenceBefore - City->Defence, ControlDefenceBefore - ControlCity->Defence,
			  0.0001f);
	TestEqual(TEXT("CONTROL: and the same people"),
			  PopulationBefore - City->Population,
			  ControlPopulationBefore - ControlCity->Population, 0.0001f);

	return true;
}

// ---------------------------------------------------------------------------
// The Hollow: four floors, and its hits add stacks -- 2026-10-22, 2026-12-23
// ---------------------------------------------------------------------------
//
// The owner, 2026-10-16, on the Void's Quest dungeons, verbatim: "So, maybe
// Hollow works, but we shouldn't just flat out erase a city if they player
// can't get to it in time." Its hits add 1, then 2, then 3 stacks and no damage,
// never erasing a city below eight. Until 2026-12-23 it had 20 to 50 floors and
// lost one a day; a run saved then is given four floors on loading.
//
// EVERY TEST BELOW STARTS FROM `MakeEmptyRun` AND STOPS WELL BEFORE DAY 26. Since
// issue #2865 a day that ends with only Quest dungeons standing brings a wave of
// 30 at its end, and a Hollow's erasing hit, which is a fall, brings a wave of 12
// at the moment it falls (the owner's ruling of 2026-11-24). Either wave lands
// after the hit and the Hollow's move, no timer of it runs out before day 15,
// and no Siege of it can fell a city in these days, so nothing these tests read
// is changed by it. The one whose watched city a Siege could reach holds the
// board instead (`HoldTheBoard`). Swept on 2026-11-24. Each has a control.

namespace CataclysmEmpireRunTest
{
	/** The run's own copy of a dungeon, for a test to arrange, or null. */
	FCataclysmDungeon* Arrange(UCataclysmEmpireRun& Run, int32 DungeonId)
	{
		return Run.Dungeons.FindByPredicate(
			[DungeonId](const FCataclysmDungeon& Standing)
			{
				return Standing.DungeonId == DungeonId;
			});
	}

	/**
	 * Puts a Hollow on a city: a Quest dungeon the Void sent, of four floors,
	 * whose timer has run out `HitsBefore` times. The clock's copy of its floors
	 * is set to match.
	 */
	void PlaceHollow(UCataclysmEmpireRun& Run, int32 DungeonId,
					 const FCataclysmCity& City, float ResolveDays,
					 int32 HitsBefore)
	{
		constexpr int32 Floors = UCataclysmSurgeScheduler::HollowFloors;
		PlaceDungeon(Run, DungeonId, ECataclysmDungeonType::Quest,
					 ECataclysmDungeonSubType::Hollow, City, ResolveDays);

		if (FCataclysmDungeon* Hollow = Arrange(Run, DungeonId))
		{
			Hollow->Cataclysm = ECataclysmType::Void;
			Hollow->Floors = Floors;
			Hollow->UpgradeFloors = 0;
			Hollow->WalkDays = Floors * UCataclysmDayClock::DaysPerFloor;
		}

		Run.Clock->SetFloors(DungeonId, Floors);
		if (FCataclysmDungeonTimer* Timer = Run.Clock->Timers.FindByPredicate(
				[DungeonId](const FCataclysmDungeonTimer& One) { return One.DungeonId == DungeonId; }))
		{
			Timer->TimesResolved = HitsBefore;
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHollowKeepsItsFloorsTest,
	"Cataclysm.EmpireRun.AHollowKeepsItsFourFloorsAndItsHitsAddOneThenTwoThenThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Hollow nobody walks, over three hits on one city: its floors and its walk never change, and the city gains 1, then 2,
 * then 3 Void stacks. CONTROL: a Horde beside it, hit for hit, adds none.
 */
bool FCataclysmEmpireRunHollowKeepsItsFloorsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 HollowId = 9951;
	const int32 HordeId = 9952;
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"), Outposts.Num(), 2))
	{
		return false;
	}
	PlaceHollow(*Run, HollowId, *Run->Map->Find(Outposts[0]), 60.0f, 0);
	PlaceDungeon(*Run, HordeId, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Horde,
				 *Run->Map->Find(Outposts[1]), 60.0f);
	SendFrom(*Run, HordeId, ECataclysmType::Death, 20);

	const int32 Carried[] = { 1, 3, 6 };
	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		// EACH BACK ON ITS CITY: after a hit a Quest dungeon goes on to a neighbour half of the time (`QuestMoveChance`).
		FCataclysmDungeon* TheHollow = Arrange(*Run, HollowId);
		FCataclysmDungeon* TheHorde = Arrange(*Run, HordeId);
		if (!TestTrue(TEXT("set-up: both dungeons stand"), TheHollow && TheHorde))
		{
			return false;
		}
		TheHollow->CityId = Outposts[0];
		TheHorde->CityId = Outposts[1];
		ResolveOnTheNextDay(*Run, HollowId);
		ResolveOnTheNextDay(*Run, HordeId);
		const FCataclysmDayReport Report = Run->AdvanceDay();
		const FCataclysmDungeon* Hollow = Run->FindDungeon(HollowId);
		if (!TestTrue(TEXT("both timers ran out"),
					  Report.Resolved.Contains(HollowId) && Report.Resolved.Contains(HordeId))
			|| !TestNotNull(TEXT("the Hollow is on the map"), Hollow))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("**after hit %d the city carries %d**"), Hit + 1, Carried[Hit]),
				  Run->Map->Find(Outposts[0])->VoidStacks, Carried[Hit]);
		TestEqual(TEXT("CONTROL: and the Horde's none"), Run->Map->Find(Outposts[1])->VoidStacks, 0);
		TestEqual(TEXT("it still has four floors"), Hollow->Floors, 4);
		TestEqual(TEXT("and its walk of four days"), Hollow->WalkDays, 4.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunOldHollowsTest,
	"Cataclysm.EmpireRun.AHollowOfAnOldRunIsGivenFourFloorsAndTheWalkGoesOnAtTheMatchingOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `GiveOldHollowsFourFloors`, worked out by hand. Floor 11 of 20: ten done, so it goes on at floor 3 of four. One
 * nobody is in, with 3 days left of 60: it keeps its 3 and refills to 16. CONTROLS: a Hollow made today, and a Horde
 * carrying the old field, are as they were; asked again, nothing changes.
 */
bool FCataclysmEmpireRunOldHollowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 WalkedId = 9955;
	const int32 WaitingId = 9956;
	const int32 NewId = 9957;
	const int32 HordeId = 9958;
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"), Outposts.Num(), 2))
	{
		return false;
	}
	auto Timer = [Run](int32 Id)
	{
		return Run->Clock->Timers.FindByPredicate([Id](const FCataclysmDungeonTimer& One) { return One.DungeonId == Id; });
	};
	for (const int32 Id : { WalkedId, WaitingId, NewId })
	{
		PlaceHollow(*Run, Id, *Run->Map->Find(Outposts[0]), 60.0f, 2);
		if (Id != NewId)
		{
			FCataclysmDungeon* Old = Arrange(*Run, Id);
			Old->HollowFrom = 26;
			Old->Floors = 20;
			Old->UpgradeFloors = 3;
			Old->WalkDays = 20.0f;
			Run->Clock->SetFloors(Id, 20);
		}
	}
	Timer(WaitingId)->DaysUntilResolve = 3.0f;
	PlaceDungeon(*Run, HordeId, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Horde,
				 *Run->Map->Find(Outposts[1]), 60.0f);
	SendFrom(*Run, HordeId, ECataclysmType::Death, 20);
	Arrange(*Run, HordeId)->HollowFrom = 20;
	Run->Clock->EnterDungeon(WalkedId);
	Run->OwedDays = 10;

	const TArray<int32> Changed = Run->GiveOldHollowsFourFloors();
	TestTrue(TEXT("the two old ones are changed and no other"),
			 Changed.Num() == 2 && Changed.Contains(WalkedId) && Changed.Contains(WaitingId));

	for (const int32 Id : { WalkedId, WaitingId })
	{
		const FCataclysmDungeon& Now = *Run->FindDungeon(Id);
		TestEqual(TEXT("**four floors**"), Now.Floors, 4);
		TestEqual(TEXT("none added by an upgrade"), Now.UpgradeFloors, 0);
		TestEqual(TEXT("and no old depth"), Now.HollowFrom, 0);
		TestEqual(TEXT("a walk of four days"), Now.WalkDays, 4.0f, 0.001f);
		TestEqual(TEXT("the timer of four floors"), Now.ResolveDays, 16.0f, 0.001f);
		TestEqual(TEXT("on the clock as well"), Timer(Id)->ResolveDays, 16.0f, 0.001f);
		TestEqual(TEXT("with four floors there"), Timer(Id)->Floors, 4);
		TestEqual(TEXT("and the two hits it has made"), Timer(Id)->TimesResolved, 2);
	}
	TestEqual(TEXT("the walked one had 60 days left and has 16"), Timer(WalkedId)->DaysUntilResolve, 16.0f, 0.001f);
	TestEqual(TEXT("**the other had 3 and keeps them**"), Timer(WaitingId)->DaysUntilResolve, 3.0f, 0.001f);
	TestEqual(TEXT("**ten of twenty floors done goes on at floor 3 of four**"),
			  UCataclysmEmpireRun::FloorOfAnOldHollow(11, 20), 3);
	TestEqual(TEXT("the first floor is the first"), UCataclysmEmpireRun::FloorOfAnOldHollow(1, 50), 1);
	TestEqual(TEXT("the last floor is the last"), UCataclysmEmpireRun::FloorOfAnOldHollow(20, 20), 4);
	TestEqual(TEXT("**and none is past the last**"), UCataclysmEmpireRun::FloorOfAnOldHollow(5, 1), 4);
	TestEqual(TEXT("the days the walk owes are untouched"), Run->OwedDays, 10);

	TestEqual(TEXT("CONTROL: a Hollow made today keeps its timer"), Timer(NewId)->ResolveDays, 60.0f, 0.001f);
	TestEqual(TEXT("CONTROL: a Horde carrying the field keeps its floors"), Run->FindDungeon(HordeId)->Floors, 20);
	TestEqual(TEXT("asked again it changes nothing"), Run->GiveOldHollowsFourFloors().Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunOldSiegesTest,
	"Cataclysm.EmpireRun.AQuestDungeonOfWarOfAnOldRunIsGivenTheSiegesEightFloors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `GiveOldSiegesEightFloors`: one of 30 floors with 60 days left becomes the siege, and one with 3 days left keeps them. CONTROLS: a
 * siege made today and Death's are as they were; asked again, nothing changes. 2027-01-01.
 */
bool FCataclysmEmpireRunOldSiegesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	constexpr int32 WalkedId = 9965;
	constexpr int32 WaitingId = 9966;
	constexpr int32 NewId = 9967;
	constexpr int32 DeathsId = 9968;
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
	{
		return false;
	}
	auto Timer = [Run](int32 Id)
	{
		return Run->Clock->Timers.FindByPredicate([Id](const FCataclysmDungeonTimer& One) { return One.DungeonId == Id; });
	};
	for (const int32 Id : {WalkedId, WaitingId, NewId, DeathsId})
	{
		PlaceDungeon(*Run, Id, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Siege, *Run->Map->Find(CityId), 60.0f);
		SendFrom(*Run, Id, Id == DeathsId ? ECataclysmType::Death : ECataclysmType::War, 30);
		Arrange(*Run, Id)->WalkDays = 30.0f;
	}
	Arrange(*Run, WalkedId)->UpgradeFloors = 3;
	Arrange(*Run, NewId)->Place = ECataclysmDungeonPlace::WarField;
	Timer(WaitingId)->DaysUntilResolve = 3.0f;
	Run->Clock->EnterDungeon(WalkedId);
	Run->OwedDays = 10;

	const TArray<int32> Changed = Run->GiveOldSiegesEightFloors();
	TestTrue(TEXT("the two old ones are changed and no other"),
			 Changed.Num() == 2 && Changed.Contains(WalkedId) && Changed.Contains(WaitingId));
	const float Longest = UCataclysmDayClock::WholeDays(UCataclysmDayClock::ResolveDaysFor(8));
	for (const int32 Id : {WalkedId, WaitingId})
	{
		const FCataclysmDungeon& Now = *Run->FindDungeon(Id);
		TestEqual(TEXT("**eight floors**"), Now.Floors, 8);
		TestEqual(TEXT("none added by an upgrade"), Now.UpgradeFloors, 0);
		TestTrue(TEXT("on the battlefield"), Now.Place == ECataclysmDungeonPlace::WarField);
		TestEqual(TEXT("a walk of eight days"), Now.WalkDays, 8.0f, 0.001f);
		TestEqual(TEXT("the timer of eight floors"), Now.ResolveDays, Longest, 0.001f);
		TestEqual(TEXT("on the clock as well"), Timer(Id)->ResolveDays, Longest, 0.001f);
		TestEqual(TEXT("with eight floors there"), Timer(Id)->Floors, 8);
	}
	TestTrue(TEXT("set-up: that timer is shorter than 60 days"), Longest < 60.0f);
	TestEqual(TEXT("the walked one had 60 days left and has those of eight floors"), Timer(WalkedId)->DaysUntilResolve, Longest, 0.001f);
	TestEqual(TEXT("**the other had 3 and keeps them**"), Timer(WaitingId)->DaysUntilResolve, 3.0f, 0.001f);
	TestEqual(TEXT("**floor 6 of 30 goes on at floor 2**"), UCataclysmEmpireRun::FloorOfAnOldSiege(6, 30), 2);
	TestEqual(TEXT("the first floor is the first"), UCataclysmEmpireRun::FloorOfAnOldSiege(1, 50), 1);
	TestEqual(TEXT("ten of twenty done is floor 5"), UCataclysmEmpireRun::FloorOfAnOldSiege(11, 20), 5);
	TestEqual(TEXT("**the last floor is the last of the weapons, never the commander's**"), UCataclysmEmpireRun::FloorOfAnOldSiege(30, 30), 7);
	TestEqual(TEXT("and none is past it"), UCataclysmEmpireRun::FloorOfAnOldSiege(5, 1), 7);
	TestEqual(TEXT("the days the walk owes are untouched"), Run->OwedDays, 10);

	TestEqual(TEXT("CONTROL: a siege made today keeps its timer"), Timer(NewId)->ResolveDays, 60.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and Death's its floors"), Run->FindDungeon(DeathsId)->Floors, 30);
	TestEqual(TEXT("asked again it changes nothing"), Run->GiveOldSiegesEightFloors().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHollowHitTest,
	"Cataclysm.EmpireRun.AHollowsTimerAddsItsStacksTakesNoDefenceOrPeopleAndRefreshes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunHollowHitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9961;

	// TWO RUNS FROM ONE SEED, A QUEST DUNGEON OF 10 FLOORS ON THE SAME OUTPOST
	// WITH ONE DAY LEFT. In `Run` it is a Hollow that has hit twice, so this
	// hit adds 3. In `Control` it is a Horde Death sent.
	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	PlaceHollow(*Run, QuestId, *Run->Map->Find(CityId), 25.0f, 2);
	ResolveOnTheNextDay(*Run, QuestId);

	PlaceDungeon(*Control, QuestId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::Horde, *Control->Map->Find(CityId), 25.0f);
	SendFrom(*Control, QuestId, ECataclysmType::Death, 10);
	ResolveOnTheNextDay(*Control, QuestId);

	const FCataclysmDungeon* Placed = Run->FindDungeon(QuestId);
	const FCataclysmCity* City = Run->Map->Find(CityId);
	const FCataclysmCity* ControlCity = Control->Map->Find(CityId);
	if (!TestNotNull(TEXT("set-up: the Hollow is on the map"), Placed)
		|| !TestNotNull(TEXT("set-up: and the city"), City)
		|| !TestNotNull(TEXT("set-up: and the control's city"), ControlCity)
		|| !TestEqual(TEXT("set-up: a Hollow's third hit adds 3"),
					  Placed->HollowStacksOnto(0, 3), 3))
	{
		return false;
	}

	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);

	const float DefenceBefore = City->Defence;
	const float PopulationBefore = City->Population;
	const float ControlDefenceBefore = ControlCity->Defence;

	const FCataclysmDayReport Report = Run->AdvanceDay();
	const FCataclysmDayReport ControlReport = Control->AdvanceDay();

	TestTrue(TEXT("the Hollow's timer ran out"), Report.Resolved.Contains(QuestId));

	// STACKS, AND NOTHING ELSE.
	TestEqual(TEXT("its city carries the 3 stacks it adds"), City->VoidStacks, 3);
	TestTrue(TEXT("and lost no defence"), City->Defence == DefenceBefore);
	TestTrue(TEXT("and no people"), City->Population == PopulationBefore);
	TestFalse(TEXT("and stands"), City->bFallen);

	// AND OTHERWISE EXACTLY A QUEST HIT.
	TestEqual(TEXT("it is counted as one Quest hit"), Run->QuestHits, 1);
	TestTrue(TEXT("and the report names the city it hit"), Report.QuestHits.Contains(CityId));
	TestEqual(TEXT("and not as an ordinary dungeon hitting a city"), Run->DungeonsDetonated, 0);
	TestNotNull(TEXT("it is still on the map"), Run->FindDungeon(QuestId));
	TestEqual(TEXT("with its timer full again"),
			  Run->Clock->DaysUntilResolveFor(QuestId), 25.0f, 0.001f);
	TestEqual(TEXT("and the run keeps day 2 as the last hit"), Run->LastHitDay, 2);

	// THE CONTROL: A HORDE OF THE SAME DEPTH TAKES THE ORDINARY ROW.
	TestTrue(TEXT("CONTROL: the Horde's timer ran out"), ControlReport.Resolved.Contains(QuestId));
	TestEqual(TEXT("CONTROL: the city carries no stacks"), ControlCity->VoidStacks, 0);
	TestEqual(TEXT("CONTROL: and lost the ordinary row's defence"),
			  ControlDefenceBefore - ControlCity->Defence, OutpostRow.DefenceDamage, 0.01f);
	TestTrue(TEXT("CONTROL: which is a real amount"), OutpostRow.DefenceDamage > 1.0f);
	TestEqual(TEXT("CONTROL: it is counted as one Quest hit too"), Control->QuestHits, 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHollowCapTest,
	"Cataclysm.EmpireRun.AHollowsHitOnACityAtSevenStacksStopsItAtNine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunHollowCapTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9962;

	// TWO RUNS FROM ONE SEED, THE SAME HOLLOW AT ITS THIRD HIT, WHICH ADDS 3, ON
	// THE SAME OUTPOST. In `Held` the city carries 7, so 3 would erase it; in
	// `Control` it carries 5, and 3 bring it to 8 unheld.
	UCataclysmEmpireRun* Held = MakeEmptyRun(1);
	UCataclysmEmpireRun* Control = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Held);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE)
		|| !TestEqual(TEXT("set-up: and it is the same Outpost in the control"),
					  FirstStandingOutpost(*Control), CityId))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Each : { Held, Control })
	{
		PlaceHollow(*Each, QuestId, *Each->Map->Find(CityId), 25.0f, 2);
		ResolveOnTheNextDay(*Each, QuestId);
	}

	Held->Map->FindMutable(CityId)->VoidStacks = 7;
	Control->Map->FindMutable(CityId)->VoidStacks = 5;

	const FCataclysmDayReport Report = Held->AdvanceDay();
	const FCataclysmDayReport ControlReport = Control->AdvanceDay();

	const FCataclysmCity* City = Held->Map->Find(CityId);
	const FCataclysmCity* ControlCity = Control->Map->Find(CityId);
	if (!TestNotNull(TEXT("the city is on the map"), City)
		|| !TestNotNull(TEXT("and the control's"), ControlCity))
	{
		return false;
	}

	TestTrue(TEXT("the Hollow's timer ran out"), Report.Resolved.Contains(QuestId));
	TestEqual(TEXT("the city at 7 stops at 9"), City->VoidStacks, 9);
	TestFalse(TEXT("and stands"), City->bFallen);
	TestEqual(TEXT("no city fell"), Report.Fallen.Num(), 0);
	TestEqual(TEXT("the hit still counts"), Held->QuestHits, 1);

	TestEqual(TEXT("CONTROL: the city at 5 takes all 3 and reaches 8"), ControlCity->VoidStacks, 8);
	TestEqual(TEXT("CONTROL: and no city fell"), ControlReport.Fallen.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHollowErasesTest,
	"Cataclysm.EmpireRun.AHollowsHitThatTakesACityAtEightOrNineToTenErasesItAndTheHollowMoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunHollowErasesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9963;

	// THREE RUNS FROM ONE SEED, THE SAME HOLLOW AT ITS THIRD HIT, WHICH ADDS 3, ON
	// THE SAME OUTPOST. At 8 and at 9 the hit is not held and erases the city;
	// at 7, the control, it is held at 9 and the city stands.
	const int32 Before[] = { 8, 9, 7 };
	UCataclysmEmpireRun* Runs[] = { MakeEmptyRun(1), MakeEmptyRun(1), MakeEmptyRun(1) };

	const int32 CityId = FirstStandingOutpost(*Runs[0]);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
	{
		return false;
	}

	for (int32 Index = 0; Index < 3; ++Index)
	{
		UCataclysmEmpireRun& Each = *Runs[Index];
		if (!TestEqual(TEXT("set-up: the same Outpost in every run"),
					   FirstStandingOutpost(Each), CityId))
		{
			return false;
		}

		PlaceHollow(Each, QuestId, *Each.Map->Find(CityId), 25.0f, 2);
		ResolveOnTheNextDay(Each, QuestId);
		Each.Map->FindMutable(CityId)->VoidStacks = Before[Index];
	}

	for (int32 Index = 0; Index < 2; ++Index)
	{
		UCataclysmEmpireRun& Each = *Runs[Index];
		const FCataclysmDayReport Report = Each.AdvanceDay();
		const FCataclysmCity* City = Each.Map->Find(CityId);
		if (!TestNotNull(TEXT("the city is still on the map"), City))
		{
			return false;
		}

		// UNHELD: ALL 3 ADDED, AND THE CITY FELL AND WAS ERASED.
		TestTrue(FString::Printf(TEXT("from %d the city fell"), Before[Index]),
				 Report.Fallen.Contains(CityId));
		TestEqual(FString::Printf(TEXT("from %d it carries all 3 more"), Before[Index]),
				  City->VoidStacks, Before[Index] + 3);
		TestTrue(FString::Printf(TEXT("from %d it is erased"), Before[Index]), City->bErased);
		TestNull(TEXT("and no Dungeon City stands on it"), DungeonCityOn(Each, CityId));
		TestEqual(TEXT("the hit counts as one Quest hit"), Each.QuestHits, 1);

		// THE HOLLOW MOVED, AS A QUEST DUNGEON DOES ON A FALL.
		const FCataclysmDungeon* Moved = Each.FindDungeon(QuestId);
		if (TestNotNull(TEXT("the Hollow is still on the map"), Moved))
		{
			TestNotEqual(TEXT("and no longer on the erased city"), Moved->CityId, CityId);
			TestTrue(TEXT("and stands on a city that is exposed and standing"),
					 Each.Map->IsExposed(Moved->CityId));
		}
		TestTrue(TEXT("the report names its move as a fall's"),
				 Report.MovedByAFall.Contains(QuestId));
		TestFalse(TEXT("and does not name it as absorbed"), Report.Absorbed.Contains(QuestId));
	}

	// THE CONTROL: AT 7 THE HIT IS HELD AND THE CITY STANDS.
	const FCataclysmDayReport ControlReport = Runs[2]->AdvanceDay();
	const FCataclysmCity* ControlCity = Runs[2]->Map->Find(CityId);
	if (TestNotNull(TEXT("CONTROL: the city is on the map"), ControlCity))
	{
		TestEqual(TEXT("CONTROL: from 7 no city fell"), ControlReport.Fallen.Num(), 0);
		TestEqual(TEXT("CONTROL: and it carries 9"), ControlCity->VoidStacks, 9);
		TestFalse(TEXT("CONTROL: and is not erased"), ControlCity->bErased);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunNotAHollowTest,
	"Cataclysm.EmpireRun.AQuestDungeonThatIsNotAHollowAddsNoStacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunNotAHollowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 QuestId = 9964;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);

	const int32 CityId = FirstStandingOutpost(*Run);
	if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
	{
		return false;
	}

	// THE BOARD HELD, before the Horde is arranged through a pointer: with only the Horde standing, since issue #2865
	// a wave would land on day 2, and a Siege in it on this Outpost would bite before the Horde's hit on day 6.
	HoldTheBoard(*Run, 9965);

	// A HORDE DEATH SENT, 20 FLOORS DEEP. Its timer runs out on the sixth day.
	PlaceDungeon(*Run, QuestId, ECataclysmDungeonType::Quest,
				 ECataclysmDungeonSubType::Horde, *Run->Map->Find(CityId), 25.0f);
	FCataclysmDungeon* Horde = Arrange(*Run, QuestId);
	if (!TestNotNull(TEXT("set-up: the Horde is on the map"), Horde))
	{
		return false;
	}
	Horde->Cataclysm = ECataclysmType::Death;
	Horde->WalkDays = 20.0f;

	Run->AdvanceDays(4);

	const FCataclysmDungeon* Kept = Run->FindDungeon(QuestId);
	if (!TestNotNull(TEXT("the Horde is on the map"), Kept))
	{
		return false;
	}

	TestEqual(TEXT("four days on it is still 20 floors deep"), Kept->Floors, 20);
	TestEqual(TEXT("with its 20 day walk"), Kept->WalkDays, 20.0f, 0.001f);

	const FCataclysmDungeonSpec OutpostRow = UCataclysmSurgeScheduler::SpecFor(
		ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const FCataclysmCity* City = Run->Map->Find(CityId);
	const float DefenceBefore = City->Defence;

	ResolveOnTheNextDay(*Run, QuestId);
	const FCataclysmDayReport Report = Run->AdvanceDay();

	TestTrue(TEXT("its timer ran out"), Report.Resolved.Contains(QuestId));
	TestEqual(TEXT("its city lost the ordinary row's defence"),
			  DefenceBefore - City->Defence, OutpostRow.DefenceDamage, 0.01f);
	TestEqual(TEXT("and carries no stacks"), City->VoidStacks, 0);
	TestEqual(TEXT("the hit counts as one Quest hit"), Run->QuestHits, 1);

	return true;
}

// ---------------------------------------------------------------------------
// The Ascendant: the Edict its hit leaves on its city -- 2026-10-22
// ---------------------------------------------------------------------------
//
// The design, Heaven's Wrath: "When its timer runs out and it hits its city,
// the Ascendant leaves one of its active Edicts, drawn at random, at base
// strength, on that city for 30 days: every dungeon on that city, standing or
// arriving, carries that Edict until the 30 days end. A city carries at most
// one left Edict; a new hit replaces it and restarts the 30 days." Ruled by
// the coordinating session on 2026-10-22: one of those it would hold from
// floor 4, drawn as a walk draws them, and it adds to the modifier score.
//
// EVERY TEST BELOW STARTS FROM `MakeEmptyRun` AND KEEPS SOMETHING STANDING. Since
// issue #2865 only an ordinary dungeon keeps the board from being empty, so the
// test that keeps only an Ascendant (a Quest dungeon) standing gets a wave of 30
// at the end of day 2, after the day's hit; nothing it reads is changed by it.
// Swept on 2026-11-24.

namespace CataclysmEmpireRunTest
{
	const FName AscendantSilenceKey(TEXT("Celestial_Edict_of_Silence"));
	const FName AscendantTitheKey(TEXT("Celestial_Forced_Tithes"));

	/** Puts an Ascendant on a city: a Quest dungeon Celestial sent, carrying `Modifiers` of its own. */
	void PlaceAscendant(UCataclysmEmpireRun& Run, int32 DungeonId, const FCataclysmCity& City, float ResolveDays,
						const TArray<FName>& Modifiers)
	{
		PlaceDungeon(Run, DungeonId, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Ascendant, City,
					 ResolveDays);
		if (FCataclysmDungeon* Ascendant = Arrange(Run, DungeonId))
		{
			Ascendant->Cataclysm = ECataclysmType::Celestial;
			Ascendant->Modifiers = Modifiers;
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunAscendantLeavesTest,
	"Cataclysm.EmpireRun.AnAscendantsTimerLeavesOneOfItsEdictsOnItsCityForThirtyDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunAscendantLeavesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 AscendantId = 9971;
	const int32 HordeId = 9972;
	const int32 StandingId = 9973;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"), Outposts.Num(), 2))
	{
		return false;
	}

	// AN ASCENDANT AND, BESIDE IT, AN ORDINARY DUNGEON WITH A LONG TIMER, which is what carries the Edict once it is
	// left: the Ascendant may move after its hit. ON THE OTHER OUTPOST, THE CONTROL: a Horde Death sent. Timers of
	// 200 days after the first, so nothing hits again inside the thirty.
	PlaceAscendant(*Run, AscendantId, *Run->Map->Find(Outposts[0]), 200.0f, TArray<FName>());
	PlaceDungeon(*Run, StandingId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Run->Map->Find(Outposts[0]), 200.0f);
	PlaceDungeon(*Run, HordeId, ECataclysmDungeonType::Quest, ECataclysmDungeonSubType::Horde,
				 *Run->Map->Find(Outposts[1]), 200.0f);
	SendFrom(*Run, HordeId, ECataclysmType::Death, 0);
	ResolveOnTheNextDay(*Run, AscendantId);
	ResolveOnTheNextDay(*Run, HordeId);

	const FCataclysmDungeon* Placed = Run->FindDungeon(AscendantId);
	if (!TestNotNull(TEXT("set-up: the Ascendant is on the map"), Placed)
		|| !TestTrue(TEXT("set-up: and is one"), Placed->IsAscendant()))
	{
		return false;
	}
	const FName Expected = UCataclysmDungeonModifierRules::EdictLeftBy(Placed->WalkSeed(Run->WalkSeedMask), Placed->Modifiers,
																	   Run->Day() + 1);
	const FCataclysmDungeonSpec OutpostRow =
		UCataclysmSurgeScheduler::SpecFor(ECataclysmDungeonType::Basic, ECataclysmCityTier::Outpost);
	const FCataclysmCity* City = Run->Map->Find(Outposts[0]);
	const FCataclysmCity* ControlCity = Run->Map->Find(Outposts[1]);
	const float DefenceBefore = City->Defence;

	TestTrue(TEXT("set-up: no Edict is left on its city yet"), City->LeftEdict.IsNone());
	TestTrue(TEXT("set-up: and the dungeon beside it carries none"), Run->LeftEdictCarriedBy(StandingId).IsNone());

	const FCataclysmDayReport Report = Run->AdvanceDay();

	TestTrue(TEXT("the Ascendant's timer ran out"), Report.Resolved.Contains(AscendantId));
	TestTrue(TEXT("it left an Edict on its city"), UCataclysmDungeonModifierRules::IsEdict(City->LeftEdict));
	TestEqual(TEXT("the one the walk's draw names for the day of the hit"), City->LeftEdict, Expected);
	TestEqual(TEXT("for thirty days from the hit"), City->LeftEdictUntilDay, Report.Day + 30);
	TestEqual(TEXT("which is the named constant"), UCataclysmEmpireMap::LeftEdictDays, 30);

	// AND OTHERWISE EXACTLY THE ORDINARY QUEST HIT.
	TestEqual(TEXT("its city lost the ordinary row's defence"), DefenceBefore - City->Defence,
			  OutpostRow.DefenceDamage, 0.01f);
	TestTrue(TEXT("and the report names the city it hit"), Report.QuestHits.Contains(Outposts[0]));
	TestNotNull(TEXT("and it is still on the map"), Run->FindDungeon(AscendantId));

	// THE CONTROL: A HORDE'S HIT LEAVES NOTHING.
	TestTrue(TEXT("CONTROL: the Horde's timer ran out"), Report.Resolved.Contains(HordeId));
	TestTrue(TEXT("CONTROL: and its city carries no Edict"), ControlCity->LeftEdict.IsNone());
	TestEqual(TEXT("CONTROL: and no days"), ControlCity->LeftEdictUntilDay, 0);
	TestEqual(TEXT("two Quest hits in all"), Run->QuestHits, 2);

	// EVERY DAY OF THE THIRTY THE DUNGEON STANDING THERE CARRIES IT, AND NOT THE DAY AFTER.
	TestEqual(TEXT("the dungeon standing there carries it on the day of the hit"),
			  Run->LeftEdictCarriedBy(StandingId), Expected);
	Run->AdvanceDays(29);
	TestEqual(TEXT("set-up: twenty-nine days on"), Run->Day(), Report.Day + 29);
	TestEqual(TEXT("and still carries it on the thirtieth day"), Run->LeftEdictCarriedBy(StandingId), Expected);
	TestEqual(TEXT("with a day left"), City->EdictDaysLeftOn(Run->Day()), 1);
	Run->AdvanceDay();
	TestTrue(TEXT("and on the day after, it carries none"), Run->LeftEdictCarriedBy(StandingId).IsNone());
	TestEqual(TEXT("with no days left"), City->EdictDaysLeftOn(Run->Day()), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunAscendantReplacesTest,
	"Cataclysm.EmpireRun.ASecondAscendantHitReplacesTheLeftEdictAndRestartsItsThirtyDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunAscendantReplacesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	const int32 AscendantId = 9974;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"), Outposts.Num(), 2))
	{
		return false;
	}

	PlaceAscendant(*Run, AscendantId, *Run->Map->Find(Outposts[0]), 200.0f, TArray<FName>());
	const FCataclysmDungeon* Placed = Run->FindDungeon(AscendantId);
	if (!TestNotNull(TEXT("set-up: the Ascendant is on the map"), Placed))
	{
		return false;
	}

	// AN EARLIER EDICT, THE OTHER ONE, LEFT BY AN EARLIER HIT AND THREE DAYS FROM ENDING.
	const FName ThisHit = UCataclysmDungeonModifierRules::EdictLeftBy(Placed->WalkSeed(Run->WalkSeedMask), Placed->Modifiers,
																	  Run->Day() + 1);
	const FName Earlier = ThisHit == AscendantSilenceKey ? AscendantTitheKey : AscendantSilenceKey;
	FCataclysmCity* City = Run->Map->FindMutable(Outposts[0]);
	City->LeftEdict = Earlier;
	City->LeftEdictUntilDay = Run->Day() + 3;
	TestEqual(TEXT("set-up: the city carries the earlier Edict"), City->EdictCarriedOn(Run->Day()), Earlier);
	TestTrue(TEXT("CONTROL: which is not the one this hit leaves"), Earlier != ThisHit);

	ResolveOnTheNextDay(*Run, AscendantId);
	const FCataclysmDayReport Report = Run->AdvanceDay();

	TestTrue(TEXT("the Ascendant's timer ran out"), Report.Resolved.Contains(AscendantId));
	TestEqual(TEXT("the new Edict replaces the earlier one"), City->LeftEdict, ThisHit);
	TestEqual(TEXT("and its thirty days start again from the hit"), City->LeftEdictUntilDay, Report.Day + 30);

	// AND THE MAP'S OWN RULE, ASKED DIRECTLY ON THE OTHER OUTPOST.
	TestTrue(TEXT("an Edict is left"), Run->Map->LeaveEdict(Outposts[1], AscendantSilenceKey, 10));
	TestTrue(TEXT("and a second"), Run->Map->LeaveEdict(Outposts[1], AscendantTitheKey, 20));
	const FCataclysmCity* Other = Run->Map->Find(Outposts[1]);
	TestEqual(TEXT("the second replaces the first"), Other->LeftEdict, AscendantTitheKey);
	TestEqual(TEXT("and runs thirty days from its own day"), Other->LeftEdictUntilDay, 50);
	TestFalse(TEXT("leaving no Edict is refused"), Run->Map->LeaveEdict(Outposts[1], NAME_None, 30));
	TestEqual(TEXT("and changes nothing"), Other->LeftEdict, AscendantTitheKey);
	TestFalse(TEXT("and so is a city that does not exist"), Run->Map->LeaveEdict(-5, AscendantSilenceKey, 30));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunAscendantUnwalkedTest,
	"Cataclysm.EmpireRun.AnUnwalkedAscendantLeavesAnEdictItWouldHoldFromFloorFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunAscendantUnwalkedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	// TWENTY-FOUR ASCENDANTS NOBODY WALKED, each in a run of its own; every third carries the Edict of Silence
	// among its own modifiers, so it never holds or leaves the Edict of Silence.
	TSet<FName> Seen;
	for (int32 Index = 0; Index < 24; ++Index)
	{
		UCataclysmEmpireRun* Run = MakeEmptyRun(1);
		const int32 CityId = FirstStandingOutpost(*Run);
		if (!TestTrue(TEXT("set-up: the map has an Outpost standing"), CityId != INDEX_NONE))
		{
			return false;
		}

		const int32 AscendantId = 9980 + Index * 7;
		const TArray<FName> Own = (Index % 3 == 0) ? TArray<FName>({ AscendantSilenceKey }) : TArray<FName>();
		PlaceAscendant(*Run, AscendantId, *Run->Map->Find(CityId), 200.0f, Own);
		PlaceDungeon(*Run, AscendantId + 1, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
					 *Run->Map->Find(CityId), 200.0f);
		ResolveOnTheNextDay(*Run, AscendantId);

		const int32 WalkSeed = Run->FindDungeon(AscendantId)->WalkSeed(Run->WalkSeedMask);
		TestEqual(TEXT("set-up: nobody is inside it"), Run->Clock->CurrentDungeonId, static_cast<int32>(INDEX_NONE));
		Run->AdvanceDay();

		const FName Left = Run->Map->Find(CityId)->LeftEdict;
		const TArray<FName> Held = UCataclysmDungeonModifierRules::EdictsOnFloor(
			WalkSeed, Own, UCataclysmDungeonModifierRules::AscendantMostEdicts);
		TestTrue(FString::Printf(TEXT("dungeon %d left %s, one it would hold from floor 4"), AscendantId,
								 *Left.ToString()),
				 Held.Contains(Left));
		if (Index % 3 == 0)
		{
			TestNotEqual(TEXT("one carrying the Edict of Silence never leaves it"), Left, AscendantSilenceKey);
		}
		Seen.Add(Left);
	}

	// THE CONTROL: which one is left really is drawn. Not "Silence by some and Tithe by others" since five Edicts
	// are rows: with eight of the twenty-four unable to leave Silence, a fixed Edict being absent from what the other
	// sixteen leave is no longer rare enough to rely on.
	TestTrue(FString::Printf(TEXT("CONTROL: more than one Edict was left (%d)"), Seen.Num()), Seen.Num() > 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunLeftEdictCarriedTest,
	"Cataclysm.EmpireRun.EveryDungeonOnACityCarryingALeftEdictCarriesItBeyondItsCountAndItsScoreUntilTheThirtyDaysEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunLeftEdictCarriedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEmpireRunTest;

	UCataclysmEmpireRun* Run = MakeEmptyRun(1);
	const TArray<int32> Outposts = StandingOutposts(*Run, 2);
	if (!TestEqual(TEXT("set-up: the map has two Outposts standing"), Outposts.Num(), 2))
	{
		return false;
	}

	// THE TABLE'S DANGER FOR THE EDICT, BY HAND: twenty, the row's weight.
	FCataclysmDungeonModifier Silence;
	Silence.RowKey = AscendantSilenceKey;
	Silence.Cataclysm = ECataclysmType::Celestial;
	Silence.Danger = 20.0f;
	Run->ModifierPool.Add(Silence);

	const FName Own(TEXT("Famine_Starvation"));
	const int32 StandingId = 9990;
	const int32 ElsewhereId = 9991;
	const int32 AlreadyId = 9992;
	const int32 ArrivingId = 9993;

	PlaceDungeon(*Run, StandingId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Run->Map->Find(Outposts[0]), 200.0f);
	PlaceDungeon(*Run, ElsewhereId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Run->Map->Find(Outposts[1]), 200.0f);
	PlaceDungeon(*Run, AlreadyId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Run->Map->Find(Outposts[0]), 200.0f);
	for (const int32 Id : { StandingId, ElsewhereId, AlreadyId })
	{
		FCataclysmDungeon* Dungeon = Arrange(*Run, Id);
		if (!TestNotNull(TEXT("set-up: the dungeon is on the map"), Dungeon))
		{
			return false;
		}
		Dungeon->Modifiers = { Own };
		Dungeon->ModifierScore = 5.0f;
		if (Id == AlreadyId)
		{
			Dungeon->Modifiers.Add(AscendantSilenceKey);
			Dungeon->ModifierScore = 25.0f;
		}
	}

	TestTrue(TEXT("set-up: before any Edict is left a dungeon carries its own"),
			 Run->ModifiersCarriedBy(StandingId) == TArray<FName>({ Own }));
	TestEqual(TEXT("set-up: and its own score"), Run->ModifierScoreCarriedBy(StandingId), 5.0f, 0.0001f);

	TestTrue(TEXT("an Edict is left on the first Outpost"),
			 Run->Map->LeaveEdict(Outposts[0], AscendantSilenceKey, Run->Day()));

	// STANDING: BEYOND ITS COUNT, AND ITS SCORE COUNTS IT.
	TestTrue(TEXT("a dungeon standing there carries it after its own"),
			 Run->ModifiersCarriedBy(StandingId) == TArray<FName>({ Own, AscendantSilenceKey }));
	TestEqual(TEXT("and its score counts the Edict's danger"), Run->ModifierScoreCarriedBy(StandingId), 25.0f,
			  0.0001f);
	TestEqual(TEXT("while its own list is not touched"), Arrange(*Run, StandingId)->Modifiers.Num(), 1);

	// ARRIVING: ONE THAT COMES AFTER THE HIT CARRIES IT TOO.
	PlaceDungeon(*Run, ArrivingId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
				 *Run->Map->Find(Outposts[0]), 200.0f);
	TestTrue(TEXT("a dungeon arriving after it was left carries it"),
			 Run->ModifiersCarriedBy(ArrivingId) == TArray<FName>({ AscendantSilenceKey }));
	TestEqual(TEXT("and counts it"), Run->ModifierScoreCarriedBy(ArrivingId), 20.0f, 0.0001f);

	// ONE ALREADY CARRYING IT: NOT TWICE, AND NOT COUNTED TWICE.
	TestTrue(TEXT("a dungeon that already carries it carries it once"),
			 Run->ModifiersCarriedBy(AlreadyId) == TArray<FName>({ Own, AscendantSilenceKey }));
	TestEqual(TEXT("and its score is its own"), Run->ModifierScoreCarriedBy(AlreadyId), 25.0f, 0.0001f);

	// THE CONTROL: A DUNGEON ON ANOTHER CITY.
	TestTrue(TEXT("CONTROL: a dungeon on another city carries its own alone"),
			 Run->ModifiersCarriedBy(ElsewhereId) == TArray<FName>({ Own }));
	TestEqual(TEXT("CONTROL: and its own score"), Run->ModifierScoreCarriedBy(ElsewhereId), 5.0f, 0.0001f);

	// UNTIL THE THIRTY DAYS END.
	Run->AdvanceDays(29);
	TestEqual(TEXT("on the thirtieth day it is still carried"), Run->LeftEdictCarriedBy(StandingId),
			  AscendantSilenceKey);
	Run->AdvanceDay();
	TestTrue(TEXT("and on the day after it is not"),
			 Run->ModifiersCarriedBy(StandingId) == TArray<FName>({ Own }));
	TestEqual(TEXT("and the score is the dungeon's own again"), Run->ModifierScoreCarriedBy(StandingId), 5.0f,
			  0.0001f);
	return true;
}

// ---------------------------------------------------------------------------
// A walk's days run when the player leaves, 2026-10-24
// ---------------------------------------------------------------------------

/**
 * Inside a dungeon a floor's time is owed and not run; `SettleDaysOwed` runs it, in order.
 *
 * THE OWNER'S DECISION OF 2026-10-24, verbatim: "all of the resolutions and day/timer updates happen once a player
 * leaves a dungeon". `UCataclysmEmpireRun::SpendFloorTime` owes each whole day while the clock names a dungeon, and
 * the part of a day stays on the clock as it always has.
 *
 * THE CONTROL is the same call with the clock naming no dungeon, which runs the day at once.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDaysOwedTest,
	"Cataclysm.EmpireRun.InsideADungeonFloorTimeIsOwedAndSettlingRunsItInOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunDaysOwedTest::RunTest(const FString& Parameters)
{
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten5; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 606, ECataclysmSurgeMode::Static);
	Run->AdvanceDay();
	if (!TestTrue(TEXT("set-up: the first surge put a dungeon on the map"), Run->DungeonCount() > 0))
	{
		return false;
	}

	const int32 Walked = Run->Dungeons[0].DungeonId;
	const int32 Started = Run->Day();

	TestFalse(TEXT("CONTROL: before entering no walk is under way"), Run->IsAWalkUnderWay());
	Run->Clock->EnterDungeon(Walked);
	TestTrue(TEXT("with the clock naming a dungeon a walk is under way"), Run->IsAWalkUnderWay());

	// HALF A DAY, TWICE, IS ONE WHOLE DAY OWED, and the part of a day works as it did.
	TestEqual(TEXT("half a day runs nothing"), Run->SpendFloorTime(0.5f).Num(), 0);
	TestEqual(TEXT("and owes no whole day"), Run->DaysOwed(), 0);
	TestEqual(TEXT("the second half runs nothing either"), Run->SpendFloorTime(0.5f).Num(), 0);
	TestEqual(TEXT("and owes one whole day"), Run->DaysOwed(), 1);

	// A FLOOR COSTING TWO DAYS OWES BOTH.
	TestEqual(TEXT("a floor costing two days runs nothing"), Run->SpendFloorTime(2.0f).Num(), 0);
	TestEqual(TEXT("and owes three days in all"), Run->DaysOwed(), 3);
	TestEqual(TEXT("the run's day has not moved"), Run->Day(), Started);

	// SETTLING RUNS THEM, ONE REPORT A DAY, OLDEST FIRST, and owes none after.
	const TArray<FCataclysmDayReport> Settled = Run->SettleDaysOwed();
	if (TestEqual(TEXT("settling runs the three days owed"), Settled.Num(), 3))
	{
		for (int32 Index = 0; Index < Settled.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("report %d is for day %d"), Index, Started + 1 + Index),
					  Settled[Index].Day, Started + 1 + Index);
		}
	}
	TestEqual(TEXT("the run's day moved by the three"), Run->Day(), Started + 3);
	TestEqual(TEXT("nothing is owed after settling"), Run->DaysOwed(), 0);
	TestEqual(TEXT("and settling again runs nothing"), Run->SettleDaysOwed().Num(), 0);

	// THE CONTROL: OUTSIDE A DUNGEON THE SAME CALL RUNS THE DAY AT ONCE.
	Run->Clock->LeaveDungeon();
	TestFalse(TEXT("CONTROL: after leaving no walk is under way"), Run->IsAWalkUnderWay());
	TestEqual(TEXT("CONTROL: outside a dungeon a whole day runs at once"), Run->SpendFloorTime(1.0f).Num(), 1);
	TestEqual(TEXT("CONTROL: and is not owed"), Run->DaysOwed(), 0);
	TestEqual(TEXT("CONTROL: the day moved by one"), Run->Day(), Started + 4);

	// A FRESH RUN OWES NOTHING, whatever the last one owed.
	Run->OwedDays = 5;
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten6; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* InSeed */ 606, ECataclysmSurgeMode::Static);
	TestEqual(TEXT("Begin starts a run owing nothing"), Run->DaysOwed(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// The Cataclysm boss dungeon, once earned -- issue #1324 slice 6b
// ---------------------------------------------------------------------------

/**
 * The Cataclysm boss dungeon opens when a run has earned it. Issue #1324 slice
 * 6b, 2026-11-02.
 *
 * THE OWNER'S DECISION, VERBATIM: "On no city (Recommended)". Once earned -- the
 * quest objectives of half the run's Cataclysms met, rounded up -- the boss
 * dungeon sits on no city: it never bites one, no timer runs out on it, and a
 * Last Stand later moves it to the Pillar (issue #43's). The coordinating
 * session ruled the rest for the slice: its depth is a roll from the Cataclysm
 * row plus one floor for every ordinary dungeon defeated, before it opens and
 * after; it is never a Siege; it is sent by the newest active Cataclysm.
 *
 * `Cataclysm.EarnedBoss.` IS A NEW GROUP and selects these and nothing else. The
 * save half is `Cataclysm.EarnedBossSave.`, in the `Cataclysm` module, because
 * this module may not read the save records.
 *
 * NO WORLD AND NO ACTOR. A run is an object; the quest dungeons are built by hand
 * and cleared through `ClearDungeon`, the live path, which is what the roster
 * tests do for the unlock rule.
 */
namespace CataclysmEarnedBossTest
{
	UCataclysmEmpireRun* MakeTierRun(int32 Seed, int32 DifficultyTier)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten7; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static, /* LethalityRung */ 0,
				   DifficultyTier);
		return Run;
	}

	/**
	 * Clears one dungeon of this kind, built by hand on the map's first city,
	 * through `ClearDungeon`. NO DRAW IS TAKEN for it: it never reaches a wave or
	 * the clock, and `ClearDungeon` draws only when the clear opens the boss.
	 */
	void ClearOneByHand(UCataclysmEmpireRun& Run, ECataclysmDungeonType Kind,
						ECataclysmType Sender)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId++;
		Dungeon.Type = Kind;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = Run.Map->Cities[0].CityId;

		Run.Dungeons.Add(Dungeon);
		Run.ClearDungeon(Dungeon.DungeonId);
	}

	/** Clears exactly as many quest dungeons as this Cataclysm asks for. */
	void FinishOne(UCataclysmEmpireRun& Run, ECataclysmType Cataclysm)
	{
		const int32 Needed = Run.QuestObjectivesToFinish(Cataclysm);
		for (int32 Index = 0; Index < Needed; ++Index)
		{
			ClearOneByHand(Run, ECataclysmDungeonType::Quest, Cataclysm);
		}
	}

	/** How many dungeons of the Cataclysm kind stand on the board. */
	int32 CataclysmDungeonsStanding(const UCataclysmEmpireRun& Run)
	{
		int32 Count = 0;
		for (const FCataclysmDungeon& Standing : Run.Dungeons)
		{
			Count += Standing.Type == ECataclysmDungeonType::Cataclysm ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossOpensTest,
	"Cataclysm.EarnedBoss.ItOpensOnTheQuestClearThatMeetsTheRequirementAndNotOneBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE WORKED EXAMPLE: difficulty tier 3, three Cataclysms. SINCE 2026-12-09 EACH OPENS ITS OWN BOSS (the owner's ruling
 * of 2026-12-06), so the win needs all three and the first boss opens on the clear that finishes the first Cataclysm:
 * one quest clear short opens nothing; the clear that finishes it opens its boss, on no city, sent by that Cataclysm,
 * its one arena, 125 floors deep and walked in a day. Until then two of three had to be finished, and the boss was sent
 * by the newest and as deep as its roll. Prints "BOSS OPENS".
 */
bool FCataclysmEarnedBossOpensTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 3, /* DifficultyTier */ 3);
	Run->AdvanceDays(3);

	if (!TestEqual(TEXT("set-up: a tier 3 run faces three Cataclysms"),
				   Run->ActiveCataclysms.Num(), 3)
		|| !TestEqual(TEXT("set-up: and the win needs all three finished"),
					  Run->CataclysmDungeonRequirement(), 3)
		|| !TestEqual(TEXT("set-up: the run is on day 3"), Run->Day(), 3))
	{
		return false;
	}

	const int32 StandingBefore = Run->DungeonCount();
	// THE MIDDLE ONE, so a boss sent by the newest or the first would be seen.
	const ECataclysmType Second = Run->ActiveCataclysms[1];

	const int32 SecondNeeds = Run->QuestObjectivesToFinish(Second);
	for (int32 Index = 0; Index < SecondNeeds - 1; ++Index)
	{
		ClearOneByHand(*Run, ECataclysmDungeonType::Quest, Second);
	}

	TestFalse(TEXT("one quest clear short of finishing a Cataclysm it is not opened"),
			  Run->bCataclysmDungeonOpened);
	TestNull(TEXT("and no boss dungeon stands"), Run->FindCataclysmDungeon());
	TestEqual(TEXT("and the board holds what it held"), Run->DungeonCount(),
			  StandingBefore);
	TestEqual(TEXT("CONTROL: no Cataclysm is finished at that point"),
			  Run->CataclysmsComplete(), 0);

	ClearOneByHand(*Run, ECataclysmDungeonType::Quest, Second);

	TestTrue(TEXT("the clear that finishes it opens its boss"),
			 Run->bCataclysmDungeonOpened);

	const FCataclysmDungeon* Boss = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("and the boss dungeon stands on the board"), Boss))
	{
		return false;
	}

	AddInfo(FString::Printf(
		TEXT("BOSS OPENS: dungeon %d on day %d, %d floors rolled, %d now, city %d, "
			 "sub-type %d, Cataclysm %d of active last %d"),
		Boss->DungeonId, Run->CataclysmDungeonOpenedDay,
		Run->CataclysmDungeonBaseFloors, Boss->Floors, Boss->CityId,
		static_cast<int32>(Boss->SubType), static_cast<int32>(Boss->Cataclysm),
		static_cast<int32>(Run->ActiveCataclysms.Last())));

	TestEqual(TEXT("it stands on no city"), Boss->CityId, INDEX_NONE);
	TestEqual(TEXT("it is sent by the Cataclysm it ends"),
			  static_cast<int32>(Boss->Cataclysm), static_cast<int32>(Second));
	TestTrue(TEXT("its one arena is that Cataclysm's"), Boss->Arenas == TArray<ECataclysmType>({Second}));
	TestEqual(TEXT("it opened on the day of the clear"),
			  Run->CataclysmDungeonOpenedDay, 3);
	TestEqual(TEXT("and arrived that day"), Boss->SpawnedDay, 3);
	TestEqual(TEXT("it is as deep as its arena is paid, 125 floors"), Boss->Floors,
			  FCataclysmDungeon::ArenaScoredAsFloors);
	TestEqual(TEXT("and the run records that depth as the first boss's"), Run->CataclysmDungeonBaseFloors,
			  FCataclysmDungeon::ArenaScoredAsFloors);
	TestEqual(TEXT("its walk is one floor, its one arena"), Boss->WalkDays, 1.0f);
	TestEqual(TEXT("it takes no defence from a city"), Boss->DefenceDamage, 0.0f);
	TestEqual(TEXT("and no people"), Boss->PopulationDamage, 0.0f);
	TestEqual(TEXT("the board holds one dungeon more"), Run->DungeonCount(),
			  StandingBefore + 1);
	TestNotNull(TEXT("and the clock holds a timer for it"),
				Run->Clock->FindTimer(Boss->DungeonId));

	// CONTROL: NO CITY LISTS IT, and the one question that asks for no city does.
	bool bOnACity = false;
	for (const FCataclysmCity& City : Run->Map->Cities)
	{
		bOnACity |= Run->DungeonsOn(City.CityId).Contains(Boss->DungeonId);
	}
	TestFalse(TEXT("no city lists it among its dungeons"), bOnACity);
	TestTrue(TEXT("the dungeons on no city are it"),
			 Run->DungeonsOn(INDEX_NONE) == TArray<int32>{ Boss->DungeonId });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossNeverResolvesTest,
	"Cataclysm.EarnedBoss.ItOpensOnceAndNeverResolvesOrBitesOverTwoThousandDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Opened at tier 3 by the first Cataclysm finished, a further quest clear of it opens no second one;
 * then 2,000 days pass with nobody clearing anything, and the boss is in no
 * day's resolved, moved or absorbed list, its timer reads what it was given,
 * and it is still on the board on no city. Beaten, it does not come back.
 * Prints "BOSS NEVER RESOLVES".
 */
bool FCataclysmEarnedBossNeverResolvesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 5, /* DifficultyTier */ 3);
	Run->AdvanceDays(2);

	if (!TestEqual(TEXT("set-up: three Cataclysms are active"),
				   Run->ActiveCataclysms.Num(), 3))
	{
		return false;
	}

	// SINCE 2026-12-09 ONE FINISHED CATACLYSM OPENS ITS OWN BOSS, so the first alone is finished here and its boss is
	// the only one; the other two, unfinished, open none in the 2000 days below.
	const ECataclysmType Finished = Run->ActiveCataclysms[0];
	FinishOne(*Run, Finished);

	const FCataclysmDungeon* Opened = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the finished Cataclysm opened its boss dungeon"), Opened))
	{
		return false;
	}

	const int32 BossId = Opened->DungeonId;
	const int32 OpenedDay = Run->CataclysmDungeonOpenedDay;
	const int32 Depth = Opened->Floors;

	// ONCE: A FURTHER QUEST CLEAR OF THE SAME CATACLYSM OPENS NO SECOND ONE.
	ClearOneByHand(*Run, ECataclysmDungeonType::Quest, Finished);

	TestEqual(TEXT("a further quest clear of it leaves one boss dungeon standing"),
			  CataclysmDungeonsStanding(*Run), 1);
	TestEqual(TEXT("the same one"), Run->FindCataclysmDungeon()->DungeonId, BossId);
	TestEqual(TEXT("opened on the same day"), Run->CataclysmDungeonOpenedDay,
			  OpenedDay);
	TestEqual(TEXT("with the same depth"), Run->FindCataclysmDungeon()->Floors, Depth);

	int32 OthersResolved = 0;
	int32 DaysItAppeared = 0;
	for (int32 Day = 0; Day < 2000; ++Day)
	{
		const FCataclysmDayReport Report = Run->AdvanceDay();
		OthersResolved += Report.Resolved.Num();

		const bool bAppeared = Report.Resolved.Contains(BossId)
			|| Report.Relocated.Contains(BossId)
			|| Report.Absorbed.Contains(BossId)
			|| Report.MovedByAFall.Contains(BossId);
		DaysItAppeared += bAppeared ? 1 : 0;
	}

	const FCataclysmDungeon* Boss = Run->FindDungeon(BossId);
	const FCataclysmDungeonTimer* Timer = Run->Clock->FindTimer(BossId);

	AddInfo(FString::Printf(
		TEXT("BOSS NEVER RESOLVES: day %d, boss %s, timer %.1f resolved %d times, "
			 "on %d of 2000 days' lists, %d other timers ran out, %d cities fell"),
		Run->Day(), Boss ? TEXT("standing") : TEXT("GONE"),
		Timer ? Timer->DaysUntilResolve : -1.0f, Timer ? Timer->TimesResolved : -1,
		DaysItAppeared, OthersResolved, Run->Map->FallenCityCount()));

	TestEqual(TEXT("it is in no day's resolved, moved or absorbed list"),
			  DaysItAppeared, 0);
	if (!TestNotNull(TEXT("it is still on the board after 2000 days"), Boss)
		|| !TestNotNull(TEXT("with its timer"), Timer))
	{
		return false;
	}
	TestEqual(TEXT("still on no city"), Boss->CityId, INDEX_NONE);
	TestEqual(TEXT("its timer reads what it was given"), Timer->DaysUntilResolve,
			  UCataclysmSurgeScheduler::NeverResolveDays);
	TestEqual(TEXT("and it has never run out"), Timer->TimesResolved, 0);
	TestTrue(TEXT("CONTROL: the clock was running, other timers ran out"),
			 OthersResolved > 0);
	TestTrue(TEXT("CONTROL: and cities fell around it"),
			 Run->Map->FallenCityCount() > 0);

	const FString Described = Run->Describe();
	TestTrue(TEXT("the run's description lists it on no city, never resolving"),
			 Described.Contains(FString::Printf(TEXT("dungeon %d (Cataclysm"), BossId))
				 && Described.Contains(TEXT("on no city: "))
				 && Described.Contains(TEXT("it never resolves")));

	// BEATEN, IT DOES NOT COME BACK: a quest clear of its Cataclysm afterwards opens nothing. Its death stopped that
	// Cataclysm, and one boss of three does not win the run.
	TestTrue(TEXT("the player beats it"), Run->ClearDungeon(BossId));
	TestFalse(TEXT("one boss of three is not the win"), Run->bWon);
	ClearOneByHand(*Run, ECataclysmDungeonType::Quest, Finished);

	TestEqual(TEXT("and a quest clear afterwards opens no other"),
			  CataclysmDungeonsStanding(*Run), 0);
	TestTrue(TEXT("the run still says it opened"), Run->bCataclysmDungeonOpened);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossDepthTest,
	"Cataclysm.EarnedBoss.ItIsAsDeepAsItsArenaIsPaidAndNoDungeonDefeatedDeepensIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SINCE 2026-12-09 A BOSS IS AS DEEP AS ITS ARENA IS PAID, 125 FLOORS, AND DOES NOT GROW: the coordinating session's
 * ruling for per-Cataclysm bosses slice S2. One run defeats four ordinary dungeons before the boss opens and its control
 * none: both bosses are 125 floors. A fifth ordinary dungeon defeated after it opened, and a quest clear, leave its
 * depth, its one-day walk and the clock's copy of its floors where they were. Until then each ordinary dungeon defeated
 * added a floor. Prints "BOSS DEPTH".
 */
bool FCataclysmEarnedBossDepthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	UCataclysmEmpireRun* Deeper = MakeTierRun(/* Seed */ 7, /* DifficultyTier */ 1);
	UCataclysmEmpireRun* Plain = MakeTierRun(/* Seed */ 7, /* DifficultyTier */ 1);
	Deeper->AdvanceDays(2);
	Plain->AdvanceDays(2);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		ClearOneByHand(*Deeper, ECataclysmDungeonType::Basic, ECataclysmType::None);
	}

	const ECataclysmType Only = Deeper->ActiveCataclysms[0];
	FinishOne(*Deeper, Only);
	FinishOne(*Plain, Plain->ActiveCataclysms[0]);

	const FCataclysmDungeon* Boss = Deeper->FindCataclysmDungeon();
	const FCataclysmDungeon* Control = Plain->FindCataclysmDungeon();
	if (!TestEqual(TEXT("set-up: four ordinary dungeons were defeated first"),
				   Deeper->BasicDungeonsCleared, 4)
		|| !TestEqual(TEXT("set-up: and none in the control"),
					  Plain->BasicDungeonsCleared, 0)
		|| !TestNotNull(TEXT("set-up: the boss opened"), Boss)
		|| !TestNotNull(TEXT("set-up: and in the control"), Control))
	{
		return false;
	}

	const int32 BossId = Boss->DungeonId;
	const int32 Paid = FCataclysmDungeon::ArenaScoredAsFloors;

	TestEqual(TEXT("four ordinary dungeons defeated before it opened add no floor"), Boss->Floors, Control->Floors);
	TestEqual(TEXT("it opens as deep as its arena is paid"), Boss->Floors, Paid);
	TestEqual(TEXT("which is what the run says it is"), Deeper->CataclysmDungeonFloorsNow(), Paid);
	TestEqual(TEXT("and walked in one day"), Boss->WalkDays, 1.0f);

	// AND ONE MORE AFTER IT OPENED.
	ClearOneByHand(*Deeper, ECataclysmDungeonType::Basic, ECataclysmType::None);
	Boss = Deeper->FindDungeon(BossId);
	if (!TestNotNull(TEXT("set-up: the boss still stands"), Boss))
	{
		return false;
	}

	const FCataclysmDungeonTimer* Timer = Deeper->Clock->FindTimer(BossId);

	AddInfo(FString::Printf(
		TEXT("BOSS DEPTH: opened at %d against the control's %d, %d after a fifth ordinary clear, walk %.1f, clock "
			 "floors %d"),
		Paid, Control->Floors, Boss->Floors, Boss->WalkDays, Timer ? Timer->Floors : -1));

	TestEqual(TEXT("CONTROL: the fifth ordinary dungeon was counted"), Deeper->BasicDungeonsCleared, 5);
	TestEqual(TEXT("an ordinary dungeon defeated after it opened adds no floor"), Boss->Floors, Paid);
	TestEqual(TEXT("nor a day to its walk"), Boss->WalkDays, 1.0f);
	TestTrue(TEXT("nor a floor to the clock's copy of its floors"), Timer != nullptr && Timer->Floors == Paid);
	TestTrue(TEXT("and leaves its timer where it was"),
			 Timer != nullptr
				 && Timer->DaysUntilResolve == UCataclysmSurgeScheduler::NeverResolveDays);

	// A QUEST CLEAR AFTER IT OPENED ADDS NOTHING.
	const int32 ObjectivesBefore = Deeper->QuestObjectives;
	ClearOneByHand(*Deeper, ECataclysmDungeonType::Quest, Only);
	Boss = Deeper->FindDungeon(BossId);

	TestEqual(TEXT("CONTROL: the quest clear counted as an objective"),
			  Deeper->QuestObjectives, ObjectivesBefore + 1);
	TestTrue(TEXT("a quest dungeon defeated after it opened adds no floor"),
			 Boss != nullptr && Boss->Floors == Paid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossContributionsTest,
	"Cataclysm.EarnedBoss.AnOrdinaryClearRecordsItsSenderAndSubTypeAndABonusOrQuestClearDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3037, slice S2. An ordinary dungeon defeated is a contribution to the boss's fight, recorded with the
 * Cataclysm that sent it and its sub-type, as the model's `_finish_current` appends `(d.source, d.subtype)`. A Scout
 * Parties bonus dungeon and a Quest dungeon add none, exactly as they add no floor. Prints "BOSS CONTRIBUTIONS".
 */
bool FCataclysmEarnedBossContributionsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 7, /* DifficultyTier */ 1);
	Run->AdvanceDays(2);

	const auto ClearOne = [Run](ECataclysmDungeonType Kind, ECataclysmType Sender, ECataclysmDungeonSubType SubType,
								bool bBonus)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run->NextDungeonId++;
		Dungeon.Type = Kind;
		Dungeon.Cataclysm = Sender;
		Dungeon.SubType = SubType;
		Dungeon.bBonus = bBonus;
		Dungeon.CityId = Run->Map->Cities[0].CityId;
		Run->Dungeons.Add(Dungeon);
		Run->ClearDungeon(Dungeon.DungeonId);
	};

	ClearOne(ECataclysmDungeonType::Basic, ECataclysmType::Demonic, ECataclysmDungeonSubType::Siege, false);
	ClearOne(ECataclysmDungeonType::Basic, ECataclysmType::None, ECataclysmDungeonSubType::None, false);
	ClearOne(ECataclysmDungeonType::Basic, ECataclysmType::Death, ECataclysmDungeonSubType::Horde, /* bBonus */ true);
	ClearOne(ECataclysmDungeonType::Quest, ECataclysmType::None, ECataclysmDungeonSubType::Timed, false);

	AddInfo(FString::Printf(TEXT("BOSS CONTRIBUTIONS: %d recorded, %d ordinary, %d bonus, %d quest objectives"),
							Run->CataclysmContributions.Num(), Run->BasicDungeonsCleared, Run->BonusDungeonsCleared,
							Run->QuestObjectives));

	if (!TestEqual(TEXT("set-up: two ordinary dungeons were defeated"), Run->BasicDungeonsCleared, 2)
		|| !TestEqual(TEXT("CONTROL: the bonus dungeon was counted as one"), Run->BonusDungeonsCleared, 1)
		|| !TestEqual(TEXT("CONTROL: the quest dungeon was counted as an objective"), Run->QuestObjectives, 1))
	{
		return false;
	}
	if (!TestEqual(TEXT("one contribution for each ordinary dungeon and none for the bonus or the quest"),
				   Run->CataclysmContributions.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("the first names the Cataclysm that sent it"),
			 Run->CataclysmContributions[0].Sender == ECataclysmType::Demonic);
	TestTrue(TEXT("and its sub-type"), Run->CataclysmContributions[0].SubType == ECataclysmDungeonSubType::Siege);
	TestTrue(TEXT("one nobody sent has no sender"), Run->CataclysmContributions[1].Sender == ECataclysmType::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossQuestWeakensTest,
	"Cataclysm.EarnedBoss.AQuestClearTakesTheNewestContributionOfItsOwnCataclysmOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's rule of 2026-12-23, for each of the four built Cataclysms alike: a Quest dungeon cleared takes the newest
 * contribution its own Cataclysm sent off the list the last boss is strengthened by. It takes no other Cataclysm's and
 * none that nobody sent. When there is none it takes the next one its own Cataclysm sends, so the order of clearing does
 * not matter. The count of ordinary dungeons defeated stays. Prints "QUEST WEAKENS".
 */
bool FCataclysmEarnedBossQuestWeakensTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	for (const ECataclysmType Own :
		 {ECataclysmType::Demonic, ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Void})
	{
		const ECataclysmType Other = Own == ECataclysmType::Death ? ECataclysmType::War : ECataclysmType::Death;
		const FString Name = UCataclysmRoster::NameFor(Own).ToString();
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		CataclysmTestRun::BeginFacing(*Run, {Own, Other}, /* Seed */ 7);
		Run->AdvanceDays(2);

		const auto Place = [Run](ECataclysmDungeonType Kind, ECataclysmType Sender, ECataclysmDungeonSubType SubType)
		{
			FCataclysmDungeon Dungeon;
			Dungeon.DungeonId = Run->NextDungeonId++;
			Dungeon.Type = Kind;
			Dungeon.Cataclysm = Sender;
			Dungeon.SubType = SubType;
			Dungeon.CityId = Run->Map->Cities[0].CityId;
			Run->Dungeons.Add(Dungeon);
			return Dungeon.DungeonId;
		};
		// WHAT IS HELD, as "own Siege, other Horde": the sender against this Cataclysm, and the sub-type.
		const auto Held = [Run, Own]()
		{
			TArray<FString> Each;
			for (const FCataclysmContribution& One : Run->CataclysmContributions)
			{
				Each.Add(FString::Printf(TEXT("%s %s"),
										 One.Sender == Own ? TEXT("own")
														   : One.Sender == ECataclysmType::None ? TEXT("nobody's")
																								: TEXT("other"),
										 *UCataclysmSurgeScheduler::SubTypeName(One.SubType)));
			}
			return FString::Join(Each, TEXT(", "));
		};
		const auto Named = [](const TCHAR* Who, ECataclysmDungeonSubType SubType)
		{
			return FString::Printf(TEXT("%s %s"), Who, *UCataclysmSurgeScheduler::SubTypeName(SubType));
		};

		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Own, ECataclysmDungeonSubType::Siege));
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Own, ECataclysmDungeonSubType::Elite));
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Other, ECataclysmDungeonSubType::Horde));
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, ECataclysmType::None, ECataclysmDungeonSubType::Timed));
		const FString Siege = Named(TEXT("own"), ECataclysmDungeonSubType::Siege);
		const FString Rest = Named(TEXT("other"), ECataclysmDungeonSubType::Horde) + TEXT(", ")
			+ Named(TEXT("nobody's"), ECataclysmDungeonSubType::Timed);
		const FString All = Siege + TEXT(", ") + Named(TEXT("own"), ECataclysmDungeonSubType::Elite) + TEXT(", ") + Rest;
		TestEqual(FString::Printf(TEXT("%s: set-up: four are held"), *Name), Held(), All);

		const auto ClearAQuest = [Run, Own, &Place]()
		{ Run->ClearDungeon(Place(ECataclysmDungeonType::Quest, Own, ECataclysmDungeonSubType::None)); };
		ClearAQuest();
		TestEqual(FString::Printf(TEXT("%s: the first takes the newest of its own"), *Name), Held(),
				  Siege + TEXT(", ") + Rest);
		TestTrue(FString::Printf(TEXT("%s: and the run knows whose boss it weakened"), *Name),
				 Run->LastClearWeakenedTheBossOf == Own);
		ClearAQuest();
		TestEqual(FString::Printf(TEXT("%s: the second takes the last of its own"), *Name), Held(), Rest);
		ClearAQuest();
		TestEqual(FString::Printf(TEXT("%s: the third finds none and takes nobody else's"), *Name), Held(), Rest);
		TestEqual(FString::Printf(TEXT("%s: so it waits for the next"), *Name),
				  Run->ContributionsOwedToQuests.FindRef(Own), 1);

		const FString OtherElite = TEXT(", ") + Named(TEXT("other"), ECataclysmDungeonSubType::Elite);
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Other, ECataclysmDungeonSubType::Elite));
		TestEqual(FString::Printf(TEXT("%s: another Cataclysm's next one is not taken"), *Name), Held(), Rest + OtherElite);
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Own, ECataclysmDungeonSubType::Siege));
		TestEqual(FString::Printf(TEXT("%s: its own next one is"), *Name), Held(), Rest + OtherElite);
		TestEqual(FString::Printf(TEXT("%s: and it waits no more"), *Name), Run->ContributionsOwedToQuests.FindRef(Own), 0);
		Run->ClearDungeon(Place(ECataclysmDungeonType::Basic, Own, ECataclysmDungeonSubType::Siege));
		TestEqual(FString::Printf(TEXT("%s: the one after that counts"), *Name), Held(),
				  Rest + OtherElite + TEXT(", ") + Siege);
		TestEqual(FString::Printf(TEXT("%s: three were taken in all"), *Name), Run->ContributionsTakenByQuests, 3);
		TestEqual(FString::Printf(TEXT("%s: the ordinary dungeons defeated stay counted"), *Name),
				  Run->BasicDungeonsCleared, 7);
		ClearAQuest(); // Takes the last held.
		ClearAQuest(); // Waits, so the new run below has something to forget.
		AddInfo(FString::Printf(TEXT("QUEST WEAKENS: %s: \"%s\", %d taken, %d ordinary"), *Name, *Held(),
								Run->ContributionsTakenByQuests, Run->BasicDungeonsCleared));

		Run->Begin(/* Seed */ 7);
		TestEqual(FString::Printf(TEXT("%s: a new run has taken none"), *Name), Run->ContributionsTakenByQuests, 0);
		TestTrue(FString::Printf(TEXT("%s: and none waits"), *Name), Run->ContributionsOwedToQuests.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossArenasTest,
	"Cataclysm.EarnedBoss.EachFinishedCataclysmOpensItsOwnBossOfOneArena",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SINCE 2026-12-09 EACH CATACLYSM HAS ITS OWN BOSS (the owner's ruling of 2026-12-06): a run that finishes every
 * Cataclysm it faces has one boss dungeon for each, sent by that Cataclysm and holding its one arena, as the model's
 * per-Cataclysm opener stamps `d.source = t`. At tier 1 that is one boss, at tier 2 two. Until then one dungeon held an
 * arena for every active Cataclysm (issue #3037, slice S2). Prints "BOSS ARENAS".
 */
bool FCataclysmEarnedBossArenasTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	for (const int32 Tier : {1, 2})
	{
		UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 7, Tier);
		Run->AdvanceDays(2);
		const TArray<ECataclysmType> Active = Run->ActiveCataclysms;
		if (!TestEqual(FString::Printf(TEXT("set-up: tier %d faces %d Cataclysms"), Tier, Tier), Active.Num(), Tier))
		{
			return false;
		}
		for (const ECataclysmType Cataclysm : Active)
		{
			FinishOne(*Run, Cataclysm);
		}

		TestEqual(FString::Printf(TEXT("tier %d: one boss dungeon for each Cataclysm"), Tier),
				  CataclysmDungeonsStanding(*Run), Tier);
		for (const ECataclysmType Cataclysm : Active)
		{
			const FCataclysmDungeon* Boss = Run->Dungeons.FindByPredicate(
				[Cataclysm](const FCataclysmDungeon& Standing)
				{
					return Standing.Type == ECataclysmDungeonType::Cataclysm && Standing.Cataclysm == Cataclysm;
				});
			const FString Name = UEnum::GetValueAsString(Cataclysm);
			if (!TestNotNull(FString::Printf(TEXT("tier %d: %s sent its own boss"), Tier, *Name), Boss))
			{
				return false;
			}
			AddInfo(FString::Printf(TEXT("BOSS ARENAS: tier %d, %s's boss has %d arenas, %d floors"), Tier, *Name,
									Boss->Arenas.Num(), Boss->Floors));
			TestTrue(FString::Printf(TEXT("tier %d: %s's boss holds its one arena"), Tier, *Name),
					 Boss->Arenas == TArray<ECataclysmType>({Cataclysm}));
			TestEqual(FString::Printf(TEXT("tier %d: %s's boss is as deep as its arena is paid"), Tier, *Name),
					  Boss->Floors, FCataclysmDungeon::ArenaScoredAsFloors);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEarnedBossNoSiegeTest,
	"Cataclysm.EarnedBoss.ACataclysmDungeonIsNeverASiege",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The second barred pair, since 2026-11-02: a Cataclysm dungeon rolls neither a
 * Siege nor a Cow Level, in 20,000 rolls and in 2,000 built bosses, and the roll
 * still takes one draw. CONTROL: an ordinary dungeon rolls both on the same
 * stream. Prints "BOSS NO SIEGE".
 */
bool FCataclysmEarnedBossNoSiegeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEarnedBossTest;

	constexpr int32 Rolls = 20000;

	FRandomStream Cataclysms(20261103);
	FRandomStream Ordinary(20261103);
	int32 CataclysmSieges = 0;
	int32 CataclysmCowLevels = 0;
	int32 OrdinarySieges = 0;
	int32 OrdinaryCowLevels = 0;

	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		const ECataclysmDungeonSubType Boss = UCataclysmSurgeScheduler::RollSubType(
			Cataclysms, /* bSiegeAllowed */ true, ECataclysmDungeonType::Cataclysm);
		CataclysmSieges += Boss == ECataclysmDungeonSubType::Siege ? 1 : 0;
		CataclysmCowLevels += Boss == ECataclysmDungeonSubType::CowLevel ? 1 : 0;

		const ECataclysmDungeonSubType Plain = UCataclysmSurgeScheduler::RollSubType(
			Ordinary, /* bSiegeAllowed */ true, ECataclysmDungeonType::Basic);
		OrdinarySieges += Plain == ECataclysmDungeonSubType::Siege ? 1 : 0;
		OrdinaryCowLevels += Plain == ECataclysmDungeonSubType::CowLevel ? 1 : 0;
	}

	int32 BuiltSieges = 0;
	int32 BuiltOutOfRow = 0;
	int32 BuiltOnACity = 0;
	for (int32 Seed = 0; Seed < 2000; ++Seed)
	{
		FRandomStream Stream(Seed);
		const FCataclysmDungeon Built = UCataclysmSurgeScheduler::MakeCataclysmDungeon(
			Seed, /* Day */ 1, Stream, ECataclysmType::Death);
		BuiltSieges += Built.SubType == ECataclysmDungeonSubType::Siege ? 1 : 0;
		BuiltOutOfRow += (Built.Floors < 100 || Built.Floors > 150) ? 1 : 0;
		BuiltOnACity += Built.CityId != INDEX_NONE ? 1 : 0;
	}

	AddInfo(FString::Printf(
		TEXT("BOSS NO SIEGE: in %d rolls a Cataclysm rolled %d Sieges and %d Cow "
			 "Levels, an ordinary dungeon %d and %d; of 2000 built bosses %d were "
			 "Sieges, %d out of the row, %d on a city"),
		Rolls, CataclysmSieges, CataclysmCowLevels, OrdinarySieges, OrdinaryCowLevels,
		BuiltSieges, BuiltOutOfRow, BuiltOnACity));

	TestEqual(TEXT("a Cataclysm dungeon never rolls a Siege"), CataclysmSieges, 0);
	TestEqual(TEXT("nor a Cow Level"), CataclysmCowLevels, 0);
	TestTrue(TEXT("CONTROL: an ordinary dungeon rolls a Siege"), OrdinarySieges > 0);
	TestTrue(TEXT("CONTROL: and a Cow Level"), OrdinaryCowLevels > 0);
	TestEqual(TEXT("no boss dungeon built is a Siege"), BuiltSieges, 0);
	TestEqual(TEXT("every one is rolled from the Cataclysm row"), BuiltOutOfRow, 0);
	TestEqual(TEXT("and none stands on a city"), BuiltOnACity, 0);

	TestEqual(TEXT("the Cataclysm kind bars the Siege"),
			  static_cast<int32>(UCataclysmSurgeScheduler::AlsoBarredSubTypeOn(
				  ECataclysmDungeonType::Cataclysm)),
			  static_cast<int32>(ECataclysmDungeonSubType::Siege));
	for (const ECataclysmDungeonType Kind :
			{ ECataclysmDungeonType::Basic, ECataclysmDungeonType::Quest,
			  ECataclysmDungeonType::FallenCity })
	{
		TestEqual(TEXT("and no other kind bars a second sub-type"),
				  static_cast<int32>(UCataclysmSurgeScheduler::AlsoBarredSubTypeOn(Kind)),
				  static_cast<int32>(ECataclysmDungeonSubType::None));
	}

	// ONE DRAW, STILL: the bar shortens the line rather than refusing after it.
	FRandomStream Rolled(77);
	FRandomStream Drawn(77);
	UCataclysmSurgeScheduler::RollSubType(Rolled, true, ECataclysmDungeonType::Cataclysm);
	Drawn.FRand();
	TestEqual(TEXT("rolling a Cataclysm's sub-type takes exactly one draw"),
			  Rolled.GetCurrentSeed(), Drawn.GetCurrentSeed());
	return true;
}

// ---------------------------------------------------------------------------
// Clearing the boss dungeon wins the run -- issue #1324 slice 6e
// ---------------------------------------------------------------------------

/**
 * Clearing the Cataclysm boss dungeon wins the run, and the walk's owed days are not run. Issue #1324 slice 6e, ruled
 * by the coordinating session on 2026-11-02 under the owner's delegation: clearing the Cataclysm-type dungeon, through
 * `ClearDungeon` as any dungeon is cleared, is the win (R5's half that is this slice's), and "the walk's owed days are
 * NOT run after a win" (R6).
 *
 * `Cataclysm.BossClearedWins.` IS A NEW GROUP and selects these and nothing else. The character's half of a win -- the
 * first-kill passive points, the tier one higher, the next run -- is `Cataclysm.WinningTheRun.`, in the `Cataclysm`
 * module, because this module may not reach the character.
 *
 * NO WORLD AND NO ACTOR. The boss is opened as a tier 1 run opens it, by its one Cataclysm's quest dungeons cleared
 * by hand through `ClearDungeon`, which is what `Cataclysm.EarnedBoss.` does. A walk is the clock told the player is
 * inside, and floor time spent while it is (`SpendFloorTime`), which is what the dungeon game mode does on each floor.
 */
namespace CataclysmBossClearedWinsTest
{
	/** A tier 1 run on this seed, on day 2, with its one Cataclysm's quest dungeons cleared by hand, which opens the
	 *  boss. The quest dungeons draw nothing; the opening draws the boss's depth and sub-type. */
	UCataclysmEmpireRun* MakeRunWithItsBossOpen(int32 Seed)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten8; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* DifficultyTier */ 1);
		Run->AdvanceDays(2);

		const ECataclysmType Only = Run->ActiveCataclysms.Num() > 0
			? Run->ActiveCataclysms[0] : ECataclysmType::None;
		for (int32 Index = 0; Index < Run->QuestObjectivesToFinish(Only); ++Index)
		{
			FCataclysmDungeon Quest;
			Quest.DungeonId = Run->NextDungeonId++;
			Quest.Type = ECataclysmDungeonType::Quest;
			Quest.Cataclysm = Only;
			Quest.CityId = Run->Map->Cities[0].CityId;
			Run->Dungeons.Add(Quest);
			Run->ClearDungeon(Quest.DungeonId);
		}
		return Run;
	}

	/** An ordinary dungeon built by hand on the map's first city, standing and not yet cleared. It draws nothing. */
	int32 PlaceAnOrdinaryOneByHand(UCataclysmEmpireRun& Run)
	{
		FCataclysmDungeon Ordinary;
		Ordinary.DungeonId = Run.NextDungeonId++;
		Ordinary.Type = ECataclysmDungeonType::Basic;
		Ordinary.CityId = Run.Map->Cities[0].CityId;
		Run.Dungeons.Add(Ordinary);
		return Ordinary.DungeonId;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossClearedWinsTest,
	"Cataclysm.BossClearedWins.ClearingTheBossDungeonWinsTheRunAndRunsNoneOfTheWalksOwedDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A tier 1 run at seed 9 opens its boss on day 2; the player walks into it and spends four days of floors, which the
 * walk owes; clearing it wins the run on day 6, the day the walk had reached, and the four days are dropped: leaving
 * runs none and the run's day stays at 2. It counts as one dungeon cleared and leaves the board.
 *
 * CONTROL: a second run from the same seed walks an ordinary dungeon for the same four days instead, and clearing it
 * wins nothing and leaves the four days owed, which leaving then runs. Prints "BOSS CLEARED WINS".
 */
bool FCataclysmBossClearedWinsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossClearedWinsTest;

	UCataclysmEmpireRun* Won = MakeRunWithItsBossOpen(/* Seed */ 9);
	const FCataclysmDungeon* Boss = Won->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the tier 1 run opened its boss"), Boss)
		|| !TestEqual(TEXT("set-up: on day 2"), Won->Day(), 2)
		|| !TestFalse(TEXT("set-up: and is not won"), Won->bWon))
	{
		return false;
	}
	const int32 BossId = Boss->DungeonId;

	Won->Clock->EnterDungeon(BossId);
	Won->SpendFloorTime(4.0f);
	if (!TestEqual(TEXT("set-up: the walk owes four days"), Won->DaysOwed(), 4)
		|| !TestTrue(TEXT("set-up: and is under way"), Won->IsAWalkUnderWay()))
	{
		return false;
	}
	const int32 ClearedBefore = Won->DungeonsCleared;

	const bool bCleared = Won->ClearDungeon(BossId);
	const int32 OwedAfterTheClear = Won->DaysOwed();
	const TArray<FCataclysmDayReport> Settled = Won->SettleDaysOwed();

	// THE CONTROL: the same seed, an ordinary dungeon walked for the same four days.
	UCataclysmEmpireRun* Control = MakeRunWithItsBossOpen(/* Seed */ 9);
	const int32 OrdinaryId = PlaceAnOrdinaryOneByHand(*Control);
	Control->Clock->EnterDungeon(OrdinaryId);
	Control->SpendFloorTime(4.0f);
	const int32 ControlDayBefore = Control->Day();
	const bool bControlCleared = Control->ClearDungeon(OrdinaryId);
	const int32 ControlOwedAfterTheClear = Control->DaysOwed();
	const TArray<FCataclysmDayReport> ControlSettled = Control->SettleDaysOwed();

	AddInfo(FString::Printf(
		TEXT("BOSS CLEARED WINS: boss %d cleared %s, won %s on day %d; owed %d after the clear, %d days run on "
			 "leaving, the run's day %d; dungeons cleared %d to %d; the boss %s. CONTROL: an ordinary dungeon cleared "
			 "%s, won %s, owed %d after the clear, %d days run on leaving, day %d to %d"),
		BossId, bCleared ? TEXT("yes") : TEXT("NO"), Won->bWon ? TEXT("yes") : TEXT("no"), Won->WonDay,
		OwedAfterTheClear, Settled.Num(), Won->Day(), ClearedBefore, Won->DungeonsCleared,
		Won->FindCataclysmDungeon() ? TEXT("STILL STANDS") : TEXT("is gone"),
		bControlCleared ? TEXT("yes") : TEXT("NO"), Control->bWon ? TEXT("YES") : TEXT("no"), ControlOwedAfterTheClear,
		ControlSettled.Num(), ControlDayBefore, Control->Day()));

	TestTrue(TEXT("the boss dungeon was there to clear"), bCleared);
	TestTrue(TEXT("clearing it wins the run"), Won->bWon);
	TestEqual(TEXT("on day 6, the day the walk had reached"), Won->WonDay, 6);
	TestEqual(TEXT("the walk owes nothing once it is won"), OwedAfterTheClear, 0);
	TestEqual(TEXT("so leaving runs none of its days"), Settled.Num(), 0);
	TestEqual(TEXT("and the run's day stays where it was"), Won->Day(), 2);
	TestEqual(TEXT("the boss counts as one dungeon cleared"), Won->DungeonsCleared, ClearedBefore + 1);
	TestNull(TEXT("and leaves the board"), Won->FindCataclysmDungeon());
	TestFalse(TEXT("and the clock no longer holds a walk"), Won->IsAWalkUnderWay());

	TestTrue(TEXT("CONTROL: the ordinary dungeon was there to clear"), bControlCleared);
	TestFalse(TEXT("CONTROL: clearing an ordinary dungeon wins nothing"), Control->bWon);
	TestEqual(TEXT("CONTROL: and no win day"), Control->WonDay, 0);
	TestEqual(TEXT("CONTROL: its walk still owes its four days after the clear"), ControlOwedAfterTheClear, 4);
	TestEqual(TEXT("CONTROL: and leaving runs all four"), ControlSettled.Num(), 4);
	TestEqual(TEXT("CONTROL: so the run's day moves by four"), Control->Day(), ControlDayBefore + 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossClearedWinsBeginTest,
	"Cataclysm.BossClearedWins.ABegunRunIsNotWonAndCarriesOnlyTheWinLineItIsGiven",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A won run that carries a win line of its own, begun again, is not won and carries no line; the four figures of a
 * line are then exactly what `NoteLastRunWon` is given. So a run begun any way but after a win says nothing about one.
 * Prints "BOSS CLEARED BEGIN".
 */
bool FCataclysmBossClearedWinsBeginTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossClearedWinsTest;

	UCataclysmEmpireRun* Run = MakeRunWithItsBossOpen(/* Seed */ 9);
	const FCataclysmDungeon* Boss = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Boss))
	{
		return false;
	}
	Run->ClearDungeon(Boss->DungeonId);
	Run->NoteLastRunWon(381, 3, ECataclysmType::War, 10);
	if (!TestTrue(TEXT("set-up: the run is won"), Run->bWon)
		|| !TestEqual(TEXT("set-up: and carries a win line"), Run->LastRunWonDay, 381))
	{
		return false;
	}

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten9; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* Seed */ 10, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* DifficultyTier */ 2);
	const bool bWonAfterBegin = Run->bWon;
	const int32 WonDayAfterBegin = Run->WonDay;
	const int32 LineDayAfterBegin = Run->LastRunWonDay;
	const int32 LineTierAfterBegin = Run->LastRunWonTier;
	const ECataclysmType LineCataclysmAfterBegin = Run->LastRunWonCataclysm;
	const int32 LinePointsAfterBegin = Run->LastRunWonPassivePoints;

	Run->NoteLastRunWon(77, 1, ECataclysmType::Death, 0);

	AddInfo(FString::Printf(
		TEXT("BOSS CLEARED BEGIN: after Begin won %s on day %d, line day %d tier %d Cataclysm %d points %d; noted day "
			 "%d tier %d Cataclysm %d points %d"),
		bWonAfterBegin ? TEXT("YES") : TEXT("no"), WonDayAfterBegin, LineDayAfterBegin, LineTierAfterBegin,
		static_cast<int32>(LineCataclysmAfterBegin), LinePointsAfterBegin, Run->LastRunWonDay, Run->LastRunWonTier,
		static_cast<int32>(Run->LastRunWonCataclysm), Run->LastRunWonPassivePoints));

	TestFalse(TEXT("a run begun again is not won"), bWonAfterBegin);
	TestEqual(TEXT("and has no win day"), WonDayAfterBegin, 0);
	TestEqual(TEXT("and carries no win line: no day"), LineDayAfterBegin, 0);
	TestEqual(TEXT("no tier"), LineTierAfterBegin, 0);
	TestEqual(TEXT("no Cataclysm"), static_cast<int32>(LineCataclysmAfterBegin),
			  static_cast<int32>(ECataclysmType::None));
	TestEqual(TEXT("no points"), LinePointsAfterBegin, 0);
	TestEqual(TEXT("the line noted has the day given"), Run->LastRunWonDay, 77);
	TestEqual(TEXT("the tier given"), Run->LastRunWonTier, 1);
	TestEqual(TEXT("the Cataclysm given"), static_cast<int32>(Run->LastRunWonCataclysm),
			  static_cast<int32>(ECataclysmType::Death));
	TestEqual(TEXT("and the points given"), Run->LastRunWonPassivePoints, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunLosingTest,
	"Cataclysm.EmpireRun.LosingTheRunDropsTheOwedDaysAndMarksItLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The empire's half of a death in an arena of the Cataclysm boss dungeon, issue #3034: a tier 1 run at seed 9 opens its
 * boss on day 2; the player walks into it and spends four days of floors, which the walk owes; `LoseTheRun` marks the
 * run lost on day 6, the day the walk had reached, and drops the four days, so leaving runs none and the run's day stays
 * at 2 (the coordinating session's ruling R6 of 2026-12-04, as a win drops them). The boss is not cleared and still
 * stands. Then the run, begun again, is not lost and carries no lost-run line, and the line noted afterwards holds
 * exactly the four figures given.
 *
 * CONTROL: before `LoseTheRun` the run is not lost and the walk owes the four days. Prints "RUN LOST".
 */
bool FCataclysmEmpireRunLosingTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossClearedWinsTest;

	UCataclysmEmpireRun* Run = MakeRunWithItsBossOpen(/* Seed */ 9);
	const FCataclysmDungeon* Boss = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the tier 1 run opened its boss"), Boss)
		|| !TestEqual(TEXT("set-up: on day 2"), Run->Day(), 2))
	{
		return false;
	}
	const int32 BossId = Boss->DungeonId;
	Run->Clock->EnterDungeon(BossId);
	Run->SpendFloorTime(4.0f);
	const bool bLostBefore = Run->bLost;
	const int32 OwedBefore = Run->DaysOwed();

	Run->LoseTheRun();
	const int32 OwedAfter = Run->DaysOwed();
	const TArray<FCataclysmDayReport> Settled = Run->SettleDaysOwed();
	const bool bLost = Run->bLost;
	const int32 LostDay = Run->LostDay;
	const int32 DayAfter = Run->Day();
	const bool bBossStands = Run->FindCataclysmDungeon() != nullptr;

	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten10; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(/* Seed */ 10, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* DifficultyTier */ 2);
	const bool bLostAfterBegin = Run->bLost;
	const int32 LineFiguresAfterBegin =
		Run->LastRunLostDay + Run->LastRunLostTier + Run->LastRunLostArena + Run->LastRunLostArenas + Run->LostDay;
	Run->NoteLastRunLost(412, 3, 2, 3);

	AddInfo(FString::Printf(
		TEXT("RUN LOST: before, lost %s owing %d; after, lost %s on day %d owing %d, %d days run on leaving, the run's "
			 "day %d, the boss %s; begun again lost %s, figures summing %d; noted day %d tier %d arena %d of %d"),
		bLostBefore ? TEXT("YES") : TEXT("no"), OwedBefore, bLost ? TEXT("yes") : TEXT("NO"), LostDay, OwedAfter,
		Settled.Num(), DayAfter, bBossStands ? TEXT("still stands") : TEXT("is GONE"),
		bLostAfterBegin ? TEXT("YES") : TEXT("no"), LineFiguresAfterBegin, Run->LastRunLostDay, Run->LastRunLostTier,
		Run->LastRunLostArena, Run->LastRunLostArenas));

	TestFalse(TEXT("CONTROL: before it, the run is not lost"), bLostBefore);
	TestEqual(TEXT("CONTROL: and the walk owes four days"), OwedBefore, 4);
	TestTrue(TEXT("losing marks the run lost"), bLost);
	TestEqual(TEXT("on day 6, the day the walk had reached"), LostDay, 6);
	TestEqual(TEXT("the walk owes nothing once the run is lost"), OwedAfter, 0);
	TestEqual(TEXT("so leaving runs none of its days"), Settled.Num(), 0);
	TestEqual(TEXT("and the run's day stays where it was"), DayAfter, 2);
	TestTrue(TEXT("the boss was not cleared and still stands"), bBossStands);
	TestFalse(TEXT("a run begun again is not lost"), bLostAfterBegin);
	TestEqual(TEXT("and carries no lost-run figures"), LineFiguresAfterBegin, 0);
	TestEqual(TEXT("the line noted has the day given"), Run->LastRunLostDay, 412);
	TestEqual(TEXT("the tier given"), Run->LastRunLostTier, 3);
	TestEqual(TEXT("the arena given"), Run->LastRunLostArena, 2);
	TestEqual(TEXT("and the arenas given"), Run->LastRunLostArenas, 3);
	return true;
}

// ---------------------------------------------------------------------------
// Empire upgrade points a defeat earns -- issue #52, the first slice
// ---------------------------------------------------------------------------

/**
 * What a defeated dungeon is worth in empire upgrade points, measured by the run. Issue #52, the first slice.
 *
 * THE RULE, `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades, ruled by the owner on 2026-09-06: "points awarded = base
 * points for the dungeon type x (living population / total maximum population)", measured at the instant each dungeon
 * is defeated, with no floor and no cap, the denominator counting every city, fallen or not. The bases are the
 * simulation's, 1, 3, 5 and 25, ruled by the coordinating session on 2026-11-03.
 *
 * EVERY EXPECTED FIGURE IS A LITERAL OR IS BUILT FROM THE MAP'S MAXIMUM, which the share's numerator never touches, for
 * the reason `sim/tests/test_population_scales_empire_points.py` gives: an expectation computed the way the code
 * computes it cannot fail.
 *
 * WHAT IS NOT HERE. Banking the award into the account and showing it: the Cataclysm module's
 * `CataclysmEmpirePointsBankTests.cpp`, under the same prefix.
 *
 * IN THIS FILE AND NOT ONE OF ITS OWN because `tools/tests/test_game_readme_is_true.py` holds the empire module to
 * the files `game/README.md` describes; these are the empire run's own tests, under a prefix of their own.
 */

namespace CataclysmEmpirePointsRunTest
{
	/** A run begun and nothing standing on it: `Begin` lands no wave until the first day is advanced. */
	UCataclysmEmpireRun* MakeRun()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten10; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(1);
		return Run;
	}

	/** The first Outpost that has not fallen, or `INDEX_NONE`. */
	int32 AnOutpost(const UCataclysmEmpireRun& Run)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen)
			{
				return City.CityId;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * One dungeon of this kind on this city, by hand, with its timer: both lists, as a surge fills them. Its timer has
	 * `DaysLeft` to run. Answers its number, or `INDEX_NONE`.
	 */
	int32 Place(UCataclysmEmpireRun& Run, ECataclysmDungeonType Type, int32 CityId, float DaysLeft = 100.0f)
	{
		const FCataclysmCity* City = Run.Map->Find(CityId);
		if (City == nullptr || Run.Clock == nullptr)
		{
			return INDEX_NONE;
		}

		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = Run.NextDungeonId;
		Dungeon.Type = Type;
		Dungeon.SubType = ECataclysmDungeonSubType::None;
		Dungeon.CityId = CityId;
		Dungeon.CityTier = City->Tier;
		Dungeon.Floors = 5;
		Dungeon.ResolveDays = 100.0f;
		Dungeon.SpawnedDay = Run.Day();
		Run.NextDungeonId = Dungeon.DungeonId + 1;
		Run.Dungeons.Add(Dungeon);

		if (!Run.Clock->AddDungeon(Dungeon.DungeonId, Dungeon.Floors)
			|| !Run.Clock->SetResolveDays(Dungeon.DungeonId, 100.0f))
		{
			return INDEX_NONE;
		}
		for (FCataclysmDungeonTimer& Counting : Run.Clock->Timers)
		{
			if (Counting.DungeonId == Dungeon.DungeonId)
			{
				Counting.DaysUntilResolve = DaysLeft;
			}
		}
		return Dungeon.DungeonId;
	}

	/** Every city at half its maximum population: 2,500, 10,000, 30,000 and 75,000 people, all exact in binary. */
	void HalveEveryCity(UCataclysmEmpireRun& Run)
	{
		for (FCataclysmCity& City : Run.Map->Cities)
		{
			City.Population = City.MaxPopulation * 0.5f;
		}
	}
}

// ---------------------------------------------------------------------------
// At full population a defeat is worth its base
// ---------------------------------------------------------------------------

/**
 * An intact empire's defeat of each of the four kinds awards that kind's base exactly: 1, 3, 5 and 25.
 *
 * A FRESH RUN FOR EACH KIND, so no clear before it can move the population a later one reads. A Fallen City dungeon is
 * put on a standing Outpost here, which play never does; `Retake` refuses a city that has not fallen, so the clear
 * changes no population, and the kind's base is what is under test. Prints "BASES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpirePointsBasesTest,
	"Cataclysm.EmpirePoints.ADefeatAtFullPopulationAwardsTheBaseOfEachKind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpirePointsBasesTest::RunTest(const FString&)
{
	using namespace CataclysmEmpirePointsRunTest;

	struct FCase
	{
		ECataclysmDungeonType Type;
		double Expected;
		const TCHAR* Name;
	};
	const FCase Cases[] = {
		{ ECataclysmDungeonType::Basic, 1.0, TEXT("an ordinary dungeon") },
		{ ECataclysmDungeonType::Quest, 3.0, TEXT("a Quest dungeon") },
		{ ECataclysmDungeonType::FallenCity, 5.0, TEXT("a Fallen City") },
		{ ECataclysmDungeonType::Cataclysm, 25.0, TEXT("the Cataclysm boss dungeon") },
	};

	FString Seen;
	for (const FCase& Case : Cases)
	{
		UCataclysmEmpireRun* Run = MakeRun();
		if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Run->Map != nullptr && Run->Clock != nullptr))
		{
			return false;
		}
		TestTrue(TEXT("CONTROL: an intact empire has all of its population living"),
				 Run->LivingPopulationShare() == 1.0);
		TestTrue(TEXT("CONTROL: nothing has been awarded before a defeat"), Run->LastEmpirePointsAwarded == 0.0);

		const int32 DungeonId = Place(*Run, Case.Type, AnOutpost(*Run));
		if (!TestTrue(TEXT("set-up: the dungeon was placed"), DungeonId != INDEX_NONE)
			|| !TestTrue(TEXT("set-up: and it was cleared"), Run->ClearDungeon(DungeonId)))
		{
			return false;
		}

		Seen += FString::Printf(TEXT("%s %g; "), Case.Name, Run->LastEmpirePointsAwarded);
		TestTrue(FString::Printf(TEXT("%s at full population awards its base, %g"), Case.Name, Case.Expected),
				 Run->LastEmpirePointsAwarded == Case.Expected);
	}

	AddInfo(FString::Printf(TEXT("BASES: %s"), *Seen));
	return true;
}

// ---------------------------------------------------------------------------
// The share of the population living scales it
// ---------------------------------------------------------------------------

/**
 * With every city at half its people, an ordinary dungeon awards 0.5 and a Quest dungeon 1.5. Linear: half the
 * population is half the points. Prints "HALF".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpirePointsHalfTest,
	"Cataclysm.EmpirePoints.ADefeatAtHalfTheLivingPopulationAwardsHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpirePointsHalfTest::RunTest(const FString&)
{
	using namespace CataclysmEmpirePointsRunTest;

	UCataclysmEmpireRun* Run = MakeRun();
	if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Run->Map != nullptr && Run->Clock != nullptr))
	{
		return false;
	}
	HalveEveryCity(*Run);

	// THE CONTROL IS ON THE MAP'S OWN TOTALS, NOT ON THE SHARE UNDER TEST.
	TestTrue(TEXT("CONTROL: the living population is exactly half the maximum"),
			 2.0 * Run->Map->TotalPopulation() == Run->Map->TotalMaxPopulation());

	const int32 Outpost = AnOutpost(*Run);
	const int32 Ordinary = Place(*Run, ECataclysmDungeonType::Basic, Outpost);
	const int32 Quest = Place(*Run, ECataclysmDungeonType::Quest, Outpost);
	if (!TestTrue(TEXT("set-up: both dungeons were placed"), Ordinary != INDEX_NONE && Quest != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: the ordinary one was cleared"), Run->ClearDungeon(Ordinary)))
	{
		return false;
	}
	const double FromOrdinary = Run->LastEmpirePointsAwarded;

	if (!TestTrue(TEXT("set-up: the Quest one was cleared"), Run->ClearDungeon(Quest)))
	{
		return false;
	}
	const double FromQuest = Run->LastEmpirePointsAwarded;

	AddInfo(FString::Printf(TEXT("HALF: ordinary %g, Quest %g"), FromOrdinary, FromQuest));
	TestTrue(TEXT("an ordinary dungeon at half the population awards 0.5"), FromOrdinary == 0.5);
	TestTrue(TEXT("a Quest dungeon at half the population awards 1.5"), FromQuest == 1.5);
	return true;
}

/**
 * A Fallen City's defeat is measured BEFORE the city it retakes gets half its people back.
 *
 * ONE OUTPOST FALLEN, ITS PEOPLE GONE: the share is every other city's people over every city's maximum, the fallen one
 * included. Clearing its Fallen City dungeon retakes it, which gives it half its maximum back. The award is the share
 * before that, 5 x (all - outpost) / all, and not the share after it, 5 x (all - outpost / 2) / all. Built from the
 * map's maximum. Prints "FALLEN CITY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpirePointsBeforeRetakeTest,
	"Cataclysm.EmpirePoints.AFallenCitysDefeatIsMeasuredBeforeItsCityIsRetaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpirePointsBeforeRetakeTest::RunTest(const FString&)
{
	using namespace CataclysmEmpirePointsRunTest;

	UCataclysmEmpireRun* Run = MakeRun();
	if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Run->Map != nullptr && Run->Clock != nullptr))
	{
		return false;
	}

	const int32 Outpost = AnOutpost(*Run);
	FCataclysmCity* City = Run->Map->FindMutable(Outpost);
	if (!TestNotNull(TEXT("set-up: an Outpost was found"), City))
	{
		return false;
	}
	const double All = Run->Map->TotalMaxPopulation();
	const double OutpostMax = City->MaxPopulation;
	City->bFallen = true;
	City->Defence = 0.0f;
	City->Population = 0.0f;

	const int32 DungeonId = Place(*Run, ECataclysmDungeonType::FallenCity, Outpost);
	if (!TestTrue(TEXT("set-up: the Fallen City dungeon was placed"), DungeonId != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: and cleared"), Run->ClearDungeon(DungeonId)))
	{
		return false;
	}

	const double Before = 5.0 * (All - OutpostMax) / All;
	const double After = 5.0 * (All - 0.5 * OutpostMax) / All;
	AddInfo(FString::Printf(TEXT("FALLEN CITY: awarded %.9f; the share before the retake gives %.9f, after it %.9f; "
								 "the city is %s"),
							Run->LastEmpirePointsAwarded, Before, After, City->bFallen ? TEXT("still fallen") : TEXT("retaken")));

	TestFalse(TEXT("CONTROL: the clear retook the city"), City->bFallen);
	TestTrue(TEXT("CONTROL: the retake gave it half its people back"), City->Population == 0.5f * City->MaxPopulation);
	TestEqual(TEXT("the award is the share before the retake"), Run->LastEmpirePointsAwarded, Before, 1.0e-9);
	TestTrue(TEXT("and not the share after it"), FMath::Abs(Run->LastEmpirePointsAwarded - After) > 1.0e-3);
	return true;
}

// ---------------------------------------------------------------------------
// What awards nothing
// ---------------------------------------------------------------------------

/**
 * A dungeon whose timer runs out hits its city and leaves, and nothing is awarded for it: only `ClearDungeon` awards,
 * and a resolve never reaches it. And a clear that clears nothing awards nothing, so the award a caller reads after it
 * is that call's and not the last one's. Prints "NOTHING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpirePointsNothingTest,
	"Cataclysm.EmpirePoints.AResolveAndARefusedClearAwardNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpirePointsNothingTest::RunTest(const FString&)
{
	using namespace CataclysmEmpirePointsRunTest;

	UCataclysmEmpireRun* Run = MakeRun();
	if (!TestTrue(TEXT("set-up: the run has a map and a clock"), Run->Map != nullptr && Run->Clock != nullptr))
	{
		return false;
	}

	// THE FIRST WAVE LANDS ON DAY ONE; it is cleared out of the way so the resolve below is the only thing that day.
	Run->AdvanceDay();
	Run->Dungeons.Empty();
	Run->Clock->Timers.Empty();

	// A RESOLVE: half a day left on the timer, so the next day runs it out.
	const int32 Detonated = Run->DungeonsDetonated;
	const int32 Resolving = Place(*Run, ECataclysmDungeonType::Basic, AnOutpost(*Run), 0.5f);
	if (!TestTrue(TEXT("set-up: the resolving dungeon was placed"), Resolving != INDEX_NONE))
	{
		return false;
	}
	Run->AdvanceDay();
	const double AfterTheResolve = Run->LastEmpirePointsAwarded;

	TestEqual(TEXT("CONTROL: the dungeon hit its city"), Run->DungeonsDetonated, Detonated + 1);
	TestNull(TEXT("CONTROL: and left the map"), Run->FindDungeon(Resolving));
	TestTrue(TEXT("a resolve awards nothing"), AfterTheResolve == 0.0);

	// A CLEAR, THEN A CLEAR OF A DUNGEON THAT IS NOT THERE.
	const int32 Cleared = Place(*Run, ECataclysmDungeonType::Quest, AnOutpost(*Run));
	if (!TestTrue(TEXT("set-up: a Quest dungeon was placed"), Cleared != INDEX_NONE)
		|| !TestTrue(TEXT("set-up: and cleared"), Run->ClearDungeon(Cleared)))
	{
		return false;
	}
	const double AfterTheClear = Run->LastEmpirePointsAwarded;
	const bool bRefused = !Run->ClearDungeon(9999);
	const double AfterTheRefusal = Run->LastEmpirePointsAwarded;

	AddInfo(FString::Printf(TEXT("NOTHING: after the resolve %g; after a clear %g; after a refused clear %g"),
							AfterTheResolve, AfterTheClear, AfterTheRefusal));
	TestTrue(TEXT("CONTROL: the clear awarded something"), AfterTheClear > 0.0);
	TestTrue(TEXT("CONTROL: clearing a dungeon that is not there is refused"), bRefused);
	TestTrue(TEXT("a refused clear awards nothing"), AfterTheRefusal == 0.0);
	return true;
}

/**
 * The award is the formula with no floor and no cap: nobody living is worth nothing, an empire with no population at
 * all is worth nothing rather than a division by zero, and a share above one -- which nothing in play produces -- is
 * not cut back. Prints "SHAPE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpirePointsShapeTest,
	"Cataclysm.EmpirePoints.TheAwardIsLinearWithNoFloorAndNoCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpirePointsShapeTest::RunTest(const FString&)
{
	using Run = UCataclysmEmpireRun;

	const double Nobody = Run::EmpirePointsFor(ECataclysmDungeonType::Quest, 0.0, 610000.0);
	const double NoEmpire = Run::EmpirePointsFor(ECataclysmDungeonType::Quest, 0.0, 0.0);
	const double Quarter = Run::EmpirePointsFor(ECataclysmDungeonType::Cataclysm, 152500.0, 610000.0);
	const double Over = Run::EmpirePointsFor(ECataclysmDungeonType::Basic, 3.0, 2.0);

	AddInfo(FString::Printf(TEXT("SHAPE: nobody %g; no empire %g; a quarter of the boss %g; a share of 1.5 %g"),
							Nobody, NoEmpire, Quarter, Over));
	TestTrue(TEXT("no floor: nobody living is worth nothing"), Nobody == 0.0);
	TestTrue(TEXT("an empire with no population is worth nothing, not a division by zero"), NoEmpire == 0.0);
	TestTrue(TEXT("linear: a quarter of the population is a quarter of the boss's 25"), Quarter == 6.25);
	TestTrue(TEXT("no cap: a share of 1.5 is 1.5 times the base"), Over == 1.5);
	return true;
}


// ---------------------------------------------------------------------------
// What each hit took, and what the days away did -- issue #2733 slice 3
//
// The coordinating session's ruling of 2026-11-17 (Q6): the day report records each hit with what it actually took
// (`FCataclysmDayReport::Hits`), ADDITIVE ONLY -- nothing the day loop computes changes, which every other test in this
// file, run unchanged, is the check of -- and the run keeps what the days of the last walk did
// (`UCataclysmEmpireRun::NoteDaysAway`), for the empire map's summary of them.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunHitsAddUpTest,
	"Cataclysm.EmpireRun.EachDaysHitsAddUpToWhatEachCityLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every day's `Hits` add up, city by city, to what that city's defence and people fell by over the day, and a city that
 * fell that day has exactly one hit marked as felling it. Two Heretic runs, seeds 11 and 23, for up to 400 days each or
 * until lost. A run begun fresh has no city upgrade, so nothing repairs a city during a day and a hit is the only thing
 * that lowers one; the figures are compared to a hundredth. CONTROL: ordinary hits were seen, and the counts of every
 * kind are printed. Prints "HITS ADD UP".
 */
bool FCataclysmEmpireRunHitsAddUpTest::RunTest(const FString& Parameters)
{
	int32 Days = 0;
	int32 Ordinary = 0;
	int32 Quest = 0;
	int32 Siege = 0;
	int32 Felled = 0;
	int32 Fallen = 0;
	int32 Wrong = 0;
	int32 FallsWrong = 0;
	FString FirstWrong;

	for (const int32 Seed : {11, 23})
	{
		UCataclysmEmpireRun* Run = CataclysmEmpireRunTest::MakeRun(Seed, ECataclysmSurgeMode::Static, 2);
		if (!TestNotNull(TEXT("set-up: the run began"), Run->Map.Get()))
		{
			return false;
		}
		for (int32 Day = 0; Day < 400 && !Run->IsLost(); ++Day)
		{
			TMap<int32, FVector2D> Before;
			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				Before.Add(City.CityId, FVector2D(City.Defence, City.Population));
			}

			const FCataclysmDayReport Report = Run->AdvanceDay();
			++Days;

			TMap<int32, FVector2D> Summed;
			TMap<int32, int32> FellingHits;
			for (const FCataclysmCityHit& Hit : Report.Hits)
			{
				FVector2D& Total = Summed.FindOrAdd(Hit.CityId, FVector2D::ZeroVector);
				Total += FVector2D(Hit.DefenceLost, Hit.PopulationLost);
				FellingHits.FindOrAdd(Hit.CityId, 0) += Hit.bFelledTheCity ? 1 : 0;
				Ordinary += Hit.Kind == ECataclysmCityHitKind::Ordinary ? 1 : 0;
				Quest += Hit.Kind == ECataclysmCityHitKind::QuestTimer ? 1 : 0;
				Siege += Hit.Kind == ECataclysmCityHitKind::SiegeShare ? 1 : 0;
				Felled += Hit.bFelledTheCity ? 1 : 0;
			}

			for (const FCataclysmCity& City : Run->Map->Cities)
			{
				// FOUND RATHER THAN `FindRef`, whose default would be an `FVector2D` constructed with nothing in it.
				const FVector2D* WasFound = Before.Find(City.CityId);
				const FVector2D* HitsFound = Summed.Find(City.CityId);
				const FVector2D Lost =
					(WasFound ? *WasFound : FVector2D::ZeroVector) - FVector2D(City.Defence, City.Population);
				const FVector2D Hits = HitsFound ? *HitsFound : FVector2D::ZeroVector;
				if (!FMath::IsNearlyEqual(Lost.X, Hits.X, 0.01) || !FMath::IsNearlyEqual(Lost.Y, Hits.Y, 0.01))
				{
					++Wrong;
					if (FirstWrong.IsEmpty())
					{
						FirstWrong = FString::Printf(TEXT("seed %d day %d city %d lost %.2f defence and %.2f people, its "
														  "hits say %.2f and %.2f"),
													 Seed, Report.Day, City.CityId, Lost.X, Lost.Y, Hits.X, Hits.Y);
					}
				}
			}
			for (const int32 CityId : Report.Fallen)
			{
				++Fallen;
				FallsWrong += FellingHits.FindRef(CityId) == 1 ? 0 : 1;
			}
		}
	}

	AddInfo(FString::Printf(TEXT("HITS ADD UP: %d days; hits %d ordinary, %d Quest timer, %d Siege share, %d felling; %d "
								 "falls, %d without exactly one felling hit; %d city-days wrong%s%s"),
							Days, Ordinary, Quest, Siege, Felled, Fallen, FallsWrong, Wrong,
							FirstWrong.IsEmpty() ? TEXT("") : TEXT(", the first: "), *FirstWrong));

	TestTrue(TEXT("CONTROL: ordinary hits were dealt"), Ordinary > 0);
	TestEqual(TEXT("every city's hits add up to what it lost, every day"), Wrong, 0);
	TestEqual(TEXT("and every city that fell has exactly one hit that felled it"), FallsWrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunDaysAwayTest,
	"Cataclysm.EmpireRun.TheDaysAwayAreTotalledFromTheDaysOwnReports",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `NoteDaysAway` totals the reports it is given: each city once, in the order first hit, its losses summed; a hit that
 * took nothing, added no Void stack and felled nothing left out; every city that fell once; the days a surge fired counted, and the
 * dungeons they landed summed. CONTROL: a run begun has no walk ended. Prints "DAYS AWAY".
 */
bool FCataclysmEmpireRunDaysAwayTest::RunTest(const FString& Parameters)
{
	UCataclysmEmpireRun* Run = CataclysmEmpireRunTest::MakeRun(7);
	const bool bEndedBefore = Run->LastDaysAway.HasEnded();

	auto AHit = [](int32 CityId, float Defence, float People, bool bFelled)
	{
		FCataclysmCityHit Hit;
		Hit.CityId = CityId;
		Hit.DefenceLost = Defence;
		Hit.PopulationLost = People;
		Hit.bFelledTheCity = bFelled;
		return Hit;
	};
	// A VOID DUNGEON'S HIT TAKES NO POINTS AND ADDS STACKS; it was left out until 2026-12-30.
	auto AVoidHit = [](int32 CityId, int32 Stacks)
	{
		FCataclysmCityHit Hit;
		Hit.CityId = CityId;
		Hit.VoidStacksAdded = Stacks;
		return Hit;
	};

	TArray<FCataclysmDayReport> Reports;
	FCataclysmDayReport& First = Reports.AddDefaulted_GetRef();
	First.Hits = {AHit(4, 100.0f, 200.0f, false), AHit(9, 0.0f, 0.0f, false)};
	FCataclysmDayReport& Second = Reports.AddDefaulted_GetRef();
	Second.Hits = {AHit(12, 50.0f, 75.0f, true), AHit(4, 25.0f, 30.0f, false)};
	Second.Fallen = {12};
	Second.bSurged = true;
	Second.Surges = 1; // A day a surge fired on, as `FireSurge` writes it: the days away count this since issue #2865.
	Second.SurgeDungeons = 6;
	FCataclysmDayReport& Third = Reports.AddDefaulted_GetRef();
	Third.Hits = {AVoidHit(15, 3), AVoidHit(15, 2), AVoidHit(4, 1)};
	Third.Fallen = {12};

	Run->NoteDaysAway(3, 9, Reports, /*bEndedInAClear*/ true);
	const FCataclysmDaysAway& Away = Run->LastDaysAway;

	FString Cities;
	for (const FCataclysmCityLosses& City : Away.Cities)
	{
		Cities += FString::Printf(TEXT("[%d %.0f %.0f]"), City.CityId, City.DefenceLost, City.PopulationLost);
	}
	AddInfo(FString::Printf(TEXT("DAYS AWAY: before, ended %s; days %d to %d, by a clear %s; cities %s; fallen %d; surges "
								 "%d bringing %d"),
							bEndedBefore ? TEXT("YES") : TEXT("no"), Away.FromDay, Away.ToDay,
							Away.bEndedInAClear ? TEXT("yes") : TEXT("NO"), *Cities, Away.Fallen.Num(), Away.Surges,
							Away.SurgeDungeons));

	TestFalse(TEXT("CONTROL: a run begun has no walk ended"), bEndedBefore);
	TestTrue(TEXT("a walk has ended"), Away.HasEnded());
	TestEqual(TEXT("left on day 3"), Away.FromDay, 3);
	TestEqual(TEXT("back on day 9"), Away.ToDay, 9);
	TestTrue(TEXT("by a clear"), Away.bEndedInAClear);
	if (TestEqual(TEXT("three cities were hit; the hit that did nothing is left out"), Away.Cities.Num(), 3))
	{
		TestEqual(TEXT("the first hit first"), Away.Cities[0].CityId, 4);
		TestEqual(TEXT("its defence summed over its two hits"), Away.Cities[0].DefenceLost, 125.0f);
		TestEqual(TEXT("and its people"), Away.Cities[0].PopulationLost, 230.0f);
		TestEqual(TEXT("and the Void stack another added"), Away.Cities[0].VoidStacksAdded, 1);
		TestEqual(TEXT("then the city that fell"), Away.Cities[1].CityId, 12);
		TestEqual(TEXT("**then the city the Void hit twice**"), Away.Cities[2].CityId, 15);
		TestEqual(TEXT("**with its five stacks**"), Away.Cities[2].VoidStacksAdded, 5);
	}
	TestTrue(TEXT("the city that fell is listed once"), Away.Fallen == TArray<int32>({12}));
	TestEqual(TEXT("one surge"), Away.Surges, 1);
	TestEqual(TEXT("bringing six"), Away.SurgeDungeons, 6);
	return true;
}

/**
 * The forecast a press that spends days in the capital warns with, issue #2857: the dungeons whose timers run out
 * within those days, soonest first, each on the day it runs out and with the city it would hit; and the days, run, run
 * those timers out on those days and hit those cities. A Scout Parties bonus dungeon whose timer runs out is not
 * forecast: it leaves with no consequence. No days, or fewer, forecast nothing. Prints "TIMERS FORECAST".
 *
 * THE TIMERS ARE SET BY HAND on the opening wave of seed 2857, so the days are known whatever the seed rolled: two
 * ordinary dungeons on standing cities due after 2 and 4 days, a third made a bonus dungeon due after 1, and every other
 * timer pushed to 60.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireRunTimersForecastTest,
	"Cataclysm.EmpireRun.TheTimersForecastToRunOutAreTheOnesTheDaysRunOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireRunTimersForecastTest::RunTest(const FString& Parameters)
{
	UCataclysmEmpireRun* Run = CataclysmEmpireRunTest::MakeRun(2857);
	Run->FireOpeningSurge();

	int32 Sooner = INDEX_NONE;
	int32 Later = INDEX_NONE;
	int32 Bonus = INDEX_NONE;
	for (FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		const FCataclysmCity* City = Run->Map != nullptr ? Run->Map->Find(Dungeon.CityId) : nullptr;
		if (Dungeon.Type != ECataclysmDungeonType::Basic || Dungeon.bBonus || City == nullptr || City->bFallen)
		{
			continue;
		}
		if (Sooner == INDEX_NONE)
		{
			Sooner = Dungeon.DungeonId;
		}
		// ON ANOTHER CITY, so the sooner's hit cannot fell the later's city and take it before its day.
		else if (Later == INDEX_NONE && Dungeon.CityId != Run->FindDungeon(Sooner)->CityId)
		{
			Later = Dungeon.DungeonId;
		}
		else if (Bonus == INDEX_NONE && Later != INDEX_NONE)
		{
			Bonus = Dungeon.DungeonId;
			Dungeon.bBonus = true;
		}
	}
	if (!TestTrue(TEXT("set-up: the opening wave stands three ordinary dungeons on standing cities"),
				  Run->Clock != nullptr && Sooner != INDEX_NONE && Later != INDEX_NONE && Bonus != INDEX_NONE))
	{
		return false;
	}
	for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
	{
		Timer.DaysUntilResolve = Timer.DungeonId == Sooner ? 2.0f
			: Timer.DungeonId == Later					   ? 4.0f
			: Timer.DungeonId == Bonus					   ? 1.0f
														   : 60.0f;
	}
	const int32 Today = Run->Day();
	const int32 SoonerCity = Run->FindDungeon(Sooner)->CityId;
	const int32 LaterCity = Run->FindDungeon(Later)->CityId;

	const TArray<FCataclysmTimerForecast> WithinOne = Run->TimersRunningOutWithin(1);
	const TArray<FCataclysmTimerForecast> WithinTwo = Run->TimersRunningOutWithin(2);
	const TArray<FCataclysmTimerForecast> WithinFour = Run->TimersRunningOutWithin(4);

	// THE DAYS THEMSELVES, and the day each timer ran out on and each city was hit on.
	const TArray<FCataclysmDayReport> Reports = Run->AdvanceDays(4);
	const auto RanOutOn = [&Reports](int32 DungeonId)
	{
		for (const FCataclysmDayReport& Report : Reports)
		{
			if (Report.Resolved.Contains(DungeonId))
			{
				return Report.Day;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};
	const auto HitOn = [&Reports](int32 CityId, int32 Day)
	{
		for (const FCataclysmDayReport& Report : Reports)
		{
			if (Report.Day == Day
				&& Report.Hits.ContainsByPredicate([CityId](const FCataclysmCityHit& Hit) { return Hit.CityId == CityId; }))
			{
				return true;
			}
		}
		return false;
	};

	AddInfo(FString::Printf(TEXT("TIMERS FORECAST: day %d; dungeons %d (city %d) due in 2, %d (city %d) in 4, bonus %d in 1; "
								 "within 1: %d, within 2: %d, within 4: %d; ran out on days %d, %d and %d"),
							Today, Sooner, SoonerCity, Later, LaterCity, Bonus, WithinOne.Num(), WithinTwo.Num(),
							WithinFour.Num(), RanOutOn(Sooner), RanOutOn(Later), RanOutOn(Bonus)));

	TestEqual(TEXT("within one day, nothing: the bonus dungeon due then leaves with no consequence"), WithinOne.Num(), 0);
	if (TestEqual(TEXT("within two days, one timer"), WithinTwo.Num(), 1))
	{
		TestEqual(TEXT("the one due after two"), WithinTwo[0].DungeonId, Sooner);
		TestEqual(TEXT("running out two days on"), WithinTwo[0].Day, Today + 2);
		TestEqual(TEXT("and hitting the city it stands on"), WithinTwo[0].CityId, SoonerCity);
	}
	if (TestEqual(TEXT("within four days, two"), WithinFour.Num(), 2))
	{
		TestEqual(TEXT("the sooner first"), WithinFour[0].DungeonId, Sooner);
		TestEqual(TEXT("then the later"), WithinFour[1].DungeonId, Later);
		TestEqual(TEXT("running out four days on"), WithinFour[1].Day, Today + 4);
		TestEqual(TEXT("and hitting its own city"), WithinFour[1].CityId, LaterCity);
	}
	TestEqual(TEXT("no days forecast nothing"), Run->TimersRunningOutWithin(0).Num(), 0);
	TestEqual(TEXT("nor do fewer"), Run->TimersRunningOutWithin(-3).Num(), 0);

	TestEqual(TEXT("the sooner timer ran out on its forecast day"), RanOutOn(Sooner), Today + 2);
	TestTrue(TEXT("and its city was hit that day"), HitOn(SoonerCity, Today + 2));
	TestEqual(TEXT("the later on its"), RanOutOn(Later), Today + 4);
	TestTrue(TEXT("and its city that day"), HitOn(LaterCity, Today + 4));
	TestEqual(TEXT("CONTROL: the bonus dungeon's timer did run out, on the first day, and was not forecast"),
			  RanOutOn(Bonus), Today + 1);
	return true;
}

// ---------------------------------------------------------------------------
// Every wave brings a Quest dungeon that still counts -- the owner, 2026-12-27
// ---------------------------------------------------------------------------

namespace CataclysmEveryWaveQuestTest
{
	constexpr int32 HolderId = 9890;
	constexpr int32 FellerId = 9891;

	/** The Quest dungeons `Sender` sent among those `Report` landed, Death's lair on a fall left out: no wave sent it. */
	int32 QuestsOf(const UCataclysmEmpireRun& Run, const FCataclysmDayReport& Report, ECataclysmType Sender)
	{
		int32 Quests = 0;
		for (const int32 DungeonId : Report.Spawned)
		{
			const FCataclysmDungeon* Landed = Run.FindDungeon(DungeonId);
			Quests += Landed != nullptr && Landed->Type == ECataclysmDungeonType::Quest && Landed->Cataclysm == Sender
				&& !Report.LairOnAFall.Contains(DungeonId) ? 1 : 0;
		}
		return Quests;
	}

	/** Nothing on the map, and the clock's next surge 500 days off. */
	void Clear(UCataclysmEmpireRun& Run)
	{
		Run.Dungeons.Empty();
		Run.Clock->Timers.Empty();
		Run.Surges->NextSurgeDay = static_cast<float>(Run.Day() + 500);
	}

	/** The next day's report, on a map holding one ordinary dungeon that never runs out, with the clock's surge due. */
	FCataclysmDayReport ScheduledWave(UCataclysmEmpireRun& Run)
	{
		Clear(Run);
		CataclysmEmpireRunTest::HoldTheBoard(Run, HolderId);
		Run.Surges->NextSurgeDay = static_cast<float>(Run.Day() + 1);
		return Run.AdvanceDay();
	}
}

/**
 * The first wave of a run, the clock's, an empty map's and a fall's each bring at least one Quest dungeon that counts,
 * on 40 seeds. The rolls alone gave none in about a fifth of first waves and more than half of a fall's.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryWaveQuestTest,
	"Cataclysm.EmpireRun.EveryWaveBringsAQuestDungeonThatStillCounts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEveryWaveQuestTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEveryWaveQuestTest;
	enum EWave : int32 { Opening, Scheduled, EmptyBoard, CityFall, WaveCount };
	const TCHAR* const Names[WaveCount] = {TEXT("the first wave"), TEXT("the clock's wave"), TEXT("an empty map's wave"),
										   TEXT("a fall's wave")};
	int32 Seen[WaveCount] = {};
	int32 WithoutOne[WaveCount] = {};

	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		CataclysmTestRun::BeginFacing(*Run, {ECataclysmType::Death, ECataclysmType::Void}, Seed);
		const auto Note = [&](EWave Wave, const FCataclysmDayReport& Report)
		{
			Seen[Wave] += Report.Surges;
			WithoutOne[Wave] += QuestsOf(*Run, Report, ECataclysmType::Death) + QuestsOf(*Run, Report, ECataclysmType::Void)
				> 0 ? 0 : 1;
		};

		Note(Opening, Run->AdvanceDay());
		Note(Scheduled, ScheduledWave(*Run));

		Clear(*Run);
		Note(EmptyBoard, Run->AdvanceDay());

		Clear(*Run);
		CataclysmEmpireRunTest::HoldTheBoard(*Run, HolderId);
		const int32 CityId = Run->Map->ExposedCities()[0];
		CataclysmEmpireRunTest::PlaceDungeon(*Run, FellerId, ECataclysmDungeonType::Basic, ECataclysmDungeonSubType::None,
											 *Run->Map->Find(CityId), 1.0f);
		CataclysmEmpireRunTest::GiveDamageAndDaysLeft(*Run, FellerId, 1000000.0f, 0.0f, 1.0f);
		const FCataclysmDayReport Fell = Run->AdvanceDay();
		TestTrue(FString::Printf(TEXT("set-up: the city fell on seed %d"), Seed), Fell.Fallen.Contains(CityId));
		Note(CityFall, Fell);
	}

	for (int32 Wave = 0; Wave < WaveCount; ++Wave)
	{
		AddInfo(FString::Printf(TEXT("%s: %d seen, %d without a Quest dungeon that counts"), Names[Wave], Seen[Wave],
								WithoutOne[Wave]));
		TestEqual(FString::Printf(TEXT("set-up: %s came once a seed"), Names[Wave]), Seen[Wave], 40);
		TestEqual(FString::Printf(TEXT("%s always brings one"), Names[Wave]), WithoutOne[Wave], 0);
	}
	return true;
}

/**
 * It counts for a Cataclysm that still needs it: not one whose boss has died, nor one whose objectives are complete.
 * The first case is the owner's run of 2026-12-26: Death's boss dead, the Void at 1. CONTROL: when nobody needs one the
 * rolls are left alone, so some waves bring none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryWaveQuestWhoTest,
	"Cataclysm.EmpireRun.TheQuestDungeonAWaveOwesIsOfACataclysmThatStillNeedsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEveryWaveQuestWhoTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmEveryWaveQuestTest;

	int32 WithoutTheVoids = 0;
	int32 WithoutTheVoidsWhileDeathLives = 0;
	int32 NobodyNeedsOneAndNoneCame = 0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		const auto Make = [Seed](bool bDeathStopped, bool bVoidComplete)
		{
			UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
			CataclysmTestRun::BeginFacing(*Run, {ECataclysmType::Death, ECataclysmType::Void}, Seed);
			Run->AdvanceDay();
			Run->QuestObjectivesByCataclysm.Add(ECataclysmType::Death, Run->QuestObjectivesToFinish(ECataclysmType::Death));
			Run->QuestObjectivesByCataclysm.Add(
				ECataclysmType::Void, bVoidComplete ? Run->QuestObjectivesToFinish(ECataclysmType::Void) : 1);
			if (bDeathStopped)
			{
				Run->StoppedCataclysms = {ECataclysmType::Death};
			}
			return Run;
		};

		UCataclysmEmpireRun* Owners = Make(true, false);
		WithoutTheVoids += QuestsOf(*Owners, ScheduledWave(*Owners), ECataclysmType::Void) > 0 ? 0 : 1;

		UCataclysmEmpireRun* DeathLives = Make(false, false);
		WithoutTheVoidsWhileDeathLives += QuestsOf(*DeathLives, ScheduledWave(*DeathLives), ECataclysmType::Void) > 0 ? 0 : 1;

		UCataclysmEmpireRun* Nobody = Make(false, true);
		const FCataclysmDayReport Report = ScheduledWave(*Nobody);
		NobodyNeedsOneAndNoneCame += QuestsOf(*Nobody, Report, ECataclysmType::Death)
			+ QuestsOf(*Nobody, Report, ECataclysmType::Void) > 0 ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("40 waves each: without one of the Void's with Death's boss dead %d, with Death complete and "
								 "alive %d; without any when nobody needs one %d"),
							WithoutTheVoids, WithoutTheVoidsWhileDeathLives, NobodyNeedsOneAndNoneCame));
	TestEqual(TEXT("Death's boss dead: every wave brings one of the Void's"), WithoutTheVoids, 0);
	TestEqual(TEXT("Death complete, its boss alive: every wave still brings one of the Void's"),
			  WithoutTheVoidsWhileDeathLives, 0);
	TestTrue(TEXT("CONTROL: nobody needs one, so some waves bring none"), NobodyNeedsOneAndNoneCame > 0);

	// WHO IS ASKED FIRST: the smallest share done, a tie in the run's order, and nobody who needs none.
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	CataclysmTestRun::BeginFacing(*Run, {ECataclysmType::Death, ECataclysmType::Void}, 1);
	TestTrue(TEXT("on a tie, the run's order"), Run->CataclysmsStillNeedingQuests()
		== TArray<ECataclysmType>({ECataclysmType::Death, ECataclysmType::Void}));
	Run->QuestObjectivesByCataclysm.Add(ECataclysmType::Death, 1);
	TestTrue(TEXT("the one furthest behind first"), Run->CataclysmsStillNeedingQuests()
		== TArray<ECataclysmType>({ECataclysmType::Void, ECataclysmType::Death}));
	Run->QuestObjectivesByCataclysm.Add(ECataclysmType::Void, Run->QuestObjectivesToFinish(ECataclysmType::Void));
	TestTrue(TEXT("not a complete one"),
			 Run->CataclysmsStillNeedingQuests() == TArray<ECataclysmType>({ECataclysmType::Death}));
	Run->StoppedCataclysms = {ECataclysmType::Death};
	TestTrue(TEXT("nor a stopped one"), Run->CataclysmsStillNeedingQuests().IsEmpty());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
