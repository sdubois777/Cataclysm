// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCraftLine.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Rendering/SlateRenderer.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT THE FORGE'S AND THE MERCHANT'S LISTS HOLD, AND WHERE IT ENDS (2026-12-18): three tests in the
 * `Cataclysm.ForgeMockMatch.` group.
 *
 * 1. EVERY AFFIX NAME FITS ON ONE LINE of the Learned tab's affix list (the owner, 2026-12-18), measured by Slate in the
 *    font the generated `WBP_CraftLine` gives its words, rather than by Pillow in the font file, as
 *    `tools/tests/test_the_learned_tab_lists_each_affix_on_one_line.py` measures it. THE ENCHANTMENT LIST IS LEFT OUT OF
 *    THAT RULE ON PURPOSE: its lines are whole sentences, about half of them wider than the list, and they wrap by
 *    design. What is asked of them is the third test's: that they wrap and nothing is clipped.
 * 2. EVERY SCROLLING LIST ENDS ITS TEXT AN INSET BEFORE THE SCROLL BAR (the coordinating session's ruling of 2026-12-18,
 *    after the owner's capture of the Learned tab, whose note "dismantle a piece that has it" ended six pixels before the
 *    bar and read as cut).
 * 3. EVERY ENCHANTMENT SENTENCE WRAPS, AND ITS ROW HOLDS EVERY LINE (the same session's ruling, the same day).
 *
 * MEASURED AT AN INTERFACE SIZE OF 100%. The player's Interface size is the engine's application scale
 * (`UCataclysmHudScale`), which multiplies the whole viewport's Slate tree: a column's width override, a slot's padding
 * and a font's points are all in that tree's units, so they grow together, and a line that fits at 100% fits at another
 * size to within the font's hinting.
 */
namespace CataclysmLearnedNamesFitTest
{
	/** THE SCROLL BAR'S ALLOWANCE, A JUDGEMENT, the Python test's: `UScrollBox`'s bar is 9 px with 2 px of padding each
	 *  side, 13 px; 16 is allowed so that a bar a few pixels wider still leaves the names on one line. */
	constexpr float ScrollBarAllowancePx = 16.0f;

	/** THE CARD'S PADDING ON THE LEARNED TAB, each side, besides the list's inset: `UCataclysmForgeWidget::BuildCard`
	 *  sets none there but the scroll inset on the right, which the measures below take off as the inset, where the
	 *  other tabs keep the Blueprint's 21 px. */
	constexpr float LearnedCardPaddingPx = 0.0f;

	/** THE FRAMED CARD'S OWN PADDING, ruled and written here rather than read: CARD_PADDING_X + CARD_FRAME, 20 + 1. Its
	 *  words keep this gap inside the frame, now that the frame's slot carries no inset (2026-12-18). */
	constexpr float RuledCardPaddingPx = 21.0f;

	/** THE RULING'S INSET, written here and not read from `CataclysmCraftingLook::ScrollTextInsetPx`, so that a change
	 *  to the constant the screens apply is measured against the ruling rather than agreeing with itself. */
	constexpr float RuledInsetPx = 24.0f;

	/** A widget's horizontal slot padding, left plus right, in a horizontal or a vertical box; 0 for any other slot. */
	float LearnedFitPaddingX(const UWidget* Widget)
	{
		if (Widget == nullptr)
		{
			return 0.0f;
		}
		if (const UHorizontalBoxSlot* InRow = Cast<UHorizontalBoxSlot>(Widget->Slot))
		{
			return InRow->GetPadding().Left + InRow->GetPadding().Right;
		}
		if (const UVerticalBoxSlot* InStack = Cast<UVerticalBoxSlot>(Widget->Slot))
		{
			return InStack->GetPadding().Left + InStack->GetPadding().Right;
		}
		return 0.0f;
	}

	bool LearnedFitIsLaidOut(const UWidget* Widget)
	{
		return Widget != nullptr && Widget->GetVisibility() != ESlateVisibility::Collapsed;
	}

	/** The pips' width as built: each pip box's width override and its slot padding. -1 when a child is not a size box
	 *  with a width, so a rebuilt widget is a set-up failure rather than a pip row measured as nothing. */
	float LearnedFitPipsWidth(const UPanelWidget* Pips)
	{
		if (Pips == nullptr || Pips->GetChildrenCount() == 0)
		{
			return -1.0f;
		}
		float Width = 0.0f;
		for (int32 Index = 0; Index < Pips->GetChildrenCount(); ++Index)
		{
			const USizeBox* Box = Cast<USizeBox>(Pips->GetChildAt(Index));
			if (Box == nullptr || Box->GetWidthOverride() <= 0.0f)
			{
				return -1.0f;
			}
			Width += Box->GetWidthOverride() + LearnedFitPaddingX(Box);
		}
		return Width;
	}

	/** Every affix line the Learned tab can show, headings left out: each slot's, as nothing learned and as all learned. */
	TArray<FCataclysmCraftLine> LearnedFitAffixLines()
	{
		const TArray<FCataclysmLearnedAffix> Table = UCataclysmForgeCraft::LearnedAffixesFor(nullptr);
		TArray<FCataclysmCraftLine> Out;
		TSet<FString> Seen;
		for (const int32 KnownTier : {0, UCataclysmItemValues::MaxAffixTier})
		{
			TArray<FCataclysmLearnedAffix> Affixes = Table;
			for (FCataclysmLearnedAffix& Each : Affixes)
			{
				Each.KnownTier = KnownTier;
			}
			for (const FString& ItemSlot : UCataclysmForgeLayout::LearnedSlotsFor(Affixes))
			{
				for (const FCataclysmCraftLine& Line : UCataclysmForgeLayout::LearnedAffixLinesFor(Affixes, ItemSlot))
				{
					const FString Key = FString::Printf(TEXT("%d|%s"), static_cast<int32>(Line.Kind), *Line.Left);
					if (Line.Kind != ECataclysmCraftLineKind::Heading && !Seen.Contains(Key))
					{
						Seen.Add(Key);
						Out.Add(Line);
					}
				}
			}
		}
		return Out;
	}

	/** A world with this project's game instance, for a widget made from a Blueprint; the caller destroys it. */
	UWorld* LearnedFitBareWorld()
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
		if (World)
		{
			World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		}
		return World;
	}

	/** A `WBP_CraftLine` made in `World`, or null. */
	UCataclysmCraftLine* LearnedFitMakeLine(UWorld* World)
	{
		const TSubclassOf<UCataclysmCraftLine> LineClass = TSoftClassPtr<UCataclysmCraftLine>(
			FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftLine.WBP_CraftLine_C"))).LoadSynchronous();
		return LineClass && World ? CreateWidget<UCataclysmCraftLine>(World, LineClass) : nullptr;
	}

	//~ THE INSET'S MEASURE, read from the widget tree.

	/** The padding at the right of `Widget` inside its parent: its slot's, or its border's own padding. */
	float LearnedFitRightPaddingOf(const UWidget* Widget)
	{
		const UPanelSlot* Placed = Widget != nullptr ? Widget->Slot.Get() : nullptr;
		if (Placed == nullptr)
		{
			return 0.0f;
		}
		if (const UBorder* Border = Cast<UBorder>(Placed->Parent))
		{
			return Border->GetPadding().Right;
		}
		if (const UHorizontalBoxSlot* Each = Cast<UHorizontalBoxSlot>(Placed)) { return Each->GetPadding().Right; }
		if (const UVerticalBoxSlot* Each = Cast<UVerticalBoxSlot>(Placed)) { return Each->GetPadding().Right; }
		if (const UScrollBoxSlot* Each = Cast<UScrollBoxSlot>(Placed)) { return Each->GetPadding().Right; }
		if (const UOverlaySlot* Each = Cast<UOverlaySlot>(Placed)) { return Each->GetPadding().Right; }
		if (const USizeBoxSlot* Each = Cast<USizeBoxSlot>(Placed)) { return Each->GetPadding().Right; }
		if (const UButtonSlot* Each = Cast<UButtonSlot>(Placed)) { return Each->GetPadding().Right; }
		// ANY OTHER SLOT COUNTS AS NOTHING, which can only make the measure smaller and the check stricter.
		return 0.0f;
	}

	/**
	 * How far the right edge of `Leaf`'s box sits inside the right edge of what `Scroll` gives its content: the right
	 * padding of every slot and border from the leaf up to the scroll box, stepping out of a row's own widget tree into
	 * the row. A LOWER BOUND: siblings to a leaf's right, an alignment or a narrower size box only move it further left.
	 * The content's right edge is where the scroll bar's slot begins, so this is the gap to the bar's left edge, less
	 * the bar's own padding. `bOutReached` is false when the walk never met the scroll box.
	 */
	float LearnedFitRightInsetOf(const UWidget* Leaf, const UWidget* Scroll, bool& bOutReached)
	{
		float Inset = 0.0f;
		const UWidget* Widget = Leaf;
		for (int32 Steps = 0; Widget != nullptr && Widget != Scroll && Steps < 64; ++Steps)
		{
			Inset += LearnedFitRightPaddingOf(Widget);
			const UWidget* Up = Widget->GetParent();
			// A ROW'S OWN TREE ENDS AT ITS ROOT: the row is the user widget that holds that tree.
			Widget = Up != nullptr ? Up : Widget->GetTypedOuter<UUserWidget>();
		}
		bOutReached = Widget == Scroll;
		return Inset;
	}

	/** Every text with words and every image under `Widget` that is laid out, but one at a row's left: what a row draws. Frames, rules and grounds
	 *  are borders with nothing in them and are not counted. */
	void LearnedFitCollectDrawn(UWidget* Widget, TArray<UWidget*>& Out)
	{
		if (Widget == nullptr || Widget->GetVisibility() == ESlateVisibility::Collapsed
			|| Widget->GetVisibility() == ESlateVisibility::Hidden)
		{
			return;
		}
		if (UUserWidget* Row = Cast<UUserWidget>(Widget))
		{
			if (Row->WidgetTree != nullptr)
			{
				LearnedFitCollectDrawn(Row->WidgetTree->RootWidget, Out);
			}
			return;
		}
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
			{
				LearnedFitCollectDrawn(Panel->GetChildAt(Index), Out);
			}
			return;
		}
		if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
		{
			if (!Text->GetText().IsEmpty())
			{
				Out.Add(Widget);
			}
			return;
		}
		if (Cast<UImage>(Widget) != nullptr)
		{
			// NOT ONE THAT LIES AT THE ROW'S LEFT, as an item's picture does since 2026-12-31: the padding at its right says
			// nothing about where it ends.
			const UOverlaySlot* const Over = Cast<UOverlaySlot>(Widget->Slot);
			if (!Over || Over->GetHorizontalAlignment() != HAlign_Left)
			{
				Out.Add(Widget);
			}
		}
	}

	FString LearnedFitDescribe(const UWidget* Widget)
	{
		const UTextBlock* Text = Cast<UTextBlock>(Widget);
		return Text != nullptr ? FString::Printf(TEXT("\"%s\""), *Text->GetText().ToString())
							   : FString::Printf(TEXT("image %s"), *Widget->GetName());
	}

	/** Every row widget under `Widget` that is laid out, not looking inside a row. */
	void LearnedFitCollectRows(UWidget* Widget, TArray<UUserWidget*>& Out)
	{
		if (Widget == nullptr || Widget->GetVisibility() == ESlateVisibility::Collapsed)
		{
			return;
		}
		if (UUserWidget* Row = Cast<UUserWidget>(Widget))
		{
			Out.Add(Row);
			return;
		}
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
			{
				LearnedFitCollectRows(Panel->GetChildAt(Index), Out);
			}
		}
	}

	/**
	 * THE FRAMED CARD REACHES ITS COLUMN'S EDGE (ruled 2026-12-18): `CardFrame`'s slot in `CardScroll` has no right
	 * padding, so the frame ends where the column does, x 1081 at 1920 by 1080 as the mocks draw it; run 2's captures
	 * had it 24 px short while the slot carried the scroll inset. Then the card's own right padding is `OwnRightPx`:
	 * the ruled 20 + 1 where it is framed, and the ruled inset on the Learned tab, where it is a list with no frame.
	 */
	void LearnedFitCheckCardFrame(FAutomationTestBase& Test, UUserWidget* Screen, const TCHAR* Where, float OwnRightPx)
	{
		const UBorder* Card = Cast<UBorder>(Screen->GetWidgetFromName(FName(TEXT("CardFrame"))));
		const UScrollBoxSlot* Placed = Card != nullptr ? Cast<UScrollBoxSlot>(Card->Slot) : nullptr;
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s has CardFrame in a scroll box"), Where), Placed))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("**%s: the card's slot has no right inset (%.0f, of 0)**"), Where,
									  Placed->GetPadding().Right),
					  FMath::IsNearlyZero(Placed->GetPadding().Right));
		Test.TestTrue(FString::Printf(TEXT("**%s: the card's own right padding is %.0f, of %.0f**"), Where,
									  Card->GetPadding().Right, OwnRightPx),
					  FMath::IsNearlyEqual(Card->GetPadding().Right, OwnRightPx));
	}

	/**
	 * THE GROUNDS REACH THE BAR (2026-12-18): every piece's and action row's ground in the scroll box `ScrollName`
	 * (`PieceGround`, `RowGround`) has no right padding between it and the scroll bar, so a chosen row's ground keeps the
	 * list's whole width and the inset is taken inside it. Run 4's mock comparison found the chosen piece's ground 24 px
	 * narrower while the pieces' list carried the inset on its slot. Returns how many grounds were checked.
	 *
	 * THE SCOPE, ruled 2026-12-18 for forge PR 1b: a scrolling list whose rows are the list itself (pieces, action rows)
	 * has its highlights reach the scroll bar; lines inside a framed card keep the card's gap on `CardFrame`, as mock 8
	 * draws them. So a card line's ground, `CardRowGround` in `WBP_CraftCardRow`, is NOT checked here: it is found by
	 * neither name looked for, and a row with neither is skipped, so even this pointed at `CardScroll` would check no
	 * card line. The card line's highlight is measured instead against mock 8 by `tools/compare_crafting_mocks.py`
	 * (`--screen progressive`): inside the card's frame, 20 px short of it.
	 */
	int32 LearnedFitCheckGrounds(FAutomationTestBase& Test, UUserWidget* Screen, const TCHAR* Where,
								 const TCHAR* ScrollName)
	{
		UScrollBox* Scroll = Cast<UScrollBox>(Screen->GetWidgetFromName(FName(ScrollName)));
		if (Scroll == nullptr)
		{
			return 0;
		}
		TArray<UUserWidget*> Rows;
		LearnedFitCollectRows(Scroll, Rows);
		int32 Checked = 0;
		for (UUserWidget* Row : Rows)
		{
			UWidget* Ground = Row->WidgetTree == nullptr ? nullptr
				: Row->WidgetTree->FindWidget(FName(TEXT("PieceGround"))) != nullptr
				? Row->WidgetTree->FindWidget(FName(TEXT("PieceGround")))
				: Row->WidgetTree->FindWidget(FName(TEXT("RowGround")));
			if (Ground == nullptr)
			{
				continue;
			}
			++Checked;
			bool bReached = false;
			const float Inset = LearnedFitRightInsetOf(Ground, Scroll, bReached);
			Test.TestTrue(FString::Printf(TEXT("%s's %s: %s's ground is reached from the scroll box"), Where, ScrollName,
										  *Row->GetName()),
						  bReached);
			Test.TestTrue(FString::Printf(TEXT("%s's %s: %s's ground reaches the scroll bar (%.0f between them, of 0)"),
										  Where, ScrollName, *Row->GetName(), Inset),
						  FMath::IsNearlyZero(Inset));
		}
		return Checked;
	}

	/**
	 * Checks the scroll box `ScrollName` on `Screen`: everything drawn in it ends at least `RuledInsetPx` before the
	 * bar. Returns the inset found for the text `Named`, or -1 when no such text is drawn there.
	 */
	float LearnedFitCheckList(FAutomationTestBase& Test, UUserWidget* Screen, const TCHAR* Where, const TCHAR* ScrollName,
							  const FString& Named = FString())
	{
		UScrollBox* Scroll = Cast<UScrollBox>(Screen->GetWidgetFromName(FName(ScrollName)));
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s has its %s"), Where, ScrollName), Scroll))
		{
			return -1.0f;
		}
		TArray<UWidget*> Drawn;
		LearnedFitCollectDrawn(Scroll, Drawn);
		Test.TestTrue(FString::Printf(TEXT("set-up: %s's %s draws something (%d)"), Where, ScrollName, Drawn.Num()),
					  Drawn.Num() > 0);
		float Least = TNumericLimits<float>::Max();
		FString LeastWhat;
		float NamedInset = -1.0f;
		for (const UWidget* Each : Drawn)
		{
			bool bReached = false;
			const float Inset = LearnedFitRightInsetOf(Each, Scroll, bReached);
			const FString What = LearnedFitDescribe(Each);
			Test.TestTrue(FString::Printf(TEXT("%s's %s: %s is reached from the scroll box"), Where, ScrollName, *What),
						  bReached);
			Test.TestTrue(FString::Printf(TEXT("%s's %s: %s ends %.0f before the scroll bar, of the %.0f ruled"), Where,
										  ScrollName, *What, Inset, RuledInsetPx),
						  Inset >= RuledInsetPx);
			if (Inset < Least)
			{
				Least = Inset;
				LeastWhat = What;
			}
			const UTextBlock* Text = Cast<UTextBlock>(Each);
			if (!Named.IsEmpty() && Text != nullptr && Text->GetText().ToString() == Named)
			{
				NamedInset = Inset;
			}
		}
		if (Drawn.Num() > 0)
		{
			Test.AddInfo(FString::Printf(TEXT("INSET: %s's %s, %d drawn; the closest to the bar is %s, %.0f before it"),
										 Where, ScrollName, Drawn.Num(), *LeastWhat, Least));
		}
		return NamedInset;
	}

	struct FLearnedFitScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && State && Character && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
	};

	/** A world with a possessed Solo Self-Found player, gold of its own, nothing carried, and a run: the scene
	 *  `CataclysmForgeMockMatchTests.cpp` and `CataclysmMerchantScreenTests.cpp` build. */
	FLearnedFitScene LearnedFitMakeScene()
	{
		FLearnedFitScene Out;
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
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Inset"), Partition);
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

	/** A Head_Helm with flat evasion at tier 2 and flat armour at tier 4, as `CataclysmForgeMockMatchTests.cpp`'s. */
	FCataclysmItem LearnedFitHelm()
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = 3;
		Item.Residue = 40.0f;
		FCataclysmRolledAffix Evasion;
		Evasion.Affix = FName(TEXT("Stat_Flat_evasion"));
		Evasion.Tier = 2;
		Evasion.Roll = 0.5f;
		FCataclysmRolledAffix Armour;
		Armour.Affix = FName(TEXT("Stat_Flat_armor"));
		Armour.Tier = 4;
		Armour.Roll = 0.5f;
		Item.Affixes = {Evasion, Armour};
		return Item;
	}
}

// ---------------------------------------------------------------------------
// 1. Every affix name fits on one line
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedNamesFitAffixTest,
	"Cataclysm.ForgeMockMatch.EveryAffixNameFitsOnOneLineOfTheLearnedList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT IS MEASURED. Every line `UCataclysmForgeLayout::LearnedAffixLinesFor` writes for every item slot the affix table
 * names (`LearnedSlotsFor`), once as if nothing were learned (an `Unlearned` line: the name, then the grey note
 * "dismantle a piece that has it") and once as if every affix were learned (a `Tier` line: the name, then seven pips).
 * Each line is shown on a real `WBP_CraftLine` and read back from it: the words, the fonts, which parts are laid out,
 * the slots' padding and the pip boxes' widths. So the figures are the generated widget's, not restated here.
 *
 * WHAT A LINE HAS. The card column's width on the Learned tab (`UCataclysmForgeLayout::CardColumnWidthFor`, which is
 * `CataclysmCraftingLook::LearnedCardColumnPx`), less the card's padding, which `UCataclysmForgeWidget::BuildCard`
 * sets to nothing on that tab, less the inset every scrolling list takes from its bar
 * (`CataclysmCraftingLook::ScrollTextInsetPx`), and less the scroll bar's allowance, `ScrollBarAllowancePx`.
 *
 * WHAT A LINE NEEDS BESIDE ITS NAME. `RightLabel` is collapsed only on an enchantment line whose drawback has been put
 * on the line below the benefit (`UCataclysmCraftLine::ShowDrawbackBeside`, 2026-12-19), never on an affix's line, so
 * its 12 px slot padding is taken on every line measured here, with its text's width: the note on an `Unlearned` line,
 * nothing on a `Tier` line. `TierPips` is laid out on a `Tier` line only: its own 12 px of padding, then the pip boxes and the gaps
 * between them. A collapsed widget takes no room in a horizontal box, padding included. Prints "LEARNED AFFIX FIT".
 */
bool FCataclysmLearnedNamesFitAffixTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedNamesFitTest;

	// ---- the lines, from the functions the screen fills the list with --------------------------------------------
	const TArray<FCataclysmCraftLine> Lines = LearnedFitAffixLines();
	int32 Unlearned = 0;
	int32 Learned = 0;
	for (const FCataclysmCraftLine& Line : Lines)
	{
		Unlearned += Line.Kind == ECataclysmCraftLineKind::Unlearned ? 1 : 0;
		Learned += Line.Kind == ECataclysmCraftLineKind::Tier ? 1 : 0;
	}
	// MORE THAN FIFTY OF EACH, as the Python test asks of the names: a table that failed to load gives none, and a
	// check over nothing passes.
	TestTrue(FString::Printf(TEXT("set-up: more than 50 unlearned lines were gathered (%d)"), Unlearned), Unlearned > 50);
	TestTrue(FString::Printf(TEXT("set-up: more than 50 learned lines were gathered (%d)"), Learned), Learned > 50);

	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; that the Learned tab's affix lines are gathered from the "
				 "affix table is still checked, but whether any of them FITS on one line is not checked at all"));
		return true;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	UWorld* World = LearnedFitBareWorld();
	if (!TestNotNull(TEXT("set-up: a test world was made"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	UCataclysmCraftLine* Shown = LearnedFitMakeLine(World);
	if (!TestNotNull(TEXT("set-up: a line was made from WBP_CraftLine; tools/generate_crafting_screen_assets.py makes it"),
					 Shown))
	{
		return false;
	}
	const UTextBlock* Left = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("LeftLabel")));
	const UTextBlock* Right = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("RightLabel")));
	const UPanelWidget* Pips = Cast<UPanelWidget>(Shown->GetWidgetFromName(TEXT("TierPips")));
	const UWidget* Row = Shown->GetWidgetFromName(TEXT("LineRow"));
	if (!TestNotNull(TEXT("set-up: the line has its LeftLabel"), Left)
		|| !TestNotNull(TEXT("set-up: the line has its RightLabel"), Right)
		|| !TestNotNull(TEXT("set-up: the line has its TierPips"), Pips))
	{
		return false;
	}
	const float PipsPx = LearnedFitPipsWidth(Pips);
	if (!TestTrue(FString::Printf(TEXT("set-up: each pip is a size box with a width (%.0f px in all)"), PipsPx),
				  PipsPx > 0.0f))
	{
		return false;
	}

	const float Column = UCataclysmForgeLayout::CardColumnWidthFor(ECataclysmCraftTab::Learned);
	const float Room = Column - 2.0f * LearnedCardPaddingPx - CataclysmCraftingLook::ScrollTextInsetPx
		- ScrollBarAllowancePx;

	struct FWidest
	{
		FString Text;
		float NamePx = 0.0f;
		float NeededPx = -1.0f;
	};
	FWidest Widest[2];
	bool bFontReported = false;
	int32 Measured = 0;
	for (const FCataclysmCraftLine& Line : Lines)
	{
		Shown->SetLine(Line);
		// THE WORDS AND FONTS AS THE WIDGET HOLDS THEM after `SetLine`: the row size at the left, the note's at the right.
		const FString Name = Left->GetText().ToString();
		const FSlateFontInfo NameFont = Left->GetFont();
		if (!bFontReported)
		{
			bFontReported = true;
			if (!TestNotNull(TEXT("set-up: the words have the generated font asset, not the engine's default"),
							 NameFont.FontObject.Get()))
			{
				return false;
			}
			AddInfo(FString::Printf(TEXT("LEARNED AFFIX FIT: font %s, typeface '%s', %.2f points; pips %.0f px"),
									*NameFont.FontObject->GetName(), *NameFont.TypefaceFontName.ToString(), NameFont.Size,
									PipsPx));
		}
		const float NamePx = static_cast<float>(Measure->Measure(Name, NameFont).X);
		float BesidePx = LearnedFitPaddingX(Row) + LearnedFitPaddingX(Left);
		if (LearnedFitIsLaidOut(Right))
		{
			BesidePx += LearnedFitPaddingX(Right)
				+ static_cast<float>(Measure->Measure(Right->GetText().ToString(), Right->GetFont()).X);
		}
		if (Shown->ArePipsShown())
		{
			BesidePx += LearnedFitPaddingX(Pips) + PipsPx;
		}
		const float NeededPx = NamePx + BesidePx;
		++Measured;

		const bool bLearned = Line.Kind == ECataclysmCraftLineKind::Tier;
		TestTrue(FString::Printf(TEXT("%s \"%s\" needs %.0f px (the name %.0f, beside it %.0f) of the %.0f a line has"),
								 bLearned ? TEXT("learned") : TEXT("unlearned"), *Name, NeededPx, NamePx, BesidePx, Room),
				 NeededPx <= Room);
		FWidest& Kept = Widest[bLearned ? 1 : 0];
		if (NeededPx > Kept.NeededPx)
		{
			Kept = {Name, NamePx, NeededPx};
		}
	}

	TestEqual(TEXT("every gathered line was measured"), Measured, Lines.Num());
	const TCHAR* KindWords[2] = {TEXT("unlearned"), TEXT("learned")};
	for (int32 Kind = 0; Kind < 2; ++Kind)
	{
		AddInfo(FString::Printf(TEXT("LEARNED AFFIX FIT: widest %s line \"%s\", %.0f px (the name %.0f) of %.0f (the "
									 "column %.0f, less %.0f padding, %.0f inset and %.0f for the scroll bar)"),
								KindWords[Kind], *Widest[Kind].Text, Widest[Kind].NeededPx, Widest[Kind].NamePx, Room,
								Column, 2.0f * LearnedCardPaddingPx, CataclysmCraftingLook::ScrollTextInsetPx,
								ScrollBarAllowancePx));
	}
	return true;
}

// ---------------------------------------------------------------------------
// 2. Every scrolling list ends its text an inset before the scroll bar
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedNamesFitInsetTest,
	"Cataclysm.ForgeMockMatch.EveryScrollingListEndsItsTextAnInsetBeforeTheScrollBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S CASE FIRST: the Learned tab on the Weapon slot, where the capture showed the note "dismantle a piece that
 * has it" six pixels from the bar. Its affix list (`CardScroll`), its enchantment list (`ActionScroll`) and its slots
 * (`PieceScroll`); then the merchant's screen, a piece chosen on Sell: its pieces (`PieceScroll`), its lines
 * (`InfoScroll`) and its card (`CardScroll`). Both screens are made from the generated Blueprints.
 *
 * IT READS LAYOUT VALUES, NOT PIXELS. No paint pass is made: for each text with words and each image a list draws, the
 * right padding of every slot and border from it up to the scroll box is added (`LearnedFitRightInsetOf`), which is a
 * lower bound of the gap between that box's right edge and the scroll bar's left edge. Each must be at least the
 * ruled 24. Prints "INSET".
 *
 * AND EVERY PIECE'S AND ACTION ROW'S GROUND REACHES THE BAR, on both screens' piece lists and the forge's action list
 * (`LearnedFitCheckGrounds`): the inset is taken
 * inside the ground, so a chosen piece's ground keeps the list's whole width. Ruled after run 4's mock comparison found
 * the chosen piece's ground 24 px narrower while the pieces' list carried the inset on its slot.
 *
 * THE RULE, AS RULED 2026-12-18 FOR FORGE PR 1b: a scrolling list whose rows are the list itself (pieces, action rows)
 * has its highlights reach the scroll bar; lines inside a framed card keep the card's gap on `CardFrame`, as mock 8
 * draws them. So the card's picked line is not checked against the bar here; its highlight's place inside the frame is
 * measured against mock 8 by `tools/compare_crafting_mocks.py --screen progressive`.
 *
 * AND THE FRAMED CARD REACHES ITS COLUMN'S EDGE (ruled 2026-12-18, `LearnedFitCheckCardFrame`): on the Forge tab its
 * slot has no right inset and its own padding is the ruled 20 + 1; on the Learned tab, where it is a list with no
 * frame, its slot has none either and its own right padding is the ruled 24. The merchant's card is left as it was and
 * is checked only by its list's inset. `tools/compare_crafting_mocks.py` measures the frame's right edge against the
 * mocks' 1081 ("card frame, right (x)").
 */
bool FCataclysmLearnedNamesFitInsetTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedNamesFitTest;

	const TSubclassOf<UCataclysmForgeWidget> ForgeClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	const TSubclassOf<UCataclysmMerchantWidget> MerchantClass = TSoftClassPtr<UCataclysmMerchantWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_Merchant.WBP_Merchant_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ForgeClass.Get())
		|| !TestNotNull(TEXT("set-up: WBP_Merchant loads; tools/generate_crafting_screen_assets.py makes it"),
						MerchantClass.Get()))
	{
		return false;
	}
	FLearnedFitScene Scene = LearnedFitMakeScene();
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 HelmCell = Scene.Character->GetInventory()->AddItem(LearnedFitHelm());

	// ---- the forge's Learned tab on the Weapon slot, the owner's case -------------------------------------------
	UCataclysmForgeWidget* Forge = CreateWidget<UCataclysmForgeWidget>(Scene.World, ForgeClass);
	if (!TestNotNull(TEXT("set-up: the forge's screen was made from the asset"), Forge))
	{
		return false;
	}
	Forge->SetWorldContextForTests(Scene.World);
	Forge->RefreshDisplay();
	Forge->SelectTabForTests(ECataclysmCraftTab::Learned);
	Forge->ClickPieceForTests(UCataclysmForgeLayout::LearnedSlotButtonNameFor(TEXT("Weapon")));
	if (!TestEqual(TEXT("set-up: the Learned tab shows the Weapon slot"), Forge->LearnedSlot(), FString(TEXT("Weapon"))))
	{
		return false;
	}
	// NOTHING IS LEARNED IN THIS SCENE, so every affix line carries the note the capture showed.
	const FString Note = UCataclysmForgeLayout::LearnedNote();
	const float NoteInset = LearnedFitCheckList(*this, Forge, TEXT("the forge's Learned tab"), TEXT("CardScroll"), Note);
	if (TestTrue(TEXT("**the owner's case: the note is drawn in the Weapon slot's affix list**"), NoteInset >= 0.0f))
	{
		TestTrue(FString::Printf(TEXT("**the owner's case: \"%s\" ends %.0f before the scroll bar, of the %.0f ruled**"),
								 *Note, NoteInset, RuledInsetPx),
				 NoteInset >= RuledInsetPx);
	}
	LearnedFitCheckCardFrame(*this, Forge, TEXT("the forge's Learned tab"), RuledInsetPx);
	LearnedFitCheckList(*this, Forge, TEXT("the forge's Learned tab"), TEXT("ActionScroll"));
	LearnedFitCheckList(*this, Forge, TEXT("the forge's Learned tab"), TEXT("PieceScroll"));
	const int32 ForgeGrounds = LearnedFitCheckGrounds(*this, Forge, TEXT("the forge's Learned tab"), TEXT("PieceScroll"));
	TestTrue(FString::Printf(TEXT("set-up: the forge's slot pieces' grounds were checked (%d)"), ForgeGrounds),
			 ForgeGrounds > 0);

	// ---- the forge's Forge tab with the helm chosen: the action rows' grounds -------------------------------------
	// EVERY HIGHLIGHT FOLLOWS ONE RULE (ruled 2026-12-18): an action row's ground, like a piece's, reaches the bar; the
	// gap sits on the row's words inside it.
	Forge->SelectTabForTests(ECataclysmCraftTab::Forge);
	Forge->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(HelmCell)));
	LearnedFitCheckList(*this, Forge, TEXT("the forge's Forge tab"), TEXT("ActionScroll"));
	// THE FRAMED CARD, on the same tab: it reaches its column's edge and keeps its words 20 + 1 inside its frame.
	LearnedFitCheckCardFrame(*this, Forge, TEXT("the forge's Forge tab"), RuledCardPaddingPx);
	const int32 ActionGrounds =
		LearnedFitCheckGrounds(*this, Forge, TEXT("the forge's Forge tab"), TEXT("ActionScroll"));
	TestTrue(FString::Printf(TEXT("set-up: the forge's action rows' grounds were checked (%d)"), ActionGrounds),
			 ActionGrounds > 0);

	// ---- the merchant's screen, a piece chosen on Sell ----------------------------------------------------------
	UCataclysmMerchantWidget* Merchant = CreateWidget<UCataclysmMerchantWidget>(Scene.World, MerchantClass);
	if (!TestNotNull(TEXT("set-up: the merchant's screen was made from the asset"), Merchant))
	{
		return false;
	}
	Merchant->SetWorldContextForTests(Scene.World);
	Merchant->SetShiftHeldForTests(false);
	Merchant->Refresh();
	Merchant->ClickPieceForTests(0);
	LearnedFitCheckList(*this, Merchant, TEXT("the merchant's Sell tab"), TEXT("PieceScroll"));
	const int32 MerchantGrounds =
		LearnedFitCheckGrounds(*this, Merchant, TEXT("the merchant's Sell tab"), TEXT("PieceScroll"));
	TestTrue(FString::Printf(TEXT("set-up: the merchant's pieces' grounds were checked (%d)"), MerchantGrounds),
			 MerchantGrounds > 0);
	LearnedFitCheckList(*this, Merchant, TEXT("the merchant's Sell tab"), TEXT("InfoScroll"));
	// The merchant's framed card follows the card rule, 20 + 1 inside a frame at the column's edge, not the list inset.
	LearnedFitCheckCardFrame(*this, Merchant, TEXT("the merchant's Sell tab"), RuledCardPaddingPx);
	return true;
}

// ---------------------------------------------------------------------------
// 3. Every enchantment sentence wraps, and its row holds every line
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedNamesFitWrapTest,
	"Cataclysm.ForgeMockMatch.EveryEnchantmentSentenceWrapsAndItsRowHoldsEveryLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE LEARNED TAB'S ENCHANTMENT LIST (`ActionScroll`) HAS NO LINE CAP, AND NOTHING IN IT MAY BE CLIPPED (the
 * coordinating session, 2026-12-18). The widest sentence `UCataclysmForgeCraft::LearnedEnchantmentListFor` gives, by
 * Slate's measure in the row's own font, is shown on a real `WBP_CraftLine` as an `Enchantment` line, as
 * `UCataclysmForgeWidget::BuildActionButtons` shows a learned one. Then:
 * - its words wrap: `AutoWrapText` is on, as the generator builds them;
 * - and the row grows to hold every line. The width the row gives its words is the Learned tab's actions column
 *   (`ActionsColumnWidthFor`), less the scroll bar's allowance, the list's inset, and the row's padding and the empty
 *   right-hand label beside the words, all read from the widget.
 *
 * WHY THE WRAP WIDTH IS SET HERE. `AutoWrapText` wraps at the width the text block was given at its last paint, and no
 * test in this project paints a widget, so before a paint a prepass measures one long line. The test gives the words
 * that same width as `WrapTextAt`, prepasses the row, and asks that its desired height is at least the lines the
 * sentence needs at that width -- its measured width over the wrap width, rounded up, a lower bound of a word wrap's
 * count -- times the font's line height. So the height half says the row is not held to a fixed height; the wrap half
 * says the words wrap in the game. Prints "ENCHANTMENT WRAP".
 */
bool FCataclysmLearnedNamesFitWrapTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedNamesFitTest;

	TArray<FString> Sentences;
	for (const FCataclysmLearnedEnchantment& Each : UCataclysmForgeCraft::LearnedEnchantmentListFor(nullptr))
	{
		Sentences.AddUnique(Each.Text);
	}
	TestTrue(FString::Printf(TEXT("set-up: more than 50 enchantment sentences were gathered (%d)"), Sentences.Num()),
			 Sentences.Num() > 50);

	UWorld* World = LearnedFitBareWorld();
	if (!TestNotNull(TEXT("set-up: a test world was made"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCraftLine* Shown = LearnedFitMakeLine(World);
	if (!TestNotNull(TEXT("set-up: a line was made from WBP_CraftLine; tools/generate_crafting_screen_assets.py makes it"),
					 Shown))
	{
		return false;
	}
	UTextBlock* Left = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("LeftLabel")));
	const UTextBlock* Right = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("RightLabel")));
	const UPanelWidget* Pips = Cast<UPanelWidget>(Shown->GetWidgetFromName(TEXT("TierPips")));
	const UWidget* Row = Shown->GetWidgetFromName(TEXT("LineRow"));
	if (!TestNotNull(TEXT("set-up: the line has its LeftLabel"), Left)
		|| !TestNotNull(TEXT("set-up: the line has its RightLabel"), Right))
	{
		return false;
	}
	FCataclysmCraftLine Words;
	Words.Kind = ECataclysmCraftLineKind::Enchantment;
	Shown->SetLine(Words);

	// ---- the words wrap -----------------------------------------------------------------------------------------
	TestTrue(TEXT("**an enchantment's words wrap (AutoWrapText on WBP_CraftLine's LeftLabel)**"), Left->GetAutoWrapText());

	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; that an enchantment's words wrap is still checked, but "
				 "whether the row's height holds every line of the widest sentence is not checked at all"));
		return true;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	const FSlateFontInfo Font = Left->GetFont();
	FString Widest;
	float WidestPx = 0.0f;
	for (const FString& Each : Sentences)
	{
		const float Px = static_cast<float>(Measure->Measure(Each, Font).X);
		if (Px > WidestPx)
		{
			WidestPx = Px;
			Widest = Each;
		}
	}
	Words.Left = Widest;
	Shown->SetLine(Words);

	// ---- the width the row gives its words ------------------------------------------------------------------------
	float BesidePx = LearnedFitPaddingX(Row) + LearnedFitPaddingX(Left);
	if (LearnedFitIsLaidOut(Right))
	{
		BesidePx += LearnedFitPaddingX(Right)
			+ static_cast<float>(Measure->Measure(Right->GetText().ToString(), Right->GetFont()).X);
	}
	if (Shown->ArePipsShown())
	{
		BesidePx += LearnedFitPaddingX(Pips) + LearnedFitPipsWidth(Pips);
	}
	const float Column = UCataclysmForgeLayout::ActionsColumnWidthFor(ECataclysmCraftTab::Learned);
	const float WrapPx = Column - ScrollBarAllowancePx - CataclysmCraftingLook::ScrollTextInsetPx - BesidePx;
	if (!TestTrue(FString::Printf(TEXT("set-up: the row gives its words some width (%.0f px)"), WrapPx), WrapPx > 0.0f))
	{
		return false;
	}

	// ---- the row holds every line -------------------------------------------------------------------------------
	const int32 LinesNeeded = FMath::CeilToInt(WidestPx / WrapPx);
	TestTrue(FString::Printf(TEXT("set-up: the widest sentence needs more than one line (%d), or nothing is checked"),
							 LinesNeeded),
			 LinesNeeded > 1);
	const float LinePx = static_cast<float>(Measure->GetMaxCharacterHeight(Font));
	Left->SetWrapTextAt(WrapPx);
	const TSharedRef<SWidget> Slate = Shown->TakeWidget();
	Slate->SlatePrepass(1.0f);
	const float HeightPx = static_cast<float>(Slate->GetDesiredSize().Y);
	TestTrue(FString::Printf(TEXT("**the row is %.0f px high, and %d lines of %.0f need %.0f**"), HeightPx, LinesNeeded,
							 LinePx, LinesNeeded * LinePx),
			 HeightPx >= LinesNeeded * LinePx);
	AddInfo(FString::Printf(TEXT("ENCHANTMENT WRAP: \"%s\", %.0f px, wrapped at %.0f (the column %.0f, less %.0f for the "
								 "scroll bar, %.0f inset and %.0f beside the words): at least %d lines of %.0f px; the "
								 "row is %.0f px high"),
							*Widest, WidestPx, WrapPx, Column, ScrollBarAllowancePx,
							CataclysmCraftingLook::ScrollTextInsetPx, BesidePx, LinesNeeded, LinePx, HeightPx));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
