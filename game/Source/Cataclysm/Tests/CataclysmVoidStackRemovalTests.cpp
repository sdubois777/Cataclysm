// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Tests/CataclysmTestRun.h"

/**
 * Clearing the Void's dungeons takes Void stacks off the city they stand on: 1 for an ordinary one, 3 for a Hollow,
 * never below none, and only while the city stands. The project owner's decision of 2026-12-21, the Void plan's step
 * 7a.
 *
 * WHAT ELSE THE OWNER SAID THAT DAY, VERBATIM. Of a city the tenth stack erased: "once a city is lost to the void, it's
 * gone forever. It doesn't get the fallen city dungeon mechanic like the rest do." Of one that fell with fewer: "They
 * should be able to be retaken, as they weren't consumed by the void. Otherwise you could have one void stack when the
 * city falls and lose it forever." The fifth test holds both through the day loop. The map's half of each was already
 * held by `Cataclysm.EmpireMap.AnErasedCityCannotBeRetaken` and
 * `Cataclysm.EmpireMap.ACityFallenWithFewerThanTenVoidStacksIsRetakenWithNone`.
 *
 * NOTHING IS DRAWN. The automation command passes `-nullrhi`, so the last test reads the city screen's words and nobody
 * has looked at the line on a screen.
 */
namespace CataclysmVoidStackRemovalTest
{
	/** Longer than any of these tests runs, for a timer that must not run out. */
	constexpr float NeverDays = 10000.0f;

	/**
	 * A run on day 2 with every dungeon of its opening wave taken off, and one ordinary dungeon on the Pillar whose
	 * timer never runs out, so no empty-board wave lands. A city's fall still brings a wave of its own.
	 */
	UCataclysmEmpireRun* QuietRun(const FCataclysmEmpireTreeBonuses& Bonuses = FCataclysmEmpireTreeBonuses());

	/** Puts a dungeon `Sender` sent on a city, `Floors` deep with none of them an upgrade's, taking no points. */
	void Place(UCataclysmEmpireRun& Run, int32 DungeonId, ECataclysmDungeonType Type, ECataclysmType Sender,
			   int32 CityId, float ResolveDays, int32 Floors)
	{
		const FCataclysmCity* City = Run.Map->Find(CityId);
		check(City != nullptr);

		FCataclysmDungeon Dungeon;
		Dungeon.DungeonId = DungeonId;
		Dungeon.Type = Type;
		Dungeon.Cataclysm = Sender;
		Dungeon.CityId = CityId;
		Dungeon.CityTier = City->Tier;
		Dungeon.Floors = Floors;
		Dungeon.WalkDays = static_cast<float>(Floors);
		Dungeon.ResolveDays = ResolveDays;
		Dungeon.SpawnedDay = Run.Day();
		if (Type == ECataclysmDungeonType::Quest)
		{
			// THE SUB-TYPE EACH CATACLYSM'S QUEST DUNGEONS CARRY: the Void's is a Hollow.
			Dungeon.SubType = UCataclysmSurgeScheduler::QuestSubTypeFor(Sender);
		}

		Run.Dungeons.Add(Dungeon);
		Run.Clock->AddDungeon(DungeonId, Floors);
		Run.Clock->SetResolveDays(DungeonId, ResolveDays);
	}

	UCataclysmEmpireRun* QuietRun(const FCataclysmEmpireTreeBonuses& Bonuses)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		Run->SetTreeBonuses(Bonuses);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(4242);
		Run->AdvanceDay();
		Run->Dungeons.Empty();
		Run->Clock->Timers.Empty();
		Place(*Run, 9700, ECataclysmDungeonType::Basic, ECataclysmType::None, Run->Map->PillarId, NeverDays, 20);
		return Run;
	}

	/** Two standing Outposts, or fewer when the map has fewer. */
	TArray<int32> TwoOutposts(const UCataclysmEmpireRun& Run)
	{
		TArray<int32> Found;
		for (const FCataclysmCity& City : Run.Map->Cities)
		{
			if (City.Tier == ECataclysmCityTier::Outpost && !City.bFallen && Found.Num() < 2)
			{
				Found.Add(City.CityId);
			}
		}
		return Found;
	}

	/** The Fallen City dungeon standing on a city, or `INDEX_NONE`. */
	int32 FallenCityDungeonOn(const UCataclysmEmpireRun& Run, int32 CityId)
	{
		for (const FCataclysmDungeon& Standing : Run.Dungeons)
		{
			if (Standing.Type == ECataclysmDungeonType::FallenCity && Standing.CityId == CityId)
			{
				return Standing.DungeonId;
			}
		}
		return INDEX_NONE;
	}
}

/**
 * An ordinary Void dungeon's clear takes one stack off its own city and no other, a Scout Parties bonus dungeon the Void
 * sent included. CONTROLS: a dungeon Death sent takes none off the same city, and a city with none stays at none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalOrdinaryTest,
	"Cataclysm.VoidStackRemoval.AClearedVoidDungeonTakesOneStackOffTheCityItStandsOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalOrdinaryTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	UCataclysmEmpireRun* Run = QuietRun();
	const TArray<int32> Outposts = TwoOutposts(*Run);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2))
	{
		return false;
	}

	Run->Map->AddVoidStacks(Outposts[0], 4);
	Run->Map->AddVoidStacks(Outposts[1], 4);
	const FCataclysmCity* City = Run->Map->Find(Outposts[0]);
	const FCataclysmCity* Other = Run->Map->Find(Outposts[1]);

	// 10 FLOORS, THE DEEPEST AN OUTPOST ROLLS, WHOSE TIMER WOULD ADD 3: the clear still takes 1.
	Place(*Run, 9701, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], NeverDays, 10);
	Place(*Run, 9702, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], NeverDays, 8);
	Place(*Run, 9703, ECataclysmDungeonType::Basic, ECataclysmType::Death, Outposts[0], NeverDays, 8);
	Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& Each) { return Each.DungeonId == 9702; })->bBonus = true;

	TestTrue(TEXT("CONTROL: Death's dungeon is cleared"), Run->ClearDungeon(9703));
	TestEqual(TEXT("CONTROL: and takes no stack off"), City->VoidStacks, 4);

	TestTrue(TEXT("the Void's dungeon is cleared"), Run->ClearDungeon(9701));
	TestEqual(TEXT("and takes one stack off its city"), City->VoidStacks, 3);
	TestTrue(TEXT("the bonus dungeon the Void sent is cleared"), Run->ClearDungeon(9702));
	TestEqual(TEXT("and takes one off as well"), City->VoidStacks, 2);
	TestEqual(TEXT("the other city keeps its four"), Other->VoidStacks, 4);

	// THE SAME IDENTIFIER AGAIN CLEARS NOTHING, so it takes nothing off.
	TestFalse(TEXT("a dungeon already cleared clears nothing"), Run->ClearDungeon(9701));
	TestEqual(TEXT("and takes nothing off"), City->VoidStacks, 2);

	// A CITY WITH NONE STAYS AT NONE.
	Run->Map->RemoveVoidStacks(Outposts[1], 4);
	Place(*Run, 9704, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[1], NeverDays, 8);
	TestTrue(TEXT("CONTROL: a Void dungeon on a city with none is cleared"), Run->ClearDungeon(9704));
	TestEqual(TEXT("CONTROL: and the city stays at none"), Other->VoidStacks, 0);
	return true;
}

/**
 * A Hollow's clear takes three off, and a city holding fewer goes to none: 5 to 2, then 2 to none. CONTROL: Death's Quest
 * dungeon, a Horde, takes none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalHollowTest,
	"Cataclysm.VoidStackRemoval.AClearedHollowTakesThreeOffAndNeverBelowNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalHollowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	UCataclysmEmpireRun* Run = QuietRun();
	const TArray<int32> Outposts = TwoOutposts(*Run);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2))
	{
		return false;
	}

	Run->Map->AddVoidStacks(Outposts[0], 5);
	const FCataclysmCity* City = Run->Map->Find(Outposts[0]);

	Place(*Run, 9711, ECataclysmDungeonType::Quest, ECataclysmType::Death, Outposts[0], NeverDays, 20);
	Place(*Run, 9712, ECataclysmDungeonType::Quest, ECataclysmType::Void, Outposts[0], NeverDays, 20);
	Place(*Run, 9713, ECataclysmDungeonType::Quest, ECataclysmType::Void, Outposts[0], NeverDays, 10);
	if (!TestTrue(TEXT("set-up: the Void's Quest dungeon is a Hollow"), Run->FindDungeon(9712)->IsHollow())
		|| !TestFalse(TEXT("set-up: and Death's is not"), Run->FindDungeon(9711)->IsHollow()))
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: Death's Quest dungeon is cleared"), Run->ClearDungeon(9711));
	TestEqual(TEXT("CONTROL: and takes no stack off"), City->VoidStacks, 5);

	TestTrue(TEXT("the first Hollow is cleared"), Run->ClearDungeon(9712));
	TestEqual(TEXT("and takes three off"), City->VoidStacks, 2);
	TestTrue(TEXT("the second Hollow is cleared"), Run->ClearDungeon(9713));
	TestEqual(TEXT("and takes the two that are left, and no more"), City->VoidStacks, 0);
	return true;
}

/**
 * What the rule is for: a city at nine stacks with two Void dungeons on it. Clearing one leaves eight, so the other's
 * timer brings it to nine and it stands. CONTROL: in a second run on the same seed nothing is cleared, and the same
 * timer erases the city.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalSavesTest,
	"Cataclysm.VoidStackRemoval.AClearAtNineStacksKeepsTheNextVoidDungeonFromErasingTheCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalSavesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	UCataclysmEmpireRun* Cleared = QuietRun();
	UCataclysmEmpireRun* Left = QuietRun();
	const TArray<int32> Outposts = TwoOutposts(*Cleared);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2)
		|| !TestTrue(TEXT("set-up: the same two in the control"), TwoOutposts(*Left) == Outposts))
	{
		return false;
	}

	for (UCataclysmEmpireRun* Each : { Cleared, Left })
	{
		Each->Map->AddVoidStacks(Outposts[0], 9);
		// 3 FLOORS, THE LEAST OF AN OUTPOST'S 3 TO 5, ADD ONE STACK; 4 add two and 5 three. The second's timer runs out
		// tomorrow.
		Place(*Each, 9721, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], NeverDays, 3);
		Place(*Each, 9722, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], 1.0f, 3);
	}
	if (!TestEqual(TEXT("set-up: the timer adds one stack"), Cleared->FindDungeon(9722)->VoidStacksItAdds(), 1))
	{
		return false;
	}

	TestTrue(TEXT("the first dungeon is cleared"), Cleared->ClearDungeon(9721));
	const FCataclysmDayReport Report = Cleared->AdvanceDay();
	const FCataclysmDayReport LeftReport = Left->AdvanceDay();

	const FCataclysmCity* City = Cleared->Map->Find(Outposts[0]);
	TestTrue(TEXT("the second dungeon's timer ran out"), Report.Resolved.Contains(9722));
	TestEqual(TEXT("nine, less one, and one"), City->VoidStacks, 9);
	TestFalse(TEXT("so the city stands"), City->bFallen);

	TestTrue(TEXT("CONTROL: the same timer ran out"), LeftReport.Resolved.Contains(9722));
	TestTrue(TEXT("CONTROL: and with nothing cleared it erased the city"), Left->Map->Find(Outposts[0])->bErased);
	return true;
}

/**
 * A dungeon taken off the map without being cleared takes no stacks off, the way it pays nothing: The Warlord removes the
 * Void's dungeon beside the one the player cleared. CONTROL: the Void's dungeon cleared by the player takes one.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalWarlordTest,
	"Cataclysm.VoidStackRemoval.AVoidDungeonTheWarlordRemovesTakesNoStacksOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalWarlordTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	FCataclysmEmpireTreeBonuses Certain;
	Certain.RemoveAnotherDungeonChance = 1.0f;
	UCataclysmEmpireRun* Run = QuietRun(Certain);
	const TArray<int32> Outposts = TwoOutposts(*Run);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2))
	{
		return false;
	}

	Run->Map->AddVoidStacks(Outposts[0], 5);
	const FCataclysmCity* City = Run->Map->Find(Outposts[0]);
	Place(*Run, 9731, ECataclysmDungeonType::Basic, ECataclysmType::Death, Outposts[0], NeverDays, 8);
	Place(*Run, 9732, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], NeverDays, 8);

	TestTrue(TEXT("Death's dungeon is cleared"), Run->ClearDungeon(9731));
	TestEqual(TEXT("The Warlord removed the Void's beside it"), Run->LastDungeonTheWarlordRemoved, 9732);
	TestEqual(TEXT("and the city keeps its five stacks"), City->VoidStacks, 5);

	Place(*Run, 9733, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[0], NeverDays, 8);
	TestTrue(TEXT("CONTROL: the player clears a Void dungeon"), Run->ClearDungeon(9733));
	TestEqual(TEXT("CONTROL: and one stack comes off"), City->VoidStacks, 4);
	return true;
}

/**
 * The owner's two rulings of 2026-12-21 through the day loop. A city felled by damage with four stacks gets a Fallen City
 * dungeon, clearing it brings the city back, and it comes back with no stacks. A city the tenth stack erased gets none.
 *
 * AND A FALLEN CITY'S COUNT IS LEFT ALONE UNTIL THEN: clearing a Hollow still standing on it takes nothing off, and
 * neither does the map when asked directly, of a fallen city, an erased one or one that does not exist.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalFallenTest,
	"Cataclysm.VoidStackRemoval.AFallenCityKeepsItsStacksUntilItsFallenCityDungeonIsClearedAndAnErasedOneHasNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalFallenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	UCataclysmEmpireRun* Run = QuietRun();
	const TArray<int32> Outposts = TwoOutposts(*Run);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2))
	{
		return false;
	}

	// ONE CITY AT FOUR STACKS, FELLED BY DAMAGE. ONE AT NINE, WHOSE VOID DUNGEON ADDS THE TENTH. Both tomorrow.
	Run->Map->AddVoidStacks(Outposts[0], 4);
	Run->Map->AddVoidStacks(Outposts[1], 9);
	Place(*Run, 9741, ECataclysmDungeonType::Basic, ECataclysmType::None, Outposts[0], 1.0f, 20);
	Run->Dungeons.Last().DefenceDamage = 1000000.0f;
	Place(*Run, 9742, ECataclysmDungeonType::Basic, ECataclysmType::Void, Outposts[1], 1.0f, 3); // 3 floors: one stack.
	Run->AdvanceDay();

	const FCataclysmCity* Fallen = Run->Map->Find(Outposts[0]);
	const FCataclysmCity* Erased = Run->Map->Find(Outposts[1]);
	if (!TestTrue(TEXT("set-up: the first city fell"), Fallen->bFallen)
		|| !TestFalse(TEXT("set-up: and is not erased"), Fallen->bErased)
		|| !TestTrue(TEXT("set-up: the second is erased"), Erased->bErased))
	{
		return false;
	}
	TestEqual(TEXT("the fallen city keeps the four it fell with"), Fallen->VoidStacks, 4);

	// A HOLLOW LEFT ON THE FALLEN CITY, CLEARED.
	Place(*Run, 9743, ECataclysmDungeonType::Quest, ECataclysmType::Void, Outposts[0], NeverDays, 20);
	TestTrue(TEXT("a Hollow standing on the fallen city is cleared"), Run->ClearDungeon(9743));
	TestEqual(TEXT("and takes nothing off a fallen city"), Fallen->VoidStacks, 4);
	TestEqual(TEXT("nor does the map asked directly"), Run->Map->RemoveVoidStacks(Outposts[0], 3), 0);
	TestEqual(TEXT("nor of an erased city"), Run->Map->RemoveVoidStacks(Outposts[1], 3), 0);
	TestEqual(TEXT("which keeps its ten"), Erased->VoidStacks, 10);
	TestEqual(TEXT("nor of a city that does not exist"), Run->Map->RemoveVoidStacks(999, 3), 0);

	// THE FALLEN CITY IS RETAKEN BY ITS DUNGEON; THE ERASED ONE HAS NO DUNGEON TO CLEAR.
	const int32 DungeonCity = FallenCityDungeonOn(*Run, Outposts[0]);
	if (!TestNotEqual(TEXT("a city that fell with four stacks has a Fallen City dungeon"), DungeonCity,
					  static_cast<int32>(INDEX_NONE)))
	{
		return false;
	}
	TestTrue(TEXT("clearing it succeeds"), Run->ClearDungeon(DungeonCity));
	TestFalse(TEXT("the city stands again"), Fallen->bFallen);
	TestEqual(TEXT("with no stacks"), Fallen->VoidStacks, 0);
	TestEqual(TEXT("an erased city has no Fallen City dungeon"), FallenCityDungeonOn(*Run, Outposts[1]),
			  static_cast<int32>(INDEX_NONE));
	return true;
}

/**
 * The city screen says, on a Void dungeon's line, what clearing it takes off this city, and the status counts the lower
 * number afterwards. CONTROLS: every line on a city with no stacks, and another Cataclysm's line on a city with some,
 * read as they did.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidStackRemovalCityScreenTest,
	"Cataclysm.VoidStackRemoval.TheCityScreenSaysWhatClearingAVoidDungeonTakesOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidStackRemovalCityScreenTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmVoidStackRemovalTest;

	UCataclysmEmpireRun* Run = QuietRun();
	const TArray<int32> Outposts = TwoOutposts(*Run);
	if (!TestEqual(TEXT("set-up: two Outposts stand"), Outposts.Num(), 2))
	{
		return false;
	}
	const int32 CityId = Outposts[0];

	Place(*Run, 9751, ECataclysmDungeonType::Basic, ECataclysmType::Void, CityId, 9.0f, 12);
	Place(*Run, 9752, ECataclysmDungeonType::Quest, ECataclysmType::Void, CityId, 25.0f, 4);
	Place(*Run, 9753, ECataclysmDungeonType::Basic, ECataclysmType::Death, CityId, 40.0f, 30);

	// AN ORDINARY VOID DUNGEON SAYS WHAT IT ADDS, since 2026-12-30, as a Hollow does.
	const int32 Adds = Run->FindDungeon(9751)->VoidStacksItAdds();
	const FString Ordinary = FString::Printf(TEXT("12 floors, walk 12 days, 9 days until it adds %d Void stack%s"), Adds,
											 Adds == 1 ? TEXT("") : TEXT("s"));
	const FString Hollow = TEXT("Hollow Quest, 4 floors, walk 4 days, 25 days until it adds 1 Void stack");
	// AND A QUEST DUNGEON ENDS WITH WHAT IT TAKES OFF THE LAST BOSS, since 2026-12-23, with stacks or without.
	const FString Boss =
		TEXT(". Clearing it takes the strength of one ordinary dungeon off the last boss of the Void.");
	const FString Deaths = TEXT("30 floors, walk 30 days, 40 days until it bites");

	const TArray<FString> None = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
	if (!TestEqual(TEXT("three dungeons are listed"), None.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("with no stacks an ordinary Void dungeon says what it adds and nothing of clearing it"), None[0], Ordinary);
	TestEqual(TEXT("CONTROL: and a Hollow names no stacks"), None[1], Hollow + Boss);

	Run->Map->AddVoidStacks(CityId, 4);
	const TArray<FString> Four = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
	TestEqual(TEXT("an ordinary Void dungeon says it removes one"), Four[0],
			  Ordinary + TEXT(", clearing it removes 1 Void stack"));
	TestEqual(TEXT("a Hollow says it removes three"), Four[1], Hollow + TEXT(", clearing it removes 3 Void stacks") + Boss);
	TestEqual(TEXT("CONTROL: Death's dungeon reads as before"), Four[2], Deaths);

	// WITH TWO LEFT, A HOLLOW SAYS TWO, and the status follows the clear.
	Run->Map->RemoveVoidStacks(CityId, 2);
	const TArray<FString> Two = UCataclysmCityScreenLayout::DungeonLinesFor(Run, CityId);
	TestEqual(TEXT("on a city holding two a Hollow says two"), Two[1],
			  Hollow + TEXT(", clearing it removes 2 Void stacks") + Boss);

	TestTrue(TEXT("the status counts two"),
			 UCataclysmCityScreenLayout::StatusTextFor(Run, CityId).Contains(TEXT("Void stacks 2 / 10")));
	TestTrue(TEXT("the ordinary Void dungeon is cleared"), Run->ClearDungeon(9751));
	TestTrue(TEXT("the status then counts one"),
			 UCataclysmCityScreenLayout::StatusTextFor(Run, CityId).Contains(TEXT("Void stacks 1 / 10")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
