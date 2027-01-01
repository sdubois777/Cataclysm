// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/CataclysmDataRows.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmChoicePanelWidget.h"
#include "Interface/CataclysmCityScreenWidget.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Interface/CataclysmEmpireTreeLayout.h"
#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Interface/CataclysmPassiveTreeLayout.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The empire upgrade tree's screen, and the empire map's button that opens it. Issue #2741 slice 2.
 *
 * `Cataclysm.EmpireTreeScreen.` IS A NEW GROUP and selects these and nothing else.
 *
 * HEADLESS, LIKE THE CLASS TREE SCREEN'S TESTS: the automation command passes `-nullrhi`, so a test can make
 * `UCataclysmEmpireTreeWidget` but not its Widget Blueprint, and every bound widget is null. What the screen says is
 * read from its own text functions, which write the labels, and from `UCataclysmEmpireTreeLayout`; what a click does is
 * driven through `TouchNode` and `PressRespec`, the functions the buttons call. Buying, choosing and respec go through
 * `UCataclysmGameInstance`, slice 1b's, against a world with a possessed player, built as slice 1b's tests build it.
 *
 * THE SLOT IS THE TEST'S OWN, for slice 1b's reason: the account slot of an automation test ends in `_AutomationTest`,
 * and each scene deletes it first. No scene begins the save writer, so nothing here writes a save.
 *
 * WHAT IS NOT HERE: the Widget Blueprint (the editor's compile of `WBP_EmpireTree` checks its bindings, and
 * `tools/tests/test_the_empire_tree_screen_is_generated_with_its_bindings.py` checks the generator adds them); opening
 * the screen through the player controller, which loads that Blueprint; the first view, the whole tree, which
 * `NativeConstruct` chooses and no test reads; what a bought node does (slices 3 to 5); and how the drawing looks, which
 * no headless test can see (the automation command passes `-nullrhi`).
 */
namespace CataclysmEmpireTreeScreenTest
{
	// The tree file's identifiers, as slice 1a's and 1b's tests name them.
	const FName StructuralIntegrity(TEXT("basic_0000000w"));	// Architect, a root, 10 points
	const FName FortifiedGates(TEXT("basic_arch_t1d"));			// <- Structural Integrity at 2, 8 points
	const FName MasonryTechniques(TEXT("basic_00000010"));		// <- Fortified Gates at 6, 15 points
	const FName MerchantGuild(TEXT("basic_tres_t1e"));		// Treasury, <- Coinage at 2; waits on a market
	// (Rough Draft, an Artisan root, was the node used here until #2741's crafting slice C4 built it, 2026-11-25.)
	const FName Foundations(TEXT("capstone_0000000m"));			// the centre, at 25: Aegis of Hope, The Delver, The Hoarder

	/** The one sentence buying, choosing and respec all say during a walk. */
	const TCHAR* const WalkRefusal = TEXT("The empire upgrade tree can be changed in the capital, not during a walk.");

	/** A world with this project's game instance and a possessed player of one partition. */
	struct FTreeScreenScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const { return World && Instance && State; }

		/** The scene's account record: the one the game instance holds for its partition. */
		UCataclysmAccountSave* Account() const { return Instance != nullptr ? Instance->AccountFor(Partition) : nullptr; }

		/** The run, or null when the scene has none. */
		UCataclysmEmpireRun* Run() const
		{
			return World != nullptr ? UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false) : nullptr;
		}
	};

	/** Waits for any write to the slot to finish, then deletes it when it exists. */
	void DeleteTheSlot(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		if (UGameplayStatics::DoesSaveGameExist(SlotName, UCataclysmSaveWriter::UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, UCataclysmSaveWriter::UserIndex);
		}
	}

	/**
	 * The scene: a Standard partition, offline, the test's account slot emptied first. `bWithARun` begins a run at the
	 * Standard rung, as a character's run is begun. The save writer is not begun, so nothing is written.
	 */
	FTreeScreenScene MakeScene(bool bSoloSelfFound, bool bWithARun)
	{
		FTreeScreenScene Out;
		Out.Partition.Lethality = ECataclysmLethality::Standard;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		Out.Partition.bSoloSelfFound = bSoloSelfFound;

		const FString Slot = UCataclysmGameInstance::AccountSlotFor(Out.Partition);
		if (!Slot.IsEmpty())
		{
			DeleteTheSlot(Slot);
		}

		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}

		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);

		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Character);
			Out.State->SetIdentity(TEXT("Treewatcher"), Out.Partition);
		}
		else
		{
			Out.State = nullptr;
		}

		if (bWithARun)
		{
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
			Out.Instance->BeginEmpireRun(/*Seed*/ 2741, ECataclysmSurgeMode::Static,
										 static_cast<int32>(ECataclysmLethality::Standard), /*DifficultyTier*/ 1);
		}
		return Out;
	}

	/** The screen, reading the scene's world, with the generated tables. Made with no Blueprint, as every test makes it. */
	UCataclysmEmpireTreeWidget* MakeScreen(const FTreeScreenScene& Scene)
	{
		UCataclysmEmpireTreeWidget* Screen = NewObject<UCataclysmEmpireTreeWidget>();
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->SetPanelSizeForTests(FVector2D(1600.0, 900.0));
		}
		return Screen;
	}

	/** Twenty-five points in the Architect branch, the centre's first threshold: 10, 8 and 7 along one line of it. */
	void SpendTwentyFiveInArchitect(FCataclysmPassiveAllocation& Tree)
	{
		Tree.Add(StructuralIntegrity, 10);
		Tree.Add(FortifiedGates, 8);
		Tree.Add(MasonryTechniques, 7);
	}
}

// NO `using namespace` AT FILE SCOPE, for the reason `CataclysmEmpireTreeTests.cpp` gives: in a unity build it would
// reach the files compiled after this one. Each test opens the namespace inside its body.

// ---------------------------------------------------------------------------
// The words
// ---------------------------------------------------------------------------

/**
 * Every sentence the screen shows comes from `UCataclysmEmpireTreeLayout`, and these are its words: the six views, the
 * whole tree first and then the branches in the file's order with the centre named "The centre", each view's button
 * with its points, the bank (an account's, and a Solo Self-Found character's own), a view's points, a node's name and
 * its line, a capstone's options, and the Respec button's two faces. Prints "WORDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenWordsTest,
	"Cataclysm.EmpireTreeScreen.TheLayoutSaysWhatTheScreenShows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenWordsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const FCataclysmEmpireTreeNodeRow* Integrity = UCataclysmEmpireTree::FindNode(Nodes, StructuralIntegrity);
	const FCataclysmEmpireTreeNodeRow* Capstone = UCataclysmEmpireTree::FindNode(Nodes, Foundations);
	if (!TestNotNull(TEXT("set-up: the generated node table loads"), Nodes)
		|| !TestNotNull(TEXT("set-up: with Structural Integrity in it"), Integrity)
		|| !TestNotNull(TEXT("set-up: and Foundations of the Empire"), Capstone))
	{
		return false;
	}

	const TArray<FString> Views = UCataclysmEmpireTreeLayout::Views();
	AddInfo(FString::Printf(TEXT("WORDS: the views are %s"), *FString::Join(Views, TEXT(", "))));
	TestEqual(TEXT("six views: the whole tree, then the four branches and the centre in the file's order"), Views,
			  TArray<FString>({ TEXT("Whole tree"), TEXT("Architect"), TEXT("Explorer"), TEXT("Treasury"), TEXT("Artisan"),
								TEXT("Centre") }));
	TestEqual(TEXT("the whole tree's view is named for a person"),
			  UCataclysmEmpireTreeLayout::ViewLabel(UCataclysmEmpireTreeLayout::WholeTreeView),
			  FString(TEXT("The whole tree")));
	TestEqual(TEXT("the centre's view too"), UCataclysmEmpireTreeLayout::ViewLabel(TEXT("Centre")),
			  FString(TEXT("The centre")));
	TestEqual(TEXT("a branch's view by its own name"), UCataclysmEmpireTreeLayout::ViewLabel(TEXT("Explorer")),
			  FString(TEXT("Explorer")));
	TestEqual(TEXT("a view's button says its points"), UCataclysmEmpireTreeLayout::ViewButtonLabel(TEXT("Architect"), 26),
			  FString(TEXT("Architect  26 points")));
	TestEqual(TEXT("one point is one point"), UCataclysmEmpireTreeLayout::ViewButtonLabel(TEXT("Centre"), 1),
			  FString(TEXT("The centre  1 point")));

	TestEqual(TEXT("the bank, with the whole points that can be spent"), UCataclysmEmpireTreeLayout::BankLine(3.5, false),
			  FString(TEXT("3 empire upgrade points to spend")));
	TestEqual(TEXT("a Solo Self-Found character's bank says it is its own"),
			  UCataclysmEmpireTreeLayout::BankLine(1.0, true),
			  FString(TEXT("1 empire upgrade point to spend; this character's own")));

	TestEqual(TEXT("a branch's points, one"), UCataclysmEmpireTreeLayout::BranchLine(TEXT("Centre"), 1, 1, 26, 26),
			  FString(TEXT("The centre: 1 point spent here, 26 in the whole tree")));
	TestEqual(TEXT("and more than one"), UCataclysmEmpireTreeLayout::BranchLine(TEXT("Architect"), 3, 3, 3, 3),
			  FString(TEXT("Architect: 3 points spent here, 3 in the whole tree")));
	TestEqual(TEXT("a branch some of whose points sleep says how many work now"),
			  UCataclysmEmpireTreeLayout::BranchLine(TEXT("Explorer"), 26, 8, 106, 40),
			  FString(TEXT("Explorer: 26 points spent here, 8 work now; 106 in the whole tree")));
	TestEqual(TEXT("and one that works"), UCataclysmEmpireTreeLayout::BranchLine(TEXT("Explorer"), 2, 1, 2, 1),
			  FString(TEXT("Explorer: 2 points spent here, 1 works now; 2 in the whole tree")));
	// AND HOW MANY OF THEM WORK IN THE TIER THE RUN HAS OPEN, since 2026-12-30: until then "The whole tree: 26 points
	// spent".
	TestEqual(TEXT("the whole tree's line says the tree's points once, and how many work now"),
			  UCataclysmEmpireTreeLayout::BranchLine(UCataclysmEmpireTreeLayout::WholeTreeView, 26, 14, 26, 14),
			  FString(TEXT("The whole tree: 26 points spent, 14 work now")));
	TestEqual(TEXT("one point, and one that works"),
			  UCataclysmEmpireTreeLayout::BranchLine(UCataclysmEmpireTreeLayout::WholeTreeView, 1, 1, 1, 1),
			  FString(TEXT("The whole tree: 1 point spent, 1 works now")));

	TestEqual(TEXT("a node's name beside its mark: its name and points"), UCataclysmEmpireTreeLayout::NodeLabel(*Integrity, 2),
			  FString(TEXT("Structural Integrity  2/10")));
	const FString CapstoneLine = UCataclysmEmpireTreeLayout::NodeDetail(*Capstone, 1, 2, FString());
	AddInfo(FString::Printf(TEXT("WORDS: \"%s\""), *CapstoneLine));
	// AND WHAT EACH OPTION DOES, from the node table, issue #3013: the owner saw only the three names.
	TestEqual(TEXT("**a capstone's line names its three options, which was chosen, and what each does**"), CapstoneLine,
			  FString(TEXT("Foundations of the Empire (The centre, 1 of 1): Choose one empire-wide capstone as you enter "
						   "Tier 1. Options: 1 The Aegis of Hope: Your Outposts have 50% increased defenses. 2 The Delver "
						   "(chosen): Reduces the number of days to clear a dungeon by 5, to a minimum of half the dungeon's "
						   "floors. 3 The Hoarder: "
						   "Magic Find increased by 25% and loot quantity by 100%.")));

	// EVERY NODE WITH OPTIONS IN THE TABLE: each option's description is in its line. Four centre capstones, three options each,
	// and Auto-Loot with the two the owner asked for on 2026-12-27: sell or dismantle.
	int32 OptionsDescribed = 0;
	Nodes->ForeachRow<FCataclysmEmpireTreeNodeRow>(TEXT("CapstoneDescriptions"),
		[this, &OptionsDescribed](const FName& Key, const FCataclysmEmpireTreeNodeRow& Row)
		{
			const TArray<FString> Names = UCataclysmEmpireTree::OptionNamesOf(Row);
			const TArray<FString> Descriptions = UCataclysmEmpireTree::OptionDescriptionsOf(Row);
			const FString Line = UCataclysmEmpireTreeLayout::NodeDetail(Row, 0, 0, FString());
			for (int32 Index = 0; Index < Names.Num(); ++Index)
			{
				if (Names[Index].IsEmpty())
				{
					continue;
				}
				TestFalse(FString::Printf(TEXT("%s's option %s has a description"), *Row.NodeName, *Names[Index]),
						  Descriptions[Index].IsEmpty());
				TestTrue(FString::Printf(TEXT("**%s's line says what %s does**"), *Row.NodeName, *Names[Index]),
						 Line.Contains(Descriptions[Index]));
				++OptionsDescribed;
			}
		});
	TestEqual(TEXT("CONTROL: fourteen options were checked, three for each of the four capstones and Auto-Loot's two"), OptionsDescribed, 14);
	TestTrue(TEXT("a node's line ends with why it cannot take a point"),
			 UCataclysmEmpireTreeLayout::NodeDetail(*Integrity, 0, 0, TEXT("No points to spend."))
				 .EndsWith(TEXT(". No points to spend.")));
	TestTrue(TEXT("and begins with the node, its view and its points"),
			 UCataclysmEmpireTreeLayout::NodeDetail(*Integrity, 0, 0, FString())
				 .StartsWith(TEXT("Structural Integrity (Architect, 0 of 10): ")));

	TestEqual(TEXT("an option chosen"), UCataclysmEmpireTreeLayout::OptionLabel(2, TEXT("The Delver"), true, FString()),
			  FString(TEXT("2  The Delver  (chosen)")));
	TestEqual(TEXT("an option that waits on a system the game does not have"),
			  UCataclysmEmpireTreeLayout::OptionLabel(3, TEXT("The Soul Forge"), false, TEXT("crafting")),
			  FString(TEXT("3  The Soul Forge  (waits on crafting)")));

	TestEqual(TEXT("the Respec button before it is pressed"), UCataclysmEmpireTreeLayout::RespecLabel(5, false),
			  FString(TEXT("Respec: 5 days of the run")));
	TestEqual(TEXT("and after its first press"), UCataclysmEmpireTreeLayout::RespecLabel(10, true),
			  FString(TEXT("Press again to respec: 10 days of the run")));

	// A CAPSTONE'S CHOSEN OPTION AND THE QUESTION BEFORE ITS PURCHASE, the owner's 2026-12-02 ruling: "yes, show the
	// chosen option and confirm". The class tree screen says the same words.
	TestEqual(TEXT("a chosen option under its capstone's mark, its point bought"),
			  UCataclysmPassiveTreeLayout::ChosenOptionCaption(TEXT("The Delver"), true), FString(TEXT("The Delver")));
	TestEqual(TEXT("and before"), UCataclysmPassiveTreeLayout::ChosenOptionCaption(TEXT("The Delver"), false),
			  FString(TEXT("The Delver (not yet active)")));
	TestEqual(TEXT("its tool tip, its point bought"), UCataclysmPassiveTreeLayout::ChosenOptionTip(TEXT("The Delver"), true),
			  FString(TEXT("Chosen: The Delver.")));
	TestEqual(TEXT("and before"), UCataclysmPassiveTreeLayout::ChosenOptionTip(TEXT("The Delver"), false),
			  FString(TEXT("Chosen: The Delver. Not yet active: its point is not bought.")));
	TestEqual(TEXT("the question before a capstone's purchase"),
			  UCataclysmPassiveTreeLayout::CapstonePurchaseQuestion(TEXT("Foundations of the Empire"), TEXT("The Delver")),
			  FString(TEXT("Buy Foundations of the Empire with The Delver?")));
	TestEqual(TEXT("the list's Confirm entry says so"),
			  UCataclysmPassiveTreeLayout::EntryLabel(UCataclysmPassiveTreeLayout::ConfirmEntry()), FString(TEXT("Confirm")));
	TestEqual(TEXT("and Cancel"), UCataclysmPassiveTreeLayout::EntryLabel(UCataclysmPassiveTreeLayout::CancelEntry()),
			  FString(TEXT("Cancel")));
	TestEqual(TEXT("and Back"), UCataclysmPassiveTreeLayout::EntryLabel(UCataclysmPassiveTreeLayout::BackEntry()),
			  FString(TEXT("Back")));
	TestTrue(TEXT("CONTROL: a view's name is no entry"), UCataclysmPassiveTreeLayout::EntryLabel(FName(TEXT("Centre"))).IsEmpty());
	TestEqual(TEXT("and none of the three is an option"),
			  UCataclysmEmpireTreeWidget::OptionFromValue(UCataclysmPassiveTreeLayout::ConfirmEntry())
				  + UCataclysmEmpireTreeWidget::OptionFromValue(UCataclysmPassiveTreeLayout::CancelEntry())
				  + UCataclysmEmpireTreeWidget::OptionFromValue(UCataclysmPassiveTreeLayout::BackEntry()),
			  0);
	TestFalse(TEXT("and none of them is a view"),
			  UCataclysmEmpireTreeLayout::Views().ContainsByPredicate([](const FString& View)
				  { return !UCataclysmPassiveTreeLayout::EntryLabel(FName(*View)).IsEmpty(); }));
	const FVector2D Under = UCataclysmPassiveTreeLayout::ChosenOptionCaptionPosition(FVector2D(400.0, 300.0),
																					 FVector2D(40.0, 40.0));
	TestEqual(TEXT("the chosen option's caption is centred under the mark"), Under.X, 400.0);
	TestTrue(TEXT("below its bottom edge"), Under.Y > 320.0);
	return true;
}

/**
 * The three PLAY LOOP lines the game instance says when a point is bought, an option chosen and the tree respecced,
 * word for word as `docs/Play_Loop_Checklist.md` step 12 quotes them. Prints "LOG".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenLogLinesTest,
	"Cataclysm.EmpireTreeScreen.TheLogLinesNameWhatWasBoughtChosenAndRespecced",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenLogLinesTest::RunTest(const FString&)
{
	const FString Bought =
		FCataclysmPlayLoopLog::TreePointLine(TEXT("Structural Integrity"), TEXT("Architect"), 1, 10, 0.0);
	const FString Chosen = FCataclysmPlayLoopLog::TreeOptionLine(TEXT("The Delver"), TEXT("Foundations of the Empire"));
	const FString One = FCataclysmPlayLoopLog::TreeRespecLine(1, 1.0, 5, 20, 25);
	const FString Many = FCataclysmPlayLoopLog::TreeRespecLine(26, 27.5, 10, 3, 13);
	AddInfo(FString::Printf(TEXT("LOG: \"%s\" / \"%s\" / \"%s\" / \"%s\""), *Bought, *Chosen, *One, *Many));

	TestEqual(TEXT("a point bought"), Bought,
			  FString(TEXT("bought a point in Structural Integrity (Architect): 1 of 10; 0.0 empire points banked")));
	TestEqual(TEXT("an option chosen"), Chosen, FString(TEXT("chose The Delver for Foundations of the Empire")));
	TestEqual(TEXT("a respec returning one point"), One,
			  FString(TEXT("respecced the empire upgrade tree: 1 point back, 1.0 points banked; it cost 5 days, day 20 "
						   "to day 25")));
	TestEqual(TEXT("and one returning more"), Many,
			  FString(TEXT("respecced the empire upgrade tree: 26 points back, 27.5 points banked; it cost 10 days, day 3 "
						   "to day 13")));
	return true;
}

// ---------------------------------------------------------------------------
// The whole tree as drawn
// ---------------------------------------------------------------------------

/**
 * The owner, 2026-11-27: "not the beautiful circle json with 4 quadrants we built with the passivetreebuilder". Over the
 * generated tables, the screen draws every node in every view and every edge of the file, and the marks at the whole
 * tree's one scale miss each other. Prints "WHOLE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenWholeTreeTest,
	"Cataclysm.EmpireTreeScreen.EveryViewDrawsEveryNodeAndEveryEdgeAndNoMarksOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenWholeTreeTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Edges = UCataclysmEmpireTree::LoadEdgeTable();
	UCataclysmEmpireTreeWidget* Screen = NewObject<UCataclysmEmpireTreeWidget>();
	if (!TestNotNull(TEXT("set-up: the generated node table loads"), Nodes)
		|| !TestNotNull(TEXT("set-up: and the edge table"), Edges) || !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}

	// EVERY NODE, IN EVERY VIEW: a view points the drawing, it does not choose what is drawn.
	TArray<FString> Parts;
	for (const FString& View : UCataclysmEmpireTreeLayout::Views())
	{
		Screen->ShowBranch(View);
		Parts.Add(FString::Printf(TEXT("%s %d nodes"), *View, Screen->ShownNodes().Num()));
		TestEqual(FString::Printf(TEXT("the %s view draws every node of the table"), *View), Screen->ShownNodes().Num(),
				  Nodes->GetRowMap().Num());
	}
	TArray<FName> Drawn = Screen->ShownNodes();
	Drawn.Sort(FNameLexicalLess());
	TArray<FName> InTable = Nodes->GetRowNames();
	InTable.Sort(FNameLexicalLess());
	TestEqual(TEXT("and they are the table's nodes, each once"), Drawn, InTable);

	const TArray<TPair<FName, FName>> Lines = UCataclysmEmpireTreeLayout::EdgesOf(Nodes, Edges);
	TestEqual(TEXT("every edge of the file is drawn"), Lines.Num(), Edges->GetRowMap().Num());

	// THE MARKS AT THE WHOLE TREE'S ONE SCALE MISS EACH OTHER: two marks placed by their centres miss when they are clear
	// on either axis by half the two marks' sizes added. The tolerance is for the float the scale is held in.
	const float Scale = UCataclysmEmpireTreeLayout::MarkScaleFor(Nodes);
	int32 Overlaps = 0;
	for (int32 First = 0; First < InTable.Num(); ++First)
	{
		const FCataclysmEmpireTreeNodeRow* A = UCataclysmEmpireTree::FindNode(Nodes, InTable[First]);
		for (int32 Second = First + 1; Second < InTable.Num(); ++Second)
		{
			const FCataclysmEmpireTreeNodeRow* B = UCataclysmEmpireTree::FindNode(Nodes, InTable[Second]);
			if (A == nullptr || B == nullptr)
			{
				continue;
			}
			const FVector2D Half = (UCataclysmEmpireTreeLayout::MarkSizeFor(*A) + UCataclysmEmpireTreeLayout::MarkSizeFor(*B))
				* 0.5 * Scale;
			if (FMath::Abs(A->PositionX - B->PositionX) < Half.X - 0.01 && FMath::Abs(A->PositionY - B->PositionY) < Half.Y - 0.01)
			{
				++Overlaps;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("WHOLE: %s; %d edges; mark scale %.3f; %d overlapping pairs"),
							*FString::Join(Parts, TEXT(", ")), Lines.Num(), Scale, Overlaps));
	TestTrue(TEXT("the mark scale is above a half and at most one"), Scale > 0.5f && Scale <= 1.0f);
	TestEqual(TEXT("no two marks overlap at it"), Overlaps, 0);
	// THE CONTROL: at the full mark size, which the scale was worked out to avoid, two marks do overlap. Without this a
	// count of nought could come from a check that compares nothing.
	int32 OverlapsAtFullSize = 0;
	for (int32 First = 0; First < InTable.Num() && OverlapsAtFullSize == 0; ++First)
	{
		const FCataclysmEmpireTreeNodeRow* A = UCataclysmEmpireTree::FindNode(Nodes, InTable[First]);
		for (int32 Second = First + 1; Second < InTable.Num(); ++Second)
		{
			const FCataclysmEmpireTreeNodeRow* B = UCataclysmEmpireTree::FindNode(Nodes, InTable[Second]);
			if (A == nullptr || B == nullptr)
			{
				continue;
			}
			const FVector2D Half = (UCataclysmEmpireTreeLayout::MarkSizeFor(*A) + UCataclysmEmpireTreeLayout::MarkSizeFor(*B)) * 0.5;
			if (FMath::Abs(A->PositionX - B->PositionX) < Half.X && FMath::Abs(A->PositionY - B->PositionY) < Half.Y)
			{
				++OverlapsAtFullSize;
				break;
			}
		}
	}
	TestTrue(TEXT("CONTROL: at the full mark size two marks would overlap"), OverlapsAtFullSize > 0);
	return true;
}

/**
 * The positions are the tree file's, with no branch rescaled: two nodes in different quadrants -- Structural Integrity
 * in the Architect branch and Merchant Guild in the Treasury branch -- are as far apart on the panel, divided by the
 * zoom, as in the file, in every view. THE CONTROL: the views' zooms differ, so a view that rescaled its own branch
 * would change that distance; the whole tree's view is fitted further out than the Architect branch's. And a mark is
 * the same size, at the zoom, whichever view it is seen in. Prints "POSITIONS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenPositionsTest,
	"Cataclysm.EmpireTreeScreen.NodesKeepTheTreeFilesPositionsInEveryView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenPositionsTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	const UDataTable* Decorations = UCataclysmEmpireTree::LoadDecorationTable();
	const FCataclysmEmpireTreeNodeRow* Integrity = UCataclysmEmpireTree::FindNode(Nodes, StructuralIntegrity);
	const FCataclysmEmpireTreeNodeRow* Guild = UCataclysmEmpireTree::FindNode(Nodes, MerchantGuild);
	UCataclysmEmpireTreeWidget* Screen = NewObject<UCataclysmEmpireTreeWidget>();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the decoration table"), Decorations)
		|| !TestNotNull(TEXT("set-up: Structural Integrity"), Integrity) || !TestNotNull(TEXT("set-up: Merchant Guild"), Guild)
		|| !TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestEqual(TEXT("set-up: Structural Integrity is in the Architect quadrant"), Integrity->Branch, FString(TEXT("Architect")));
	TestEqual(TEXT("set-up: Merchant Guild in the Treasury quadrant"), Guild->Branch, FString(TEXT("Treasury")));

	const FVector2D Panel(1600.0, 900.0);
	Screen->SetPanelSizeForTests(Panel);
	const FVector2D InFile(Integrity->PositionX - Guild->PositionX, Integrity->PositionY - Guild->PositionY);

	TArray<FString> Parts;
	float WholeZoom = 0.0f;
	float ArchitectZoom = 0.0f;
	for (const FString& View : UCataclysmEmpireTreeLayout::Views())
	{
		Screen->ShowBranch(View);
		const float Zoom = Screen->GetZoom();
		const FVector2D OnPanel = Screen->NodeScreenPositionForTests(StructuralIntegrity)
			- Screen->NodeScreenPositionForTests(MerchantGuild);
		Parts.Add(FString::Printf(TEXT("%s zoom %.3f, apart (%.1f, %.1f) px"), *View, Zoom, OnPanel.X, OnPanel.Y));
		TestTrue(FString::Printf(TEXT("in the %s view the two are as far apart as in the file, at the zoom"), *View),
				 (OnPanel / Zoom).Equals(InFile, 0.01));
		WholeZoom = View == UCataclysmEmpireTreeLayout::WholeTreeView ? Zoom : WholeZoom;
		ArchitectZoom = View == TEXT("Architect") ? Zoom : ArchitectZoom;
	}
	AddInfo(FString::Printf(TEXT("POSITIONS: in the file (%.1f, %.1f); %s"), InFile.X, InFile.Y,
							*FString::Join(Parts, TEXT("; "))));
	TestTrue(TEXT("CONTROL: the views' zooms differ, the whole tree fitted further out than one branch"),
			 WholeZoom > 0.0f && WholeZoom < ArchitectZoom - 0.01f);

	Screen->ShowBranch(UCataclysmEmpireTreeLayout::WholeTreeView);
	// AND A MARK IS THE SAME SIZE IN EVERY VIEW AT THE SAME ZOOM: one scale for the whole tree.
	const FVector2D WholeMark = Screen->NodeMarkSizeForTests(StructuralIntegrity) / Screen->GetZoom();
	Screen->ShowBranch(TEXT("Architect"));
	TestTrue(TEXT("Structural Integrity's mark is the same size, at the zoom, in its branch's view"),
			 (Screen->NodeMarkSizeForTests(StructuralIntegrity) / Screen->GetZoom()).Equals(WholeMark, 0.001));
	return true;
}

/**
 * The whole tree's view holds the builder's outermost ring, which is wider than the nodes: the four points where the
 * 740 ring meets the axes are inside the panel, no nearer its edge than the whole view's margin less a pixel. THE
 * CONTROL: the nodes alone reach 630 below the middle and the ring 740, so a view fitted to the nodes alone puts the
 * ring's lowest point past the margin.
 *
 * AND THE RING FILLS THE PANEL a 1280 by 720 window gives it, about 1824 by 790 of Slate's units: at least 85% of its
 * height across. THE CONTROL: the class tree's 90 unit margin, which the whole view used until the packaged game showed
 * the ring 376 pixels across in a 720 pixel window (2026-11-27), leaves it about 71%. Prints "RING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenRingTest,
	"Cataclysm.EmpireTreeScreen.TheWholeTreesViewHoldsItsOutermostRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenRingTest::RunTest(const FString&)
{
	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	UCataclysmEmpireTreeWidget* Screen = NewObject<UCataclysmEmpireTreeWidget>();
	if (!TestNotNull(TEXT("set-up: the node table"), Nodes) || !TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const FVector2D Panel(1600.0, 900.0);
	Screen->SetPanelSizeForTests(Panel);
	Screen->ShowBranch(UCataclysmEmpireTreeLayout::WholeTreeView);

	const double Margin = UCataclysmEmpireTreeLayout::WholeTreeFitMarginPx - 1.0;
	TArray<FString> Parts;
	for (const FVector2D& Point : {FVector2D(740.0, 0.0), FVector2D(-740.0, 0.0), FVector2D(0.0, 740.0), FVector2D(0.0, -740.0)})
	{
		const FVector2D At = UCataclysmPassiveTreeLayout::ScreenPositionFor(Point, Screen->GetFocus(), Screen->GetZoom(), Panel);
		Parts.Add(FString::Printf(TEXT("(%.0f, %.0f) at (%.1f, %.1f)"), Point.X, Point.Y, At.X, At.Y));
		TestTrue(FString::Printf(TEXT("the ring's point (%.0f, %.0f) is inside the panel's margin"), Point.X, Point.Y),
				 At.X >= Margin && At.X <= Panel.X - Margin && At.Y >= Margin && At.Y <= Panel.Y - Margin);
	}
	AddInfo(FString::Printf(TEXT("RING: zoom %.3f; %s"), Screen->GetZoom(), *FString::Join(Parts, TEXT("; "))));

	// THE CONTROL, worked out rather than drawn: fitted to the nodes alone, AT THE SAME MARGIN, the ring's lowest point is
	// past the margin. (Window emp-w2's first try fitted this at the class tree's 90 unit margin and compared it with the
	// whole view's 24, so it showed nothing and failed; 2026-11-27.)
	const FCataclysmTreeExtent NodesOnly = UCataclysmEmpireTreeLayout::ExtentOf(Nodes, UCataclysmEmpireTreeLayout::WholeTreeView);
	const FVector2D Lowest = UCataclysmPassiveTreeLayout::ScreenPositionFor(
		FVector2D(0.0, 740.0), NodesOnly.Centre(),
		UCataclysmPassiveTreeLayout::ZoomToFit(NodesOnly, Panel, UCataclysmEmpireTreeLayout::WholeTreeFitMarginPx), Panel);
	TestTrue(FString::Printf(TEXT("CONTROL: fitted to the nodes alone, the ring's lowest point would be at %.1f, past %.1f"),
							 Lowest.Y, Panel.Y - Margin),
			 Lowest.Y > Panel.Y - Margin);

	// THE RING FILLS A 1280 BY 720 WINDOW'S PANEL: its diameter on the panel, against the panel's height.
	const FVector2D Window(1824.0, 790.0);
	Screen->SetPanelSizeForTests(Window);
	Screen->ShowBranch(TEXT("Architect"));
	Screen->ShowBranch(UCataclysmEmpireTreeLayout::WholeTreeView);
	const double Across = 2.0 * 740.0 * Screen->GetZoom();
	const FCataclysmTreeExtent Whole = UCataclysmEmpireTreeLayout::WithDecorations(
		UCataclysmEmpireTreeLayout::ExtentOf(Nodes, UCataclysmEmpireTreeLayout::WholeTreeView),
		UCataclysmEmpireTree::LoadDecorationTable());
	const double AcrossAtTheClassMargin = 2.0 * 740.0 * UCataclysmPassiveTreeLayout::ZoomToFit(Whole, Window);
	AddInfo(FString::Printf(TEXT("RING: at %.0f by %.0f the ring is %.1f across, %.1f%% of the height; at the class tree's "
								 "margin %.1f, %.1f%%"),
							Window.X, Window.Y, Across, 100.0 * Across / Window.Y, AcrossAtTheClassMargin,
							100.0 * AcrossAtTheClassMargin / Window.Y));
	TestTrue(TEXT("at a 1280 by 720 window's panel the ring is at least 85% of its height across"),
			 Across >= 0.85 * Window.Y);
	TestTrue(TEXT("CONTROL: at the class tree's margin it would be less"), AcrossAtTheClassMargin < 0.85 * Window.Y);

	// THE LINES' TIPS STAY ON THE PANEL: the panel clips what is past its edge.
	for (const FVector2D& Tip : {FVector2D(800.0, 0.0), FVector2D(-800.0, 0.0), FVector2D(0.0, 800.0), FVector2D(0.0, -800.0)})
	{
		const FVector2D At = UCataclysmPassiveTreeLayout::ScreenPositionFor(Tip, Screen->GetFocus(), Screen->GetZoom(), Window);
		TestTrue(FString::Printf(TEXT("the line's tip (%.0f, %.0f) is on the panel, at (%.1f, %.1f)"), Tip.X, Tip.Y, At.X, At.Y),
				 At.X >= 0.0 && At.X <= Window.X && At.Y >= 0.0 && At.Y <= Window.Y);
	}
	return true;
}

/**
 * Each kind of node is drawn in its own colour, the colours of the preview the owner approved on 2026-11-27: an ordinary
 * node grey, a keystone a lighter blue-grey, a capstone gold. The screen gives a node's button its kind's colour, and the
 * label keeps the state's colour. And the screen's background is the preview's near-black, opaque. THE CONTROL: a button
 * the screen never described keeps the Widget Blueprint's style, which drew every node of the packaged game alike.
 * Prints "MARKS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenMarkColoursTest,
	"Cataclysm.EmpireTreeScreen.EachKindOfMarkIsDrawnInItsOwnColour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenMarkColoursTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UDataTable* Nodes = UCataclysmEmpireTree::LoadNodeTable();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()) || !TestNotNull(TEXT("set-up: the node table"), Nodes)
		|| !TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	// ONE NODE OF EACH KIND, read from the table: the first keystone, and the named ordinary node and capstone.
	FName Keystone;
	for (const TPair<FName, uint8*>& Pair : Nodes->GetRowMap())
	{
		const FCataclysmEmpireTreeNodeRow* Row = reinterpret_cast<const FCataclysmEmpireTreeNodeRow*>(Pair.Value);
		if (Row && UCataclysmPassiveTreeLayout::MarkFor(Row->Kind) == ECataclysmTreeMark::Keystone)
		{
			Keystone = Pair.Key;
			break;
		}
	}
	if (!TestFalse(TEXT("set-up: the tree has a keystone"), Keystone.IsNone()))
	{
		return false;
	}

	TMap<FName, FColor> Drawn;
	TArray<FString> Parts;
	const TPair<FName, FColor> Expected[] = {
		{StructuralIntegrity, FColor(110, 120, 135)}, {Keystone, FColor(150, 160, 175)}, {Foundations, FColor(200, 176, 120)}};
	for (const TPair<FName, FColor>& Each : Expected)
	{
		UCataclysmChoiceButton* Button = NewObject<UCataclysmChoiceButton>();
		Screen->DescribeNodeButtonForTests(*Button, Each.Key);
		const FColor Colour = Button->GetMarkColour().ToFColor(/*bSRGB=*/true);
		Drawn.Add(Each.Key, Colour);
		Parts.Add(FString::Printf(TEXT("%s %s"), *Each.Key.ToString(), *Colour.ToHex()));
		TestTrue(FString::Printf(TEXT("%s's button is given a mark colour"), *Each.Key.ToString()), Button->HasMarkColour());
		TestEqual(FString::Printf(TEXT("%s is drawn in the preview's colour for its kind"), *Each.Key.ToString()), Colour,
				  Each.Value);
	}
	AddInfo(FString::Printf(TEXT("MARKS: %s"), *FString::Join(Parts, TEXT("; "))));
	TestNotEqual(TEXT("a capstone and a keystone read as different kinds"), Drawn.FindRef(Foundations), Drawn.FindRef(Keystone));
	TestNotEqual(TEXT("and a keystone and an ordinary node"), Drawn.FindRef(Keystone), Drawn.FindRef(StructuralIntegrity));

	TestEqual(TEXT("the background is the preview's near-black"),
			  UCataclysmEmpireTreeLayout::BackdropColour().ToFColor(/*bSRGB=*/true), FColor(14, 16, 22, 255));

	UCataclysmChoiceButton* NeverDescribed = NewObject<UCataclysmChoiceButton>();
	TestFalse(TEXT("CONTROL: a button the screen never described has no mark colour"), NeverDescribed->HasMarkColour());
	return true;
}

/**
 * The builder's drawn elements, as the screen draws them: six rings centred on the middle, each drawn through points on
 * itself; four lines from the middle along the axes; the quadrant names; and the builder's colours. Prints "DRAWN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenDecorationsTest,
	"Cataclysm.EmpireTreeScreen.TheRingsLinesAndLabelsAreTheBuildersOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenDecorationsTest::RunTest(const FString&)
{
	const UDataTable* Decorations = UCataclysmEmpireTree::LoadDecorationTable();
	if (!TestNotNull(TEXT("set-up: the decoration table loads"), Decorations))
	{
		return false;
	}

	int32 Rings = 0;
	int32 Lines = 0;
	TArray<FString> Words;
	TArray<float> Radii;
	for (const TPair<FName, uint8*>& Pair : Decorations->GetRowMap())
	{
		const FCataclysmEmpireTreeDecorationRow* Row = reinterpret_cast<const FCataclysmEmpireTreeDecorationRow*>(Pair.Value);
		if (!Row)
		{
			continue;
		}
		if (Row->Kind == TEXT("circle"))
		{
			++Rings;
			Radii.Add(Row->Radius);
			TestTrue(FString::Printf(TEXT("the %.0f ring is centred on the middle"), Row->Radius),
					 FMath::IsNearlyZero(Row->CentreX) && FMath::IsNearlyZero(Row->CentreY));
			const TArray<FVector2D> Points = UCataclysmEmpireTreeLayout::RingPoints(FVector2D(Row->CentreX, Row->CentreY),
																					Row->Radius);
			TestEqual(FString::Printf(TEXT("the %.0f ring is drawn through its pieces' ends"), Row->Radius), Points.Num(),
					  UCataclysmEmpireTreeLayout::RingSegments(Row->Radius) + 1);
			bool bAllOnTheRing = Points.Num() > 0;
			for (const FVector2D& Point : Points)
			{
				bAllOnTheRing &= FMath::IsNearlyEqual(Point.Size(), static_cast<double>(Row->Radius), 0.01);
			}
			TestTrue(FString::Printf(TEXT("every point of the %.0f ring is on it"), Row->Radius), bAllOnTheRing);
			TestTrue(FString::Printf(TEXT("and the %.0f ring closes on itself"), Row->Radius),
					 Points.Num() > 1 && Points[0].Equals(Points.Last(), 0.01));
		}
		else if (Row->Kind == TEXT("line"))
		{
			++Lines;
			const FVector2D End = UCataclysmEmpireTreeLayout::LineEnd(*Row);
			TestTrue(FString::Printf(TEXT("the line at %.0f degrees runs 800 along an axis"), Row->AngleDegrees),
					 FMath::IsNearlyEqual(End.Size(), 800.0, 0.01)
						 && (FMath::IsNearlyZero(End.X, 0.01) || FMath::IsNearlyZero(End.Y, 0.01)));
			if (FMath::IsNearlyEqual(Row->AngleDegrees, -90.0f))
			{
				TestTrue(TEXT("the line at -90 degrees points up the panel, to a negative y"), End.Equals(FVector2D(0.0, -800.0), 0.01));
			}
		}
		else
		{
			Words.Add(Row->Text);
		}
	}
	Radii.Sort();
	AddInfo(FString::Printf(TEXT("DRAWN: %d rings (%s), %d lines, %d labels: %s"), Rings,
							*FString::JoinBy(Radii, TEXT(", "), [](float Radius) { return FString::SanitizeFloat(Radius); }),
							Lines, Words.Num(), *FString::Join(Words, TEXT(", "))));
	TestEqual(TEXT("six rings"), Rings, 6);
	TestEqual(TEXT("four lines"), Lines, 4);
	for (const TCHAR* Quadrant : {TEXT("ARCHITECT"), TEXT("EXPLORER"), TEXT("TREASURY"), TEXT("ARTISAN")})
	{
		TestTrue(FString::Printf(TEXT("a label names the %s quadrant"), Quadrant), Words.Contains(Quadrant));
	}

	// THE BUILDER'S COLOURS, READ AS A WEB PAGE'S ARE: "#6366F1" at an opacity of 1 is that colour, and half opacity is
	// half alpha. THE CONTROL: a colour that does not read is white rather than black or nothing.
	const FLinearColor Architect = UCataclysmEmpireTreeLayout::ColourOf(TEXT("#6366F1"), 1.0f);
	TestEqual(TEXT("#6366F1 reads as that colour"), Architect.ToFColor(true), FColor(0x63, 0x66, 0xF1, 0xFF));
	TestEqual(TEXT("half opacity is half alpha"), UCataclysmEmpireTreeLayout::ColourOf(TEXT("#6366F1"), 0.5f).A, 0.5f);
	TestEqual(TEXT("CONTROL: a colour that does not read is white"), UCataclysmEmpireTreeLayout::ColourOf(TEXT("blue"), 1.0f),
			  FLinearColor::White);
	TestEqual(TEXT("a 15 unit label at a zoom of 0.4 is 6 pixels, 5 of Slate's points"),
			  UCataclysmEmpireTreeLayout::LabelFontSize(15.0f, 0.4f), 5);
	// TWO, SINCE THE PACKAGED GAME DREW NO UPRIGHT LINE AT 1.5 (2026-11-27): see `ThinnestDecorationPx`.
	TestEqual(TEXT("a ring 1 unit thick is never thinner than 2 panel units"),
			  UCataclysmEmpireTreeLayout::DecorationThicknessPx(1.0f, 0.4f), 2.0f);
	TestEqual(TEXT("and a thick one keeps its thickness at the zoom"),
			  UCataclysmEmpireTreeLayout::DecorationThicknessPx(10.0f, 0.4f), 4.0f);
	return true;
}

// ---------------------------------------------------------------------------
// A click
// ---------------------------------------------------------------------------

/**
 * A click on a node buys a point through the game instance: the account record holds it, the bank falls by one, and the
 * screen's bank, branch and description lines say so; the node's box shows it held. A node the rules refuse is drawn
 * dimmed and still clickable, its tool tip says why, and a click on it says why and changes nothing. Prints "CLICK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenClickTest,
	"Cataclysm.EmpireTreeScreen.AClickBuysAPointThroughTheGameInstance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenClickTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	Account->EmpireUpgradePoints = 3.5;

	TestTrue(TEXT("the Architect branch can be shown"), Screen->ShowBranch(TEXT("Architect")));
	TestFalse(TEXT("a name no view has cannot"), Screen->ShowBranch(TEXT("Nowhere")));
	TestEqual(TEXT("which leaves Architect shown"), Screen->GetShownBranch(), FString(TEXT("Architect")));
	TestEqual(TEXT("the screen draws every node of the tree in a branch's view too"), Screen->ShownNodes().Num(),
			  UCataclysmEmpireTree::LoadNodeTable()->GetRowMap().Num());
	TestTrue(TEXT("Structural Integrity among them"), Screen->ShownNodes().Contains(StructuralIntegrity));
	TestEqual(TEXT("the bank before"), Screen->BankText().ToString(),
			  FString(TEXT("3 empire upgrade points to spend")));

	const bool bBought = Screen->TouchNode(StructuralIntegrity);
	UCataclysmChoiceButton* Held = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*Held, StructuralIntegrity);

	AddInfo(FString::Printf(TEXT("CLICK: Structural Integrity %s; \"%s\" / \"%s\" / \"%s\""),
							bBought ? TEXT("bought") : TEXT("refused"), *Screen->BankText().ToString(),
							*Screen->BranchText().ToString(), *Screen->DescriptionText().ToString()));
	TestTrue(TEXT("a click on Structural Integrity buys a point"), bBought);
	TestEqual(TEXT("which the account record holds"), Account->EmpireTree.PointsIn(StructuralIntegrity), 1);
	TestTrue(TEXT("paid from its bank, 3.5 to 2.5"), Account->EmpireUpgradePoints == 2.5);
	TestEqual(TEXT("the screen's bank says so"), Screen->BankText().ToString(),
			  FString(TEXT("2 empire upgrade points to spend")));
	TestEqual(TEXT("and its branch line"), Screen->BranchText().ToString(),
			  FString(TEXT("Architect: 1 point spent here, 1 in the whole tree")));
	TestTrue(TEXT("and the line under the branch describes the node touched"),
			 Screen->DescriptionText().ToString().StartsWith(TEXT("Structural Integrity (Architect, 1 of 10): ")));
	TestTrue(TEXT("nothing was refused"), Screen->RefusalText().IsEmpty());
	TestTrue(TEXT("its box shows it held"), Held->IsChosen());
	TestFalse(TEXT("and not dimmed, with points left to spend"), Held->IsDimmed());

	// A NODE THE RULES REFUSE: Merchant Guild, whose edge (Coinage at 2) is shut. It waits on a market too, which refused
	// it until issue #3015; a node not built yet is bought like any other now, so the shut edge is what its tool tip and
	// the screen's refusal name.
	UCataclysmChoiceButton* Refused = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*Refused, MerchantGuild);
	Screen->ShowBranch(TEXT("Treasury"));
	const bool bRefusedBought = Screen->TouchNode(MerchantGuild);
	AddInfo(FString::Printf(TEXT("CLICK: Merchant Guild %s, \"%s\"; its tool tip \"%s\""),
							bRefusedBought ? TEXT("bought") : TEXT("refused"), *Screen->RefusalText().ToString(),
							*Refused->GetToolTipText().ToString()));
	TestTrue(TEXT("Merchant Guild's box is dimmed"), Refused->IsDimmed());
	TestTrue(TEXT("and still clickable"), Refused->IsAvailable());
	TestTrue(TEXT("its tool tip says it is shut"), Refused->GetToolTipText().ToString().Contains(TEXT("is shut")));
	TestFalse(TEXT("a click on it buys nothing"), bRefusedBought);
	TestTrue(TEXT("and the screen says why"), Screen->RefusalText().ToString().Contains(TEXT("is shut")));
	TestEqual(TEXT("the tree is as it was"), Account->EmpireTree.Total(), 1);
	TestTrue(TEXT("and the bank"), Account->EmpireUpgradePoints == 2.5);
	return true;
}

/**
 * A node not built yet whose edge is open says so on its tool tip, issue #3015: Scorched Earth, with Imperial Roads full,
 * reads "Scorched Earth (not built yet: it does nothing)" and is not dimmed, so the player can see it buys nothing and
 * still opens the nodes behind it. AND AFTER IT, SINCE 2026-12-30, THAT IT SLEEPS: it stands in the third circle and the
 * scene has no run, which is read as tier 1. CONTROL: Structural Integrity, which is built, has no tool tip; Merchant Guild, not
 * built and with its edge shut, names the shut edge. The save writer is not begun, so nothing is written. Prints
 * "NOT BUILT TIP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenNotBuiltTipTest,
	"Cataclysm.EmpireTreeScreen.ANodeNotBuiltYetSaysSoOnItsToolTipAndIsNotDimmed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenNotBuiltTipTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const FName ImperialRoads(TEXT("basic_arch_t3d"));		// 10 points
	const FName ScorchedEarth(TEXT("keystone_00000019"));	// <- Imperial Roads full; waits on destroying an upgrade

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	Account->EmpireUpgradePoints = 3.0;
	Account->EmpireTree.Add(ImperialRoads, 10);

	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(UCataclysmEmpireTree::LoadNodeTable(), ScorchedEarth);
	if (!TestNotNull(TEXT("set-up: Scorched Earth's row"), Row)
		|| !TestFalse(TEXT("set-up: Scorched Earth is not built yet"), Row->WaitsOn.IsEmpty()))
	{
		return false;
	}

	UCataclysmChoiceButton* NotBuilt = NewObject<UCataclysmChoiceButton>();
	UCataclysmChoiceButton* Built = NewObject<UCataclysmChoiceButton>();
	UCataclysmChoiceButton* Shut = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*NotBuilt, ScorchedEarth);
	Screen->DescribeNodeButtonForTests(*Built, StructuralIntegrity);
	Screen->DescribeNodeButtonForTests(*Shut, MerchantGuild);
	const FString Tip = NotBuilt->GetToolTipText().ToString();

	AddInfo(FString::Printf(TEXT("NOT BUILT TIP: Scorched Earth \"%s\", dimmed %s; Structural Integrity \"%s\"; Merchant "
								 "Guild \"%s\""),
							*Tip, NotBuilt->IsDimmed() ? TEXT("yes") : TEXT("no"),
							*Built->GetToolTipText().ToString(), *Shut->GetToolTipText().ToString()));
	TestEqual(TEXT("**Scorched Earth's tool tip says it is not built yet, and then that it sleeps**"), Tip,
			  UCataclysmPassiveTree::MarkedNotBuiltYet(Row->NodeName)
				  + TEXT(" Works from tier 3. This run is in tier 1."));
	TestTrue(TEXT("in those words"), Tip.Contains(TEXT("not built yet")));
	TestFalse(TEXT("**and it is not dimmed: it can be bought**"), NotBuilt->IsDimmed());
	TestTrue(TEXT("CONTROL: a built node has no tool tip"), Built->GetToolTipText().IsEmpty());
	TestTrue(TEXT("CONTROL: a node not built with its edge shut names the shut edge"),
			 Shut->GetToolTipText().ToString().Contains(TEXT("is shut")));
	TestTrue(TEXT("CONTROL: and is dimmed"), Shut->IsDimmed());
	return true;
}

/**
 * The coordinating session's S2 of 2026-11-18: buying, choosing and respec are all refused during a walk, one rule for
 * the three, and the screen says why. A purchase in a walk spends nothing -- through the game instance and through a
 * click on the screen; a click on a capstone that has opened offers no options, and says why; Respec is refused on its
 * first press and passes no day. With nothing refused the screen says the same sentence while the walk lasts. And once
 * the walk has ended, the same click buys: the refusal was the walk's. Prints "WALK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenWalkTest,
	"Cataclysm.EmpireTreeScreen.APurchaseDuringAWalkIsRefusedAndSpendsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenWalkTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestTrue(TEXT("set-up: and a run with a clock"), Run != nullptr && Run->Clock != nullptr)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 3.0;
	if (!TestTrue(TEXT("set-up: Foundations of the Empire has opened and awaits a choice"),
				  UCataclysmEmpireTree::AwaitsAnOptionChoice(UCataclysmEmpireTree::LoadNodeTable(), Account->EmpireTree,
															 Foundations)))
	{
		return false;
	}

	// IN A WALK: the clock says a dungeon is being stood in, as entering one does.
	const int32 DayBefore = Run->Day();
	Run->Clock->EnterDungeon(/*DungeonId*/ 7);
	TestTrue(TEXT("CONTROL: the run says a walk is under way"), Run->IsAWalkUnderWay());

	// THROUGH THE GAME INSTANCE, which every way of buying goes through. MASONRY TECHNIQUES, which holds 7 of 15 and
	// could take a point outside a walk: Structural Integrity is full here, and a refusal for that would prove nothing.
	FString BuyReason;
	const bool bBoughtDirectly = UCataclysmGameInstance::BuyEmpireTreePoint(Scene.World, MasonryTechniques, BuyReason);
	FString ChooseReason;
	const bool bChoseDirectly = UCataclysmGameInstance::ChooseEmpireTreeOption(Scene.World, Foundations, 2, ChooseReason);

	// THROUGH THE SCREEN.
	Screen->ShowBranch(TEXT("Architect"));
	const FString Unprompted = Screen->RefusalText().ToString();
	const bool bClicked = Screen->TouchNode(MasonryTechniques);
	const FString AfterTheClick = Screen->RefusalText().ToString();
	Screen->ShowBranch(TEXT("Centre"));
	const bool bCapstoneClicked = Screen->TouchNode(Foundations);
	const FName Offered = Screen->GetCapstoneAwaitingAChoice();
	const FString AfterTheCapstone = Screen->RefusalText().ToString();
	const bool bRespecced = Screen->PressRespec();
	const bool bAwaitingAfterTheRespec = Screen->IsAwaitingTheSecondRespecPress();
	const FString AfterTheRespec = Screen->RefusalText().ToString();

	const int32 PointsInTheWalk = Account->EmpireTree.Total();
	const double BankInTheWalk = Account->EmpireUpgradePoints;
	const int32 ChosenInTheWalk = Account->EmpireTree.ChosenOptionIn(Foundations);
	const int32 DayInTheWalk = Run->Day();

	// AND ONCE THE WALK HAS ENDED.
	Run->Clock->LeaveDungeon();
	Screen->ShowBranch(TEXT("Architect"));
	const FString AfterTheWalk = Screen->RefusalText().ToString();
	const bool bClickedAfter = Screen->TouchNode(MasonryTechniques);

	AddInfo(FString::Printf(TEXT("WALK: bought directly %s (\"%s\"); chose directly %s (\"%s\"); unprompted \"%s\"; a "
								 "click %s, \"%s\"; the capstone %s, offering %s, \"%s\"; Respec %s, awaiting %s, \"%s\"; "
								 "%d point(s), %g banked, option %d, day %d to %d; after the walk \"%s\", a click %s"),
							bBoughtDirectly ? TEXT("yes") : TEXT("no"), *BuyReason,
							bChoseDirectly ? TEXT("yes") : TEXT("no"), *ChooseReason, *Unprompted,
							bClicked ? TEXT("bought") : TEXT("refused"), *AfterTheClick,
							bCapstoneClicked ? TEXT("took") : TEXT("refused"), *Offered.ToString(), *AfterTheCapstone,
							bRespecced ? TEXT("done") : TEXT("refused"), bAwaitingAfterTheRespec ? TEXT("yes") : TEXT("no"),
							*AfterTheRespec, PointsInTheWalk, BankInTheWalk, ChosenInTheWalk, DayBefore, DayInTheWalk,
							*AfterTheWalk, bClickedAfter ? TEXT("bought") : TEXT("refused")));

	TestFalse(TEXT("a purchase through the game instance during a walk is refused"), bBoughtDirectly);
	TestEqual(TEXT("saying it is changed in the capital"), BuyReason, FString(WalkRefusal));
	TestFalse(TEXT("so is choosing a capstone's option"), bChoseDirectly);
	TestEqual(TEXT("with the same sentence"), ChooseReason, FString(WalkRefusal));
	TestEqual(TEXT("the screen says it before anything is clicked"), Unprompted, FString(WalkRefusal));
	TestFalse(TEXT("a click on a node buys nothing"), bClicked);
	TestEqual(TEXT("and the screen says why"), AfterTheClick, FString(WalkRefusal));
	TestFalse(TEXT("a click on the capstone that has opened takes nothing"), bCapstoneClicked);
	TestTrue(TEXT("and offers no options"), Offered.IsNone());
	TestEqual(TEXT("saying why"), AfterTheCapstone, FString(WalkRefusal));
	TestFalse(TEXT("Respec is refused"), bRespecced);
	TestFalse(TEXT("on its first press, asking for no second"), bAwaitingAfterTheRespec);
	TestEqual(TEXT("saying why"), AfterTheRespec, FString(WalkRefusal));
	TestEqual(TEXT("NOTHING SPENT: the tree holds its 25 points"), PointsInTheWalk, 25);
	TestTrue(TEXT("and the bank its 3"), BankInTheWalk == 3.0);
	TestEqual(TEXT("and no option is chosen"), ChosenInTheWalk, 0);
	TestEqual(TEXT("and no day passed"), DayInTheWalk, DayBefore);

	TestTrue(TEXT("CONTROL: after the walk the screen refuses nothing"), AfterTheWalk.IsEmpty());
	TestTrue(TEXT("and the same click buys"), bClickedAfter);
	TestEqual(TEXT("an eighth point in Masonry Techniques"), Account->EmpireTree.PointsIn(MasonryTechniques), 8);
	TestTrue(TEXT("paid from the bank"), Account->EmpireUpgradePoints == 2.0);
	return true;
}

// ---------------------------------------------------------------------------
// A capstone's options
// ---------------------------------------------------------------------------

/**
 * A click on a centre capstone that has opened puts its three options in the list rather than buying, and says so;
 * its box is not dimmed and carries no refusal. Choosing an option goes through the game instance and stands; the next
 * click on the capstone asks before buying, naming the option, and Confirm buys its point (the owner, 2026-12-02: "yes,
 * show the chosen option and confirm"; until then that click bought). The option values the list's buttons carry come
 * back as their numbers, and a branch's name is no option. Prints "CAPSTONE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenCapstoneTest,
	"Cataclysm.EmpireTreeScreen.ACapstoneClickOffersItsOptionsAndAChoiceStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenCapstoneTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	TestEqual(TEXT("an option's value comes back as its number"),
			  UCataclysmEmpireTreeWidget::OptionFromValue(UCataclysmEmpireTreeWidget::OptionValue(3)), 3);
	TestEqual(TEXT("and a branch's name is no option"), UCataclysmEmpireTreeWidget::OptionFromValue(FName(TEXT("Centre"))),
			  0);

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;

	Screen->ShowBranch(TEXT("Centre"));
	UCataclysmChoiceButton* Box = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*Box, Foundations);

	const bool bOffered = Screen->TouchNode(Foundations);
	const FName Awaiting = Screen->GetCapstoneAwaitingAChoice();
	const FString Offer = Screen->RefusalText().ToString();
	const int32 PointsAfterTheOffer = Account->EmpireTree.PointsIn(Foundations);

	const bool bChosen = Screen->ChooseOption(Foundations, 2);
	const FString Described = Screen->DescriptionText().ToString();
	const bool bAsked = Screen->TouchNode(Foundations);
	const FString Question = Screen->RefusalText().ToString();
	const int32 PointsWhileAsking = Account->EmpireTree.PointsIn(Foundations);
	const bool bBought = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());

	AddInfo(FString::Printf(TEXT("CAPSTONE: offered %s (%s), \"%s\"; chosen %s; \"%s\"; then a click %s, \"%s\", %d "
								 "point(s); Confirm %s, %d point(s), option %d, %g banked"),
							bOffered ? TEXT("yes") : TEXT("no"), *Awaiting.ToString(), *Offer,
							bChosen ? TEXT("yes") : TEXT("no"), *Described, bAsked ? TEXT("asked") : TEXT("did nothing"),
							*Question, PointsWhileAsking, bBought ? TEXT("bought") : TEXT("refused"),
							Account->EmpireTree.PointsIn(Foundations), Account->EmpireTree.ChosenOptionIn(Foundations),
							Account->EmpireUpgradePoints));

	TestFalse(TEXT("the capstone's box is not dimmed while it awaits a choice"), Box->IsDimmed());
	TestTrue(TEXT("and carries no refusal"), Box->GetToolTipText().IsEmpty());
	TestTrue(TEXT("a click on it offers its options"), bOffered);
	TestEqual(TEXT("for Foundations of the Empire"), Awaiting, Foundations);
	TestTrue(TEXT("and says to take one"), Offer.StartsWith(TEXT("Foundations of the Empire has opened.")));
	TestEqual(TEXT("buying nothing"), PointsAfterTheOffer, 0);
	TestTrue(TEXT("the second option is chosen"), bChosen);
	TestEqual(TEXT("and the tree holds it"), Account->EmpireTree.ChosenOptionIn(Foundations), 2);
	TestTrue(TEXT("the line names it chosen"), Described.Contains(TEXT("2 The Delver (chosen)")));
	TestTrue(TEXT("**the next click asks before buying**"), bAsked);
	TestEqual(TEXT("**naming the option**"), Question, FString(TEXT("Buy Foundations of the Empire with The Delver?")));
	TestEqual(TEXT("**and buys nothing yet**"), PointsWhileAsking, 0);
	TestTrue(TEXT("Confirm buys the capstone's point"), bBought);
	TestEqual(TEXT("which the tree holds"), Account->EmpireTree.PointsIn(Foundations), 1);
	TestTrue(TEXT("paid from the bank"), Account->EmpireUpgradePoints == 1.0);
	TestTrue(TEXT("and the options have left the list"), Screen->GetCapstoneAwaitingAChoice().IsNone());
	return true;
}

/**
 * A centre capstone's chosen option is named under its mark, beside its name when it is touched, and first on its tool
 * tip: "(not yet active)" while its point is not bought, and plainly once it is. The owner, 2026-12-02: they bought
 * Foundations of the Empire's point thinking the choice had been skipped, because the screen never showed The Aegis of
 * Hope chosen. CONTROL: before a choice, and on a capstone with none, nothing is named. The choice and the purchase go
 * through `ChooseOption` and `BuyPoint`, not through the question, which `BuyingACapstonesPointAsksFirstAndNamesTheOption`
 * tests. Prints "CHOSEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenChosenOptionShownTest,
	"Cataclysm.EmpireTreeScreen.AChosenCapstoneOptionIsNamedBesideItsMarkAndOnItsToolTip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenChosenOptionShownTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const FName EdictsOfPower(TEXT("capstone_0000000n"));	// the centre, at 50: nothing chosen here

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;
	Screen->ShowBranch(TEXT("Centre"));

	const FString CaptionBefore = Screen->ChosenOptionCaptionFor(Foundations);

	const bool bChosen = Screen->ChooseOption(Foundations, 1);
	UCataclysmChoiceButton* Unbought = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*Unbought, Foundations);
	const FString CaptionUnbought = Screen->ChosenOptionCaptionFor(Foundations);
	const FString NameUnbought = Screen->NodeNameCaptionText();
	const FString TipUnbought = Unbought->GetToolTipText().ToString();

	const bool bBought = Screen->BuyPoint(Foundations);
	UCataclysmChoiceButton* Bought = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeNodeButtonForTests(*Bought, Foundations);
	const FString CaptionBought = Screen->ChosenOptionCaptionFor(Foundations);
	const FString NameBought = Screen->NodeNameCaptionText();
	const FString TipBought = Bought->GetToolTipText().ToString();

	AddInfo(FString::Printf(TEXT("CHOSEN: before \"%s\"; chosen %s: under the mark \"%s\", beside it \"%s\", tip \"%s\"; "
								 "bought %s: \"%s\", \"%s\", \"%s\"; Edicts of Power \"%s\", Structural Integrity \"%s\""),
							*CaptionBefore, bChosen ? TEXT("yes") : TEXT("no"), *CaptionUnbought, *NameUnbought,
							*TipUnbought, bBought ? TEXT("yes") : TEXT("no"), *CaptionBought, *NameBought, *TipBought,
							*Screen->ChosenOptionCaptionFor(EdictsOfPower),
							*Screen->ChosenOptionCaptionFor(StructuralIntegrity)));

	TestTrue(TEXT("CONTROL: before a choice nothing is named under the capstone"), CaptionBefore.IsEmpty());
	TestTrue(TEXT("set-up: The Aegis of Hope is chosen"), bChosen);
	TestEqual(TEXT("**its name is under the capstone's mark, not yet active**"), CaptionUnbought,
			  FString(TEXT("The Aegis of Hope (not yet active)")));
	TestTrue(TEXT("**and beside its name**"), NameUnbought.EndsWith(TEXT(": The Aegis of Hope (not yet active)")));
	TestTrue(TEXT("after the name and count"), NameUnbought.StartsWith(TEXT("Foundations of the Empire")));
	TestTrue(TEXT("**and first on its tool tip**"),
			 TipUnbought.StartsWith(TEXT("Chosen: The Aegis of Hope. Not yet active: its point is not bought.")));
	TestTrue(TEXT("set-up: the capstone's point is bought"), bBought);
	TestEqual(TEXT("once bought it is named plainly under the mark"), CaptionBought, FString(TEXT("The Aegis of Hope")));
	TestTrue(TEXT("and beside the name"), NameBought.EndsWith(TEXT(": The Aegis of Hope")));
	// STARTS WITH, because a full node's tool tip goes on to say it is full.
	TestTrue(TEXT("and first on the tool tip"), TipBought.StartsWith(TEXT("Chosen: The Aegis of Hope.")));
	TestFalse(TEXT("without \"not yet active\""), TipBought.Contains(TEXT("not yet active")));
	TestTrue(TEXT("CONTROL: a capstone with nothing chosen names nothing"),
			 Screen->ChosenOptionCaptionFor(EdictsOfPower).IsEmpty());
	TestTrue(TEXT("CONTROL: nor does a node that is no capstone"),
			 Screen->ChosenOptionCaptionFor(StructuralIntegrity).IsEmpty());
	return true;
}

/**
 * A click on a centre capstone whose option is chosen asks before buying its point: "Buy Foundations of the Empire with
 * The Delver?", the list holding Confirm and Cancel, nothing bought. Cancel buys nothing and puts the views back; a click
 * on another node cancels the question and buys that node as it always did; Confirm buys the capstone's point through the
 * game instance. A purchase the rules refuse is not asked about: with an empty bank the click says why at once. And
 * `UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint`, which the question is asked behind, agrees with the purchase:
 * empty and it buys, a sentence and it is refused with that sentence. The owner, 2026-12-02. Prints "ASK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenAskBeforeBuyingTest,
	"Cataclysm.EmpireTreeScreen.BuyingACapstonesPointAsksFirstAndNamesTheOption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenAskBeforeBuyingTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;
	Screen->ShowBranch(TEXT("Centre"));
	if (!TestTrue(TEXT("set-up: The Delver is chosen"), Screen->ChooseOption(Foundations, 2)))
	{
		return false;
	}
	const TArray<FName> QuestionList({ UCataclysmPassiveTreeLayout::ConfirmEntry(), UCataclysmPassiveTreeLayout::CancelEntry() });

	// AN EMPTY BANK: refused, and said at once rather than asked.
	Account->EmpireUpgradePoints = 0.0;
	const FString Poor = UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Scene.World, Foundations);
	FString PoorDirectly;
	const bool bPoorBoughtDirectly = UCataclysmGameInstance::BuyEmpireTreePoint(Scene.World, Foundations, PoorDirectly);
	const bool bPoorClick = Screen->TouchNode(Foundations);
	const FName PoorPending = Screen->GetPurchaseAwaitingConfirmation();
	const FString PoorSaid = Screen->RefusalText().ToString();

	// THE BANK FILLED: asked.
	Account->EmpireUpgradePoints = 2.0;
	const FString Ready = UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Scene.World, Foundations);
	const bool bAsked = Screen->TouchNode(Foundations);
	const FName Pending = Screen->GetPurchaseAwaitingConfirmation();
	const FString Question = Screen->RefusalText().ToString();
	const TArray<FName> ListWhileAsking = Screen->ListValues();
	const int32 PointsWhileAsking = Account->EmpireTree.PointsIn(Foundations);
	const double BankWhileAsking = Account->EmpireUpgradePoints;

	// CANCEL.
	const bool bCancelled = Screen->PressListEntry(UCataclysmPassiveTreeLayout::CancelEntry());
	const FName PendingAfterCancel = Screen->GetPurchaseAwaitingConfirmation();
	const FString SaidAfterCancel = Screen->RefusalText().ToString();
	const TArray<FName> ListAfterCancel = Screen->ListValues();
	const int32 PointsAfterCancel = Account->EmpireTree.PointsIn(Foundations);

	// ANOTHER NODE'S CLICK, WHILE ASKING.
	Screen->TouchNode(Foundations);
	const bool bOtherBought = Screen->TouchNode(MasonryTechniques);
	const FName PendingAfterOther = Screen->GetPurchaseAwaitingConfirmation();
	const int32 PointsAfterOther = Account->EmpireTree.PointsIn(Foundations);

	// CONFIRM.
	const bool bAskedAgain = Screen->TouchNode(Foundations);
	const bool bConfirmed = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());
	const FName PendingAfterConfirm = Screen->GetPurchaseAwaitingConfirmation();
	const FString SaidAfterConfirm = Screen->RefusalText().ToString();
	const bool bConfirmWithNothingAsked = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());

	// FULL: refused, with the sentence the refusal function gives.
	const FString Full = UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Scene.World, Foundations);
	const bool bFullClick = Screen->TouchNode(Foundations);
	const FString FullSaid = Screen->RefusalText().ToString();

	AddInfo(FString::Printf(TEXT("ASK: empty bank \"%s\", bought directly %s (\"%s\"), a click %s, pending %s, \"%s\"; "
								 "filled \"%s\", a click %s, pending %s, \"%s\", list of %d, %d point(s), %g banked; "
								 "Cancel %s, pending %s, \"%s\", list of %d, %d point(s); another node %s, pending %s, %d "
								 "point(s); asked again %s, Confirm %s, pending %s, \"%s\", %d point(s), %g banked; Confirm "
								 "with nothing asked %s; full \"%s\", a click %s, \"%s\""),
							*Poor, bPoorBoughtDirectly ? TEXT("yes") : TEXT("no"), *PoorDirectly,
							bPoorClick ? TEXT("did something") : TEXT("refused"), *PoorPending.ToString(), *PoorSaid,
							*Ready, bAsked ? TEXT("asked") : TEXT("did nothing"), *Pending.ToString(), *Question,
							ListWhileAsking.Num(), PointsWhileAsking, BankWhileAsking,
							bCancelled ? TEXT("yes") : TEXT("no"), *PendingAfterCancel.ToString(), *SaidAfterCancel,
							ListAfterCancel.Num(), PointsAfterCancel, bOtherBought ? TEXT("bought") : TEXT("refused"),
							*PendingAfterOther.ToString(), PointsAfterOther, bAskedAgain ? TEXT("yes") : TEXT("no"),
							bConfirmed ? TEXT("bought") : TEXT("refused"), *PendingAfterConfirm.ToString(),
							*SaidAfterConfirm, Account->EmpireTree.PointsIn(Foundations), Account->EmpireUpgradePoints,
							bConfirmWithNothingAsked ? TEXT("did something") : TEXT("did nothing"), *Full,
							bFullClick ? TEXT("bought") : TEXT("refused"), *FullSaid));

	TestFalse(TEXT("an empty bank: the refusal function gives a sentence"), Poor.IsEmpty());
	TestFalse(TEXT("and the purchase is refused"), bPoorBoughtDirectly);
	TestEqual(TEXT("with that sentence"), PoorDirectly, Poor);
	TestFalse(TEXT("**a click the rules refuse is not asked about**"), bPoorClick);
	TestTrue(TEXT("nothing is pending"), PoorPending.IsNone());
	TestEqual(TEXT("and the screen says why at once"), PoorSaid, Poor);

	TestTrue(TEXT("the bank filled: the refusal function says nothing"), Ready.IsEmpty());
	TestTrue(TEXT("**the click asks**"), bAsked);
	TestEqual(TEXT("**about Foundations of the Empire**"), Pending, Foundations);
	TestEqual(TEXT("**naming the option**"), Question, FString(TEXT("Buy Foundations of the Empire with The Delver?")));
	TestEqual(TEXT("**the list holds Confirm and Cancel**"), ListWhileAsking, QuestionList);
	TestEqual(TEXT("**nothing bought while asking**"), PointsWhileAsking, 0);
	TestTrue(TEXT("nor paid"), BankWhileAsking == 2.0);

	TestTrue(TEXT("Cancel was answering a question"), bCancelled);
	TestTrue(TEXT("and leaves nothing pending"), PendingAfterCancel.IsNone());
	TestTrue(TEXT("and the question goes"), SaidAfterCancel.IsEmpty());
	TestEqual(TEXT("the views come back"), ListAfterCancel.Num(), UCataclysmEmpireTreeLayout::Views().Num());
	TestEqual(TEXT("and nothing is bought"), PointsAfterCancel, 0);

	TestTrue(TEXT("another node's click buys that node"), bOtherBought);
	TestTrue(TEXT("and cancels the question"), PendingAfterOther.IsNone());
	TestEqual(TEXT("buying nothing in the capstone"), PointsAfterOther, 0);

	TestTrue(TEXT("the capstone's click asks again"), bAskedAgain);
	TestTrue(TEXT("Confirm buys"), bConfirmed);
	TestEqual(TEXT("the capstone's point"), Account->EmpireTree.PointsIn(Foundations), 1);
	TestTrue(TEXT("paid from the bank: 2, less Masonry Techniques' point and this one"), Account->EmpireUpgradePoints == 0.0);
	TestTrue(TEXT("nothing pending after"), PendingAfterConfirm.IsNone());
	TestTrue(TEXT("and the question is not left on screen"), SaidAfterConfirm.IsEmpty());
	TestFalse(TEXT("CONTROL: Confirm with nothing asked does nothing"), bConfirmWithNothingAsked);
	TestEqual(TEXT("and buys nothing"), Account->EmpireTree.PointsIn(Foundations), 1);

	TestFalse(TEXT("full: the refusal function gives a sentence"), Full.IsEmpty());
	TestFalse(TEXT("and the click is refused, not asked"), bFullClick);
	TestEqual(TEXT("with that sentence"), FullSaid, Full);
	return true;
}

/**
 * Pressing a centre capstone's option asks at once whether to buy its point. The owner, 2026-12-03: "I'm still not able
 * to actually select a capstone option in the empire tree". Pressing an option only chose it, and buying took a click
 * on the capstone's mark that nothing on screen named. They chose "Choose, then ask at once": "Pressing an option shows
 * \"Buy Foundations of the Empire with The Aegis of Hope?\" straight away, with Confirm and Cancel. With no point to
 * spend, it says the option is chosen and becomes active when you spend a point."
 */
namespace CataclysmEmpireTreeScreenAskAtOnceTest
{
	using namespace CataclysmEmpireTreeScreenTest;

	/** The Confirm and Cancel the question's list holds. */
	TArray<FName> QuestionList()
	{
		return { UCataclysmPassiveTreeLayout::ConfirmEntry(), UCataclysmPassiveTreeLayout::CancelEntry() };
	}

	/** The three options and Back, the list while a capstone's options are offered. */
	TArray<FName> OptionList()
	{
		return { UCataclysmEmpireTreeWidget::OptionValue(1), UCataclysmEmpireTreeWidget::OptionValue(2),
				 UCataclysmEmpireTreeWidget::OptionValue(3), UCataclysmPassiveTreeLayout::BackEntry() };
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenOptionAsksAtOnceTest,
	"Cataclysm.EmpireTreeScreen.PressingACapstonesOptionAsksAtOnceAndConfirmBuysItsPoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With two points banked, a click on Foundations of the Empire offers its options, and pressing The Aegis of Hope
 * chooses it and asks "Buy Foundations of the Empire with The Aegis of Hope?" with Confirm and Cancel, buying nothing.
 * Confirm then buys the point. Prints "ASK AT ONCE".
 */
bool FCataclysmEmpireTreeScreenOptionAsksAtOnceTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenAskAtOnceTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;
	Screen->ShowBranch(TEXT("Centre"));
	if (!TestTrue(TEXT("set-up: a click on the capstone offers its options"), Screen->TouchNode(Foundations))
		|| !TestEqual(TEXT("set-up: the list holds them"), Screen->ListValues(), OptionList()))
	{
		return false;
	}

	const bool bPressed = Screen->PressListEntry(UCataclysmEmpireTreeWidget::OptionValue(1));
	const FName Pending = Screen->GetPurchaseAwaitingConfirmation();
	const FString Question = Screen->RefusalText().ToString();
	const TArray<FName> ListWhileAsking = Screen->ListValues();
	const int32 PointsWhileAsking = Account->EmpireTree.PointsIn(Foundations);
	const double BankWhileAsking = Account->EmpireUpgradePoints;

	const bool bConfirmed = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());
	AddInfo(FString::Printf(TEXT("ASK AT ONCE: pressed %s, pending %s, \"%s\", list of %d, %d point(s), %g banked; Confirm "
								 "%s, %d point(s), %g banked, pending %s"),
							bPressed ? TEXT("yes") : TEXT("no"), *Pending.ToString(), *Question, ListWhileAsking.Num(),
							PointsWhileAsking, BankWhileAsking, bConfirmed ? TEXT("bought") : TEXT("refused"),
							Account->EmpireTree.PointsIn(Foundations), Account->EmpireUpgradePoints,
							*Screen->GetPurchaseAwaitingConfirmation().ToString()));

	TestTrue(TEXT("the press chose the option"), bPressed);
	TestEqual(TEXT("which the tree holds"), Account->EmpireTree.ChosenOptionIn(Foundations), 1);
	TestEqual(TEXT("**the press asks about the capstone's point at once**"), Pending, Foundations);
	TestEqual(TEXT("**naming the option**"), Question,
			  FString(TEXT("Buy Foundations of the Empire with The Aegis of Hope?")));
	TestEqual(TEXT("**the list holds Confirm and Cancel**"), ListWhileAsking, QuestionList());
	TestEqual(TEXT("nothing bought while asking"), PointsWhileAsking, 0);
	TestTrue(TEXT("nor paid"), BankWhileAsking == 2.0);
	TestTrue(TEXT("**Confirm buys**"), bConfirmed);
	TestEqual(TEXT("the capstone's point"), Account->EmpireTree.PointsIn(Foundations), 1);
	TestTrue(TEXT("paid from the bank"), Account->EmpireUpgradePoints == 1.0);
	TestTrue(TEXT("and nothing is pending after"), Screen->GetPurchaseAwaitingConfirmation().IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenChosenAgainAsksTest,
	"Cataclysm.EmpireTreeScreen.PressingTheChosenOptionAgainAsksOnceAPointIsThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S OWN CASE, 2026-12-03: one point banked, The Aegis of Hope already chosen, and the option pressed again,
 * seventeen times in their log, each one re-choosing it and buying nothing. Here it is chosen with an empty bank, which
 * cannot ask; then one point is banked and the same option is pressed again with its list still open. That press asks,
 * and Confirm buys the point. Prints "CHOSEN AGAIN".
 */
bool FCataclysmEmpireTreeScreenChosenAgainAsksTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenAskAtOnceTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 0.0;
	Screen->ShowBranch(TEXT("Centre"));
	Screen->TouchNode(Foundations);
	const bool bFirst = Screen->PressListEntry(UCataclysmEmpireTreeWidget::OptionValue(1));
	if (!TestTrue(TEXT("set-up: the first press chose The Aegis of Hope"), bFirst)
		|| !TestEqual(TEXT("set-up: the tree holds it"), Account->EmpireTree.ChosenOptionIn(Foundations), 1)
		|| !TestTrue(TEXT("set-up: with nothing banked it asked nothing"),
					 Screen->GetPurchaseAwaitingConfirmation().IsNone())
		|| !TestEqual(TEXT("set-up: and its options are still in the list"), Screen->ListValues(), OptionList()))
	{
		return false;
	}

	Account->EmpireUpgradePoints = 1.0;
	const bool bAgain = Screen->PressListEntry(UCataclysmEmpireTreeWidget::OptionValue(1));
	const FName Pending = Screen->GetPurchaseAwaitingConfirmation();
	const FString Question = Screen->RefusalText().ToString();
	const TArray<FName> ListWhileAsking = Screen->ListValues();
	const bool bConfirmed = Screen->PressListEntry(UCataclysmPassiveTreeLayout::ConfirmEntry());
	AddInfo(FString::Printf(TEXT("CHOSEN AGAIN: pressed %s, pending %s, \"%s\", list of %d; Confirm %s, %d point(s), %g "
								 "banked"),
							bAgain ? TEXT("yes") : TEXT("no"), *Pending.ToString(), *Question, ListWhileAsking.Num(),
							bConfirmed ? TEXT("bought") : TEXT("refused"), Account->EmpireTree.PointsIn(Foundations),
							Account->EmpireUpgradePoints));

	TestTrue(TEXT("pressing the chosen option again is not refused"), bAgain);
	TestEqual(TEXT("**with a point banked, pressing the chosen option again asks**"), Pending, Foundations);
	TestEqual(TEXT("naming the option"), Question, FString(TEXT("Buy Foundations of the Empire with The Aegis of Hope?")));
	TestEqual(TEXT("with Confirm and Cancel"), ListWhileAsking, QuestionList());
	TestTrue(TEXT("**Confirm buys**"), bConfirmed);
	TestEqual(TEXT("the capstone's point"), Account->EmpireTree.PointsIn(Foundations), 1);
	TestTrue(TEXT("with the one point banked"), Account->EmpireUpgradePoints == 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenNoPointSaysWhyTest,
	"Cataclysm.EmpireTreeScreen.WithNoPointPressingAnOptionSaysItIsChosenAndWhyItIsNotYetActive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With nothing banked, pressing The Aegis of Hope chooses it and asks nothing, since the purchase would be refused. The
 * line says the option is chosen, that it becomes active when the capstone's point is bought, and why it cannot be bought
 * now, in the words `UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint` refuses with. The options stay in the
 * list. Prints "NO POINT".
 */
bool FCataclysmEmpireTreeScreenNoPointSaysWhyTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenAskAtOnceTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 0.0;
	Screen->ShowBranch(TEXT("Centre"));
	Screen->TouchNode(Foundations);

	const bool bPressed = Screen->PressListEntry(UCataclysmEmpireTreeWidget::OptionValue(1));
	const FString Why = UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Scene.World, Foundations);
	const FString Said = Screen->RefusalText().ToString();
	AddInfo(FString::Printf(TEXT("NO POINT: pressed %s, pending %s, \"%s\""), bPressed ? TEXT("yes") : TEXT("no"),
							*Screen->GetPurchaseAwaitingConfirmation().ToString(), *Said));

	TestTrue(TEXT("the press chose the option"), bPressed);
	TestEqual(TEXT("which the tree holds"), Account->EmpireTree.ChosenOptionIn(Foundations), 1);
	TestTrue(TEXT("nothing is asked: the purchase would be refused"), Screen->GetPurchaseAwaitingConfirmation().IsNone());
	TestEqual(TEXT("the refusal is the empty bank's"), Why,
			  FString(TEXT("No empire upgrade point to spend: a node takes a whole point.")));
	TestEqual(TEXT("**the line says it is chosen, when it becomes active, and why it waits**"), Said,
			  FString::Printf(TEXT("The Aegis of Hope is chosen. It becomes active when Foundations of the Empire's point "
								   "is bought. %s"),
							  *Why));
	TestEqual(TEXT("the options stay in the list"), Screen->ListValues(), OptionList());
	TestEqual(TEXT("and nothing is bought"), Account->EmpireTree.PointsIn(Foundations), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenCancelKeepsChoiceTest,
	"Cataclysm.EmpireTreeScreen.CancellingTheQuestionLeavesTheOptionChosenAndSpendsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With two points banked, pressing The Aegis of Hope asks; Cancel answers the question, buys nothing, clears the line and
 * puts the views back, and The Aegis of Hope is still chosen. Prints "CANCEL".
 */
bool FCataclysmEmpireTreeScreenCancelKeepsChoiceTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenAskAtOnceTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;
	Screen->ShowBranch(TEXT("Centre"));
	Screen->TouchNode(Foundations);
	Screen->PressListEntry(UCataclysmEmpireTreeWidget::OptionValue(1));
	const FName PendingBefore = Screen->GetPurchaseAwaitingConfirmation();

	const bool bCancelled = Screen->PressListEntry(UCataclysmPassiveTreeLayout::CancelEntry());
	AddInfo(FString::Printf(TEXT("CANCEL: asked about %s; Cancel %s, pending %s, \"%s\", list of %d, chosen %d, %d "
								 "point(s), %g banked"),
							*PendingBefore.ToString(), bCancelled ? TEXT("answered") : TEXT("answered nothing"),
							*Screen->GetPurchaseAwaitingConfirmation().ToString(), *Screen->RefusalText().ToString(),
							Screen->ListValues().Num(), Account->EmpireTree.ChosenOptionIn(Foundations),
							Account->EmpireTree.PointsIn(Foundations), Account->EmpireUpgradePoints));

	TestEqual(TEXT("set-up: the press asked"), PendingBefore, Foundations);
	TestTrue(TEXT("**Cancel answered the question**"), bCancelled);
	TestTrue(TEXT("nothing is pending"), Screen->GetPurchaseAwaitingConfirmation().IsNone());
	TestTrue(TEXT("the question goes"), Screen->RefusalText().ToString().IsEmpty());
	TestEqual(TEXT("the views come back"), Screen->ListValues().Num(), UCataclysmEmpireTreeLayout::Views().Num());
	TestEqual(TEXT("**the option is still chosen**"), Account->EmpireTree.ChosenOptionIn(Foundations), 1);
	TestEqual(TEXT("**nothing is bought**"), Account->EmpireTree.PointsIn(Foundations), 0);
	TestTrue(TEXT("nor paid"), Account->EmpireUpgradePoints == 2.0);
	return true;
}

/**
 * Back is the way out of a centre capstone's options: the list ends with it, and pressing it puts the views back,
 * choosing nothing and buying nothing; the capstone still awaits its choice. The owner, 2026-12-02, of the class tree
 * screen, whose only way out was a click on another node: "it doesn't let you exit the capstone options". This screen
 * had the same fault, and its other node bought a point. CONTROL: Back with no options shown does nothing. Prints "BACK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenBackTest,
	"Cataclysm.EmpireTreeScreen.BackLeavesACapstonesOptionsForTheViewsAndChangesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenBackTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	SpendTwentyFiveInArchitect(Account->EmpireTree);
	Account->EmpireUpgradePoints = 2.0;
	Screen->ShowBranch(TEXT("Centre"));

	const bool bOffered = Screen->TouchNode(Foundations);
	const TArray<FName> Offered = Screen->ListValues();
	const bool bBack = Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());
	const TArray<FName> AfterBack = Screen->ListValues();
	const FName AwaitingAfterBack = Screen->GetCapstoneAwaitingAChoice();
	const FString SaidAfterBack = Screen->RefusalText().ToString();
	const bool bBackAgain = Screen->PressListEntry(UCataclysmPassiveTreeLayout::BackEntry());

	TArray<FName> Views;
	for (const FString& View : UCataclysmEmpireTreeLayout::Views())
	{
		Views.Add(FName(*View));
	}

	AddInfo(FString::Printf(TEXT("BACK: offered %s, a list of %d ending %s; Back %s, a list of %d, awaiting %s, \"%s\"; "
								 "%d point(s) in the capstone, option %d, %g banked, branch %s; Back again %s"),
							bOffered ? TEXT("yes") : TEXT("no"), Offered.Num(),
							Offered.Num() > 0 ? *Offered.Last().ToString() : TEXT("nothing"),
							bBack ? TEXT("left the options") : TEXT("did nothing"), AfterBack.Num(),
							*AwaitingAfterBack.ToString(), *SaidAfterBack, Account->EmpireTree.PointsIn(Foundations),
							Account->EmpireTree.ChosenOptionIn(Foundations), Account->EmpireUpgradePoints,
							*Screen->GetShownBranch(), bBackAgain ? TEXT("did something") : TEXT("did nothing")));

	TestTrue(TEXT("set-up: the capstone's click offers its options"), bOffered);
	TestEqual(TEXT("**the options' list has four entries**"), Offered.Num(), UCataclysmEmpireTree::CapstoneOptions + 1);
	TestTrue(TEXT("**and ends with Back**"), Offered.Num() > 0 && Offered.Last() == UCataclysmPassiveTreeLayout::BackEntry());
	TestTrue(TEXT("**Back leaves the options**"), bBack);
	TestEqual(TEXT("**the views come back**"), AfterBack, Views);
	TestTrue(TEXT("nothing is offered"), AwaitingAfterBack.IsNone());
	TestTrue(TEXT("and the offer's line goes"), SaidAfterBack.IsEmpty());
	TestEqual(TEXT("NOTHING BOUGHT"), Account->EmpireTree.PointsIn(Foundations), 0);
	TestEqual(TEXT("nothing chosen"), Account->EmpireTree.ChosenOptionIn(Foundations), 0);
	TestTrue(TEXT("nothing paid"), Account->EmpireUpgradePoints == 2.0);
	TestEqual(TEXT("the tree holds its 25 points"), Account->EmpireTree.Total(), 25);
	TestEqual(TEXT("and the view stays the centre"), Screen->GetShownBranch(), FString(TEXT("Centre")));
	TestTrue(TEXT("the capstone still awaits its choice"),
			 UCataclysmEmpireTree::AwaitsAnOptionChoice(UCataclysmEmpireTree::LoadNodeTable(), Account->EmpireTree,
														Foundations));
	TestFalse(TEXT("CONTROL: Back with no options shown does nothing"), bBackAgain);
	return true;
}

// ---------------------------------------------------------------------------
// Respec
// ---------------------------------------------------------------------------

/**
 * Respec takes two presses, for the class tree screen's reason that it costs days and cannot be undone: the first asks
 * for the second and says what it costs; any other press between cancels; the second returns every point to the bank
 * and takes the mode's days off the run. A respec the rules refuse -- nothing spent -- is refused on the first press,
 * asking for no second. Opening the screen again cancels too, and a day that passes between the presses makes the next
 * one ask again (2026-12-21). Prints "RESPEC".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenRespecTest,
	"Cataclysm.EmpireTreeScreen.RespecTakesTwoPressesAndAnyOtherPressCancelsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenRespecTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and a run"), Run)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	const int32 Days = UCataclysmEmpireTree::RespecDays(static_cast<int32>(ECataclysmLethality::Standard));
	Screen->ShowBranch(TEXT("Architect"));

	// NOTHING SPENT: refused on the first press.
	const bool bEmpty = Screen->PressRespec();
	const bool bEmptyAwaiting = Screen->IsAwaitingTheSecondRespecPress();
	const FString EmptyWhy = Screen->RefusalText().ToString();

	Account->EmpireTree.Add(StructuralIntegrity, 2);
	Account->EmpireUpgradePoints = 1.0;

	// A FIRST PRESS, THEN THE SCREEN OPENED AGAIN: cancelled.
	Screen->PressRespec();
	Screen->NativeConstruct(); // What opening the screen again runs.
	const bool bAwaitingAfterOpeningAgain = Screen->IsAwaitingTheSecondRespecPress();

	// A FIRST PRESS, THEN A DAY PASSED BY ANOTHER SCREEN: the next press asks again and spends nothing.
	Screen->PressRespec();
	Run->AdvanceDays(1);
	const int32 DayBefore = Run->Day();
	const bool bDoneADayLater = Screen->PressRespec();
	const bool bAwaitingADayLater = Screen->IsAwaitingTheSecondRespecPress();
	const int32 PointsADayLater = Account->EmpireTree.Total();
	const int32 DayADayLater = Run->Day();
	Screen->ShowBranch(TEXT("Architect"));

	// A FIRST PRESS, THEN ANOTHER PRESS: cancelled.
	const bool bFirst = Screen->PressRespec();
	const bool bAwaiting = Screen->IsAwaitingTheSecondRespecPress();
	const FString Asking = Screen->RespecText().ToString();
	Screen->ShowBranch(TEXT("Explorer"));
	const bool bAwaitingAfterAnotherPress = Screen->IsAwaitingTheSecondRespecPress();
	const FString Cancelled = Screen->RespecText().ToString();
	const int32 PointsAfterTheCancel = Account->EmpireTree.Total();

	// A FIRST PRESS, THEN A CLICK ON A NODE: cancelled too, as well as buying what it buys.
	Screen->PressRespec();
	Screen->ShowBranch(TEXT("Architect"));
	Screen->PressRespec();
	Screen->TouchNode(StructuralIntegrity);
	const bool bAwaitingAfterAClick = Screen->IsAwaitingTheSecondRespecPress();

	// TWO PRESSES.
	const bool bAsked = Screen->PressRespec();
	const bool bDone = Screen->PressRespec();
	const int32 DayAfter = Run->Day();

	AddInfo(FString::Printf(TEXT("RESPEC: nothing spent %s, awaiting %s, \"%s\"; a first press %s, awaiting %s, \"%s\"; "
								 "another press leaves it awaiting %s, \"%s\"; a click leaves it awaiting %s; two presses "
								 "%s, %d point(s) and %g banked, day %d to %d (%d days)"),
							bEmpty ? TEXT("done") : TEXT("refused"), bEmptyAwaiting ? TEXT("yes") : TEXT("no"), *EmptyWhy,
							bFirst ? TEXT("done") : TEXT("asked"), bAwaiting ? TEXT("yes") : TEXT("no"), *Asking,
							bAwaitingAfterAnotherPress ? TEXT("yes") : TEXT("no"), *Cancelled,
							bAwaitingAfterAClick ? TEXT("yes") : TEXT("no"), bDone ? TEXT("done") : TEXT("refused"),
							Account->EmpireTree.Total(), Account->EmpireUpgradePoints, DayBefore, DayAfter, Days));

	TestFalse(TEXT("with nothing spent a press respecs nothing"), bEmpty);
	TestFalse(TEXT("and asks for no second"), bEmptyAwaiting);
	TestTrue(TEXT("saying there is nothing to respec"), EmptyWhy.Contains(TEXT("nothing to respec")));

	TestFalse(TEXT("opening the screen again cancels a first press"), bAwaitingAfterOpeningAgain);
	TestFalse(TEXT("A DAY LATER THE NEXT PRESS RESPECS NOTHING"), bDoneADayLater);
	TestTrue(TEXT("it asks again"), bAwaitingADayLater);
	TestEqual(TEXT("the points stay spent"), PointsADayLater, 2);
	TestEqual(TEXT("and no day is spent"), DayADayLater, DayBefore);

	TestFalse(TEXT("a first press respecs nothing"), bFirst);
	TestTrue(TEXT("and waits for a second"), bAwaiting);
	TestEqual(TEXT("saying what it costs"), Asking,
			  FString::Printf(TEXT("Press again to respec: %d days of the run"), Days));
	TestFalse(TEXT("another press cancels it"), bAwaitingAfterAnotherPress);
	TestEqual(TEXT("and the button says so"), Cancelled, FString::Printf(TEXT("Respec: %d days of the run"), Days));
	TestEqual(TEXT("keeping the tree"), PointsAfterTheCancel, 2);
	TestFalse(TEXT("a click on a node cancels it as well"), bAwaitingAfterAClick);

	TestFalse(TEXT("of two presses, the first asks"), bAsked);
	TestTrue(TEXT("and the second respecs"), bDone);
	TestEqual(TEXT("every point is back"), Account->EmpireTree.Total(), 0);
	TestTrue(TEXT("in the bank: 1 left, the click's 1 spent and 3 returned"), Account->EmpireUpgradePoints == 3.0);
	TestEqual(TEXT("and the mode's days were taken off the run"), DayAfter, DayBefore + Days);
	TestFalse(TEXT("and it waits for nothing"), Screen->IsAwaitingTheSecondRespecPress());
	return true;
}

namespace CataclysmEmpireTreeScreenTest
{
	/** The PLAY LOOP lines said while it lives, in order, without their prefix. Issue #2857. */
	struct FRespecDaysLines : public FOutputDevice
	{
		TArray<FString> Lines;

		FRespecDaysLines()
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FRespecDaysLines() override
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			const FString Line(Text);
			if (Category == FName(TEXT("LogCataclysm")) && Line.StartsWith(FCataclysmPlayLoopLog::Prefix))
			{
				Lines.Add(Line.RightChop(FCString::Strlen(FCataclysmPlayLoopLog::Prefix)));
			}
		}

		/** What was said, after the log is flushed: a line written off the game thread is buffered until then. */
		const TArray<FString>& Said()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}
	};
}

/**
 * Issue #2857: the respec spends days in the capital as a forge craft does, and says the same about them. Its first
 * press says which dungeons' timers run out within its days, the city each would hit and the day; its second says
 * what the days did, on the screen and in a PLAY LOOP line after the respec's own, "for the respec, days 0 to 5:
 * dungeons resolved: ...". Until then the respec counted what resolved in a log line the PLAY LOOP filter hides, and
 * the screen said nothing. One ordinary dungeon is due in three days and every other timer in 60. Prints "RESPEC DAYS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenRespecDaysTest,
	"Cataclysm.EmpireTreeScreen.ARespecSaysWhichTimersItsDaysRunOutAndThenWhatTheyDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenRespecDaysTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestTrue(TEXT("set-up: and a run with a clock and a map"),
					 Run != nullptr && Run->Clock != nullptr && Run->Map != nullptr)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}

	// ONE ORDINARY DUNGEON ON A STANDING CITY -- not a bonus dungeon, not a Void one, whose hit takes no defence -- due in
	// three days, inside the respec's five; every other timer in 60. The run's opening wave stands already.
	int32 Due = INDEX_NONE;
	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		const FCataclysmCity* City = Run->Map->Find(Dungeon.CityId);
		if (Dungeon.Type == ECataclysmDungeonType::Basic && !Dungeon.bBonus && !Dungeon.AddsVoidStacks()
			&& City != nullptr && !City->bFallen)
		{
			Due = Dungeon.DungeonId;
			break;
		}
	}
	const FCataclysmDungeon* Dungeon = Due != INDEX_NONE ? Run->FindDungeon(Due) : nullptr;
	const FCataclysmCity* City = Dungeon != nullptr ? Run->Map->Find(Dungeon->CityId) : nullptr;
	if (!TestNotNull(TEXT("set-up: the opening wave stood an ordinary dungeon on a standing city"), City))
	{
		return false;
	}
	for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
	{
		Timer.DaysUntilResolve = Timer.DungeonId == Due ? 3.0f : 60.0f;
	}
	const FString DueName = Run->NameOfDungeon(Due);
	const FString CityName = City->Name;
	const int32 Days = UCataclysmEmpireTree::RespecDays(static_cast<int32>(ECataclysmLethality::Standard));
	const int32 Today = Run->Day();

	Account->EmpireTree.Add(StructuralIntegrity, 1);
	Screen->ShowBranch(TEXT("Architect"));

	FRespecDaysLines Capture;
	const bool bAsked = Screen->PressRespec();
	const FString Warned = Screen->RefusalText().ToString();
	const bool bDone = Screen->PressRespec();
	const FString After = Screen->RefusalText().ToString();
	const TArray<FString> Said = Capture.Said();

	const FString Lead = FString::Printf(TEXT("for the respec, days %d to %d: "), Today, Today + Days);
	// THE DUNGEON BY ITS NUMBER AND NAME, which only the resolved part says, and its city among those hit, which a Siege's
	// daily share may also be.
	const FString Resolved = FString::Printf(TEXT("%d (%s)"), Due, *DueName);
	const FString Hit = FString::Printf(TEXT("%s lost "), *CityName);
	const int32 RespecAt = Said.IndexOfByPredicate([](const FString& Line)
	{
		return Line.StartsWith(TEXT("respecced the empire upgrade tree: "));
	});
	const int32 AccountAt = Said.IndexOfByPredicate([&Lead](const FString& Line) { return Line.StartsWith(Lead); });
	AddInfo(FString::Printf(TEXT("RESPEC DAYS: dungeon %d (%s) due in 3 on %s, respec %d days; asked %s \"%s\"; done %s "
								 "\"%s\"; said: %s"),
							Due, *DueName, *CityName, Days, bAsked ? TEXT("DONE") : TEXT("no"), *Warned,
							bDone ? TEXT("yes") : TEXT("NO"), *After, *FString::Join(Said, TEXT(" | "))));

	TestTrue(TEXT("set-up: the respec costs more than three days"), Days >= 3);
	TestFalse(TEXT("the first press asks"), bAsked);
	TestEqual(TEXT("naming the dungeon whose timer its days run out, the city it hits and the day"), Warned,
			  FString::Printf(TEXT("Within %d days, 1 dungeon's timer runs out: dungeon %d (%s) hits %s on day %d."), Days,
							  Due, *DueName, *CityName, Today + 3));
	TestTrue(TEXT("the second respecs"), bDone);
	TestTrue(TEXT("and the screen says what the days did: the dungeon resolved"),
			 After.StartsWith(FString::Printf(TEXT("Meanwhile, days %d to %d: "), Today, Today + Days))
				 && After.Contains(Resolved));
	TestTrue(TEXT("and the city it hit"), After.Contains(Hit));
	if (TestTrue(TEXT("a PLAY LOOP line says what the respec's days did"), Said.IsValidIndex(AccountAt)))
	{
		TestTrue(TEXT("naming the dungeon and the city"), Said[AccountAt].Contains(Resolved) && Said[AccountAt].Contains(Hit));
	}
	TestTrue(TEXT("after the respec's own line"), RespecAt != INDEX_NONE && AccountAt > RespecAt);
	return true;
}

/**
 * THE QUESTION IS ABOUT THE TREE THE RESPEC LEAVES. Ten points of Deep Boring give every dungeon 10 floors more and a longer
 * timer; one ordinary dungeon shows 7 days, more than the respec's five, and has five or fewer without those floors. The
 * first press names it. CONTROL: the timers as shown name none. Prints "RESPEC UNDER THE EMPTY TREE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenRespecLeavesTest,
	"Cataclysm.EmpireTreeScreen.ARespecWarnsOfTheTimersItLeaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenRespecLeavesTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestTrue(TEXT("set-up: with its account, its run and the screen"),
					 Account != nullptr && Run != nullptr && Run->Clock != nullptr && Run->Map != nullptr && Screen != nullptr))
	{
		return false;
	}

	Account->EmpireTree.Add(FName(TEXT("basic_0000002g")), 10); // Deep Boring, a floor a point.
	UCataclysmGameInstance::RefreshEmpireTreeBonuses(Scene.World);
	const FCataclysmDungeon* Deep = Run->Dungeons.FindByPredicate([Run](const FCataclysmDungeon& Each)
	{
		const FCataclysmCity* City = Run->Map->Find(Each.CityId);
		return Each.Type == ECataclysmDungeonType::Basic && !Each.bBonus && City != nullptr && !City->bFallen
			&& City->Tier == ECataclysmCityTier::Outpost;
	});
	if (!TestNotNull(TEXT("set-up: an ordinary dungeon on an Outpost"), Deep))
	{
		return false;
	}
	const int32 Due = Deep->DungeonId;
	const int32 Added = Deep->UpgradeFloors;
	for (FCataclysmDungeonTimer& Timer : Run->Clock->Timers)
	{
		Timer.DaysUntilResolve = Timer.DungeonId == Due ? 7.0f : 90.0f;
	}
	const FString AsShown = UCataclysmEmpireMapLayout::TimersRunningOutText(Run, 5);
	const bool bAsked = Screen->PressRespec();
	const FString Warned = Screen->RefusalText().ToString();

	AddInfo(FString::Printf(TEXT("RESPEC UNDER THE EMPTY TREE: %d floors added; as shown \"%s\"; asked \"%s\""), Added, *AsShown,
							*Warned));
	TestEqual(TEXT("set-up: the tree added ten floors to it"), Added, 10);
	TestTrue(TEXT("CONTROL: none of the timers shown runs out within five days"), AsShown.IsEmpty());
	TestFalse(TEXT("the first press asks"), bAsked);
	TestTrue(TEXT("**and names the dungeon that will hit during the respec's days**"),
			 Warned.Contains(FString::Printf(TEXT("dungeon %d ("), Due)));
	TestEqual(TEXT("asking took no floors from it"), Run->FindDungeon(Due)->UpgradeFloors, 10);
	return true;
}

// ---------------------------------------------------------------------------
// A Solo Self-Found character's own tree
// ---------------------------------------------------------------------------

/**
 * A Solo Self-Found character's screen shows and spends its own tree and bank, which its player state holds (slice
 * 1c), and says they are its own; the account record of its partition is not touched. Prints "OWN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenOwnTreeTest,
	"Cataclysm.EmpireTreeScreen.ASoloSelfFoundCharactersOwnTreeIsTheOneShown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenOwnTreeTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ true, /*bWithARun*/ false);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	Scene.State->SetOwnEmpireTree(2.0, FCataclysmPassiveAllocation());
	const double AccountBankBefore = Account != nullptr ? Account->EmpireUpgradePoints : -1.0;
	const int32 AccountTreeBefore = Account != nullptr ? Account->EmpireTree.Total() : -1;

	Screen->ShowBranch(TEXT("Architect"));
	const FString Before = Screen->BankText().ToString();
	const bool bBought = Screen->TouchNode(StructuralIntegrity);
	const FString After = Screen->BankText().ToString();

	AddInfo(FString::Printf(TEXT("OWN: \"%s\", a click %s, \"%s\"; its own tree %d point(s), %g banked; the account's "
								 "%d point(s), %g banked"),
							*Before, bBought ? TEXT("bought") : TEXT("refused"), *After,
							Scene.State->GetOwnEmpireTree().Total(), Scene.State->GetOwnEmpireUpgradePoints(),
							Account != nullptr ? Account->EmpireTree.Total() : -1,
							Account != nullptr ? Account->EmpireUpgradePoints : -1.0));

	TestEqual(TEXT("the screen shows the character's own bank and says so"), Before,
			  FString(TEXT("2 empire upgrade points to spend; this character's own")));
	TestTrue(TEXT("a click buys"), bBought);
	TestEqual(TEXT("in its own tree"), Scene.State->GetOwnEmpireTree().PointsIn(StructuralIntegrity), 1);
	TestTrue(TEXT("from its own bank"), Scene.State->GetOwnEmpireUpgradePoints() == 1.0);
	TestEqual(TEXT("which the screen says"), After,
			  FString(TEXT("1 empire upgrade point to spend; this character's own")));
	if (Account != nullptr)
	{
		TestEqual(TEXT("the account record's tree is not touched"), Account->EmpireTree.Total(), AccountTreeBefore);
		TestTrue(TEXT("nor its bank"), Account->EmpireUpgradePoints == AccountBankBefore);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The empire map's button
// ---------------------------------------------------------------------------

/**
 * The "Empire upgrade tree" button is two cities wide and one tall, a margin in from the top and the right: the boss
 * dungeon marker's corner, mirrored. On the panels the marker's test uses it is inside the panel and covers no city,
 * nor the marker or the Walk box under it. Its label measures narrower than it at full size, as the marker's does;
 * that half is skipped, and says so, when there is no Slate renderer. Prints "TREE BUTTON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenMapButtonPlaceTest,
	"Cataclysm.EmpireTreeScreen.TheMapButtonSitsInTheEmptyTopRightCorner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenMapButtonPlaceTest::RunTest(const FString&)
{
	// AT A SCALE OF ONE ON A 1600 BY 900 PANEL: 344 by 48, its centre 24 + 172 in from the right and 24 + 24 down.
	const FVector2D AtOne = UCataclysmEmpireMapLayout::EmpireTreeButtonPosition(1.0f, FVector2D(1600.0, 900.0));
	const FVector2D SizeAtOne = UCataclysmEmpireMapLayout::EmpireTreeButtonSize(1.0f);
	TestEqual(TEXT("at a scale of one it is two cities wide"), SizeAtOne.X, 344.0, 0.01);
	TestEqual(TEXT("and one tall"), SizeAtOne.Y, 48.0, 0.01);
	TestEqual(TEXT("its centre is a margin and half its width from the right"), AtOne.X, 1600.0 - 196.0, 0.01);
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

	// TWO RECTANGLES PLACED BY THEIR CENTRES MISS EACH OTHER when they are clear on either axis by half of both.
	auto Clear = [](const FVector2D& AtA, const FVector2D& SizeA, const FVector2D& AtB, const FVector2D& SizeB)
	{
		const FVector2D Gap = (AtA - AtB).GetAbs();
		return Gap.X >= (SizeA.X + SizeB.X) * 0.5 - 0.01 || Gap.Y >= (SizeA.Y + SizeB.Y) * 0.5 - 0.01;
	};

	int32 Checked = 0;
	for (const FVector2D& Panel : Panels)
	{
		const float Scale = UCataclysmEmpireMapLayout::ScaleToFit(Panel);
		const FVector2D Box = UCataclysmEmpireMapLayout::CitySize(Scale);
		const FVector2D Button = UCataclysmEmpireMapLayout::EmpireTreeButtonSize(Scale);
		const FVector2D At = UCataclysmEmpireMapLayout::EmpireTreeButtonPosition(Scale, Panel);

		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the button is inside the panel"), Panel.X, Panel.Y),
				 At.X - Button.X * 0.5 >= -0.01 && At.Y - Button.Y * 0.5 >= -0.01
					 && At.X + Button.X * 0.5 <= Panel.X + 0.01 && At.Y + Button.Y * 0.5 <= Panel.Y + 0.01);

		for (const FCataclysmCity& City : Map->Cities)
		{
			TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel the button covers no part of %s"), Panel.X, Panel.Y,
									 *City.Name),
					 Clear(UCataclysmEmpireMapLayout::PositionFor(City.R, City.C, Scale, Panel), Box, At, Button));
			++Checked;
		}

		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel it covers no part of the boss marker"), Panel.X, Panel.Y),
				 Clear(UCataclysmEmpireMapLayout::CataclysmDungeonMarkerPosition(Scale),
					   UCataclysmEmpireMapLayout::CataclysmDungeonMarkerSize(Scale), At, Button));
		TestTrue(FString::Printf(TEXT("on a %.0f by %.0f panel nor of the Walk box"), Panel.X, Panel.Y),
				 Clear(UCataclysmEmpireMapLayout::CataclysmDungeonWalkPosition(Scale),
					   UCataclysmEmpireMapLayout::CataclysmDungeonWalkSize(Scale), At, Button));
	}
	AddInfo(FString::Printf(TEXT("TREE BUTTON: %d city placements checked against the button"), Checked));
	TestEqual(TEXT("twenty-five cities on each of four panels"), Checked, 100);

	// ---- the label fits ---------------------------------------------------
	//
	// THE BOSS MARKER'S ARITHMETIC: the designed 16 points of `WBP_ChoiceButton`'s text block, the button's padding
	// allowed for as 16 pixels, at full size.
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; where the empire tree's button sits is still checked, "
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

	const FString Words = UCataclysmEmpireMapLayout::EmpireTreeButtonText();
	const float Needed = static_cast<float>(Measure->Measure(Words, Font).X) + PaddingAllowancePx;
	AddInfo(FString::Printf(TEXT("TREE BUTTON: \"%s\" needs %.0f pixels of %.0f"), *Words, Needed,
							UCataclysmEmpireMapLayout::EmpireTreeButtonWidthPx));
	TestTrue(FString::Printf(TEXT("at full size, \"%s\" needs %.0f pixels and the button is %.0f wide"), *Words, Needed,
							 UCataclysmEmpireMapLayout::EmpireTreeButtonWidthPx),
			 Needed <= UCataclysmEmpireMapLayout::EmpireTreeButtonWidthPx);
	return true;
}

/**
 * A press of the map's "Empire upgrade tree" button asks for the tree screen -- counted, because a headless test has no
 * player controller to open it -- and is no city's press: the last city clicked is unchanged. A city's press asks for
 * no tree. The button's words are "Empire upgrade tree". Prints "TREE BUTTON PRESS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenMapButtonPressTest,
	"Cataclysm.EmpireTreeScreen.TheMapButtonAsksForTheTreeAndIsNoCity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenMapButtonPressTest::RunTest(const FString&)
{
	TestEqual(TEXT("the button's words"), UCataclysmEmpireMapLayout::EmpireTreeButtonText(),
			  FString(TEXT("Empire upgrade tree")));

	UCataclysmEmpireMapWidget* Screen = NewObject<UCataclysmEmpireMapWidget>();
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	if (!TestNotNull(TEXT("set-up: the map screen was created"), Screen)
		|| !TestNotNull(TEXT("set-up: and a run"), Run))
	{
		return false;
	}
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten2; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(3);
	Screen->SetRunForTests(Run);

	const int32 Before = Screen->EmpireTreeRequestCount();
	Screen->ClickEmpireTreeForTests();
	const int32 AfterTheButton = Screen->EmpireTreeRequestCount();
	const int32 CityAfterTheButton = Screen->LastClickedCityId();
	Screen->ClickCityForTests(0);
	const int32 AfterACity = Screen->EmpireTreeRequestCount();

	AddInfo(FString::Printf(TEXT("TREE BUTTON PRESS: requests %d, then %d after the button (city %d), %d after city 0 "
								 "(city %d)"),
							Before, AfterTheButton, CityAfterTheButton, AfterACity, Screen->LastClickedCityId()));
	TestEqual(TEXT("no request before the button is pressed"), Before, 0);
	TestEqual(TEXT("one when it is"), AfterTheButton, 1);
	TestEqual(TEXT("and no city was clicked"), CityAfterTheButton, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("CONTROL: a city's press asks for no tree"), AfterACity, 1);
	TestEqual(TEXT("and is that city's"), Screen->LastClickedCityId(), 0);
	return true;
}

/**
 * A NODE THAT LOWERS A DUNGEON'S FLOORS SAYS A COW LEVEL KEEPS ITS OWN, where the player would buy it: Tactical Entry
 * and Collapsed Passages. The owner, 2026-12-27: "Cow levels aren't supposed to let you reduce the number
 * of floors". CONTROL: Deep Boring, which adds floors, says nothing of it, nor does Hunting Grounds, which stands where
 * Charted Shortcuts took floors until 2026-12-30 and takes none.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeCowLevelNoteTest,
	"Cataclysm.EmpireTreeScreen.ANodeThatLowersFloorsSaysACowLevelKeepsItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeCowLevelNoteTest::RunTest(const FString& Parameters)
{
	const UDataTable* Effects = UCataclysmEmpireTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the effect table"), Effects))
	{
		return false;
	}
	const FString Says = TEXT(" A Cow Level keeps its floors.");
	for (const TCHAR* Node : { TEXT("keystone_0000002d"), TEXT("basic_expl_t4f") })
	{
		TestEqual(FString::Printf(TEXT("%s says so"), Node), UCataclysmEmpireTreeLayout::CowLevelNote(Effects, FName(Node)), Says);
	}
	TestEqual(TEXT("CONTROL: Deep Boring says nothing of it"),
			  UCataclysmEmpireTreeLayout::CowLevelNote(Effects, FName(TEXT("basic_0000002g"))), FString());
	TestEqual(TEXT("CONTROL: nor does Hunting Grounds, which takes no floor"),
			  UCataclysmEmpireTreeLayout::CowLevelNote(Effects, FName(TEXT("basic_expl_t3h"))), FString());
	TestEqual(TEXT("CONTROL: nor does no node"), UCataclysmEmpireTreeLayout::CowLevelNote(Effects, NAME_None), FString());
	return true;
}

/**
 * WHITE WORDS STAND ON DARK BUTTONS on the empire tree, the class trees and the skills page, and on the character sheet, the
 * loot filter, the city screen, the two screens that make a character, the empire map, the character select screen and the
 * panel of choices, all the real screens, the last two with their lists filled again once they are drawn: the
 * engine's light gray button left "1 Auto-Seller" hard to read in the packaged game, 2026-12-30. With no character the class
 * trees' list is empty, so only its Respec is asked here; `test_the_crafting_screen_takes_its_colours_from_the_mocks.py`
 * reads that its list is dressed too. CONTROL: a choice button never told so is light.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmScreenButtonsAreDarkTest,
	"Cataclysm.EmpireTreeScreen.TheButtonsOfTheTreesAndTheSkillsPageAreDark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmScreenButtonsAreDarkTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto Brightness = [](const FSlateBrush& Brush) { return Brush.TintColor.GetSpecifiedColor().GetLuminance(); };
	const auto Check = [&](const FString& Which, UButton* Button)
	{
		if (!TestNotNull(*FString::Printf(TEXT("set-up: %s"), *Which), Button))
		{
			return;
		}
		const FButtonStyle& Style = Button->GetStyle();
		TestTrue(*FString::Printf(TEXT("**%s is dark**"), *Which),
				 Brightness(Style.Normal) < 0.05f && Brightness(Style.Disabled) < 0.05f);
		TestTrue(*FString::Printf(TEXT("**%s is lighter under the cursor, and still dark**"), *Which),
				 Brightness(Style.Hovered) > Brightness(Style.Normal) && Brightness(Style.Hovered) < 0.1f);
	};
	struct FScreen
	{
		const TCHAR* Path;
		TArray<const TCHAR*> Buttons;
		TArray<const TCHAR*> Lists;
	};
	const TArray<FScreen> Screens = {
		{TEXT("/Game/Interface/WBP_EmpireTree.WBP_EmpireTree_C"), {TEXT("RespecButton"), TEXT("CloseButton")}, {TEXT("BranchBox")}},
		{TEXT("/Game/Interface/WBP_PassiveTree.WBP_PassiveTree_C"), {TEXT("RespecButton")}, {}},
		{TEXT("/Game/Interface/WBP_SkillAssignment.WBP_SkillAssignment_C"), {TEXT("ClearButton")}, {TEXT("SlotBox")}},
		{TEXT("/Game/Interface/WBP_CharacterSheet.WBP_CharacterSheet_C"), {TEXT("RespecButton")}, {TEXT("AttributeBox")}},
		{TEXT("/Game/Interface/WBP_LootFilter.WBP_LootFilter_C"), {}, {TEXT("FilterBox"), TEXT("RuleBox")}},
		{TEXT("/Game/Interface/WBP_CityScreen.WBP_CityScreen_C"), {}, {TEXT("OfferBox")}},
		{TEXT("/Game/Interface/WBP_CharacterCreation.WBP_CharacterCreation_C"), {TEXT("ConfirmButton")}, {TEXT("WeaponTypeBox")}},
		{TEXT("/Game/Interface/WBP_NewCharacter.WBP_NewCharacter_C"), {TEXT("ConfirmButton"), TEXT("BackButton")},
		 {TEXT("WeaponTypeBox"), TEXT("LethalityBox"), TEXT("PopulationBox")}},
		{TEXT("/Game/Interface/WBP_EmpireMap.WBP_EmpireMap_C"), {}, {TEXT("MapCanvas")}},
		{TEXT("/Game/Interface/WBP_CharacterSelect.WBP_CharacterSelect_C"),
		 {TEXT("NewButton"), TEXT("DeleteButton"), TEXT("ConfirmDeleteButton"), TEXT("CancelButton")}, {TEXT("CharacterList")}},
		{TEXT("/Game/Interface/WBP_ChoicePanel.WBP_ChoicePanel_C"), {}, {TEXT("ChoiceBox")}}};
	// THE CITY SCREEN AND THE MAP DRAW NOTHING WITHOUT A RUN.
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
	UCataclysmEmpireRun* const Run = NewObject<UCataclysmEmpireRun>();
	Run->Begin(3);
	for (const FScreen& Each : Screens)
	{
		UClass* const ScreenClass = LoadClass<UUserWidget>(nullptr, Each.Path);
		UUserWidget* const Screen = ScreenClass ? CreateWidget<UUserWidget>(World, ScreenClass) : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("set-up: %s is made"), Each.Path), Screen))
		{
			continue;
		}
		if (UCataclysmEmpireMapWidget* const Map = Cast<UCataclysmEmpireMapWidget>(Screen))
		{
			Map->SetRunForTests(Run);
		}
		if (UCataclysmCityScreenWidget* const City = Cast<UCataclysmCityScreenWidget>(Screen))
		{
			City->SetRunForTests(Run);
			City->SetCity(0);
		}
		const TSharedRef<SWidget> Drawn = Screen->TakeWidget();
		// THESE TWO ARE FILLED AGAIN WHILE THEY STAND: the rows are the test's own, one that can be taken and one that cannot.
		if (UCataclysmCharacterSelectWidget* const Select = Cast<UCataclysmCharacterSelectWidget>(Screen))
		{
			FCataclysmCharacterSummary Readable;
			Readable.bReadable = true;
			Readable.Name = TEXT("Vesper");
			Select->SetRowsForTests({Readable, FCataclysmCharacterSummary()});
			Select->SetDeleteMode(false);
		}
		if (UCataclysmChoicePanelWidget* const Panel = Cast<UCataclysmChoicePanelWidget>(Screen))
		{
			FCataclysmFloorObjectChoice Open;
			Open.Key = TEXT("Open");
			Open.Label = TEXT("Open it");
			FCataclysmFloorObjectChoice Barred = Open;
			Barred.Key = TEXT("Barred");
			Barred.bAvailable = false;
			Panel->SetQuestion(TEXT("A chest"), TEXT("Open it?"), {Open, Barred}, TEXT("Leave"), [](FName) {});
		}
		for (const TCHAR* const Name : Each.Buttons)
		{
			Check(FString::Printf(TEXT("%s's %s"), Each.Path, Name), Cast<UButton>(Screen->WidgetTree->FindWidget(Name)));
		}
		for (const TCHAR* const Name : Each.Lists)
		{
			const UPanelWidget* const List = Cast<UPanelWidget>(Screen->WidgetTree->FindWidget(Name));
			int32 Found = 0;
			bool bChosenTold = true;
			// A CHARACTER'S ROW IS A LINE OF ITS OWN: the character's button and "Change look" beside it, both asked.
			TArray<UWidget*> Held;
			for (int32 Index = 0; List && Index < List->GetChildrenCount(); ++Index)
			{
				if (const UHorizontalBox* const Line = Cast<UHorizontalBox>(List->GetChildAt(Index)))
				{
					Held.Append(Line->GetAllChildren());
				}
				else
				{
					Held.Add(List->GetChildAt(Index));
				}
			}
			for (UWidget* const OfTheList : Held)
			{
				if (UCataclysmChoiceButton* const Choice = Cast<UCataclysmChoiceButton>(OfTheList))
				{
					++Found;
					Check(FString::Printf(TEXT("%s's '%s'"), Name, *Choice->GetLabel().ToString()),
						  Cast<UButton>(Choice->WidgetTree->FindWidget(TEXT("ChoiceButton"))));
					// A CHOSEN ONE STAYS APART: its words are another colour than those of one that is not.
					const auto Ink = [Choice](bool bChosen)
					{
						Choice->SetChoice(Choice->GetChoiceValue(), Choice->GetLabel(), bChosen, /*bInAvailable=*/true);
						const UTextBlock* const Words = Cast<UTextBlock>(Choice->WidgetTree->FindWidget(TEXT("ChoiceLabel")));
						return Words ? Words->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
					};
					bChosenTold &= Choice->IsDimmed() || !Ink(true).Equals(Ink(false), 0.2f);
				}
			}
			TestTrue(*FString::Printf(TEXT("set-up: %s holds buttons (%d)"), Name, Found), Found > 0);
			if (FCString::Strcmp(Name, TEXT("CharacterList")) == 0)
			{
				TestEqual(TEXT("the list's two characters: each its button, and \"Change look\" beside the one that can be read"), Found, 3);
			}
			TestTrue(*FString::Printf(TEXT("**%s's chosen option has words of another colour**"), Name), bChosenTold);
		}
	}
	UClass* const PlainClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C"));
	UUserWidget* const Plain = PlainClass ? CreateWidget<UUserWidget>(World, PlainClass) : nullptr;
	const UButton* const Untold = Plain ? Cast<UButton>(Plain->WidgetTree->FindWidget(TEXT("ChoiceButton"))) : nullptr;
	TestTrue(TEXT("CONTROL: a choice button never told so is light"), Untold && Brightness(Untold->GetStyle().Normal) > 0.2f);
	return true;
}

// ---------------------------------------------------------------------------
// The circles and the free respec: the owner's yes of 2026-12-30
// ---------------------------------------------------------------------------

/**
 * A NODE WHOSE CIRCLE THE RUN'S TIER HAS NOT OPENED IS DRAWN DIM AND SAYS SO, where the player reads it before a point is
 * spent: on its tool tip and in the line under the branch, "Works from tier 2. This run is in tier 1." It is not dimmed
 * as a node that cannot be bought is, because it can be. The whole tree's line says how many points were spent and how
 * many work now, and a branch's line does while some of its points sleep. A run of tier 2 wakes the second circle. Without a run the tree is read as in tier 1. CONTROL: a node of
 * the first circle is drawn in full and says nothing of it. Prints "SLEEPING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenSleepingTest,
	"Cataclysm.EmpireTreeScreen.ASleepingNodeIsDrawnDimAndSaysFromWhichTierItWorks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenSleepingTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	const FName ImperialRoads(TEXT("basic_arch_t3d")); // Architect, the third circle.
	const FString SleepsAtOne = TEXT("Works from tier 2. This run is in tier 1.");

	// A RUN BEGUN AS THE GAME BEGINS ONE, at tier 1: it opens with its tier.
	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and a run"), Run)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen)
		|| !TestEqual(TEXT("set-up: the run the game began has tier 1 open"),
					  UCataclysmGameInstance::OpenTierFor(Scene.World), 1))
	{
		return false;
	}
	Account->EmpireUpgradePoints = 2.0;
	Account->EmpireTree.Add(StructuralIntegrity, 10); // The first circle.
	Account->EmpireTree.Add(FortifiedGates, 6);		 // The first circle; it opens Masonry Techniques.
	Account->EmpireTree.Add(MasonryTechniques, 5);	 // The second circle: asleep in tier 1.
	Screen->ShowBranch(UCataclysmEmpireTreeLayout::WholeTreeView);

	const auto Mark = [&](FName Node)
	{
		UCataclysmChoiceButton* Button = NewObject<UCataclysmChoiceButton>();
		Screen->DescribeNodeButtonForTests(*Button, Node);
		return Button;
	};

	// TIER 1.
	UCataclysmChoiceButton* Asleep = Mark(MasonryTechniques);
	UCataclysmChoiceButton* Awake = Mark(FortifiedGates);
	const FString WholeAtOne = Screen->BranchText().ToString();
	Screen->HoverNodeForTests(MasonryTechniques);
	const FString ReadBeforeBuying = Screen->DescriptionText().ToString();
	Screen->HoverNodeForTests(FortifiedGates);
	const FString ReadOfAnAwakeNode = Screen->DescriptionText().ToString();

	AddInfo(FString::Printf(TEXT("SLEEPING: \"%s\"; Masonry Techniques' mark at %.2f, tip \"%s\", detail \"%s\"; Fortified "
								 "Gates' mark at %.2f, tip \"%s\""),
							*WholeAtOne, Asleep->GetMarkColour().A, *Asleep->GetToolTipText().ToString(), *ReadBeforeBuying,
							Awake->GetMarkColour().A, *Awake->GetToolTipText().ToString()));
	TestEqual(TEXT("**a sleeping node's mark is drawn dim**"), Asleep->GetMarkColour().A,
			  UCataclysmEmpireTreeLayout::SleepingMarkOpacity, 0.001f);
	TestEqual(TEXT("**its tool tip says from which tier it works**"), Asleep->GetToolTipText().ToString(), SleepsAtOne);
	TestFalse(TEXT("it is not dimmed as a node that cannot be bought is: it can be"), Asleep->IsDimmed());
	TestTrue(TEXT("**the line under the branch says so too, read by hovering**"),
			 ReadBeforeBuying.EndsWith(TEXT(" ") + SleepsAtOne));
	TestTrue(TEXT("after the node's own line"),
			 ReadBeforeBuying.StartsWith(TEXT("Masonry Techniques (Architect, 5 of 15): ")));
	TestEqual(TEXT("**and nothing was spent to read it**"), Account->EmpireTree.PointsIn(MasonryTechniques), 5);
	TestTrue(TEXT("nor from the bank"), Account->EmpireUpgradePoints == 2.0);
	TestEqual(TEXT("CONTROL: a node of the first circle is drawn in full"), Awake->GetMarkColour().A, 1.0f, 0.001f);
	TestTrue(TEXT("CONTROL: with no tool tip"), Awake->GetToolTipText().IsEmpty());
	TestFalse(TEXT("CONTROL: and its line says nothing of a tier"), ReadOfAnAwakeNode.Contains(TEXT("Works from tier")));
	TestEqual(TEXT("**the whole tree's line says how many points work now**"), WholeAtOne,
			  FString(TEXT("The whole tree: 21 points spent, 16 work now")));
	Screen->ShowBranch(TEXT("Architect"));
	TestEqual(TEXT("**and a branch's own line says how many of its points do**"), Screen->BranchText().ToString(),
			  FString(TEXT("Architect: 21 points spent here, 16 work now; 21 in the whole tree")));

	// TIER 2: the second circle wakes, the third still sleeps.
	Run->DifficultyTier = 2;
	TestEqual(TEXT("in tier 2 all of the branch's points work, and its line says no more than it did"),
			  Screen->BranchText().ToString(), FString(TEXT("Architect: 21 points spent here, 21 in the whole tree")));
	Screen->ShowBranch(UCataclysmEmpireTreeLayout::WholeTreeView);
	UCataclysmChoiceButton* Woken = Mark(MasonryTechniques);
	TestEqual(TEXT("in tier 2 the second circle's mark is drawn in full"), Woken->GetMarkColour().A, 1.0f, 0.001f);
	TestTrue(TEXT("with no tool tip"), Woken->GetToolTipText().IsEmpty());
	TestEqual(TEXT("and every point works"), Screen->BranchText().ToString(),
			  FString(TEXT("The whole tree: 21 points spent, 21 work now")));
	Screen->HoverNodeForTests(ImperialRoads);
	TestTrue(TEXT("a node of the third circle names the run's tier"),
			 Screen->DescriptionText().ToString().Contains(TEXT(" Works from tier 3. This run is in tier 2.")));

	// WITHOUT A RUN: as tier 1.
	Scene.Instance->EmpireRun = nullptr;
	TestEqual(TEXT("without a run the second circle sleeps, as in tier 1"),
			  Mark(MasonryTechniques)->GetToolTipText().ToString(), SleepsAtOne);
	TestEqual(TEXT("and the whole tree's line counts as tier 1 does"), Screen->BranchText().ToString(),
			  FString(TEXT("The whole tree: 21 points spent, 16 work now")));
	return true;
}

/**
 * THE ONE FREE RESPEC. A new account has none, and its button says the days. An account that has one, as every account
 * saved before 2026-12-30 loads with, reads "Respec: free", and "Press again to respec: free" after the first press; the
 * second press returns the points, passes no day and uses it, and the button says the days again. Prints "FREE RESPEC".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmpireTreeScreenFreeRespecTest,
	"Cataclysm.EmpireTreeScreen.TheFreeRespecSaysFreeAndPassesNoDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmpireTreeScreenFreeRespecTest::RunTest(const FString&)
{
	using namespace CataclysmEmpireTreeScreenTest;

	TestEqual(TEXT("the free respec's button"), UCataclysmEmpireTreeLayout::FreeRespecLabel(false),
			  FString(TEXT("Respec: free")));
	TestEqual(TEXT("and after its first press"), UCataclysmEmpireTreeLayout::FreeRespecLabel(true),
			  FString(TEXT("Press again to respec: free")));

	FTreeScreenScene Scene = MakeScene(/*bSoloSelfFound*/ false, /*bWithARun*/ true);
	ON_SCOPE_EXIT
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	UCataclysmAccountSave* Account = Scene.Account();
	UCataclysmEmpireRun* Run = Scene.Run();
	UCataclysmEmpireTreeWidget* Screen = MakeScreen(Scene);
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable())
		|| !TestNotNull(TEXT("set-up: with its account record"), Account)
		|| !TestNotNull(TEXT("set-up: and a run"), Run)
		|| !TestNotNull(TEXT("set-up: and the screen"), Screen))
	{
		return false;
	}
	const FString Paid = TEXT("Respec: 5 days of the run");

	TestEqual(TEXT("**a new account has no free respec**"), Account->FreeEmpireTreeRespecs, 0);
	TestEqual(TEXT("CONTROL: so its button says the days"), Screen->RespecText().ToString(), Paid);

	// ONE FREE RESPEC, as an account saved before 2026-12-30 loads with.
	Account->FreeEmpireTreeRespecs = 1;
	Account->EmpireTree.Add(StructuralIntegrity, 2);
	Account->EmpireUpgradePoints = 1.0;
	const int32 DayBefore = Run->Day();
	const FString Before = Screen->RespecText().ToString();
	const bool bFirst = Screen->PressRespec();
	const bool bAwaiting = Screen->IsAwaitingTheSecondRespecPress();
	const FString Asking = Screen->RespecText().ToString();
	const bool bSecond = Screen->PressRespec();
	const FString After = Screen->RespecText().ToString();

	AddInfo(FString::Printf(TEXT("FREE RESPEC: \"%s\"; a first press %s, \"%s\"; a second %s, day %d to %d, %d point(s) "
								 "and %g banked, %d free left; then \"%s\", \"%s\""),
							*Before, bFirst ? TEXT("done") : TEXT("asked"), *Asking,
							bSecond ? TEXT("done") : TEXT("refused"), DayBefore, Run->Day(), Account->EmpireTree.Total(),
							Account->EmpireUpgradePoints, Account->FreeEmpireTreeRespecs, *After,
							*Screen->RefusalText().ToString()));
	TestEqual(TEXT("**the button says it is free**"), Before, FString(TEXT("Respec: free")));
	TestFalse(TEXT("a first press respecs nothing"), bFirst);
	TestTrue(TEXT("and asks for a second"), bAwaiting);
	TestEqual(TEXT("**in the free one's words**"), Asking, FString(TEXT("Press again to respec: free")));
	TestTrue(TEXT("the second press respecs"), bSecond);
	TestEqual(TEXT("the tree holds nothing"), Account->EmpireTree.Total(), 0);
	TestTrue(TEXT("the points are back in the bank, 1 to 3"), Account->EmpireUpgradePoints == 3.0);
	TestEqual(TEXT("**no day passed**"), Run->Day(), DayBefore);
	TestEqual(TEXT("**the free one is used**"), Account->FreeEmpireTreeRespecs, 0);
	TestEqual(TEXT("and the button says the days again"), After, Paid);
	TestTrue(TEXT("with nothing said of days in the capital, since none passed"), Screen->RefusalText().IsEmpty());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
