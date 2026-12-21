// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * THE PROGRESSIVE FORGE, JEWELER AND ENCHANTER (the owner, 2026-12-18: "Forge views approved, include Jeweler and
 * Enchanter, before checkboxes"; `7_forge_item.png`, `8_forge_affix.png`, `9_jeweler_socket.png`). The Forge tab opens on
 * the actions that act on the whole piece; pressing an affix on the card shows only that affix's reroll, perfect, raise
 * and shift under a heading with Back. The Jeweler does the same for a socket. The Enchanter's "Infuse <type>" rows are
 * one "Add a damage type you choose..." row that opens a list of the types, as the add-an-affix list does. Screens are
 * made with `NewObject`, so these read what the screen computes, not its bound widgets.
 */
namespace CataclysmForgeProgressiveTest
{
	struct FProgressiveScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
	};

	FCataclysmRolledAffix ProgressiveAffix(const TCHAR* Row, int32 Tier, float Roll)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = FName(Row);
		Out.Tier = Tier;
		Out.Roll = Roll;
		return Out;
	}

	/** A Head_Helm at +3, residue 40: flat evasion at tier 2 and flat armor at tier 4, both rolled half way. */
	FCataclysmItem ProgressiveHelm()
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Residue = 40.0f;
		Item.Affixes = {ProgressiveAffix(TEXT("Stat_Flat_evasion"), 2, 0.5f), ProgressiveAffix(TEXT("Stat_Flat_armor"), 4, 0.5f)};
		return Item;
	}

	/** A sword carrying War and Death, as `CataclysmForgeDamageTypesTests.cpp`'s. */
	FCataclysmItem ProgressiveSword()
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Weapon_Sword"));
		Item.GearLevel = 3;
		Item.Residue = 40.0f;
		Item.DamageTypes = {FName(TEXT("War")), FName(TEXT("Death"))};
		return Item;
	}

	/** A world with this project's game instance, a possessed player with a million gold of its own, and a run. */
	FProgressiveScene MakeProgressiveScene()
	{
		FProgressiveScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so every craft can pay (#2830) and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Progressive"), Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 1218, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	UCataclysmForgeWidget* MakeProgressiveScreen(const FProgressiveScene& Scene)
	{
		UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->RefreshDisplay();
		}
		return Screen;
	}

	/** The action rows shown now, by button name: neither a heading nor a greyed line. */
	TArray<FName> ProgressiveActionNames(const UCataclysmForgeWidget& Screen)
	{
		TArray<FName> Out;
		for (const FCataclysmCraftRow& Row : Screen.RowsShown())
		{
			if (!Row.bHeading && Row.bAvailable)
			{
				Out.Add(Row.ButtonName);
			}
		}
		return Out;
	}

	/** Names sorted and joined, so two sets compare as one string a failure prints whole. */
	FString ProgressiveJoin(const TArray<FName>& Names)
	{
		TArray<FString> Words;
		for (const FName& Name : Names)
		{
			Words.Add(Name.ToString());
		}
		Words.Sort();
		return FString::Join(Words, TEXT(" | "));
	}

	/** Whether any row shown is pressed by a button whose name starts with `Prefix`. */
	bool ProgressiveAnyRowStartsWith(const UCataclysmForgeWidget& Screen, const TCHAR* Prefix)
	{
		return Screen.RowsShown().ContainsByPredicate(
			[Prefix](const FCataclysmCraftRow& Row) { return Row.ButtonName.ToString().StartsWith(Prefix); });
	}

	/** Whether any row shown reads `Words`. */
	bool ProgressiveAnyRowReads(const UCataclysmForgeWidget& Screen, const FString& Words)
	{
		return Screen.RowsShown().ContainsByPredicate([&Words](const FCataclysmCraftRow& Row) { return Row.Label == Words; });
	}
}

/**
 * THE FORGE TAB'S OPENING VIEW (`7_forge_item.png`): the upgrade, the add row, the residue tools and the hint, and NO
 * affix's reroll, perfect, raise or shift, though the screen still offers them. Its head reads "The whole piece" with no
 * Back, and each of the helm's affixes on the card can be pressed. From plain data, a card line's button: an affix on the
 * Forge tab, a socket on the Jeweler tab, nothing on the others. Prints "OPENING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveOpeningTest,
	"Cataclysm.ForgeProgressive.TheForgeOpeningViewListsNoAffixsOwnRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveOpeningTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FCataclysmCraftLine AffixLine;
	AffixLine.AffixIndex = 2;
	FCataclysmCraftLine SocketLine;
	SocketLine.SocketIndex = 1;
	TestEqual(TEXT("an affix line on the Forge tab"), UCataclysmForgeLayout::CardButtonNameFor(AffixLine, ECataclysmCraftTab::Forge),
			  FName(TEXT("CardAffix_2")));
	TestTrue(TEXT("but not on the Jeweler tab"),
			 UCataclysmForgeLayout::CardButtonNameFor(AffixLine, ECataclysmCraftTab::Jeweler).IsNone());
	TestEqual(TEXT("a socket line on the Jeweler tab"),
			  UCataclysmForgeLayout::CardButtonNameFor(SocketLine, ECataclysmCraftTab::Jeweler), FName(TEXT("CardSocket_1")));
	TestTrue(TEXT("but not on the Enchanter tab"),
			 UCataclysmForgeLayout::CardButtonNameFor(SocketLine, ECataclysmCraftTab::Enchanter).IsNone());
	TestTrue(TEXT("and a plain line on none"),
			 UCataclysmForgeLayout::CardButtonNameFor(FCataclysmCraftLine(), ECataclysmCraftTab::Forge).IsNone());
	int32 Back = INDEX_NONE;
	TestTrue(TEXT("a card button reads back to its affix"),
			 UCataclysmForgeLayout::CardAffixForButton(FName(TEXT("CardAffix_3")), Back) && Back == 3);
	TestFalse(TEXT("and a socket's is no affix's"), UCataclysmForgeLayout::CardAffixForButton(FName(TEXT("CardSocket_3")), Back));
	TestFalse(TEXT("nor is a malformed one"), UCataclysmForgeLayout::CardAffixForButton(FName(TEXT("CardAffix_x")), Back));

	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(ProgressiveHelm());
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	const TArray<FName> Shown = ProgressiveActionNames(*Screen);
	AddInfo(FString::Printf(TEXT("OPENING: %s; title '%s'; card note '%s'"), *ProgressiveJoin(Shown), *Screen->ViewTitleText(),
							*Screen->CardNoteText()));
	TestTrue(TEXT("CONTROL: the screen still offers the affixes' crafts"), Screen->AffixActionsShown().Num() >= 4);
	for (const FCataclysmForgeAffixAction& Action : Screen->AffixActionsShown())
	{
		TestFalse(FString::Printf(TEXT("**%s is not on the opening view**"), *Action.ButtonName.ToString()),
				  Shown.Contains(Action.ButtonName));
	}
	for (const FCataclysmForgeAffixChangeAction& Action : Screen->AffixChangeActionsShown())
	{
		TestEqual(FString::Printf(TEXT("%s is on the opening view only if it is the add row"), *Action.ButtonName.ToString()),
				  Shown.Contains(Action.ButtonName), !Action.bShift);
	}
	TestTrue(TEXT("the upgrade is"), Shown.Contains(UCataclysmForgeLayout::UpgradeButtonName()));
	TestTrue(TEXT("the add row is"), Shown.Contains(UCataclysmForgeLayout::AddAffixButtonName()));
	TestTrue(TEXT("the cleanse is"), Shown.Contains(UCataclysmForgeLayout::CleanseButtonName()));
	TestTrue(TEXT("and the hint"), ProgressiveAnyRowReads(*Screen, UCataclysmForgeLayout::SelectAffixHint()));
	TestEqual(TEXT("the head reads The whole piece"), Screen->ViewTitleText(), UCataclysmForgeLayout::WholePieceTitle());
	TestFalse(TEXT("with no Back"), Screen->IsViewBackOffered());
	TestEqual(TEXT("nothing is selected"), Screen->SelectedAffixForTests(), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("the card says an affix can be selected"), Screen->CardNoteText(), UCataclysmForgeLayout::SelectAffixCardNote());
	TestEqual(TEXT("each affix on the card has its place"),
			  Screen->Card().Lines.FilterByPredicate([](const FCataclysmCraftLine& Line) { return Line.AffixIndex != INDEX_NONE; }).Num(),
			  2);
	return true;
}

/**
 * SELECTING AN AFFIX (`8_forge_affix.png`): exactly that affix's reroll, perfect, raise and shift, in the mock's words;
 * its card words as the head's title, "Tier 4 of 7, roll 50%. Not learned." under it, and Back. Back returns to the
 * opening view, and so does pressing the selected affix again; pressing another switches to it. From plain data, the
 * facts line for a learned tier and an Exalted piece. Prints "AFFIX VIEW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveAffixViewTest,
	"Cataclysm.ForgeProgressive.SelectingAnAffixShowsExactlyItsRowsAndBackOrReselectionReturns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveAffixViewTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	const FCataclysmRolledAffix Rolled = ProgressiveAffix(TEXT("Stat_Flat_armor"), 3, 0.5f);
	TestEqual(TEXT("the facts, learned"), UCataclysmForgeLayout::AffixViewNote(Rolled, false, 6),
			  FString(TEXT("Tier 3 of 7, roll 50%. Learned up to tier 6.")));
	TestEqual(TEXT("an Exalted piece's"), UCataclysmForgeLayout::AffixViewNote(Rolled, true, 0),
			  FString(TEXT("Tier 3 of 7, Exalted. Not learned.")));
	TestEqual(TEXT("the raise's words"),
			  UCataclysmForgeLayout::AffixViewRowLabel(ECataclysmForgeAffixCraft::UpgradeTier, Rolled, false),
			  FString(TEXT("Raise tier, 3 to 4 (roll stays 50%)")));
	TestEqual(TEXT("the perfecting's"),
			  UCataclysmForgeLayout::AffixViewRowLabel(ECataclysmForgeAffixCraft::PerfectRoll, Rolled, false),
			  FString(TEXT("Perfect the roll (to the top of tier 3)")));

	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(ProgressiveHelm());
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(1));
	TestEqual(TEXT("affix 2 is selected"), Screen->SelectedAffixForTests(), 1);

	TArray<FName> Expected;
	for (const FCataclysmForgeAffixAction& Action : Screen->AffixActionsShown())
	{
		if (Action.Affix == 1)
		{
			Expected.Add(Action.ButtonName);
		}
	}
	for (const FCataclysmForgeAffixChangeAction& Action : Screen->AffixChangeActionsShown())
	{
		if (Action.bShift && Action.Affix == 1)
		{
			Expected.Add(Action.ButtonName);
		}
	}
	const TArray<FName> Shown = ProgressiveActionNames(*Screen);
	TArray<FString> Labels;
	for (const FCataclysmCraftRow& Row : Screen->RowsShown())
	{
		Labels.Add(Row.Label);
	}
	AddInfo(FString::Printf(TEXT("AFFIX VIEW: %s; title '%s'; note '%s'; rows: %s"), *ProgressiveJoin(Shown),
							*Screen->ViewTitleText(), *Screen->ViewNoteText(), *FString::Join(Labels, TEXT(" | "))));
	TestEqual(TEXT("set-up: affix 2 is offered a reroll, perfect, raise and shift"), Expected.Num(), 4);
	TestEqual(TEXT("**exactly affix 2's rows**"), ProgressiveJoin(Shown), ProgressiveJoin(Expected));
	TestEqual(TEXT("in the mock's words, the reroll first"), Labels.IsEmpty() ? FString() : Labels[0],
			  FString(TEXT("Reroll the value")));
	TestTrue(TEXT("and the shift"), Labels.Contains(UCataclysmForgeLayout::ShiftViewRowLabel()));
	const FCataclysmCraftLine* CardLine =
		Screen->Card().Lines.FindByPredicate([](const FCataclysmCraftLine& Line) { return Line.AffixIndex == 1; });
	TestTrue(TEXT("the title is the affix's words on the card"), CardLine != nullptr && Screen->ViewTitleText() == CardLine->Left);
	TestEqual(TEXT("the facts under it"), Screen->ViewNoteText(), FString(TEXT("Tier 4 of 7, roll 50%. Not learned.")));
	TestTrue(TEXT("and Back"), Screen->IsViewBackOffered());

	// BACK RETURNS TO THE OPENING VIEW.
	Screen->ClickActionForTests(UCataclysmForgeLayout::ViewBackButtonName());
	TestEqual(TEXT("**Back selects nothing**"), Screen->SelectedAffixForTests(), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and the head is the whole piece's"), Screen->ViewTitleText(), UCataclysmForgeLayout::WholePieceTitle());
	TestFalse(TEXT("with no reroll row"), ProgressiveActionNames(*Screen).Contains(FName(TEXT("RerollAffix_1"))));

	// PRESSING ANOTHER SWITCHES; PRESSING THE SELECTED ONE AGAIN RETURNS.
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(1));
	TestEqual(TEXT("another affix's press switches to it"), Screen->SelectedAffixForTests(), 1);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(1));
	TestEqual(TEXT("**the selected affix's press returns**"), Screen->SelectedAffixForTests(), static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("to the opening view"), ProgressiveActionNames(*Screen).Contains(UCataclysmForgeLayout::UpgradeButtonName()));
	return true;
}

/**
 * THE SELECTION BELONGS TO THE PIECE AND THE TAB: choosing another piece, or another tab, returns to the opening view,
 * and coming back to the tab does not restore it; pressing the chosen piece again keeps it. A socket selected on the
 * Jeweler is cleared the same way. Prints "CLEARED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveClearedTest,
	"Cataclysm.ForgeProgressive.ChangingPieceOrTabClearsTheSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveClearedTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Helm = ProgressiveHelm();
	Helm.Sockets.AddDefaulted_GetRef().Type = ECataclysmSocketType::Utility;
	const int32 HelmCell = Scene.Bag()->AddItem(Helm);
	const int32 OtherCell = Scene.Bag()->AddItem(ProgressiveHelm());
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const FName HelmButton = UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(HelmCell));
	Screen->ClickPieceForTests(HelmButton);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	TestEqual(TEXT("set-up: an affix is selected"), Screen->SelectedAffixForTests(), 0);

	// ANOTHER PIECE.
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(OtherCell)));
	const int32 AfterPiece = Screen->SelectedAffixForTests();
	TestEqual(TEXT("**another piece clears it**"), AfterPiece, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and shows the whole piece"), Screen->ViewTitleText(), UCataclysmForgeLayout::WholePieceTitle());

	// THE SAME PIECE PRESSED AGAIN KEEPS IT.
	Screen->ClickPieceForTests(HelmButton);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	Screen->ClickPieceForTests(HelmButton);
	TestEqual(TEXT("CONTROL: pressing the chosen piece again keeps the affix selected"), Screen->SelectedAffixForTests(), 0);

	// ANOTHER TAB, and back.
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	const int32 AfterTab = Screen->SelectedAffixForTests();
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	TestEqual(TEXT("**another tab clears it**"), AfterTab, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and coming back does not restore it"), Screen->SelectedAffixForTests(), static_cast<int32>(INDEX_NONE));

	// A SOCKET'S CARD BUTTON SELECTS NOTHING ON THE FORGE TAB; ON THE JEWELER IT DOES, and another tab clears it.
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(0));
	TestEqual(TEXT("a socket is not selected on the Forge tab"), Screen->SelectedSocketForTests(), static_cast<int32>(INDEX_NONE));
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(0));
	TestEqual(TEXT("set-up: the socket is selected on the Jeweler"), Screen->SelectedSocketForTests(), 0);
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	TestEqual(TEXT("**another tab clears a socket too**"), Screen->SelectedSocketForTests(), static_cast<int32>(INDEX_NONE));
	AddInfo(FString::Printf(TEXT("CLEARED: after a piece %d, after a tab %d"), AfterPiece, AfterTab));
	return true;
}

/**
 * A CRAFT FROM THE AFFIX VIEW: the reroll's first press waits on the confirm with its row on its ground and the foot
 * quoting it, the confirm does it, and the view stays on the same affix -- no craft removes an affix, so the selection
 * is kept by its place and the head's facts are read afresh. Prints "CRAFTED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveCraftTest,
	"Cataclysm.ForgeProgressive.ACraftFromTheAffixViewIsDoneAndTheViewStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveCraftTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(ProgressiveHelm());
	const FName Mote(UCataclysmForge::CorruptedMoteRow);
	Scene.Bag()->AddMaterial(Mote, 1);
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	const FName Reroll(TEXT("RerollAffix_0"));
	TestTrue(TEXT("set-up: the reroll is in the view"), ProgressiveActionNames(*Screen).Contains(Reroll));
	Screen->ClickActionForTests(Reroll);
	TestTrue(TEXT("the first press waits on the confirm"), Screen->IsConfirmWaiting());
	const FCataclysmCraftRow* Waiting =
		Screen->RowsShown().FindByPredicate([&Reroll](const FCataclysmCraftRow& Row) { return Row.ButtonName == Reroll; });
	TestTrue(TEXT("its row on its ground"), Waiting != nullptr && Waiting->bChosen);
	TestFalse(TEXT("the foot quotes it"), Screen->Preview().IsEmpty());
	TestEqual(TEXT("still on the affix"), Screen->SelectedAffixForTests(), 0);
	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("CRAFTED: '%s'; selected %d; note '%s'"), *Screen->MessageText(),
							Screen->SelectedAffixForTests(), *Screen->ViewNoteText()));
	TestTrue(TEXT("**the confirm rerolls it**"), Screen->MessageText().StartsWith(TEXT("Affix 1's roll is")));
	TestEqual(TEXT("using the mote"), Scene.Bag()->CountOfMaterial(Mote), 0);
	TestEqual(TEXT("**the view stays on the affix**"), Screen->SelectedAffixForTests(), 0);
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestTrue(TEXT("and its facts are the new roll's"),
			 After != nullptr && Screen->ViewNoteText() == UCataclysmForgeLayout::AffixViewNote(After->Affixes[0], false, 0));
	return true;
}

/**
 * THE JEWELER'S SOCKET VIEW (`9_jeweler_socket.png`): the opening view lists no socket's own rows; selecting the empty
 * Utility socket lists exactly its gems and its type changes, headed "Socket 2, Utility, empty"; the filled socket lists
 * its unsocket and says its type stays. Back returns. The mock's "Of Haste" is no gem of the game; Of Urgency is a
 * Utility gem. Prints "SOCKET VIEW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveSocketViewTest,
	"Cataclysm.ForgeProgressive.TheJewelerSocketViewListsOnlyThatSocketsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveSocketViewTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Helm = ProgressiveHelm();
	FCataclysmSocket& Filled = Helm.Sockets.AddDefaulted_GetRef();
	Filled.Type = ECataclysmSocketType::Defense;
	Filled.Gem = FName(TEXT("Gem_Of_Life"));
	Filled.GemRarity = ECataclysmRarity::Superb;
	Helm.Sockets.AddDefaulted_GetRef().Type = ECataclysmSocketType::Utility;
	TestEqual(TEXT("the empty socket's title, from plain data"), UCataclysmForgeLayout::SocketViewTitle(Helm, 1),
			  FString(TEXT("Socket 2, Utility, empty")));
	TestEqual(TEXT("the filled one's"), UCataclysmForgeLayout::SocketViewTitle(Helm, 0), FString(TEXT("Socket 1, Defense, filled")));
	const int32 Cell = Scene.Bag()->AddItem(Helm);
	Scene.Bag()->AddGems(FName(TEXT("Gem_Of_Urgency")), ECataclysmRarity::Superb, 1);
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	TestTrue(TEXT("CONTROL: the screen offers the sockets' crafts"),
			 !Screen->SocketActionsShown().IsEmpty() && !Screen->SocketWorkActionsShown().IsEmpty());
	TestFalse(TEXT("**the opening view lists no socket's gem**"), ProgressiveAnyRowStartsWith(*Screen, TEXT("Socket_")));
	TestFalse(TEXT("nor an unsocket"), ProgressiveAnyRowStartsWith(*Screen, TEXT("Unsocket_")));
	TestFalse(TEXT("nor a type change"), ProgressiveAnyRowStartsWith(*Screen, TEXT("ChangeSocket_")));
	TestTrue(TEXT("and says a socket can be selected"), ProgressiveAnyRowReads(*Screen, UCataclysmForgeLayout::SelectSocketHint()));

	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(1));
	TArray<FName> Expected;
	for (const FCataclysmForgeSocketAction& Action : Screen->SocketActionsShown())
	{
		if (Action.Socket == 1)
		{
			Expected.Add(Action.ButtonName);
		}
	}
	for (const FCataclysmForgeSocketWorkAction& Action : Screen->SocketWorkActionsShown())
	{
		if (!Action.bAdd && Action.Socket == 1)
		{
			Expected.Add(Action.ButtonName);
		}
	}
	const TArray<FName> Shown = ProgressiveActionNames(*Screen);
	AddInfo(FString::Printf(TEXT("SOCKET VIEW: %s; title '%s'"), *ProgressiveJoin(Shown), *Screen->ViewTitleText()));
	TestTrue(TEXT("set-up: socket 2 takes the gem and has a type to change to"),
			 Expected.ContainsByPredicate([](const FName& Name) { return Name.ToString().StartsWith(TEXT("Socket_1_")); })
				 && Expected.ContainsByPredicate([](const FName& Name) { return Name.ToString().StartsWith(TEXT("ChangeSocket_1_")); }));
	TestEqual(TEXT("**exactly socket 2's rows**"), ProgressiveJoin(Shown), ProgressiveJoin(Expected));
	TestEqual(TEXT("under its title"), Screen->ViewTitleText(), FString(TEXT("Socket 2, Utility, empty")));
	TestTrue(TEXT("with Back"), Screen->IsViewBackOffered());
	TestTrue(TEXT("the gems first, under their heading"),
			 !Screen->RowsShown().IsEmpty() && Screen->RowsShown()[0].bHeading
				 && Screen->RowsShown()[0].Label == UCataclysmForgeLayout::SocketGemsHeading());

	// THE FILLED SOCKET: its unsocket, and its type stays.
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(0));
	TestEqual(TEXT("the filled socket's title"), Screen->ViewTitleText(), FString(TEXT("Socket 1, Defense, filled")));
	TestEqual(TEXT("its one row is the unsocket"), ProgressiveJoin(ProgressiveActionNames(*Screen)), FString(TEXT("Unsocket_0")));
	TestTrue(TEXT("and it says its type stays"),
			 ProgressiveAnyRowReads(*Screen, UCataclysmForgeLayout::SocketKeepsItsTypeText(/*bFilled*/ true)));

	Screen->ClickActionForTests(UCataclysmForgeLayout::ViewBackButtonName());
	TestEqual(TEXT("Back returns"), Screen->SelectedSocketForTests(), static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("to the opening view"), ProgressiveAnyRowStartsWith(*Screen, TEXT("Unsocket_")));
	return true;
}

/**
 * THE ENCHANTER'S DAMAGE-TYPE CHOOSER: the sword shows one "Add a damage type you choose..." row and no "Infuse <type>"
 * row; its press opens the list -- its heading, Back, a row for each type the sword lacks -- in the actions column; Back
 * closes it; choosing Famine closes it, names Famine on the row, asks, and quotes it on the confirm and in the foot; and
 * the confirm infuses Famine. Prints "CHOOSER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveChooserTest,
	"Cataclysm.ForgeProgressive.TheEnchanterChooserOpensTheListAndTheConfirmAddsTheTypeChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveChooserTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(ProgressiveSword());
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::SovereignIngotRow), 1);
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	const FName Chooser = UCataclysmForgeLayout::InfuseChosenTypeButtonName();
	TestTrue(TEXT("the chooser row is shown"), ProgressiveActionNames(*Screen).Contains(Chooser));
	TestFalse(TEXT("**and no Infuse <type> row**"), ProgressiveAnyRowStartsWith(*Screen, TEXT("InfuseType_")));
	const FCataclysmCraftRow* Row =
		Screen->RowsShown().FindByPredicate([&Chooser](const FCataclysmCraftRow& Each) { return Each.ButtonName == Chooser; });
	TestTrue(TEXT("costed before a type is chosen"), Row != nullptr && Row->Cost.bCosted && Row->Cost.bPossible);

	// ITS PRESS OPENS THE LIST.
	Screen->ClickActionForTests(Chooser);
	TestTrue(TEXT("**the chooser's press opens the list**"), Screen->IsDamageTypeListOpen());
	TestFalse(TEXT("and nothing waits"), Screen->IsConfirmWaiting());
	const TArray<FCataclysmCraftRow> Rows = Screen->RowsShown();
	TestTrue(TEXT("the list's heading names the sword"),
			 Rows.Num() > 2 && Rows[0].bHeading && Rows[0].Label == UCataclysmForgeLayout::DamageTypeListHeading(Screen->Card().Name));
	TestTrue(TEXT("then Back"), Rows.Num() > 2 && Rows[1].ButtonName == UCataclysmForgeLayout::DamageTypeListBackButtonName());
	TestEqual(TEXT("then a row for each type the sword lacks"), Rows.Num() - 2, Screen->DamageTypeChoicesShown().Num());
	const FName Famine(TEXT("Famine"));
	TestTrue(TEXT("Famine among them"), Screen->DamageTypeChoicesShown().Contains(Famine));
	TestFalse(TEXT("War, which it carries, not"), Screen->DamageTypeChoicesShown().Contains(FName(TEXT("War"))));

	Screen->ClickActionForTests(UCataclysmForgeLayout::DamageTypeListBackButtonName());
	TestFalse(TEXT("Back closes it"), Screen->IsDamageTypeListOpen());
	TestTrue(TEXT("having chosen nothing"), Screen->DamageTypePickedForTests().IsNone());

	// CHOOSING FAMINE.
	Screen->ClickActionForTests(Chooser);
	Screen->ClickActionForTests(UCataclysmForgeLayout::DamageTypeChoiceButtonNameFor(Famine));
	TestFalse(TEXT("choosing closes the list"), Screen->IsDamageTypeListOpen());
	TestEqual(TEXT("and picks Famine"), Screen->DamageTypePickedForTests(), Famine);
	const FCataclysmForgeDamageTypeAction* Named = Screen->DamageTypeActionsShown().FindByPredicate(
		[&Chooser](const FCataclysmForgeDamageTypeAction& Each) { return Each.ButtonName == Chooser; });
	TestTrue(TEXT("the row names it"), Named && Named->Label == UCataclysmForgeLayout::InfuseChosenTypeRowLabel(TEXT("Famine")));
	TestTrue(TEXT("the choice waits on the confirm"), Screen->IsConfirmWaiting());
	TestTrue(TEXT("which says Infuse Famine"), Screen->ConfirmText().StartsWith(TEXT("Infuse Famine: ")));
	const TArray<FCataclysmForgePreviewRow> Foot = Screen->Preview();
	TestTrue(TEXT("the foot quotes it"), !Foot.IsEmpty() && Foot[0].Key == TEXT("Infuse") && Foot[0].Value == TEXT("Famine"));
	AddInfo(FString::Printf(TEXT("CHOOSER: confirm '%s'; message '%s'"), *Screen->ConfirmText(), *Screen->MessageText()));

	Screen->ConfirmForTests();
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestTrue(TEXT("**the confirm infuses Famine**"), After != nullptr && After->DamageTypes.Contains(Famine));
	TestTrue(TEXT("and says so"), Screen->MessageText().StartsWith(TEXT("The weapon carries Famine now.")));
	TestTrue(TEXT("and the row names no type again"), Screen->DamageTypePickedForTests().IsNone());
	return true;
}

/**
 * THE OLD "Infuse <type>" ROWS ARE GONE, from plain data: below its maximum a weapon is offered the random infusion and
 * ONE chooser row -- its type the one chosen while the weapon lacks it, none otherwise -- then its changes; no button is
 * named "InfuseType_". Prints "GONE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveGoneTest,
	"Cataclysm.ForgeProgressive.TheOldInfuseTypeRowsAreGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveGoneTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	const TArray<FName> Open = {FName(TEXT("Demonic")), FName(TEXT("Famine")), FName(TEXT("Chaos"))};
	const TArray<FCataclysmForgeDamageTypeAction> None = UCataclysmForgeLayout::DamageTypeActionsFor(ProgressiveSword(), Open, 4);
	const TArray<FCataclysmForgeDamageTypeAction> Picked =
		UCataclysmForgeLayout::DamageTypeActionsFor(ProgressiveSword(), Open, 4, FName(TEXT("Famine")));
	const TArray<FCataclysmForgeDamageTypeAction> Stale =
		UCataclysmForgeLayout::DamageTypeActionsFor(ProgressiveSword(), Open, 4, FName(TEXT("War")));
	TArray<FString> Names;
	for (const FCataclysmForgeDamageTypeAction& Each : None)
	{
		Names.Add(Each.ButtonName.ToString());
	}
	AddInfo(FString::Printf(TEXT("GONE: %s"), *FString::Join(Names, TEXT(" | "))));
	TestEqual(TEXT("the random infusion, the chooser and two changes"), FString::Join(Names, TEXT(" | ")),
			  FString(TEXT("InfuseRandomType | InfuseChosenType | ChangeType_War | ChangeType_Death")));
	TestFalse(TEXT("**no InfuseType_ button**"),
			  Names.ContainsByPredicate([](const FString& Name) { return Name.StartsWith(TEXT("InfuseType_")); }));
	const auto Specific = [](const TArray<FCataclysmForgeDamageTypeAction>& Actions)
	{
		return Actions.FilterByPredicate(
			[](const FCataclysmForgeDamageTypeAction& Each) { return Each.Craft == ECataclysmForgeDamageTypeCraft::InfuseSpecific; });
	};
	TestEqual(TEXT("one chosen infusion"), Specific(None).Num(), 1);
	TestTrue(TEXT("with no type before a choice"), Specific(None).Num() == 1 && Specific(None)[0].Type.IsNone());
	TestTrue(TEXT("Famine once chosen, named on the row"),
			 Specific(Picked).Num() == 1 && Specific(Picked)[0].Type == FName(TEXT("Famine"))
				 && Specific(Picked)[0].Label == UCataclysmForgeLayout::InfuseChosenTypeRowLabel(TEXT("Famine")));
	TestTrue(TEXT("none for a type the weapon carries"), Specific(Stale).Num() == 1 && Specific(Stale)[0].Type.IsNone());
	FName Back;
	TestTrue(TEXT("a choice's button reads back to its type"),
			 UCataclysmForgeLayout::DamageTypeChoiceForButton(UCataclysmForgeLayout::DamageTypeChoiceButtonNameFor(FName(TEXT("Chaos"))),
															 Back)
				 && Back == FName(TEXT("Chaos")));
	TestFalse(TEXT("Back is no choice"),
			  UCataclysmForgeLayout::DamageTypeChoiceForButton(UCataclysmForgeLayout::DamageTypeListBackButtonName(), Back));
	return true;
}

namespace CataclysmForgeProgressiveTest
{
	/**
	 * The helm with a Defense socket holding Of Life and an empty Utility socket, carried with Of Urgency, a Setting Agent
	 * and two Chaos Stabilizers, chosen on a fresh screen: every residue option test's scene.
	 */
	UCataclysmForgeWidget* MakeStabilizerScreen(const FProgressiveScene& Scene)
	{
		FCataclysmItem Helm = ProgressiveHelm();
		FCataclysmSocket& Filled = Helm.Sockets.AddDefaulted_GetRef();
		Filled.Type = ECataclysmSocketType::Defense;
		Filled.Gem = FName(TEXT("Gem_Of_Life"));
		Filled.GemRarity = ECataclysmRarity::Superb;
		Helm.Sockets.AddDefaulted_GetRef().Type = ECataclysmSocketType::Utility;
		const int32 Cell = Scene.Bag()->AddItem(Helm);
		Scene.Bag()->AddGems(FName(TEXT("Gem_Of_Urgency")), ECataclysmRarity::Superb, 1);
		Scene.Bag()->AddMaterial(FName(UCataclysmForge::SettingAgentRow), 1);
		Scene.Bag()->AddMaterial(FName(UCataclysmForge::ChaosStabilizerRow), 2);
		UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
		if (Screen)
		{
			Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
		}
		return Screen;
	}

	/** The Chaos Stabilizer's row as the tab shown now draws it: -1 if absent, 0 off, 1 on. */
	int32 StabilizerShownOn(const UCataclysmForgeWidget& Screen)
	{
		const FName Stabilizer = UCataclysmForgeLayout::StabilizerButtonName();
		const FCataclysmCraftRow* Row = Screen.RowsShown().FindByPredicate(
			[&Stabilizer](const FCataclysmCraftRow& Each) { return Each.ButtonName == Stabilizer; });
		return Row == nullptr ? -1 : (Row->bChosen ? 1 : 0);
	}

	/** Whether "RESIDUE OPTION" heads a row shown now, as `8_forge_affix.png` draws it. */
	bool ResidueOptionHeaded(const UCataclysmForgeWidget& Screen)
	{
		return Screen.RowsShown().ContainsByPredicate([](const FCataclysmCraftRow& Row)
													  { return Row.bHeading && Row.Label == UCataclysmForgeLayout::ResidueOptionHeading(); });
	}
}

/**
 * ONE STABILIZER SETTING, SHOWN ON EVERY TAB (the coordinating session's ruling, 2026-12-18: a toggle on one tab must
 * not change a craft on another unseen). The Jeweler shows the Chaos Stabilizer's row under "RESIDUE OPTION", on its
 * opening view and its socket view; turned on there, the Forge tab shows it on. Prints "JEWELER TO FORGE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveStabilizerJewelerToForgeTest,
	"Cataclysm.ForgeProgressive.TheStabilizerTurnedOnAtTheJewelerShowsOnAtTheForge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveStabilizerJewelerToForgeTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmForgeWidget* Screen = MakeStabilizerScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: the Forge shows the Stabilizer off"), StabilizerShownOn(*Screen), 0);
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	const int32 JewelerBefore = StabilizerShownOn(*Screen);
	TestEqual(TEXT("**the Jeweler shows the Stabilizer's row, off**"), JewelerBefore, 0);
	TestTrue(TEXT("under RESIDUE OPTION"), ResidueOptionHeaded(*Screen));
	TestEqual(TEXT("after the tab's action rows: it is the last row"),
			  Screen->RowsShown().IsEmpty() ? NAME_None : Screen->RowsShown().Last().ButtonName,
			  UCataclysmForgeLayout::StabilizerButtonName());
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(1));
	TestEqual(TEXT("the socket view shows it too"), StabilizerShownOn(*Screen), 0);

	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	const int32 JewelerAfter = StabilizerShownOn(*Screen);
	TestEqual(TEXT("its press turns it on at the Jeweler"), JewelerAfter, 1);
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	const int32 ForgeAfter = StabilizerShownOn(*Screen);
	AddInfo(FString::Printf(TEXT("JEWELER TO FORGE: Jeweler %d then %d; Forge %d"), JewelerBefore, JewelerAfter, ForgeAfter));
	TestEqual(TEXT("**the Forge shows it on**"), ForgeAfter, 1);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardAffixButtonNameFor(0));
	TestEqual(TEXT("and so does an affix's view"), StabilizerShownOn(*Screen), 1);
	return true;
}

/**
 * THE REVERSE: the Stabilizer turned on at the Forge shows on at the Jeweler, and turned off there shows off at the
 * Forge. Prints "FORGE TO JEWELER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveStabilizerForgeToJewelerTest,
	"Cataclysm.ForgeProgressive.TheStabilizerTurnedOnAtTheForgeShowsOnAtTheJeweler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveStabilizerForgeToJewelerTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmForgeWidget* Screen = MakeStabilizerScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	TestEqual(TEXT("set-up: on at the Forge"), StabilizerShownOn(*Screen), 1);
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	const int32 JewelerOn = StabilizerShownOn(*Screen);
	TestEqual(TEXT("**the Jeweler shows it on**"), JewelerOn, 1);
	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	TestEqual(TEXT("its press there turns it off"), StabilizerShownOn(*Screen), 0);
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	const int32 ForgeOff = StabilizerShownOn(*Screen);
	AddInfo(FString::Printf(TEXT("FORGE TO JEWELER: Jeweler %d; Forge after %d"), JewelerOn, ForgeOff));
	TestEqual(TEXT("**and the Forge shows it off**"), ForgeOff, 0);
	return true;
}

/**
 * THE ENCHANTER SHOWS THE SAME SETTING under "RESIDUE OPTION": off, then on once the Forge turns it on, and turned off
 * there, off at the Jeweler. Not while its damage-type list is open, which holds only the types and Back. Prints
 * "ENCHANTER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveStabilizerEnchanterTest,
	"Cataclysm.ForgeProgressive.TheEnchanterShowsTheSameStabilizerSetting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveStabilizerEnchanterTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmForgeWidget* Screen = MakeStabilizerScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	const int32 Before = StabilizerShownOn(*Screen);
	TestEqual(TEXT("**the Enchanter shows the Stabilizer's row, off**"), Before, 0);
	TestTrue(TEXT("under RESIDUE OPTION"), ResidueOptionHeaded(*Screen));
	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	const int32 After = StabilizerShownOn(*Screen);
	TestEqual(TEXT("**on once the Forge turned it on**"), After, 1);
	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	TestEqual(TEXT("its press there turns it off"), StabilizerShownOn(*Screen), 0);
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	const int32 Jeweler = StabilizerShownOn(*Screen);
	AddInfo(FString::Printf(TEXT("ENCHANTER: %d, then %d; Jeweler after %d"), Before, After, Jeweler));
	TestEqual(TEXT("and the Jeweler shows it off"), Jeweler, 0);
	return true;
}

/**
 * A JEWELER CRAFT'S QUOTED RESIDUE IS HALVED WHILE THE STABILIZER IS ON: socketing Of Urgency into the empty Utility
 * socket quotes what it adds, and with the Stabilizer turned on at the Jeweler the same row quotes half of it, from the
 * same residue. Prints "HALVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveStabilizerHalvesTest,
	"Cataclysm.ForgeProgressive.AJewelerCraftsQuotedResidueIsHalvedWhileTheStabilizerIsOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveStabilizerHalvesTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;
	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmForgeWidget* Screen = MakeStabilizerScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(1));
	const auto GemRow = [Screen]() -> const FCataclysmCraftRow*
	{
		return Screen->RowsShown().FindByPredicate(
			[](const FCataclysmCraftRow& Row) { return Row.ButtonName.ToString().StartsWith(TEXT("Socket_1_")); });
	};
	const FCataclysmCraftRow* Off = GemRow();
	if (!TestNotNull(TEXT("set-up: the socket view offers Of Urgency"), Off))
	{
		return false;
	}
	const FCataclysmForgeRowCost CostOff = Off->Cost;
	Screen->ClickActionForTests(UCataclysmForgeLayout::StabilizerButtonName());
	const FCataclysmCraftRow* On = GemRow();
	if (!TestNotNull(TEXT("set-up: and still does with the Stabilizer on"), On))
	{
		return false;
	}
	const FCataclysmForgeRowCost CostOn = On->Cost;
	const float AddedOff = CostOff.ResidueAfter - CostOff.ResidueBefore;
	const float AddedOn = CostOn.ResidueAfter - CostOn.ResidueBefore;
	AddInfo(FString::Printf(TEXT("HALVED: off %.2f to %.2f, on %.2f to %.2f; possible %d"), CostOff.ResidueBefore,
							CostOff.ResidueAfter, CostOn.ResidueBefore, CostOn.ResidueAfter, CostOn.bPossible ? 1 : 0));
	TestTrue(TEXT("set-up: both quotes carry residue"), CostOff.bResidue && CostOn.bResidue);
	TestTrue(TEXT("set-up: the craft adds residue"), AddedOff > 0.0f);
	TestEqual(TEXT("from the same residue"), CostOn.ResidueBefore, CostOff.ResidueBefore, 0.001f);
	TestEqual(TEXT("**the quote adds half as much with the Stabilizer on**"), AddedOn,
			  AddedOff * UCataclysmForge::StabilizedResidueShare, 0.001f);
	TestTrue(TEXT("and can still be done"), CostOn.bPossible);
	return true;
}

namespace CataclysmForgeProgressiveTest
{
	/** The Tainted Shards' row as the tab shown now draws it: -1 if absent, 0 off, 1 on. */
	int32 ShardsShownOn(const UCataclysmForgeWidget& Screen)
	{
		const FName Shards = UCataclysmForgeLayout::ShardsButtonName();
		const FCataclysmCraftRow* Row =
			Screen.RowsShown().FindByPredicate([&Shards](const FCataclysmCraftRow& Each) { return Each.ButtonName == Shards; });
		return Row == nullptr ? -1 : (Row->bChosen ? 1 : 0);
	}

	/** The Of Urgency row of the selected socket 2, or null. */
	const FCataclysmCraftRow* ShardsGemRow(const UCataclysmForgeWidget& Screen)
	{
		return Screen.RowsShown().FindByPredicate(
			[](const FCataclysmCraftRow& Row) { return Row.ButtonName.ToString().StartsWith(TEXT("Socket_1_")); });
	}
}

/**
 * THE TAINTED SHARDS ARE THE SAME ONE SETTING ON EVERY TAB, as the Chaos Stabilizer is (the coordinating session's ruling,
 * 2026-12-18: the shared-setting rule covers both residue options). The helm of the Stabilizer tests, at residue 750 so
 * its crafts carry seven penalty days (`UCataclysmForge::PenaltyDaysFor`), carried with one Tainted Shard: socketing
 * takes eight forge days, two of the run, and seven with the shard, one of the run (`UCataclysmForge::RunDaysFor`). On the Jeweler's
 * socket view the Shards' row is off; socketing Of Urgency is quoted; one press turns the Shards on there, and the same
 * row's quoted days are then EXACTLY `UCataclysmForge::DaysPerTaintedShard` fewer -- one shard removes one penalty day
 * and never a base day (`UCataclysmForge::OptionsOn`) -- from the same residue. The Forge tab then shows it on. Prints
 * "SHARDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeProgressiveShardsJewelerToForgeTest,
	"Cataclysm.ForgeProgressive.TheTaintedShardsTurnedOnAtTheJewelerShowOnAtTheForgeAndShortenItsQuotedDays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeProgressiveShardsJewelerToForgeTest::RunTest(const FString&)
{
	using namespace CataclysmForgeProgressiveTest;

	FProgressiveScene Scene = MakeProgressiveScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Helm = ProgressiveHelm();
	Helm.Residue = 750.0f;
	FCataclysmSocket& Filled = Helm.Sockets.AddDefaulted_GetRef();
	Filled.Type = ECataclysmSocketType::Defense;
	Filled.Gem = FName(TEXT("Gem_Of_Life"));
	Filled.GemRarity = ECataclysmRarity::Superb;
	Helm.Sockets.AddDefaulted_GetRef().Type = ECataclysmSocketType::Utility;
	const int32 Cell = Scene.Bag()->AddItem(Helm);
	Scene.Bag()->AddGems(FName(TEXT("Gem_Of_Urgency")), ECataclysmRarity::Superb, 1);
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::SettingAgentRow), 1);
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::TaintedShardRow), 1);
	UCataclysmForgeWidget* Screen = MakeProgressiveScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	TestTrue(TEXT("set-up: the helm's crafts carry a penalty day for a shard to remove"),
			 UCataclysmForge::PenaltyDaysFor(Helm.Residue) >= UCataclysmForge::DaysPerTaintedShard);
	TestEqual(TEXT("CONTROL: the Forge shows the Shards off"), ShardsShownOn(*Screen), 0);

	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	Screen->ClickCardRowForTests(UCataclysmForgeLayout::CardSocketButtonNameFor(1));
	const int32 JewelerBefore = ShardsShownOn(*Screen);
	TestEqual(TEXT("the Jeweler's socket view shows the Shards' row, off"), JewelerBefore, 0);
	const FCataclysmCraftRow* Off = ShardsGemRow(*Screen);
	if (!TestNotNull(TEXT("set-up: the socket view offers Of Urgency"), Off))
	{
		return false;
	}
	const FCataclysmForgeRowCost CostOff = Off->Cost;

	Screen->ClickActionForTests(UCataclysmForgeLayout::ShardsButtonName());
	const int32 JewelerAfter = ShardsShownOn(*Screen);
	TestEqual(TEXT("its press turns them on at the Jeweler"), JewelerAfter, 1);
	const FCataclysmCraftRow* On = ShardsGemRow(*Screen);
	if (!TestNotNull(TEXT("set-up: and still does with the Shards on"), On))
	{
		return false;
	}
	const FCataclysmForgeRowCost CostOn = On->Cost;

	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	const int32 ForgeAfter = ShardsShownOn(*Screen);
	AddInfo(FString::Printf(TEXT("SHARDS: Jeweler %d then %d; Forge %d; days off %d, on %d; residue %.2f and %.2f; "
								 "possible %d"),
							JewelerBefore, JewelerAfter, ForgeAfter, CostOff.Days, CostOn.Days, CostOff.ResidueBefore,
							CostOn.ResidueBefore, CostOn.bPossible ? 1 : 0));
	TestTrue(TEXT("set-up: both quotes are costed"), CostOff.bCosted && CostOn.bCosted);
	TestEqual(TEXT("from the same residue"), CostOn.ResidueBefore, CostOff.ResidueBefore, 0.001f);
	TestEqual(TEXT("**the quote takes one shard's day off with the Shards on**"), CostOn.Days,
			  CostOff.Days - UCataclysmForge::DaysPerTaintedShard);
	TestTrue(TEXT("and can still be done"), CostOn.bPossible);
	TestEqual(TEXT("**the Forge shows them on**"), ForgeAfter, 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
