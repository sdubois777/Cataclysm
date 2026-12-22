// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmCityUpgrade.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Dungeons with the same days left are taken in the order they arrived, by the three places that take the soonest
 * first: the city screen's list, the city upgrade that removes a share of a city's dungeons, and the cleanse. All three
 * read `UCataclysmEmpireRun::SortSoonestFirst`. Timers are whole days since 2026-12-21, so such ties are common.
 *
 * EVERY CASE HERE IS A REAL TIE OF THREE. The three places called the engine's `TArray::Sort` with the days alone until
 * this, and that sort does not keep tied items in the order they came.
 */

namespace CataclysmTiedDungeonsTest
{
	/** A run at difficulty tier 3, the lowest the cleanse is offered at, with nothing standing on the map. */
	UCataclysmEmpireRun* MakeClearedRun()
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
		Run->Begin(/* InSeed */ 2838, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, /* DifficultyTier */ 3);
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		return Run;
	}

	/** An ordinary dungeon with a chosen depth and timer, written to the run and the clock together. */
	void PlaceDungeon(UCataclysmEmpireRun& Run, int32 CityId, int32 DungeonId, int32 Floors, float ResolveDays)
	{
		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.CityId = CityId;
		Dungeon.Type = ECataclysmDungeonType::Basic;
		Dungeon.Floors = Floors;
		Dungeon.ResolveDays = ResolveDays;
		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	/** The first city that is neither the Pillar nor fallen, or `INDEX_NONE`. */
	int32 AnOrdinaryCity(const UCataclysmEmpireRun& Run)
	{
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.CityId != Run.Map->PillarId && !City.bFallen)
			{
				return City.CityId;
			}
		}
		return INDEX_NONE;
	}

	/** Dungeon identifiers as text, "701 702 703". */
	FString Named(const TArray<int32>& DungeonIds)
	{
		return FString::JoinBy(DungeonIds, TEXT(" "), [](const int32 Id) { return FString::FromInt(Id); });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTiedDungeonsScreenTest,
	"Cataclysm.TiedDungeons.TheCityScreenListsThemInTheOrderTheyArrived",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three dungeons due in 12 days and a fourth, the last to arrive, due in 9. The fourth is listed first, because days
 * decide before arrival does, and the three follow in the order they arrived. Each line stands for the dungeon at the
 * same place in the list of identifiers, read by its floors. Prints "TIED SCREEN".
 */
bool FCataclysmTiedDungeonsScreenTest::RunTest(const FString&)
{
	using namespace CataclysmTiedDungeonsTest;

	UCataclysmEmpireRun* Run = MakeClearedRun();
	const int32 CityId = AnOrdinaryCity(*Run);
	PlaceDungeon(*Run, CityId, 701, /* Floors */ 11, /* ResolveDays */ 12.0f);
	PlaceDungeon(*Run, CityId, 702, /* Floors */ 12, /* ResolveDays */ 12.0f);
	PlaceDungeon(*Run, CityId, 703, /* Floors */ 13, /* ResolveDays */ 12.0f);
	PlaceDungeon(*Run, CityId, 704, /* Floors */ 14, /* ResolveDays */ 9.0f);

	const TArray<int32> Ids = UCataclysmCityScreenLayout::DungeonIdsFor(Run, CityId);
	const TArray<FString> Lines = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
	AddInfo(FString::Printf(TEXT("TIED SCREEN: %s; %s"), *Named(Ids), *FString::Join(Lines, TEXT(" | "))));

	TestEqual(TEXT("set-up: the three are tied"), Run->Clock->DaysUntilResolveFor(701),
			  Run->Clock->DaysUntilResolveFor(703));
	TestEqual(TEXT("the soonest, then the tied three as they arrived"), Named(Ids), FString(TEXT("704 701 702 703")));
	if (TestEqual(TEXT("a line for each"), Lines.Num(), 4))
	{
		TestTrue(TEXT("the first line is the soonest dungeon's"), Lines[0].Contains(TEXT("14 floors")));
		TestTrue(TEXT("the second is the first arrival's"), Lines[1].Contains(TEXT("11 floors")));
		TestTrue(TEXT("the third is the second arrival's"), Lines[2].Contains(TEXT("12 floors")));
		TestTrue(TEXT("the fourth is the third arrival's"), Lines[3].Contains(TEXT("13 floors")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTiedDungeonsRemoveTest,
	"Cataclysm.TiedDungeons.TheUpgradeThatRemovesAShareTakesTheFirstToArrive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three dungeons due in 20 days and one in 50. A quarter of four is one, and it is the first of the tied three to have
 * arrived. The empire tree's removal, `TheWarlordsDungeonOn`, names the same one beforehand. Prints "TIED REMOVE".
 */
bool FCataclysmTiedDungeonsRemoveTest::RunTest(const FString&)
{
	using namespace CataclysmTiedDungeonsTest;

	UCataclysmEmpireRun* Run = MakeClearedRun();
	const int32 CityId = AnOrdinaryCity(*Run);
	PlaceDungeon(*Run, CityId, 801, /* Floors */ 10, /* ResolveDays */ 20.0f);
	PlaceDungeon(*Run, CityId, 802, /* Floors */ 10, /* ResolveDays */ 20.0f);
	PlaceDungeon(*Run, CityId, 803, /* Floors */ 10, /* ResolveDays */ 20.0f);
	PlaceDungeon(*Run, CityId, 804, /* Floors */ 10, /* ResolveDays */ 50.0f);
	const int32 Warlords = Run->TheWarlordsDungeonOn(CityId);

	FCataclysmCityUpgrade Remove;
	Remove.RowName = FName(TEXT("Test_TiedRemove"));
	Remove.Effect = ECataclysmCityUpgradeEffect::RemoveDungeons;
	Remove.Value = 0.25f;
	const ECataclysmCityUpgradeResult Result = Run->BuyCityUpgrade(CityId, Remove);
	const TArray<int32> Left = Run->DungeonsOn(CityId);
	AddInfo(FString::Printf(TEXT("TIED REMOVE: %s; the Warlord's %d; left %s"),
							*UCataclysmCityUpgradeRules::ResultText(Result), Warlords, *Named(Left)));

	TestEqual(TEXT("it is bought"), Result, ECataclysmCityUpgradeResult::Bought);
	TestEqual(TEXT("the first of the tied three to arrive is removed"), Named(Left), FString(TEXT("802 803 804")));
	TestEqual(TEXT("and it is the one the Warlord would take"), Warlords, 801);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTiedDungeonsCleanseTest,
	"Cataclysm.TiedDungeons.TheCleanseTakesTheFirstToArrive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Three dungeons due in 10 days. Half of three, rounded, is two: the first two to arrive go. Prints "TIED CLEANSE". */
bool FCataclysmTiedDungeonsCleanseTest::RunTest(const FString&)
{
	using namespace CataclysmTiedDungeonsTest;

	UCataclysmEmpireRun* Run = MakeClearedRun();
	const int32 CityId = AnOrdinaryCity(*Run);
	PlaceDungeon(*Run, CityId, 901, /* Floors */ 10, /* ResolveDays */ 10.0f);
	PlaceDungeon(*Run, CityId, 902, /* Floors */ 10, /* ResolveDays */ 10.0f);
	PlaceDungeon(*Run, CityId, 903, /* Floors */ 10, /* ResolveDays */ 10.0f);

	FCataclysmCityUpgrade Cleanse;
	Cleanse.RowName = FName(TEXT("Test_TiedCleanse"));
	Cleanse.Effect = ECataclysmCityUpgradeEffect::CleanseEveryCity;
	Cleanse.bOneTimeUse = true;
	const ECataclysmCityUpgradeResult Result = Run->BuyCityUpgrade(CityId, Cleanse);
	const TArray<int32> Left = Run->DungeonsOn(CityId);
	AddInfo(FString::Printf(TEXT("TIED CLEANSE: %s; left %s"), *UCataclysmCityUpgradeRules::ResultText(Result),
							*Named(Left)));

	TestEqual(TEXT("it is bought"), Result, ECataclysmCityUpgradeResult::Bought);
	TestEqual(TEXT("the first two to arrive are removed and the last stays"), Named(Left), FString(TEXT("903")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
