// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmCraftLine.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Rendering/SlateRenderer.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AN ENCHANTMENT'S DRAWBACK GOES ON THE LINE BELOW ITS BENEFIT WHEN THE TWO DO NOT FIT ON ONE LINE (the owner's report,
 * 2026-12-19): two tests in the `Cataclysm.ForgeEnchantmentLine.` group.
 *
 * THE FAULT. An enchantment on an item card is one `WBP_CraftLine`: the benefit in `LeftLabel`, which fills the row and
 * wraps, and the drawback in `RightLabel`, which takes its own width and does not wrap. A long drawback took the row's
 * width and left the benefit almost none, and the wrapped benefit drew over it. Every crafting tab's card and the
 * merchant's card use this line.
 *
 * WHAT EACH TEST CHECKS.
 * - A PART THAT ALWAYS RUNS, with stated widths and no font measure (the coordinating session's condition, 2026-12-19):
 *   `UCataclysmCraftLine::DrawbackFitsBeside` and `ArrangeDrawbackFor` for 300 px and 280 px in a 520 px row ("below")
 *   or 150 px and 120 px in the same row ("beside"), and which label then holds the drawback. Also that a line not yet
 *   laid out starts with its drawback below, so its first frame cannot overlap.
 * - A MEASURED PART: real enchantment texts, measured by Slate in the line's own fonts, placed by `ArrangeDrawback` for
 *   the row an item card gives a line on the Forge tab. Skipped, and reported as skipped, when Slate has no renderer.
 *
 * THE ROW'S WIDTH. The card column (`UCataclysmForgeLayout::CardColumnWidthFor`, 560 px on every tab but Learned) less
 * the framed card's own padding each side, 21 px (`CARD_PADDING_X` + `CARD_FRAME`, 20 + 1), as
 * `CataclysmLearnedNamesFitTests.cpp` rules it (`RuledCardPaddingPx`): `UCataclysmForgeWidget::BuildCard` adds the card's
 * lines to `CardLines` with no padding of their own.
 */
namespace CataclysmForgeEnchantmentLineTest
{
	/** The framed card's padding each side, ruled and written here rather than read. */
	constexpr float CardPaddingPx = 21.0f;

	/** The stated widths of the always-run part. */
	constexpr float StatedRowPx = 520.0f;

	/** A pair as long as the owner's: two rows of the enchantment tables, rolled. */
	const TCHAR* LongBenefit = TEXT("For every unique Cataclysm boss defeated, gain 7% more damage permanently");
	const TCHAR* LongDrawback = TEXT("Killing an enemy triggers a 1.5 second global cooldown on all your skills");

	/** A short pair: two of the shortest rows of the same tables, rolled. */
	const TCHAR* ShortBenefit = TEXT("Gain 7 class points");
	const TCHAR* ShortDrawback = TEXT("Cannot block");

	/** A world with this project's game instance, for a widget made from a Blueprint; the caller destroys it. */
	UWorld* EnchantmentLineWorld()
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
		if (World)
		{
			World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		}
		return World;
	}

	/** A `WBP_CraftLine` made in `World`, or null. */
	UCataclysmCraftLine* EnchantmentLineMake(UWorld* World)
	{
		const TSubclassOf<UCataclysmCraftLine> LineClass = TSoftClassPtr<UCataclysmCraftLine>(
			FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftLine.WBP_CraftLine_C"))).LoadSynchronous();
		return LineClass && World ? CreateWidget<UCataclysmCraftLine>(World, LineClass) : nullptr;
	}

	/** Shows `Benefit` and `Drawback` on `Shown` as an item card shows an enchantment. */
	void EnchantmentLineShow(UCataclysmCraftLine* Shown, const TCHAR* Benefit, const TCHAR* Drawback)
	{
		FCataclysmCraftLine Words;
		Words.Kind = ECataclysmCraftLineKind::Enchantment;
		Words.Left = Benefit;
		Words.Right = Drawback;
		Shown->SetLine(Words);
	}

	/** The width a card's line has on the Forge tab. */
	float EnchantmentLineRowPx()
	{
		return UCataclysmForgeLayout::CardColumnWidthFor(ECataclysmCraftTab::Forge) - 2.0f * CardPaddingPx;
	}

	/** Checks the line holds `Drawback` below the benefit, `RightLabel` collapsed. */
	void EnchantmentLineTestBelow(FAutomationTestBase& Test, const UCataclysmCraftLine* Shown, const TCHAR* Drawback,
								  const TCHAR* When)
	{
		Test.TestTrue(FString::Printf(TEXT("**%s: the drawback is on the line below the benefit**"), When),
					  Shown->IsDrawbackBelow());
		Test.TestFalse(FString::Printf(TEXT("**%s: RightLabel is collapsed, so nothing is drawn beside the benefit**"),
									   When),
					   Shown->IsRightShown());
		Test.TestEqual(FString::Printf(TEXT("%s: the line below holds the drawback"), When), Shown->DrawbackBelowShown(),
					   FString(Drawback));
		Test.TestTrue(FString::Printf(TEXT("%s: the line below is in the drawback's colour"), When),
					  Shown->DrawbackBelowColourShown().Equals(CataclysmCraftingLook::Drawback()));
	}

	/** Checks the line holds `Drawback` beside the benefit in `RightLabel`, the line below collapsed. */
	void EnchantmentLineTestBeside(FAutomationTestBase& Test, const UCataclysmCraftLine* Shown, const TCHAR* Drawback,
								   const TCHAR* When)
	{
		Test.TestTrue(FString::Printf(TEXT("**%s: the drawback is beside the benefit, in RightLabel**"), When),
					  Shown->IsRightShown());
		Test.TestFalse(FString::Printf(TEXT("**%s: the line below is collapsed**"), When), Shown->IsDrawbackBelow());
		Test.TestEqual(FString::Printf(TEXT("%s: RightLabel holds the drawback"), When), Shown->LineShown().Right,
					   FString(Drawback));
		Test.TestTrue(FString::Printf(TEXT("%s: RightLabel is in the drawback's colour"), When),
					  Shown->RightColourShown().Equals(CataclysmCraftingLook::Drawback()));
	}
}

// ---------------------------------------------------------------------------
// 1. A long benefit and a long drawback: the drawback goes below
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeEnchantmentLineLongTest,
	"Cataclysm.ForgeEnchantmentLine.ALongBenefitAndALongDrawbackPutTheDrawbackOnTheLineBelow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The owner's case. Prints "ENCHANTMENT LINE LONG" with the measured widths. */
bool FCataclysmForgeEnchantmentLineLongTest::RunTest(const FString&)
{
	using namespace CataclysmForgeEnchantmentLineTest;

	UWorld* World = EnchantmentLineWorld();
	if (!TestNotNull(TEXT("set-up: a test world was made"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCraftLine* Shown = EnchantmentLineMake(World);
	if (!TestNotNull(TEXT("set-up: a line was made from WBP_CraftLine"), Shown))
	{
		return false;
	}
	EnchantmentLineShow(Shown, LongBenefit, LongDrawback);
	TestEqual(TEXT("the line's drawback is still read back as its right-hand words"), Shown->LineShown().Right,
			  FString(LongDrawback));
	EnchantmentLineTestBelow(*this, Shown, LongDrawback, TEXT("before the row's width is known"));

	// ---- always run: stated widths --------------------------------------------------------------------------------
	TestFalse(TEXT("**300 px and 280 px, with the 12 px gap, do not fit in a 520 px row**"),
			  UCataclysmCraftLine::DrawbackFitsBeside(300.0f, 280.0f, StatedRowPx));
	Shown->ArrangeDrawbackFor(300.0f, 280.0f, StatedRowPx);
	EnchantmentLineTestBelow(*this, Shown, LongDrawback, TEXT("300 px and 280 px in a 520 px row"));

	// ---- measured: the real texts in the line's own fonts ---------------------------------------------------------
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; the stated widths' layout is still checked, but where "
				 "the real long pair's drawback goes on an item card is not checked at all"));
		return true;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const UTextBlock* Left = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("LeftLabel")));
	const UTextBlock* Right = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("RightLabel")));
	if (!TestNotNull(TEXT("set-up: the line has its LeftLabel"), Left)
		|| !TestNotNull(TEXT("set-up: the line has its RightLabel"), Right))
	{
		return false;
	}
	const float RowPx = EnchantmentLineRowPx();
	const float BenefitPx = static_cast<float>(Measure->Measure(LongBenefit, Left->GetFont()).X);
	const float DrawbackPx = static_cast<float>(Measure->Measure(LongDrawback, Right->GetFont()).X);
	TestTrue(FString::Printf(TEXT("set-up: the long pair needs %.0f px (benefit %.0f, gap %.0f, drawback %.0f), more than "
								  "the %.0f px row"),
							 BenefitPx + UCataclysmCraftLine::DrawbackGapPx + DrawbackPx, BenefitPx,
							 UCataclysmCraftLine::DrawbackGapPx, DrawbackPx, RowPx),
			 BenefitPx + UCataclysmCraftLine::DrawbackGapPx + DrawbackPx > RowPx);
	Shown->ArrangeDrawback(RowPx);
	EnchantmentLineTestBelow(*this, Shown, LongDrawback, TEXT("the long pair on an item card's row"));
	AddInfo(FString::Printf(TEXT("ENCHANTMENT LINE LONG: benefit %.0f px, drawback %.0f px, row %.0f px (the column %.0f "
								 "less %.0f padding each side): below"),
							BenefitPx, DrawbackPx, RowPx, UCataclysmForgeLayout::CardColumnWidthFor(ECataclysmCraftTab::Forge),
							CardPaddingPx));
	return true;
}

// ---------------------------------------------------------------------------
// 2. A short benefit and a short drawback: the drawback stays beside
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeEnchantmentLineShortTest,
	"Cataclysm.ForgeEnchantmentLine.AShortBenefitAndAShortDrawbackStayOnOneLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The mocks' layout, kept where it fits; and every other kind of line keeps RightLabel. Prints "ENCHANTMENT LINE
 *  SHORT" with the measured widths. */
bool FCataclysmForgeEnchantmentLineShortTest::RunTest(const FString&)
{
	using namespace CataclysmForgeEnchantmentLineTest;

	UWorld* World = EnchantmentLineWorld();
	if (!TestNotNull(TEXT("set-up: a test world was made"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCraftLine* Shown = EnchantmentLineMake(World);
	if (!TestNotNull(TEXT("set-up: a line was made from WBP_CraftLine"), Shown))
	{
		return false;
	}
	EnchantmentLineShow(Shown, ShortBenefit, ShortDrawback);
	EnchantmentLineTestBelow(*this, Shown, ShortDrawback, TEXT("before the row's width is known"));

	// ---- always run: stated widths --------------------------------------------------------------------------------
	TestTrue(TEXT("**150 px and 120 px, with the 12 px gap, fit in a 520 px row**"),
			 UCataclysmCraftLine::DrawbackFitsBeside(150.0f, 120.0f, StatedRowPx));
	Shown->ArrangeDrawbackFor(150.0f, 120.0f, StatedRowPx);
	EnchantmentLineTestBeside(*this, Shown, ShortDrawback, TEXT("150 px and 120 px in a 520 px row"));

	// ---- always run: a line of another kind keeps RightLabel and has no line below ---------------------------------
	FCataclysmCraftLine Other;
	Other.Kind = ECataclysmCraftLineKind::Line;
	Other.Left = TEXT("Socket");
	Other.Right = TEXT("empty");
	Shown->SetLine(Other);
	TestTrue(TEXT("a plain line shows its note in RightLabel"), Shown->IsRightShown());
	TestFalse(TEXT("a plain line has no line below"), Shown->IsDrawbackBelow());
	Shown->ArrangeDrawbackFor(300.0f, 280.0f, StatedRowPx);
	TestTrue(TEXT("a plain line keeps its note in RightLabel whatever the widths"), Shown->IsRightShown());

	// ---- measured: the real texts in the line's own fonts ---------------------------------------------------------
	EnchantmentLineShow(Shown, ShortBenefit, ShortDrawback);
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("no Slate renderer, so no font can be measured; the stated widths' layout is still checked, but where "
				 "the real short pair's drawback goes on an item card is not checked at all"));
		return true;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const UTextBlock* Left = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("LeftLabel")));
	const UTextBlock* Right = Cast<UTextBlock>(Shown->GetWidgetFromName(TEXT("RightLabel")));
	if (!TestNotNull(TEXT("set-up: the line has its LeftLabel"), Left)
		|| !TestNotNull(TEXT("set-up: the line has its RightLabel"), Right))
	{
		return false;
	}
	const float RowPx = EnchantmentLineRowPx();
	const float BenefitPx = static_cast<float>(Measure->Measure(ShortBenefit, Left->GetFont()).X);
	const float DrawbackPx = static_cast<float>(Measure->Measure(ShortDrawback, Right->GetFont()).X);
	TestTrue(FString::Printf(TEXT("set-up: the short pair needs %.0f px (benefit %.0f, gap %.0f, drawback %.0f), within "
								  "the %.0f px row"),
							 BenefitPx + UCataclysmCraftLine::DrawbackGapPx + DrawbackPx, BenefitPx,
							 UCataclysmCraftLine::DrawbackGapPx, DrawbackPx, RowPx),
			 BenefitPx > 0.0f && DrawbackPx > 0.0f && BenefitPx + UCataclysmCraftLine::DrawbackGapPx + DrawbackPx <= RowPx);
	Shown->ArrangeDrawback(RowPx);
	EnchantmentLineTestBeside(*this, Shown, ShortDrawback, TEXT("the short pair on an item card's row"));
	AddInfo(FString::Printf(TEXT("ENCHANTMENT LINE SHORT: benefit %.0f px, drawback %.0f px, row %.0f px: beside"),
							BenefitPx, DrawbackPx, RowPx));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
