// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/TextBlock.h"
#include "Dungeon/CataclysmArenaBossStrength.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireStatusBar.h"
#include "Math/RandomStream.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmHoard.h"
#include "Player/CataclysmPlayerController.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestRun.h"
#include "UObject/UnrealType.h"

/**
 * The empire map shows the Cataclysm boss dungeon. Issue #1324 slice 6c, 2026-11-03.
 *
 * THE OWNER'S DECISION, 2026-11-02, verbatim: "On no city (Recommended)". Once a run has earned the boss dungeon it
 * sits on no city, and the empire map shows a Cataclysm boss dungeon marker the player enters from. Slice 6b opened
 * it (`Cataclysm.EarnedBoss.`); this slice shows it: the progress line counts the Cataclysms finished against how many
 * open it, a box of its own in the map's top left corner says how deep it is, the opening is the screen's latest
 * event while nothing later has happened, and the status bar counts it as a dungeon standing.
 *
 * `Cataclysm.BossOnTheMap.` IS A NEW GROUP and selects these and nothing else.
 *
 * HEADLESS, LIKE `Cataclysm.EmpireScreen.`: a headless widget's labels are null, so every word is read from
 * `UCataclysmEmpireMapLayout`, which the widget writes from. No world and no actor; the quest dungeons are built by
 * hand and cleared through `ClearDungeon`, the live path, as `Cataclysm.EarnedBoss.` does.
 */
namespace CataclysmBossOnTheMapTest
{
	UCataclysmEmpireRun* MakeTierRun(int32 Seed, int32 DifficultyTier)
	{
		UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Run->Begin(Seed, ECataclysmSurgeMode::Static, /* LethalityRung */ 0, DifficultyTier);
		return Run;
	}

	/** One dungeon of this kind, built by hand on the map's first city and cleared through `ClearDungeon`. */
	void ClearOneByHand(UCataclysmEmpireRun& Run, ECataclysmDungeonType Kind, ECataclysmType Sender)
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

	/** A tier 1 run on day 4 that has defeated this many ordinary dungeons and then finished its one Cataclysm,
	 *  which opens the boss, and then this many more. */
	UCataclysmEmpireRun* RunWithItsBossOpen(int32 OrdinaryBefore, int32 OrdinaryAfter)
	{
		UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 11, /* DifficultyTier */ 1);
		Run->AdvanceDays(4);
		for (int32 Index = 0; Index < OrdinaryBefore; ++Index)
		{
			ClearOneByHand(*Run, ECataclysmDungeonType::Basic, ECataclysmType::None);
		}
		FinishOne(*Run, Run->ActiveCataclysms[0]);
		for (int32 Index = 0; Index < OrdinaryAfter; ++Index)
		{
			ClearOneByHand(*Run, ECataclysmDungeonType::Basic, ECataclysmType::None);
		}
		return Run;
	}
}

// ---------------------------------------------------------------------------
// The progress line
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapProgressTest,
	"Cataclysm.BossOnTheMap.TheProgressLineCountsTheBossesOpenAndDefeated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ONE BOSS FOR EACH CATACLYSM, since per-Cataclysm bosses slice S4 (2026-12-09). Tier 5: five Cataclysms. The line
 * counts each one finished, the boss dungeons open and the bosses defeated: each finished Cataclysm opens its own, and
 * each boss cleared is one defeated. Nothing about a boss shows before one opens. Then tier 1, the singular, to the
 * win; and tier 3 with two met by hand and no clear yet, which a version 3 run record can hold. Until S4 one boss
 * opened at half the Cataclysms, rounded up. Prints "BOSS PROGRESS".
 */
bool FCataclysmBossOnTheMapProgressTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 5, /* DifficultyTier */ 5);
	if (!TestEqual(TEXT("set-up: a tier 5 run faces five Cataclysms"), Run->ActiveCataclysms.Num(), 5)
		|| !TestEqual(TEXT("set-up: a fresh run has cleared nothing"), Run->DungeonsCleared, 0)
		|| !TestEqual(TEXT("set-up: and earned nothing"), Run->QuestObjectives, 0))
	{
		return false;
	}

	TestEqual(TEXT("a fresh tier 5 run has finished none of five and defeated no boss"),
			  UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString(TEXT("No dungeons cleared yet, no Quest dungeons cleared, 0 of 5 Cataclysms finished; 0 of 5 "
						   "bosses defeated; each Cataclysm's boss dungeon opens when it is finished")));

	// NOTHING ABOUT A BOSS SHOWS BEFORE ONE OPENS: no box, no brief, no opening, and the latest event names none.
	TestEqual(TEXT("before one opens the marker has no label, so no box is shown"),
			  UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(Run), FString());
	TestEqual(TEXT("and no brief"), UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Run), FString());
	TestEqual(TEXT("and no opening line"), UCataclysmEmpireMapLayout::CataclysmDungeonOpenedLine(Run), FString());
	TestFalse(TEXT("and the latest event names no boss"),
			  UCataclysmEmpireMapLayout::LatestEventLine(Run).Contains(TEXT("boss")));

	// ONE FINISHED OPENS ITS BOSS. Every Cataclysm asks for five quest dungeons or more, so both counts are plural.
	const int32 FirstNeeds = Run->QuestObjectivesToFinish(Run->ActiveCataclysms[0]);
	FinishOne(*Run, Run->ActiveCataclysms[0]);
	TestEqual(TEXT("one of five finished opens one boss"), UCataclysmEmpireMapLayout::ProgressLine(Run),
			  FString::Printf(TEXT("%d dungeons cleared, %d Quest dungeons cleared, 1 of 5 Cataclysms finished; 1 "
								   "Cataclysm boss dungeon open, 0 of 5 bosses defeated"), FirstNeeds, FirstNeeds));

	FinishOne(*Run, Run->ActiveCataclysms[1]);
	const FString TwoOpen = UCataclysmEmpireMapLayout::ProgressLine(Run);
	AddInfo(FString::Printf(TEXT("BOSS PROGRESS: tier 5, two open: \"%s\""), *TwoOpen));
	TestTrue(TEXT("two finished open two, plural"),
			 TwoOpen.EndsWith(TEXT(", 2 of 5 Cataclysms finished; 2 Cataclysm boss dungeons open, 0 of 5 bosses defeated")));

	// EACH BOSS CLEARED IS ONE DEFEATED. `ClearDungeon` is the only thing that takes one off the board.
	const FCataclysmDungeon* First = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: a boss stands"), First))
	{
		return false;
	}
	Run->ClearDungeon(First->DungeonId);
	TestTrue(TEXT("one cleared is one defeated, and one still open"), UCataclysmEmpireMapLayout::ProgressLine(Run).EndsWith(
		TEXT(", 2 of 5 Cataclysms finished; 1 Cataclysm boss dungeon open, 1 of 5 bosses defeated")));
	const FCataclysmDungeon* Second = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the second boss stands"), Second))
	{
		return false;
	}
	Run->ClearDungeon(Second->DungeonId);
	TestTrue(TEXT("with none open the line says what opens the next"), UCataclysmEmpireMapLayout::ProgressLine(Run).EndsWith(
		TEXT(", 2 of 5 Cataclysms finished; 2 of 5 bosses defeated; each Cataclysm's boss dungeon opens when it is "
			 "finished")));
	TestEqual(TEXT("and the box is hidden again"), UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(Run),
			  FString());

	// TIER 1: ONE CATACLYSM, SINGULAR, TO THE WIN.
	UCataclysmEmpireRun* Single = MakeTierRun(/* Seed */ 7, /* DifficultyTier */ 1);
	TestEqual(TEXT("a tier 1 run faces one Cataclysm, singular"), UCataclysmEmpireMapLayout::ProgressLine(Single),
			  FString(TEXT("No dungeons cleared yet, no Quest dungeons cleared, 0 of 1 Cataclysm finished; its boss "
						   "dungeon opens when it is finished")));
	FinishOne(*Single, Single->ActiveCataclysms[0]);
	const FCataclysmDungeon* Only = Single->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: the tier 1 boss opened"), Only))
	{
		return false;
	}
	Single->ClearDungeon(Only->DungeonId);
	TestTrue(TEXT("and once its boss is dead the line says so"), UCataclysmEmpireMapLayout::ProgressLine(Single).EndsWith(
		TEXT(", 1 of 1 Cataclysm finished; the Cataclysm boss has been defeated")));

	// TIER 3, TWO MET BY HAND AND NOT BY A CLEAR: the state a version 3 run record migrates into, since the upgrade
	// step to version 4 (removed 2026-11-27) wrote the boss unopened. The next quest clear opens both, and the line
	// says so before it does.
	UCataclysmEmpireRun* Met = MakeTierRun(/* Seed */ 3, /* DifficultyTier */ 3);
	if (!TestEqual(TEXT("set-up: a tier 3 run faces three"), Met->ActiveCataclysms.Num(), 3))
	{
		return false;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const ECataclysmType Cataclysm = Met->ActiveCataclysms[Index];
		Met->QuestObjectivesByCataclysm.FindOrAdd(Cataclysm) = Met->QuestObjectivesToFinish(Cataclysm);
	}
	if (!TestEqual(TEXT("set-up: two of three are finished"), Met->CataclysmsComplete(), 2)
		|| !TestFalse(TEXT("set-up: and no boss has opened"), Met->bCataclysmDungeonOpened))
	{
		return false;
	}
	TestTrue(TEXT("met and not opened, the line says the next quest clear opens it"),
			 UCataclysmEmpireMapLayout::ProgressLine(Met).EndsWith(
				 TEXT(", 2 of 3 Cataclysms finished; a boss dungeon opens on the next quest dungeon cleared")));

	ClearOneByHand(*Met, ECataclysmDungeonType::Quest, Met->ActiveCataclysms[2]);
	TestTrue(TEXT("and the next quest clear opens both"), UCataclysmEmpireMapLayout::ProgressLine(Met).EndsWith(
		TEXT(", 2 of 3 Cataclysms finished; 2 Cataclysm boss dungeons open, 0 of 3 bosses defeated")));
	return true;
}

// ---------------------------------------------------------------------------
// The marker
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapMarkerTextTest,
	"Cataclysm.BossOnTheMap.TheMarkerSaysHowManyArenasItHasWhoSentItAndThatItNeverResolves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The box and the brief give the boss dungeon's arenas, one for each Cataclysm its death stops, which the game walks one floor
 * each since slice S3 of issue #3037 (2026-12-04), and not its floors, which are only the depth it is worth. The brief
 * names the Cataclysm that sent it and its sub-type, that it stands on no city and never resolves, and -- since issue
 * #2715 -- the Walk box under it that enters it, and no console command. A tier 1 run at seed 11 opens the boss after
 * three ordinary dungeons defeated and one more after it opened: one arena, singular, and 125 floors, since no boss
 * has grown with them since per-Cataclysm bosses slice S3; given three arenas by hand, plural. Prints "BOSS MARKER".
 *
 * THE CONTROL: the same boss with its arenas taken away by hand, which only a hand-built run has, reads as every boss
 * read before S3: its floors and four added, set by hand. And with none added, "as it rolled".
 */
bool FCataclysmBossOnTheMapMarkerTextTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapTest;

	TestEqual(TEXT("no run has no marker"), UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(nullptr),
			  FString());
	TestEqual(TEXT("and no brief"), UCataclysmEmpireMapLayout::CataclysmDungeonBrief(nullptr), FString());

	const FString Rule = TEXT(". It stands on no city and never resolves. ");

	// FOUR ADDED: three before it opened and one after. Its floors grow; its arenas do not.
	UCataclysmEmpireRun* Four = RunWithItsBossOpen(/* OrdinaryBefore */ 3, /* OrdinaryAfter */ 1);
	FCataclysmDungeon* Boss = Four->Dungeons.FindByPredicate([](const FCataclysmDungeon& Standing)
	{
		return Standing.Type == ECataclysmDungeonType::Cataclysm;
	});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Boss)
		|| !TestEqual(TEXT("set-up: four ordinary dungeons were defeated"), Four->BasicDungeonsCleared, 4)
		|| !TestEqual(TEXT("set-up: and as deep as its arena is paid, whatever was defeated"), Boss->Floors,
					  FCataclysmDungeon::ArenaScoredAsFloors)
		|| !TestEqual(TEXT("set-up: a tier 1 run faces one Cataclysm, so its boss has one arena"), Boss->Arenas.Num(), 1))
	{
		return false;
	}

	const FString Label = UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(Four);
	const FString Brief = UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Four);
	const FString Sender = UCataclysmRoster::NameFor(Boss->Cataclysm).ToString();
	const FString SubType = UCataclysmSurgeScheduler::SubTypeName(Boss->SubType);
	const FString Walk = UCataclysmEmpireMapLayout::WalkPartFor(Four, Boss->DungeonId);
	AddInfo(FString::Printf(TEXT("BOSS MARKER: \"%s\" / \"%s\""), *Label, *Brief));

	TestEqual(TEXT("**the box says how many arenas it has**"), Label, FString(TEXT("Cataclysm boss: 1 arena")));
	TestTrue(TEXT("the brief names the Cataclysm that sent it, which is the run's one"),
			 Boss->Cataclysm == Four->ActiveCataclysms[0]
				 && Brief.StartsWith(FString::Printf(TEXT("The Cataclysm boss dungeon (%s"), *Sender)));
	TestTrue(TEXT("and its sub-type, when it has one"),
			 SubType.IsEmpty() || Brief.Contains(FString::Printf(TEXT(", %s): "), *SubType)));
	TestTrue(TEXT("**and says it has one arena, one for each Cataclysm its death stops, and its walk**"),
			 Brief.Contains(FString::Printf(TEXT(": 1 arena, one for each Cataclysm its death stops, %s. "), *Walk)));
	TestFalse(TEXT("and no longer gives its floors"), Brief.Contains(TEXT("floor")));
	TestTrue(TEXT("and that it stands on no city and never resolves"), Brief.Contains(Rule));

	// AND WHAT ENTERS IT: the Walk box under the marker, since issue #2715. It named the console command until then,
	// and said nothing entered a dungeon from the map, which a Walk box has made untrue.
	TestTrue(TEXT("and ends by naming the Walk box that enters it"),
			 Brief.EndsWith(TEXT(". Walk, under this box, enters it.")));
	TestFalse(TEXT("and no longer names a console command"), Brief.Contains(TEXT("Cataclysm.")));

	// AND THE ARENA'S BOSS AND WHAT IT HAS TAKEN, since slice S7 of issue #3037: between the walk and the rule. The four
	// ordinary dungeons were built by hand with no sender and no sub-type, so all four are its own and their kind was
	// not recorded: 1.01^4 = 1.041, +4% to health and to damage.
	const FString ArenaLine = UCataclysmEmpireMapLayout::ArenaBossLine(Four, 0);
	AddInfo(FString::Printf(TEXT("BOSS MARKER: its arena: \"%s\""), *ArenaLine));
	TestTrue(TEXT("**the brief gives the arena's sentence, between the walk and the rule**"),
			 !ArenaLine.IsEmpty() && Brief.Contains(FString::Printf(TEXT(", %s. %s It stands on no city"), *Walk, *ArenaLine)));
	TestTrue(TEXT("**which names the arena's Cataclysm and the four dungeons it has taken**"),
			 ArenaLine.StartsWith(TEXT("Arena 1, "))
				 && ArenaLine.Contains(FString::Printf(TEXT(" (%s): health +4%% and damage +4%% from 4 dungeons whose kind "
														   "was not recorded. Its hoard: "),
													   *UCataclysmRoster::NameFor(Boss->Arenas[0]).ToString())));

	// THREE ARENAS, PLURAL. THE WALK IS READ AGAIN after each change by hand below: since 2026-12-17 no walk is shorter
	// than half the boss's base depth, its arenas or, with none, its floors, and the stored walk is not changed here.
	Boss->Arenas = {ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Demonic};
	const FString ThreeWalk = UCataclysmEmpireMapLayout::WalkPartFor(Four, Boss->DungeonId);
	TestEqual(TEXT("three arenas on the box are plural"), UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(Four),
			  FString(TEXT("Cataclysm boss: 3 arenas")));
	TestTrue(TEXT("and in the brief"), UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Four).Contains(
		FString::Printf(TEXT(": 3 arenas, one for each Cataclysm its death stops, %s. "), *ThreeWalk)));

	// CONTROL: NO ARENAS, AS ONLY A HAND-BUILT RUN HAS: its floors, as every boss read before S3. And four floors deeper
	// than its roll, set by hand, since no boss has grown with the ordinary dungeons defeated since per-Cataclysm bosses
	// slice S3 (2026-12-09).
	Boss->Arenas.Reset();
	Boss->Floors = Four->CataclysmDungeonBaseFloors + 4;
	TestEqual(TEXT("CONTROL: a boss with no arenas shows its floors on the box"),
			  UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(Four),
			  FString::Printf(TEXT("Cataclysm boss: %d floors"), Boss->Floors));
	const FString FloorsBrief = UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Four);
	const FString FloorsWalk = UCataclysmEmpireMapLayout::WalkPartFor(Four, Boss->DungeonId);
	TestTrue(TEXT("CONTROL: and in the brief, with the four the ordinary dungeons added"),
			 FloorsBrief.Contains(FString::Printf(TEXT(": %d floors, 4 of them added by ordinary dungeons defeated, %s. "),
												  Boss->Floors, *FloorsWalk)));
	TestTrue(TEXT("CONTROL: and the rule that adds them"),
			 FloorsBrief.Contains(TEXT(". Every ordinary dungeon defeated adds a floor. It stands on no city")));

	// CONTROL, NONE ADDED: "as it rolled".
	UCataclysmEmpireRun* NoneAdded = RunWithItsBossOpen(/* OrdinaryBefore */ 0, /* OrdinaryAfter */ 0);
	FCataclysmDungeon* NoneBoss = NoneAdded->Dungeons.FindByPredicate([](const FCataclysmDungeon& Standing)
	{
		return Standing.Type == ECataclysmDungeonType::Cataclysm;
	});
	if (!TestNotNull(TEXT("set-up: the second run opened its boss"), NoneBoss)
		|| !TestEqual(TEXT("set-up: as deep as its roll"), NoneBoss->Floors, NoneAdded->CataclysmDungeonBaseFloors))
	{
		return false;
	}
	NoneBoss->Arenas.Reset();
	TestTrue(TEXT("CONTROL: with none added and no arenas, it reads as it rolled"),
			 UCataclysmEmpireMapLayout::CataclysmDungeonBrief(NoneAdded).Contains(
				 FString::Printf(TEXT(": %d floors, as it rolled, %s. "), NoneBoss->Floors,
								 *UCataclysmEmpireMapLayout::WalkPartFor(NoneAdded, NoneBoss->DungeonId))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapMarkerPlaceTest,
	"Cataclysm.BossOnTheMap.TheMarkerSitsInTheEmptyCornerAndItsLabelFits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The box is two cities wide and one tall, a margin in from the top and the left, and on every panel the city overlap
 * test uses -- and the panel the project owner's window gave on 2026-08-31 -- it is inside the panel and covers no
 * city. Its widest likely label, at a four-figure depth, measures narrower than it at full size, as
 * `Cataclysm.EmpireScreen.EveryCityLabelMeasuresNarrowerThanItsBox` measures every city's; that half is skipped, and
 * says so, when there is no Slate renderer. Prints "BOSS BOX".
 */
bool FCataclysmBossOnTheMapMarkerPlaceTest::RunTest(const FString& Parameters)
{
	// AT A SCALE OF ONE: 24 in from each edge, 344 by 48, so its centre is 24 + 172 across and 24 + 24 down.
	const FVector2D AtOne = UCataclysmEmpireMapLayout::CataclysmDungeonMarkerPosition(1.0f);
	const FVector2D SizeAtOne = UCataclysmEmpireMapLayout::CataclysmDungeonMarkerSize(1.0f);
	TestEqual(TEXT("at a scale of one it is two cities wide"), SizeAtOne.X, 344.0, 0.01);
	TestEqual(TEXT("and one tall"), SizeAtOne.Y, 48.0, 0.01);
	TestEqual(TEXT("its centre is a margin and half its width from the left"), AtOne.X, 196.0, 0.01);
	TestEqual(TEXT("and a margin and half its height from the top"), AtOne.Y, 48.0, 0.01);

	UCataclysmEmpireMap* Map = NewObject<UCataclysmEmpireMap>();
	Map->Build();

	const FVector2D Panels[] = {
		UCataclysmEmpireMapLayout::DiamondSize()
			+ FVector2D(2.0 * UCataclysmEmpireMapLayout::FitMarginPx, 2.0 * UCataclysmEmpireMapLayout::FitMarginPx),
		FVector2D(1600.0, 900.0),
		FVector2D(700.0, 1200.0),
		FVector2D(1852.0, 528.0),
	};

	int32 Checked = 0;
	for (const FVector2D& Panel : Panels)
	{
		const float Scale = UCataclysmEmpireMapLayout::ScaleToFit(Panel);
		const FVector2D Box = UCataclysmEmpireMapLayout::CitySize(Scale);
		const FVector2D Marker = UCataclysmEmpireMapLayout::CataclysmDungeonMarkerSize(Scale);
		const FVector2D At = UCataclysmEmpireMapLayout::CataclysmDungeonMarkerPosition(Scale);

		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the box is inside the panel"), Panel.X, Panel.Y),
				 At.X - Marker.X * 0.5 >= -0.01 && At.Y - Marker.Y * 0.5 >= -0.01
					 && At.X + Marker.X * 0.5 <= Panel.X + 0.01 && At.Y + Marker.Y * 0.5 <= Panel.Y + 0.01);

		// TWO RECTANGLES PLACED BY THEIR CENTRES MISS EACH OTHER when they are clear on either axis by half of both.
		for (const FCataclysmCity& City : Map->Cities)
		{
			const FVector2D Gap =
				(UCataclysmEmpireMapLayout::PositionFor(City.R, City.C, Scale, Panel) - At).GetAbs();
			TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the box covers no part of %s"), Panel.X, Panel.Y,
									 *City.Name),
					 Gap.X >= (Box.X + Marker.X) * 0.5 - 0.01 || Gap.Y >= (Box.Y + Marker.Y) * 0.5 - 0.01);
			++Checked;
		}
	}
	AddInfo(FString::Printf(TEXT("BOSS BOX: %d city placements checked against the box"), Checked));
	TestEqual(TEXT("twenty-five cities on each of four panels"), Checked, 100);

	// ---- the label fits ---------------------------------------------------
	//
	// THE SAME ARITHMETIC AS THE CITY LABELS' TEST: the designed 16 points of `WBP_ChoiceButton`'s text block, the
	// button's padding allowed for as 16 pixels, at full size, which a real window draws at.
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; where the boss dungeon's box sits is still checked, "
				 "but whether its label FITS is not checked at all"));
		return true;
	}

	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const UTextBlock* Probe = NewObject<UTextBlock>();
	if (!TestNotNull(TEXT("a text block was created to read its default font"), Probe))
	{
		return false;
	}
	FSlateFontInfo Font = Probe->GetFont();
	Font.Size = 16;
	const float PaddingAllowancePx = 16.0f;

	// A FOUR-FIGURE DEPTH, of eights, the widest digit in most faces: a roll of 150 at most and a floor for every
	// ordinary dungeon defeated, which no run reaches a thousand of.
	const FString Widest = TEXT("Cataclysm boss: 8888 floors");
	const float Needed = static_cast<float>(Measure->Measure(Widest, Font).X) + PaddingAllowancePx;
	AddInfo(FString::Printf(TEXT("BOSS BOX: \"%s\" needs %.0f pixels of %.0f"), *Widest, Needed,
							UCataclysmEmpireMapLayout::CataclysmDungeonMarkerWidthPx));
	TestTrue(FString::Printf(TEXT("at full size, \"%s\" needs %.0f pixels and the box is %.0f wide"), *Widest, Needed,
							 UCataclysmEmpireMapLayout::CataclysmDungeonMarkerWidthPx),
			 Needed <= UCataclysmEmpireMapLayout::CataclysmDungeonMarkerWidthPx);
	return true;
}

// ---------------------------------------------------------------------------
// The latest event
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapLatestEventTest,
	"Cataclysm.BossOnTheMap.TheOpeningIsTheLatestEventUntilSomethingLaterHappens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A tier 1 run on day 4 opens its boss. The screen's latest event is the opening while the last hit and the last
 * fall's move are earlier or on the same day, and a death is earlier; a later hit replaces it, as does a later move;
 * a death on its own day is shown instead. The opening stays the latest event after the boss has been cleared. The
 * fields are set by hand, as `Cataclysm.DeathCost.TheEmpireScreenShowsTheDeathWhileItIsTheLatestAndTheHitOnceOneIsLater`
 * sets them, because what is tested is the choosing. Prints "BOSS EVENT".
 */
bool FCataclysmBossOnTheMapLatestEventTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 11, /* DifficultyTier */ 1);
	Run->AdvanceDays(4);
	if (!TestEqual(TEXT("set-up: the run is on day 4"), Run->Day(), 4))
	{
		return false;
	}

	// WHATEVER THE FOUR DAYS LANDED IS PUT ASIDE, and the hit set to day 3.
	Run->LastMoveDay = 0;
	Run->LastDeathDay = 0;
	Run->LastHitDay = 3;
	Run->LastHitCityId = 0;
	Run->bLastHitWasAQuestTimer = false;
	TestEqual(TEXT("CONTROL: before the boss opens the screen shows the hit"),
			  UCataclysmEmpireMapLayout::LatestEventLine(Run), UCataclysmEmpireMapLayout::LastHitLine(Run));

	FinishOne(*Run, Run->ActiveCataclysms[0]);
	const FCataclysmDungeon* Boss = Run->FindCataclysmDungeon();
	if (!TestNotNull(TEXT("set-up: finishing the run's one Cataclysm opens the boss"), Boss)
		|| !TestEqual(TEXT("set-up: on day 4"), Run->CataclysmDungeonOpenedDay, 4))
	{
		return false;
	}
	const int32 BossId = Boss->DungeonId;

	const FString Opened = UCataclysmEmpireMapLayout::CataclysmDungeonOpenedLine(Run);
	AddInfo(FString::Printf(TEXT("BOSS EVENT: \"%s\""), *Opened));
	TestEqual(TEXT("the opening's line"), Opened, FString(TEXT("Day 4: the Cataclysm boss dungeon opened.")));
	TestEqual(TEXT("an opening later than the last hit is shown"), UCataclysmEmpireMapLayout::LatestEventLine(Run),
			  Opened);

	Run->LastHitDay = 4;
	TestEqual(TEXT("on the same day as the last hit the opening is shown"),
			  UCataclysmEmpireMapLayout::LatestEventLine(Run), Opened);

	Run->LastHitDay = 5;
	TestTrue(TEXT("a later hit replaces the opening"),
			 UCataclysmEmpireMapLayout::LatestEventLine(Run).StartsWith(TEXT("Day 5: a dungeon hit ")));

	Run->LastHitDay = 3;
	Run->LastMoveDay = 4;
	Run->LastMoveFromCityId = 0;
	Run->LastMoveToCityId = 1;
	TestEqual(TEXT("on the same day as a fall's move the opening is shown"),
			  UCataclysmEmpireMapLayout::LatestEventLine(Run), Opened);

	Run->LastMoveDay = 6;
	TestTrue(TEXT("a later fall's move replaces the opening"),
			 UCataclysmEmpireMapLayout::LatestEventLine(Run).StartsWith(TEXT("Day 6: a Quest dungeon moved")));

	Run->LastMoveDay = 0;
	Run->NoteDeath(2, TEXT("the dungeon"), 1, 5, TArray<int32>());
	TestEqual(TEXT("an earlier death does not replace the opening"), UCataclysmEmpireMapLayout::LatestEventLine(Run),
			  Opened);

	Run->NoteDeath(4, TEXT("the dungeon"), 0, 5, TArray<int32>());
	const FString Death = UCataclysmEmpireMapLayout::LastDeathLine(Run);
	TestTrue(TEXT("set-up: the death has a line"), Death.StartsWith(TEXT("Day 4: you died in the dungeon.")));
	TestEqual(TEXT("a death on the opening's own day is shown"), UCataclysmEmpireMapLayout::LatestEventLine(Run),
			  Death);

	// AND IT STAYS THE RUN'S OPENING ONCE THE BOSS HAS BEEN CLEARED.
	Run->LastDeathDay = 0;
	Run->ClearDungeon(BossId);
	TestNull(TEXT("set-up: the boss has left the board"), Run->FindCataclysmDungeon());
	TestEqual(TEXT("the opening is still the latest event after it has been cleared"),
			  UCataclysmEmpireMapLayout::LatestEventLine(Run), Opened);
	return true;
}

// ---------------------------------------------------------------------------
// The status bar
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapStatusBarTest,
	"Cataclysm.BossOnTheMap.TheStatusBarCountsTheBossAsStandingAndPutsNoCityAtRisk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The heads-up status bar (#49) counts the boss among the dungeons standing, because it stands, and puts no city at
 * risk for it, because it bites none. A board holding the boss alone reads "1 dungeon standing" and "0 cities at
 * risk". Prints "BOSS BAR".
 */
bool FCataclysmBossOnTheMapStatusBarTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapTest;

	UCataclysmEmpireRun* Run = MakeTierRun(/* Seed */ 11, /* DifficultyTier */ 1);
	Run->AdvanceDays(4);

	// HAND CLEARS ADD AND REMOVE THEIR OWN DUNGEON, so the board before the last quest clear is the board the four
	// days left.
	const FCataclysmEmpireStatusFacts Before = UCataclysmEmpireStatusBar::FactsOf(Run);
	FinishOne(*Run, Run->ActiveCataclysms[0]);
	const FCataclysmEmpireStatusFacts After = UCataclysmEmpireStatusBar::FactsOf(Run);
	if (!TestNotNull(TEXT("set-up: the boss opened"), Run->FindCataclysmDungeon())
		|| !TestTrue(TEXT("set-up: a run is bound"), After.bRunBound))
	{
		return false;
	}

	AddInfo(FString::Printf(TEXT("BOSS BAR: before \"%s\", after \"%s\""), *UCataclysmEmpireStatusBar::LineFor(Before),
							*UCataclysmEmpireStatusBar::LineFor(After)));
	TestEqual(TEXT("the boss is one dungeon more standing"), After.DungeonsStanding, Before.DungeonsStanding + 1);
	TestEqual(TEXT("and puts no city more at risk"), After.CitiesAtRisk, Before.CitiesAtRisk);

	// EVERY OTHER DUNGEON CLEARED, so the board holds the boss alone.
	TArray<int32> Others;
	for (const FCataclysmDungeon& Standing : Run->Dungeons)
	{
		if (Standing.Type != ECataclysmDungeonType::Cataclysm)
		{
			Others.Add(Standing.DungeonId);
		}
	}
	for (const int32 DungeonId : Others)
	{
		Run->ClearDungeon(DungeonId);
	}
	if (!TestEqual(TEXT("set-up: the boss stands alone"), Run->DungeonCount(), 1))
	{
		return false;
	}

	const FString Alone = UCataclysmEmpireStatusBar::LineFor(UCataclysmEmpireStatusBar::FactsOf(Run));
	TestTrue(TEXT("the boss alone is one dungeon standing, singular"), Alone.StartsWith(TEXT("1 dungeon standing | ")));
	TestTrue(TEXT("and no city at risk"), Alone.EndsWith(TEXT(" | 0 cities at risk")));
	return true;
}

// ---------------------------------------------------------------------------
// Each arena's boss and what it has taken -- issue #3037, slice S7
// ---------------------------------------------------------------------------

/**
 * Slice S7 of `docs/Proposal_Cataclysm_Boss_Room.md`: "The boss marker on the empire map lists each arena's boss and
 * what it has taken". The brief, which the line under the map shows when the marker is pressed, gives one sentence per
 * arena (`UCataclysmEmpireMapLayout::ArenaBossLine`). The coordinating session's rulings R1 to R10 of 2026-12-05 are in
 * `docs/DECISIONS.md`.
 *
 * HEADLESS, as the rest of this group: a run built by hand, its boss's arenas and its contributions set by hand, and
 * every word read from the layout. No world and no writer, so no save slot is written.
 *
 * The last arena's sentence ends with what its hoard will hold (ruling R6), from slice S6's `FCataclysmHoard`;
 * `TheLastArenaSaysWhatItsHoardWillHold` holds its figures to that struct's.
 */
namespace CataclysmBossOnTheMapArenaTest
{
	/** A tier 1 run whose boss stands, with these arenas and no contributions yet. */
	UCataclysmEmpireRun* RunWithArenas(const TArray<ECataclysmType>& Arenas)
	{
		UCataclysmEmpireRun* Run =
			CataclysmBossOnTheMapTest::RunWithItsBossOpen(/* OrdinaryBefore */ 0, /* OrdinaryAfter */ 0);
		FCataclysmDungeon* Boss = Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& Standing)
		{
			return Standing.Type == ECataclysmDungeonType::Cataclysm;
		});
		if (Boss == nullptr)
		{
			return nullptr;
		}
		Boss->Arenas = Arenas;
		// AND THE RUN FACES THEM, so the hand-built boss is the one whose death wins the run, as a real run's boss
		// always holds Cataclysms the run faces. Since per-Cataclysm bosses (2026-12-09) only that boss's last arena
		// names its hoard; a tier 1 run otherwise faces the one Cataclysm its seed draws.
		Run->ActiveCataclysms = Arenas;
		Run->StoppedCataclysms.Reset();
		Run->CataclysmContributions.Reset();
		return Run;
	}

	/** `Count` ordinary dungeons of this sub-type defeated, sent by `Sender` (`None` for nobody). */
	void Give(UCataclysmEmpireRun& Run, ECataclysmType Sender, ECataclysmDungeonSubType SubType, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FCataclysmContribution Contribution;
			Contribution.Sender = Sender;
			Contribution.SubType = SubType;
			Run.CataclysmContributions.Add(Contribution);
		}
	}

	FString NameOf(ECataclysmType Cataclysm)
	{
		return UCataclysmRoster::NameFor(Cataclysm).ToString();
	}

	/** Whether the class the fight places for this Cataclysm calls, asked as the fight asks it. */
	bool TheBossCalls(ECataclysmType Cataclysm)
	{
		const TSubclassOf<ACataclysmEnemyCharacter> Class = ACataclysmDungeonGameMode::CataclysmBossClassFor(Cataclysm);
		const ACataclysmEnemyCharacter* Default = Class ? Class->GetDefaultObject<ACataclysmEnemyCharacter>() : nullptr;
		return Default != nullptr && FCataclysmArenaBossStrength::Calls(Default->EnemyAbilities());
	}

	int32 PercentOf(float Multiplier)
	{
		return FMath::RoundToInt((Multiplier - 1.0f) * 100.0f);
	}

	/** The word for the tier's best rarity, which every hoard item is (slice S6). */
	FString BestRarityWord(int32 DifficultyTier)
	{
		return UCataclysmItemName::RarityWord(UCataclysmDropRoll::TierBestRarity(DifficultyTier));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapArenaWordsTest,
	"Cataclysm.BossOnTheMap.TheBriefNamesEachArenasBossAndWhatItHasTaken",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three arenas, Death, War and Demonic, in that order; every sub-type placed by hand. The exact words of each arena,
 * written out here with the figures worked by hand from the compounded growths:
 * - Death's boss is the Gatekeeper of the graveyard, which COUNTS AS CALLING (its Call the Damned is kept in its list,
 *   never chosen), so its 5 Horde are not health; they are 1 more headstone at the start and 1 more Risen at once, which
 *   is what its fight reads (2026-12-11). 7 Elite are 1.02^7 = 1.149, +15%; 3 Volatile are short of 4 and say what 4
 *   would give. Its 15 contributions are ability level 3, after its name.
 * - The ability level counts every sub-type: Demonic's 17, its Cow Level included, are level 3 too.
 * - War's Gatekeeper has taken nothing.
 * - Demonic's boss is the Psyker, which CALLS NOTHING, so 2 Horde are health, 1.02^2 = +4%; 3 Sacrificial are
 *   1.02^3 = +6% damage; 2 Timed +4% attack speed; 1 Siege 1.04, +4% armour, singular; 8 Volatile 2 more modifiers.
 *   It is the LAST arena, so its sentence ends with its hoard, and its 1 Cow Level is named there and not as strength:
 *   17 contributions, 1 of them Cow Level, are 8 x (1 + 0.34 + 0.10) = 11.52, 11 items, up to 3 upgrades at tier 1.
 * And the brief holds the three in the order fought, between the arena count and "It stands on no city". Prints
 * "ARENA WORDS".
 */
bool FCataclysmBossOnTheMapArenaWordsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using ESub = ECataclysmDungeonSubType;

	UCataclysmEmpireRun* Run =
		RunWithArenas({ECataclysmType::Death, ECataclysmType::War, ECataclysmType::Demonic});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run))
	{
		return false;
	}
	Give(*Run, ECataclysmType::Death, ESub::Elite, 7);
	Give(*Run, ECataclysmType::Death, ESub::Horde, 5);
	Give(*Run, ECataclysmType::Death, ESub::Volatile, 3);
	Give(*Run, ECataclysmType::Demonic, ESub::Sacrificial, 3);
	Give(*Run, ECataclysmType::Demonic, ESub::Timed, 2);
	Give(*Run, ECataclysmType::Demonic, ESub::Siege, 1);
	Give(*Run, ECataclysmType::Demonic, ESub::Horde, 2);
	Give(*Run, ECataclysmType::Demonic, ESub::Volatile, 8);
	Give(*Run, ECataclysmType::Demonic, ESub::CowLevel, 1);

	const FString Death = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	const FString War = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);
	const FString Demonic = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 2);
	const FString Brief = UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Run);
	AddInfo(FString::Printf(TEXT("ARENA WORDS: \"%s\" / \"%s\" / \"%s\""), *Death, *War, *Demonic));

	TestTrue(TEXT("set-up: Death's boss calls"), TheBossCalls(ECataclysmType::Death));
	TestFalse(TEXT("set-up: the Psyker calls nothing"), TheBossCalls(ECataclysmType::Demonic));

	TestEqual(TEXT("**the first arena: The Cursed Abomination in its full form, and what Death's dungeons gave it**"), Death,
			  FString::Printf(TEXT("Arena 1, The Cursed Abomination in its full form (%s), ability level 3: health +15%% from 7 Elite dungeons; 1 more "
								   "headstone at the start, and 1 more Risen at once, from 5 Horde dungeons; 3 Volatile "
								   "dungeons, one more enemy modifier at 4."),
							  *NameOf(ECataclysmType::Death)));
	TestEqual(TEXT("**the second: the Warlord, nothing taken**"), War,
			  FString::Printf(TEXT("Arena 2, The Warlord (%s): has taken nothing."), *NameOf(ECataclysmType::War)));
	TestEqual(TEXT("**the third: the Psyker, whose Horde is health since it calls nothing, and the last arena's hoard**"),
			  Demonic,
			  FString::Printf(TEXT("Arena 3, The Psyker (%s), ability level 3: damage +6%% from 3 Sacrificial dungeons; "
								   "attack speed +4%% "
								   "from 2 Timed dungeons; armour +4%% from 1 Siege dungeon; health +4%% from 2 Horde "
								   "dungeons, since it calls nothing; 2 more enemy modifiers from 8 Volatile dungeons. Its "
								   "hoard: 11 %s items, up to 3 of them upgrades over what you wear when it drops, with "
								   "+10%% hoard items each from 1 Cow Level dungeon."),
							  *NameOf(ECataclysmType::Demonic), *BestRarityWord(1)));
	TestFalse(TEXT("only the last arena names a hoard"), Death.Contains(TEXT("hoard")) || War.Contains(TEXT("hoard")));

	TestTrue(TEXT("**the brief holds the three in the order fought, before \"It stands on no city\"**"),
			 Brief.Contains(FString::Printf(TEXT("%s %s %s It stands on no city"), *Death, *War, *Demonic)));
	TestEqual(TEXT("no arena past the last"), UCataclysmEmpireMapLayout::ArenaBossLine(Run, 3), FString());
	TestEqual(TEXT("and none before the first"), UCataclysmEmpireMapLayout::ArenaBossLine(Run, -1), FString());
	TestEqual(TEXT("and none with no run"), UCataclysmEmpireMapLayout::ArenaBossLine(nullptr, 0), FString());
	TestFalse(TEXT("the brief still gives no floors"), Brief.Contains(TEXT("floor")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapArenaFiguresTest,
	"Cataclysm.BossOnTheMap.TheBriefsFiguresAreTheOnesTheFightApplies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The figures the brief gives are the ones the fight applies: for each arena, "in all" and the single-source figures
 * equal `FCataclysmArenaBossStrength::For` of what `UCataclysmEmpireRun::ContributionsToTheArenaOf` gives that arena,
 * with whether the boss calls asked as the fight asks it. Two arenas, Death and Demonic: Death's own 7 Elite and 4
 * Horde, Demonic's own 5 Sacrificial, and 4 contributions nobody sent, 2 to each.
 * - Death: health from Elite and the unrecorded, "in all" the compounded product; damage from the unrecorded alone.
 *   Its 4 Horde are 1 more headstone at the start and 1 more Risen at once, NOT health, because its boss counts as
 *   calling (2026-12-11).
 * - Demonic: damage from Sacrificial and the unrecorded, "in all"; health from the unrecorded alone.
 * THE CONTROL: one more Elite to Death moves its "in all" health to the new product, so the line is read from the run
 * and not fixed. Prints "ARENA FIGURES".
 */
bool FCataclysmBossOnTheMapArenaFiguresTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using ESub = ECataclysmDungeonSubType;

	const TArray<ECataclysmType> Arenas = {ECataclysmType::Death, ECataclysmType::Demonic};
	UCataclysmEmpireRun* Run = RunWithArenas(Arenas);
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run))
	{
		return false;
	}
	Give(*Run, ECataclysmType::Death, ESub::Elite, 7);
	Give(*Run, ECataclysmType::Death, ESub::Horde, 4);
	Give(*Run, ECataclysmType::Demonic, ESub::Sacrificial, 5);
	Give(*Run, ECataclysmType::None, ESub::None, 4);

	const auto FightOf = [&Run, &Arenas](ECataclysmType Arena)
	{
		return FCataclysmArenaBossStrength::For(
			UCataclysmEmpireRun::ContributionsToTheArenaOf(Arena, Arenas, Run->CataclysmContributions),
			TheBossCalls(Arena));
	};
	const FCataclysmArenaBossStrength DeathFight = FightOf(ECataclysmType::Death);
	const FCataclysmArenaBossStrength DemonicFight = FightOf(ECataclysmType::Demonic);
	const FString Death = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	const FString Demonic = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);

	TestEqual(TEXT("set-up: the fight gives Death's Gatekeeper 1 more creature per call"),
			  DeathFight.ExtraCreaturesPerCall, 1);
	TestTrue(TEXT("**Death: its health in all is the fight's**"),
			 Death.Contains(FString::Printf(TEXT("; health +%d%% in all"), PercentOf(DeathFight.HealthMultiplier))));
	TestTrue(TEXT("**and its damage, from the unrecorded alone, is the fight's**"),
			 Death.Contains(FString::Printf(TEXT("and damage +%d%% from 2 dungeons whose kind was not recorded"),
											PercentOf(DeathFight.DamageMultiplier))));
	TestTrue(TEXT("**and its Horde is headstones and Risen, as the fight gives them**"),
			 Death.Contains(FString::Printf(TEXT("; %d more headstone at the start, and %d more Risen at once, from 4 Horde "
												 "dungeons"),
											DeathFight.ExtraCreaturesPerCall, DeathFight.ExtraCreaturesPerCall)));
	TestFalse(TEXT("and not health"), Death.Contains(TEXT("since it calls nothing")));
	TestFalse(TEXT("and Death names no damage in all, which one source raises"),
			  Death.Contains(FString::Printf(TEXT("; damage +%d%% in all"), PercentOf(DeathFight.DamageMultiplier))));
	TestTrue(TEXT("**Demonic: its damage in all is the fight's**"),
			 Demonic.Contains(FString::Printf(TEXT("; damage +%d%% in all"), PercentOf(DemonicFight.DamageMultiplier))));
	TestTrue(TEXT("**and its health, from the unrecorded alone, is the fight's**"),
			 Demonic.Contains(FString::Printf(TEXT("health +%d%% and damage"), PercentOf(DemonicFight.HealthMultiplier))));
	TestFalse(TEXT("and Demonic names no health in all"),
			  Demonic.Contains(FString::Printf(TEXT("; health +%d%% in all"), PercentOf(DemonicFight.HealthMultiplier))));

	// THE CONTROL: one more Elite to Death.
	const int32 HealthBefore = PercentOf(DeathFight.HealthMultiplier);
	Give(*Run, ECataclysmType::Death, ESub::Elite, 1);
	const int32 HealthAfter = PercentOf(FightOf(ECataclysmType::Death).HealthMultiplier);
	const FString DeathAfter = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	AddInfo(FString::Printf(TEXT("ARENA FIGURES: \"%s\" / \"%s\"; one Elite more: \"%s\""), *Death, *Demonic,
							*DeathAfter));
	TestNotEqual(TEXT("CONTROL set-up: one more Elite moves the fight's health"), HealthAfter, HealthBefore);
	TestTrue(TEXT("CONTROL: and the brief's health in all moves with it"),
			 DeathAfter.Contains(FString::Printf(TEXT("; health +%d%% in all"), HealthAfter)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapArenaShareTest,
	"Cataclysm.BossOnTheMap.AShareOfTheUnplacedShowsAsAFraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Contributions nobody sent are spread evenly over the arenas (`ContributionsToTheArenaOf`), so a count can be a
 * fraction: 3 Elite over 2 arenas is 1.5 each, shown to one decimal (ruling R3), and 1.02^1.5 is +3%. THE CONTROL: 1
 * Elite over 1 arena is whole and singular, "1 Elite dungeon". Prints "ARENA SHARE".
 */
bool FCataclysmBossOnTheMapArenaShareTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using ESub = ECataclysmDungeonSubType;

	UCataclysmEmpireRun* Two = RunWithArenas({ECataclysmType::Death, ECataclysmType::War});
	UCataclysmEmpireRun* One = RunWithArenas({ECataclysmType::Death});
	if (!TestNotNull(TEXT("set-up: the first run opened its boss"), Two)
		|| !TestNotNull(TEXT("set-up: the second run opened its boss"), One))
	{
		return false;
	}
	Give(*Two, ECataclysmType::None, ESub::Elite, 3);
	Give(*One, ECataclysmType::None, ESub::Elite, 1);

	const FString First = UCataclysmEmpireMapLayout::ArenaBossLine(Two, 0);
	const FString Second = UCataclysmEmpireMapLayout::ArenaBossLine(Two, 1);
	const FString Whole = UCataclysmEmpireMapLayout::ArenaBossLine(One, 0);
	AddInfo(FString::Printf(TEXT("ARENA SHARE: \"%s\" / \"%s\"; whole: \"%s\""), *First, *Second, *Whole));

	// THE LAST ARENA'S SENTENCE GOES ON TO ITS HOARD, so these read up to the period that ends what it has taken.
	TestTrue(TEXT("**the first arena holds 1.5, to one decimal**"),
			 First.EndsWith(TEXT(": health +3% from 1.5 Elite dungeons.")));
	TestTrue(TEXT("**and so does the second**"), Second.Contains(TEXT(": health +3% from 1.5 Elite dungeons. Its hoard: ")));
	TestTrue(TEXT("CONTROL: one over one arena is whole and singular"),
			 Whole.Contains(TEXT(": health +2% from 1 Elite dungeon. Its hoard: ")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapOwnersSaveTest,
	"Cataclysm.BossOnTheMap.TheOwnersSaveReadsThePsykerWithNineUnrecordedDungeons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's save as the coordinating session described it on 2026-12-05: one arena, Demonic's, at tier 1, holding 9
 * contributions an older save was converted into, with neither a sender nor a sub-type. Its boss is the Psyker; 9 with
 * no sub-type are 1.01^9 = 1.094 to health and to damage, +9% each (ruling R7), exactly what the fight applies to it.
 * Its one arena is the last, so the sentence ends with the hoard: 9 contributions are 8 x 1.18 = 9.44, 9 items of
 * tier 1's best rarity, up to 3 of them upgrades. Prints "OWNER'S ARENA".
 */
bool FCataclysmBossOnTheMapOwnersSaveTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;

	UCataclysmEmpireRun* Run = RunWithArenas({ECataclysmType::Demonic});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run))
	{
		return false;
	}
	Give(*Run, ECataclysmType::None, ECataclysmDungeonSubType::None, 9);

	const FString Line = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	AddInfo(FString::Printf(TEXT("OWNER'S ARENA: \"%s\""), *Line));
	TestEqual(TEXT("**the Psyker, with health and damage +9% from 9 dungeons whose kind was not recorded, and its hoard**"),
			  Line,
			  FString::Printf(TEXT("Arena 1, The Psyker (%s), ability level 1: health +9%% and damage +9%% from 9 dungeons "
								   "whose kind was not recorded. Its hoard: 9 %s items, up to 3 of them upgrades over what "
								   "you wear when it drops."),
							  *NameOf(ECataclysmType::Demonic), *BestRarityWord(1)));
	TestTrue(TEXT("and the brief the marker shows holds it"),
			 UCataclysmEmpireMapLayout::CataclysmDungeonBrief(Run).Contains(Line));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapHoardTest,
	"Cataclysm.BossOnTheMap.TheLastArenaSaysWhatItsHoardWillHold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The last arena's sentence ends with what its boss's hoard will hold (ruling R6 of 2026-12-05), and its figures are
 * slice S6's: the items are `FCataclysmHoard::ItemsAt` of the tier and that arena's contributions, all of the tier's
 * best rarity, and the upgrades are given as a maximum, `FCataclysmHoard::UpgradesAt` and no more than the
 * items, since how many the hoard gives is decided against what is worn when it drops. Two arenas, Death then Demonic,
 * at tier 1: Death's 5 Elite and Demonic's 3 Sacrificial. Demonic's 3 are 8 x 1.06 = 8.48, 8 items, up to 3 upgrades,
 * and Death's arena, not the last, names no hoard.
 * - THE COW LEVEL CONTROL: 2 Cow Level to Demonic add 2% and 10% each, 8 x 1.30 = 10.4, 10 items, named in the hoard as
 *   "+10% hoard items each" and not as strength; 1 Cow Level to Death, not the last, is "no strength" and leaves the
 *   hoard's count where it was.
 * - THE TIER CONTROL: at tier 4 the base count is 3 and the upgrades 1, 3 x 1.30 = 3.9, 3 items, "up to 1 of them an
 *   upgrade", of tier 4's rarity.
 * - A last arena that holds only Cow Level "has taken no strength", and its hoard names them: 8 x 1.12 = 8.96, 8.
 * Prints "ARENA HOARD".
 */
bool FCataclysmBossOnTheMapHoardTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using ESub = ECataclysmDungeonSubType;

	const TArray<ECataclysmType> Arenas = {ECataclysmType::Death, ECataclysmType::Demonic};
	UCataclysmEmpireRun* Run = RunWithArenas(Arenas);
	UCataclysmEmpireRun* OnlyCow = RunWithArenas({ECataclysmType::Demonic});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run)
		|| !TestNotNull(TEXT("set-up: the second run opened its boss"), OnlyCow)
		|| !TestEqual(TEXT("set-up: at tier 1"), Run->DifficultyTier, 1))
	{
		return false;
	}
	Give(*Run, ECataclysmType::Death, ESub::Elite, 5);
	Give(*Run, ECataclysmType::Demonic, ESub::Sacrificial, 3);

	// WHAT THE FIGHT WOULD DROP, asked of S6's functions as `ACataclysmDungeonGameMode` asks them.
	const auto HoardOf = [&Run, &Arenas](int32 Tier, int32& OutItems, int32& OutUpgrades)
	{
		const FCataclysmArenaContributions Held =
			UCataclysmEmpireRun::ContributionsToTheArenaOf(ECataclysmType::Demonic, Arenas, Run->CataclysmContributions);
		OutItems = FCataclysmHoard::ItemsAt(Tier, Held);
		OutUpgrades = FMath::Min(FCataclysmHoard::UpgradesAt(Tier), OutItems);
		return Held;
	};
	const auto Tail = [](int32 Items, const FString& Rarity, int32 Upgrades)
	{
		return FString::Printf(TEXT(" Its hoard: %d %s items, up to %d of them %s over what you wear when it drops"),
							   Items, *Rarity, Upgrades, Upgrades == 1 ? TEXT("an upgrade") : TEXT("upgrades"));
	};

	int32 Items = 0;
	int32 Upgrades = 0;
	const FCataclysmArenaContributions Held = HoardOf(1, Items, Upgrades);
	const FString Death = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	const FString Demonic = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);
	TestEqual(TEXT("set-up: S6 gives Demonic's arena 8 items at tier 1"), Items, 8);
	TestEqual(TEXT("set-up: and up to 3 upgrades"), Upgrades, 3);
	TestTrue(TEXT("**the last arena's sentence ends with S6's hoard**"),
			 Demonic.EndsWith(Tail(Items, BestRarityWord(1), Upgrades) + TEXT(".")));
	TestEqual(TEXT("and that sentence is the layout's own"), Demonic.Right(UCataclysmEmpireMapLayout::HoardSentence(1, Held).Len()),
			  UCataclysmEmpireMapLayout::HoardSentence(1, Held));
	TestFalse(TEXT("**the first arena, not the last, names no hoard**"), Death.Contains(TEXT("hoard")));

	// THE COW LEVEL CONTROL.
	Give(*Run, ECataclysmType::Demonic, ESub::CowLevel, 2);
	Give(*Run, ECataclysmType::Death, ESub::CowLevel, 1);
	int32 CowItems = 0;
	int32 CowUpgrades = 0;
	HoardOf(1, CowItems, CowUpgrades);
	const FString DeathCow = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	const FString DemonicCow = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);
	TestEqual(TEXT("CONTROL set-up: S6 gives 10 items with 2 Cow Level"), CowItems, 10);
	TestTrue(TEXT("**CONTROL: the Cow Level raises the hoard's count and is named there as quantity**"),
			 DemonicCow.EndsWith(Tail(CowItems, BestRarityWord(1), CowUpgrades)
								 + TEXT(", with +10% hoard items each from 2 Cow Level dungeons.")));
	TestFalse(TEXT("CONTROL: and not as strength in the last arena"), DemonicCow.Contains(TEXT("no strength")));
	TestTrue(TEXT("CONTROL: in an earlier arena it is no strength"),
			 DeathCow.Contains(TEXT("; no strength from 1 Cow Level dungeon.")) && !DeathCow.Contains(TEXT("hoard")));

	// THE TIER CONTROL.
	Run->DifficultyTier = 4;
	int32 TierItems = 0;
	int32 TierUpgrades = 0;
	HoardOf(4, TierItems, TierUpgrades);
	const FString DemonicTier = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);
	TestEqual(TEXT("TIER set-up: S6 gives 3 items at tier 4 with these contributions"), TierItems, 3);
	TestEqual(TEXT("TIER set-up: and 1 upgrade"), TierUpgrades, 1);
	TestTrue(TEXT("**TIER: the hoard follows the tier, singular upgrade and the tier's rarity**"),
			 DemonicTier.Contains(Tail(TierItems, BestRarityWord(4), TierUpgrades) + TEXT(", with ")));

	// A LAST ARENA OF ONLY COW LEVEL.
	Give(*OnlyCow, ECataclysmType::Demonic, ESub::CowLevel, 1);
	const FString Cow = UCataclysmEmpireMapLayout::ArenaBossLine(OnlyCow, 0);
	AddInfo(FString::Printf(TEXT("ARENA HOARD: \"%s\" / \"%s\"; with Cow Level: \"%s\" / \"%s\"; tier 4: \"%s\"; only Cow "
								 "Level: \"%s\""),
							*Death, *Demonic, *DeathCow, *DemonicCow, *DemonicTier, *Cow));
	TestEqual(TEXT("**a last arena of only Cow Level has taken no strength, and its hoard names them**"), Cow,
			  FString::Printf(TEXT("Arena 1, The Psyker (%s): has taken no strength.%s, with +10%% hoard items each from 1 "
								   "Cow Level dungeon."),
							  *NameOf(ECataclysmType::Demonic), *Tail(8, BestRarityWord(1), 3)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapDetailWrapsTest,
	"Cataclysm.BossOnTheMap.TheDetailLineWrapsALongBrief",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The brief is several sentences once each arena has its own, and the line under the map that shows it,
 * `DetailLabel` of the empire map's widget asset, must wrap it rather than run it off the screen. The asset is the one
 * play opens: its path is read from the player controller's own `EmpireMapScreenClass`, so the test cannot name a
 * different one. `tools/generate_interface_assets.py` sets "auto_wrap_text" on it when it writes the first version;
 * a designer owns it afterwards, so this reads the asset. Prints "DETAIL WRAP".
 */
bool FCataclysmBossOnTheMapDetailWrapsTest::RunTest(const FString& Parameters)
{
	const FSoftClassProperty* Property =
		FindFProperty<FSoftClassProperty>(ACataclysmPlayerController::StaticClass(), TEXT("EmpireMapScreenClass"));
	if (!TestNotNull(TEXT("set-up: the player controller holds the empire map's class"), Property))
	{
		return false;
	}
	FSoftObjectPtr Path = Property->GetPropertyValue_InContainer(GetDefault<ACataclysmPlayerController>());
	UClass* ScreenClass = Cast<UClass>(Path.LoadSynchronous());
	const UWidgetBlueprintGeneratedClass* Generated = Cast<UWidgetBlueprintGeneratedClass>(ScreenClass);
	const UWidgetTree* Tree = Generated ? Generated->GetWidgetTreeArchetype() : nullptr;
	const UTextBlock* Detail = Tree ? Cast<UTextBlock>(Tree->FindWidget(TEXT("DetailLabel"))) : nullptr;
	AddInfo(FString::Printf(TEXT("DETAIL WRAP: %s %s; DetailLabel %s, wraps %s"), *Path.ToString(),
							ScreenClass ? TEXT("loads") : TEXT("DOES NOT LOAD"), Detail ? TEXT("found") : TEXT("NOT FOUND"),
							Detail ? (Detail->GetAutoWrapText() ? TEXT("yes") : TEXT("NO")) : TEXT("-")));
	if (!TestNotNull(TEXT("set-up: the empire map's asset loads, with a DetailLabel text block"), Detail))
	{
		return false;
	}
	TestTrue(TEXT("**the line under the map wraps**"), Detail->GetAutoWrapText());
	return true;
}

/**
 * THE ARENA LINE NAMES THE ABILITY LEVEL AND THE DEATH BOSS'S HEADSTONES (2026-12-11). Two arenas, Death and War, each
 * given its own: Death 8 Horde and 2 Elite, ten in all, which are ability level 2 and two Horde steps; War 4 Horde only,
 * one short of a level. (The first window gave War 4 Elite as well, which is 8 and level 1: the test's mistake.) Death's line names "ability level 2" after the boss and "2 more headstones at the start,
 * and 2 more Risen at once" for its Horde. War's names no level and its Horde is still "1 more creature per call", since
 * its Gatekeeper calls Imps. Prints "ARENA LEVEL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapArenaLevelTest,
	"Cataclysm.BossOnTheMap.TheArenaLineNamesTheAbilityLevelAndTheDeathBosssHeadstones",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossOnTheMapArenaLevelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using ESub = ECataclysmDungeonSubType;

	UCataclysmEmpireRun* Run = RunWithArenas({ECataclysmType::Death, ECataclysmType::War});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run))
	{
		return false;
	}
	Give(*Run, ECataclysmType::Death, ESub::Horde, 8);
	Give(*Run, ECataclysmType::Death, ESub::Elite, 2);
	Give(*Run, ECataclysmType::War, ESub::Horde, 4);
	const FString Death = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	const FString War = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 1);
	AddInfo(FString::Printf(TEXT("ARENA LEVEL: \"%s\" / \"%s\""), *Death, *War));

	// ITS NAME IS THE LAYOUT'S: "The Cursed Abomination in its full form", as the test of the first arena's whole line reads it.
	TestTrue(TEXT("**Death's ten are ability level 2, after its name**"),
			 Death.StartsWith(FString::Printf(TEXT("Arena 1, The Cursed Abomination in its full form (%s), ability level 2: "),
											  *NameOf(ECataclysmType::Death))));
	TestTrue(TEXT("**and its 8 Horde are headstones and Risen**"),
			 Death.Contains(TEXT("; 2 more headstones at the start, and 2 more Risen at once, from 8 Horde dungeons")));
	TestFalse(TEXT("**and not creatures per call**"), Death.Contains(TEXT("per call")));
	TestTrue(TEXT("**War's four name no level**"),
			 War.StartsWith(FString::Printf(TEXT("Arena 2, The Warlord (%s): "), *NameOf(ECataclysmType::War))));
	TestFalse(TEXT("**none at all**"), War.Contains(TEXT("ability level")));
	// THE WARLORD CALLS NOTHING, BUT HIS HORDE IS MORE SIEGE STANDARDS (slice L3 of the War boss, 2026-12-12, ruling U13;
	// slice L1a had made it health). Changed on purpose: one for every four, so four Horde are one more.
	TestTrue(TEXT("**and its Horde is one more Siege Standard at each Reforged**"),
			 War.Contains(TEXT("1 more Siege Standard at each Reforged from 4 Horde dungeons")));
	TestFalse(TEXT("**and not health**"), War.Contains(TEXT("since it calls nothing")));
	TestFalse(TEXT("and not creatures per call"), War.Contains(TEXT("per call")));
	TestFalse(TEXT("**and raises no headstone**"), War.Contains(TEXT("headstone")));
	return true;
}

/**
 * THE DEATH BOSS'S EXTRA HEADSTONES STOP AT THE SIX OUTER ONES THE SCHEDULE LEAVES (ruling A, 2026-12-11). An extra is
 * drawn from outside the Harvest's reach, as the others are; the yard has 20 there, and the schedule's own draws take
 * 14. So the cap is 6; ten steps are due 22 in a whole fight and a drawn fight activates 22; and forty Horde to the
 * Death arena read "6 more headstones at the start, and 10 more Risen at once": the map promises no headstone the fight
 * does not draw, and the Risen are not held. The contributions branch's first window found 22 drawn under a cap of 8.
 * Prints "SIX OUTER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBossOnTheMapSixOuterTest,
	"Cataclysm.BossOnTheMap.TheDeathBosssExtraHeadstonesStopAtTheSixOuterOnesTheScheduleLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBossOnTheMapSixOuterTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBossOnTheMapArenaTest;
	using Stones = FCataclysmGraveyardHeadstones;

	int32 Outer = 0;
	for (int32 Index = 0; Index < Stones::Count; ++Index)
	{
		Outer += Stones::IsInsideTheHarvest(Index) ? 0 : 1;
	}
	TestEqual(TEXT("set-up: the yard has 20 headstones outside the Harvest's reach"), Outer, 20);
	TestEqual(TEXT("**the cap is 6**"), Stones::MostExtraAtTheStart(), 6);
	TestEqual(TEXT("**ten steps give 6 at the start**"), Stones::ExtraAtTheStart(10), 6);
	TestEqual(TEXT("**six steps give 6**"), Stones::ExtraAtTheStart(6), 6);
	TestEqual(TEXT("**ten steps are due 22 in the whole fight**"), Stones::ActivationsDueAt(0.0f, 10), 22);

	FRandomStream Stream(11);
	TArray<ECataclysmHeadstoneState> States;
	States.Init(ECataclysmHeadstoneState::Inactive, Stones::Count);
	int32 Made = 0;
	int32 Drawn = 0;
	for (const float Share : {1.0f, 0.5f, 0.0f})
	{
		Drawn += Stones::ActivateDue(Stream, States, Made, Share, 10).Num();
	}
	TestEqual(TEXT("**and a whole fight drawn with ten steps activates all 22**"), Drawn, 22);

	UCataclysmEmpireRun* Run = RunWithArenas({ECataclysmType::Death});
	if (!TestNotNull(TEXT("set-up: the run opened its boss"), Run))
	{
		return false;
	}
	Give(*Run, ECataclysmType::Death, ECataclysmDungeonSubType::Horde, 40);
	const FString Line = UCataclysmEmpireMapLayout::ArenaBossLine(Run, 0);
	AddInfo(FString::Printf(TEXT("SIX OUTER: cap %d, due %d, drawn %d; \"%s\""), Stones::MostExtraAtTheStart(),
							Stones::ActivationsDueAt(0.0f, 10), Drawn, *Line));
	TestTrue(TEXT("**forty Horde read 6 headstones and 10 Risen**"),
			 Line.Contains(TEXT("6 more headstones at the start, and 10 more Risen at once, from 40 Horde dungeons")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
