// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmMerchantLayout.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE MERCHANT'S SCREEN, crafting slice 5: three tabs, Sell, Buy and Buy back, and the owner's rule of 2026-12-17 that
 * Shift + click trades and a plain click only chooses. The rules themselves (prices, stock, refusals, the save) are
 * `CataclysmMerchantTests.cpp` and `CataclysmMerchantStockTests.cpp`; these read what the screen says and does.
 *
 * WHAT IS NOT COVERED, said plainly: a real mouse click and a real Shift key. The tests press the commands the buttons
 * carry, call the buttons' own handlers (`ClickPieceForTests`, `ClickConfirmForTests`) with Shift answered by
 * `SetShiftHeldForTests`, and read the generated `WBP_Merchant` back in one test. The drawing is the window's captures.
 */
namespace CataclysmMerchantScreenTest
{
	using FLayout = UCataclysmMerchantLayout;
	using FMerchant = UCataclysmMerchant;

	/** A piece with an affix at each of `Tiers`, `Enchantments` enchantments counted and an upgrade level. */
	FCataclysmItem PieceAt(const TArray<int32>& Tiers, int32 Enchantments, int32 GearLevel)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Gloves_Handwraps"));
		Item.GearLevel = GearLevel;
		Item.EnchantmentCount = Enchantments;
		for (const int32 Tier : Tiers)
		{
			FCataclysmRolledAffix Rolled;
			Rolled.Affix = FName(*FString::Printf(TEXT("Affix_%d"), Item.Affixes.Num()));
			Rolled.Tier = Tier;
			Item.Affixes.Add(Rolled);
		}
		return Item;
	}

	/** The mock's Band of Ash: tiers 2, 3 and 2, one enchantment, +0. 700 + 500 = 1,200 gold. */
	FCataclysmItem TwelveHundred() { return PieceAt({2, 3, 2}, 1, 0); }

	struct FMerchantScreenScene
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
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
	};

	/** A world with a possessed Solo Self-Found player holding `Gold` of its own and a run; nothing carried. The same
	 *  scene `CataclysmMerchantTests.cpp` builds. */
	FMerchantScreenScene MakeScene(int64 Gold)
	{
		FMerchantScreenScene Out;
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
			Out.State->SetIdentity(TEXT("Hawker"), Partition);
			Out.State->SetOwnGold(Gold);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 48, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	/** A screen made with `NewObject`, which has no bound widgets, acting in the scene's world. */
	UCataclysmMerchantWidget* ScreenIn(const FMerchantScreenScene& Scene)
	{
		UCataclysmMerchantWidget* Screen = NewObject<UCataclysmMerchantWidget>(GetTransientPackage());
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->SetShiftHeldForTests(false);
			Screen->Refresh();
		}
		return Screen;
	}
}

// ---------------------------------------------------------------------------
// S1. Three tabs
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenTabsTest,
	"Cataclysm.MerchantScreen.ItHasThreeTabsSellBuyAndBuyBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's approval of 2026-12-17: Sell, Buy and Buy back, in that order, Sell shown first. Each tab's list has its
 * heading: "CARRIED GEAR"; "FOR SALE \u00B7 TIER N STOCK" at the stock's own tier, one above the character's; "SOLD SINCE YOUR
 * LAST WALK \u00B7 0 OF 12". A piece chosen on one tab is let go on another, whose index means a different piece.
 */
bool FCataclysmMerchantScreenTabsTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.Bag()->AddItem(TwelveHundred());
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const TArray<ECataclysmMerchantTab> Tabs = FLayout::Tabs();
	TestEqual(TEXT("**three tabs**"), Tabs.Num(), 3);
	TestTrue(TEXT("**named Sell, Buy and Buy back, in that order**"),
			 Tabs.Num() == 3 && FLayout::TabName(Tabs[0]) == TEXT("Sell") && FLayout::TabName(Tabs[1]) == TEXT("Buy")
				 && FLayout::TabName(Tabs[2]) == TEXT("Buy back"));
	TestTrue(TEXT("Sell is shown first"), Screen->Tab() == ECataclysmMerchantTab::Sell);
	TestEqual(TEXT("**the Sell list's heading**"), Screen->ListHeadingText(), FString(TEXT("CARRIED GEAR")));
	TestEqual(TEXT("one carried piece listed"), Screen->Entries().Num(), 1);
	TestTrue(TEXT("choose it"), Screen->Press(TEXT("Piece:0")));

	TestTrue(TEXT("show Buy"), Screen->Press(TEXT("Tab:Buy")));
	TestTrue(TEXT("**Buy is shown**"), Screen->Tab() == ECataclysmMerchantTab::Buy);
	TestEqual(TEXT("**the piece chosen on Sell is let go**"), Screen->ChosenIndex(), static_cast<int32>(INDEX_NONE));
	const int32 Tier = Scene.State->GetMerchantStockTier();
	TestTrue(TEXT("CONTROL: opening Buy stocked the merchant"), Tier >= 1 && Scene.State->GetMerchantStock().Num() > 0);
	TestEqual(TEXT("**the Buy list's heading names the stock's tier**"), Screen->ListHeadingText(),
			  FString::Printf(TEXT("FOR SALE \u00B7 TIER %d STOCK"), Tier));

	TestTrue(TEXT("show Buy back"), Screen->Press(TEXT("Tab:BuyBack")));
	TestEqual(TEXT("**the Buy back list's heading counts the sales kept**"), Screen->ListHeadingText(),
			  FString(TEXT("SOLD SINCE YOUR LAST WALK \u00B7 0 OF 12")));
	TestEqual(TEXT("nothing sold, nothing listed"), Screen->Entries().Num(), 0);
	TestFalse(TEXT("a tab that does not exist is not shown"), Screen->Press(TEXT("Tab:Steal")));
	TestTrue(TEXT("and the tab shown stays"), Screen->Tab() == ECataclysmMerchantTab::BuyBack);
	return true;
}

// ---------------------------------------------------------------------------
// S2. A plain click trades nothing, on any tab
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenPlainClickTest,
	"Cataclysm.MerchantScreen.APlainClickTradesNothingOnAnyTab",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-17: "It's easy to accidentally click something". On each tab, with Shift not held, a click on a
 * piece chooses it and a click on the confirm button says "Hold Shift and click to ..." and trades nothing: the piece is
 * still carried, the stock piece still for sale, the sale still kept, and the gold held is what it was. The buttons'
 * own handlers are called, so the Shift read is the one a real click makes.
 */
bool FCataclysmMerchantScreenPlainClickTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 Kept = Scene.Bag()->AddItem(TwelveHundred());
	const int32 Sold = Scene.Bag()->AddItem(PieceAt({1}, 0, 0));
	int64 Paid = 0;
	FString Said;
	if (!TestTrue(TEXT("set-up: one piece sold, for the Buy back tab"), FMerchant::Sell(Scene.World, Sold, Paid, Said)))
	{
		return false;
	}
	const int64 Gold = Scene.State->GetOwnGold();
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}

	for (const ECataclysmMerchantTab Tab : FLayout::Tabs())
	{
		const FString Name = FLayout::TabName(Tab);
		Screen->Press(TEXT("Tab:") + Name.Replace(TEXT(" "), TEXT("")));
		Screen->ClickPieceForTests(0);
		TestEqual(FString::Printf(TEXT("**%s: a plain click on a piece chooses it**"), *Name), Screen->ChosenIndex(), 0);
		Screen->ClickConfirmForTests();
		TestEqual(FString::Printf(TEXT("**%s: a plain click on the button says to hold Shift**"), *Name),
				  Screen->MessageText(), FLayout::HoldShiftText(Tab) + TEXT("."));
		TestFalse(FString::Printf(TEXT("%s: the press reports no trade"), *Name), Screen->Press(TEXT("Confirm")));
		TestEqual(FString::Printf(TEXT("**%s: no gold moved**"), *Name), Scene.State->GetOwnGold(), Gold);
	}
	TestNotNull(TEXT("**the carried piece is still carried**"), Scene.Bag()->ItemAt(Kept));
	TestTrue(TEXT("**the stock's first piece is still for sale**"),
			 Scene.State->GetMerchantStock().Num() > 0 && !Scene.State->GetMerchantStock()[0].bBought);
	TestEqual(TEXT("**the sale is still kept**"), Scene.State->GetMerchantBuyBack().Num(), 1);
	TestNull(TEXT("and nothing came back to the bag"), Scene.Bag()->ItemAt(Sold));
	return true;
}

// ---------------------------------------------------------------------------
// S3. Shift + click on the confirm button trades
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenShiftConfirmTest,
	"Cataclysm.MerchantScreen.AShiftClickOnTheConfirmButtonTrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A piece chosen with a plain click, then the confirm button clicked with Shift held, through the button's own handler:
 * the piece is sold for 1,200 gold, it is first on Buy back, and nothing is chosen after. Shift with nothing chosen says
 * to choose first and trades nothing.
 */
bool FCataclysmMerchantScreenShiftConfirmTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(400);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	const int32 Cell = Scene.Bag()->AddItem(TwelveHundred());
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->SetShiftHeldForTests(true);
	Screen->ClickConfirmForTests();
	TestEqual(TEXT("**Shift with nothing chosen says to choose first**"), Screen->MessageText(),
			  FString(TEXT("Choose a piece to sell first.")));
	TestNotNull(TEXT("and sells nothing"), Scene.Bag()->ItemAt(Cell));

	Screen->SetShiftHeldForTests(false);
	Screen->ClickPieceForTests(0);
	TestNotNull(TEXT("CONTROL: the plain click chose it and sold nothing"), Scene.Bag()->ItemAt(Cell));
	Screen->SetShiftHeldForTests(true);
	Screen->ClickConfirmForTests();
	TestNull(TEXT("**the Shift + click sold it**"), Scene.Bag()->ItemAt(Cell));
	TestEqual(TEXT("**for 1,200 gold**"), Scene.State->GetOwnGold(), static_cast<int64>(1600));
	TestEqual(TEXT("**it is on Buy back**"), Scene.State->GetMerchantBuyBack().Num(), 1);
	TestEqual(TEXT("nothing is chosen after a trade"), Screen->ChosenIndex(), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("the gold at the top"), Screen->GoldText(), FString(TEXT("1,600 gold")));
	return true;
}

// ---------------------------------------------------------------------------
// S4. Shift + click on a piece trades it
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenShiftPieceTest,
	"Cataclysm.MerchantScreen.AShiftClickOnAPieceTradesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * On Buy, a Shift + click on a stock piece buys it at once at the stock tier's price: it is in the bag, the gold is less
 * by that price, and its row says "\u00B7 bought" with no price, greyed. A Shift + click on the bought row is refused with
 * the rules' own sentence and buys nothing.
 */
bool FCataclysmMerchantScreenShiftPieceTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->Press(TEXT("Tab:Buy"));
	const int64 Price = FMerchant::BuyPriceAt(Scene.State->GetMerchantStockTier());
	if (!TestTrue(TEXT("set-up: a stock to buy from"), Screen->Entries().Num() > 0))
	{
		return false;
	}
	const FName Base = Scene.State->GetMerchantStock()[0].Item.Base;
	Screen->SetShiftHeldForTests(true);
	Screen->ClickPieceForTests(0);
	TestTrue(TEXT("**the piece is bought**"), Scene.State->GetMerchantStock()[0].bBought);
	TestEqual(TEXT("**for the tier's price**"), Scene.State->GetOwnGold(), 5000 - Price);
	const FCataclysmItem* Bought = Scene.Bag()->ItemAt(0);
	TestTrue(TEXT("**it is in the bag**"), Bought != nullptr && Bought->Base == Base);
	const FCataclysmForgeEntry& Row = Screen->Entries()[0];
	TestTrue(TEXT("**its row says bought, with no price**"), Row.Where.EndsWith(TEXT("bought")) && Row.Price.IsEmpty());
	TestTrue(TEXT("and is greyed"), Row.bGone);

	Screen->ClickPieceForTests(0);
	TestEqual(TEXT("**a Shift + click on it again is refused**"), Screen->MessageText(),
			  FString(FMerchant::BoughtAlreadyRefusal));
	TestEqual(TEXT("**and buys nothing**"), Scene.State->GetOwnGold(), 5000 - Price);
	return true;
}

// ---------------------------------------------------------------------------
// S5. The confirm button's words
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenConfirmWordsTest,
	"Cataclysm.MerchantScreen.TheConfirmButtonSaysShiftAndClick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The mocks: "Shift + click: Sell for 1,200 gold" with a piece chosen, and over the buttons "A plain click only chooses
 * a piece. Shift + click a piece or this button to sell it." With nothing chosen, "Choose a piece to sell". Each tab
 * says its own verb: Buy back's hint ends "to buy it back".
 */
bool FCataclysmMerchantScreenConfirmWordsTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.Bag()->AddItem(TwelveHundred());
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestEqual(TEXT("**nothing chosen**"), Screen->ConfirmText(), FString(TEXT("Choose a piece to sell")));
	Screen->Press(TEXT("Piece:0"));
	TestEqual(TEXT("**a piece chosen: the mock's words**"), Screen->ConfirmText(),
			  FString(TEXT("Shift + click: Sell for 1,200 gold")));
	TestEqual(TEXT("**the hint**"), Screen->HintText(),
			  FString(TEXT("A plain click only chooses a piece. Shift + click a piece or this button to sell it.")));
	TestEqual(TEXT("Buy's words"), FLayout::ConfirmText(ECataclysmMerchantTab::Buy, 850),
			  FString(TEXT("Shift + click: Buy for 850 gold")));
	TestEqual(TEXT("**Buy back's hint ends 'to buy it back'**"), FLayout::HintText(ECataclysmMerchantTab::BuyBack),
			  FString(TEXT("A plain click only chooses a piece. Shift + click a piece or this button to buy it back.")));
	TestEqual(TEXT("Buy back's button"), FLayout::ConfirmText(ECataclysmMerchantTab::BuyBack, 1200),
			  FString(TEXT("Shift + click: Buy back for 1,200 gold")));
	TestTrue(TEXT("Cancel lets the piece go"), Screen->Press(TEXT("Cancel")) && Screen->ChosenIndex() == INDEX_NONE);
	return true;
}

// ---------------------------------------------------------------------------
// S6. The sell preview and the price, line by line
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenSellPreviewTest,
	"Cataclysm.MerchantScreen.TheSellPreviewSaysUntilWhenItCanBeBoughtBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Sell tab with the mock's piece chosen, 48,250 gold held: the preview's five rows are Sell, You receive, Gold
 * after 49,450 gold, Time "no days pass", and Buy back "until your next walk begins, for the same 1,200 gold". The
 * right-hand column adds the price as the rules do: one line per affix ("tier 2 \u00D7 100 = 200"), the enchantment's 500,
 * the level's "0 \u00D7 200 = 0", and the sum "Sell price (7 affix tiers, 1 enchantment, +0)" at 1,200 gold. The card says
 * "\u00B7 carried".
 */
bool FCataclysmMerchantScreenSellPreviewTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(48250);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.Bag()->AddItem(TwelveHundred());
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->Press(TEXT("Piece:0"));
	const TArray<FCataclysmMerchantPreviewRow>& Preview = Screen->Preview();
	if (!TestEqual(TEXT("**five preview rows**"), Preview.Num(), 5))
	{
		return false;
	}
	const FString Label = Screen->Entries()[0].Label;
	TestEqual(TEXT("Sell"), Preview[0].Key + TEXT("|") + Preview[0].Value, TEXT("Sell|") + Label + TEXT(" leaves your bag"));
	TestEqual(TEXT("You receive"), Preview[1].Key + TEXT("|") + Preview[1].Value, FString(TEXT("You receive|1,200 gold")));
	TestEqual(TEXT("**Gold after**"), Preview[2].Key + TEXT("|") + Preview[2].Value, FString(TEXT("Gold after|49,450 gold")));
	TestEqual(TEXT("Time"), Preview[3].Key + TEXT("|") + Preview[3].Value, FString(TEXT("Time|no days pass")));
	TestEqual(TEXT("**Buy back: until when, and for what**"), Preview[4].Key + TEXT("|") + Preview[4].Value,
			  FString(TEXT("Buy back|until your next walk begins, for the same 1,200 gold")));

	const TArray<FCataclysmCraftLine>& Lines = Screen->InfoLines();
	TArray<FString> Rights;
	for (const FCataclysmCraftLine& Each : Lines)
	{
		if (Each.Kind != ECataclysmCraftLineKind::Heading)
		{
			Rights.Add(Each.Right);
		}
	}
	const TArray<FString> Expected = {TEXT("tier 2 \u00D7 100 = 200"), TEXT("tier 3 \u00D7 100 = 300"),
									  TEXT("tier 2 \u00D7 100 = 200"), TEXT("500"), TEXT("0 \u00D7 200 = 0"),
									  TEXT("1,200 gold")};
	TestEqual(TEXT("**the price, line by line**"), FString::Join(Rights, TEXT(" / ")), FString::Join(Expected, TEXT(" / ")));
	const FCataclysmCraftLine* Sum = Lines.FindByPredicate([](const FCataclysmCraftLine& Each)
														   { return Each.Kind == ECataclysmCraftLineKind::Sum; });
	TestTrue(TEXT("**the sum line**"),
			 Sum != nullptr && Sum->Left == TEXT("Sell price (7 affix tiers, 1 enchantment, +0)"));
	TestTrue(TEXT("the card says carried"), Screen->Card().Sub.EndsWith(TEXT("\u00B7 carried")));
	TestEqual(TEXT("the column's note"), Screen->ColumnNoteText(), FString(TEXT("The same price at every difficulty tier.")));
	return true;
}

// ---------------------------------------------------------------------------
// S7. Buy: the tier, the chances and the price; nothing else
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenBuyTabTest,
	"Cataclysm.MerchantScreen.TheBuyTabShowsTheTierChancesAndPriceAndHidesTheRest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-17: rarity and affixes are unknown until bought. Each stock row shows its base's name in the
 * unknown colour and the tier's price. The chosen piece's card is "<Base> +?" and "\u00B7 rarity unknown", and every line
 * under its headings is "?", so nothing rolled shows. The right-hand column names the tier, no magic find, and the
 * rarity chances at that tier: Everyday to Mythical, then "Ascendant and above", the names in their colours. A chance
 * is written with one decimal place from 1%, two below, and "under 0.01%" below 0.005%.
 */
bool FCataclysmMerchantScreenBuyTabTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->Press(TEXT("Tab:Buy"));
	const int32 Tier = Scene.State->GetMerchantStockTier();
	const FString Price = FLayout::GoldText(FMerchant::BuyPriceAt(Tier));
	const TArray<FCataclysmMerchantStockPiece>& Stock = Scene.State->GetMerchantStock();
	if (!TestEqual(TEXT("set-up: one row per stock piece"), Screen->Entries().Num(), Stock.Num()) || Stock.Num() == 0)
	{
		return false;
	}
	int32 Plain = 0;
	for (int32 Index = 0; Index < Stock.Num(); ++Index)
	{
		const FCataclysmForgeEntry& Row = Screen->Entries()[Index];
		Plain += Row.Name == FLayout::BaseNameOf(Stock[Index].Item) && Row.Price == Price
			&& Row.Colour.Equals(CataclysmCraftingLook::Material()) ? 1 : 0;
	}
	TestEqual(TEXT("**every row: the base's name, in the unknown colour, at the tier's price**"), Plain, Stock.Num());

	Screen->Press(TEXT("Piece:0"));
	const FCataclysmCraftCard& Card = Screen->Card();
	TestEqual(TEXT("**the card's name**"), Card.Name, FLayout::BaseNameOf(Stock[0].Item) + TEXT(" +?"));
	TestTrue(TEXT("**rarity unknown**"), Card.Sub.EndsWith(TEXT("\u00B7 rarity unknown")));
	int32 Shown = 0;
	for (const FCataclysmCraftLine& Each : Card.Lines)
	{
		Shown += Each.Kind != ECataclysmCraftLineKind::Heading && Each.Left != TEXT("?") ? 1 : 0;
	}
	TestEqual(TEXT("**nothing rolled is on the card**"), Shown, 0);

	const TArray<FCataclysmCraftLine>& Info = Screen->InfoLines();
	TestTrue(TEXT("**the tier is named**"), Info.ContainsByPredicate([Tier](const FCataclysmCraftLine& Each)
		{ return Each.Left == FString::Printf(TEXT("As a drop at difficulty tier %d"), Tier); }));
	TestTrue(TEXT("no magic find"), Info.ContainsByPredicate([](const FCataclysmCraftLine& Each)
		{ return Each.Left == TEXT("Magic find") && Each.Right == TEXT("none"); }));
	TestTrue(TEXT("**the chances' heading**"), Info.ContainsByPredicate([Tier](const FCataclysmCraftLine& Each)
		{ return Each.Left == FString::Printf(TEXT("RARITY CHANCES AT TIER %d"), Tier); }));
	const TArray<FCataclysmCraftLine> Odds = FLayout::OddsLinesFor(Tier);
	TestEqual(TEXT("**seven odds rows: Everyday to Mythical, then Ascendant and above**"), Odds.Num(), 7);
	TestTrue(TEXT("the first and last"), Odds.Num() == 7 && Odds[0].Left == TEXT("Everyday")
		&& Odds[6].Left == TEXT("Ascendant and above"));
	TestTrue(TEXT("each name has a colour"), !Odds.ContainsByPredicate([](const FCataclysmCraftLine& Each)
		{ return !Each.LeftColour.IsSet(); }));
	TestEqual(TEXT("one decimal place from 1%"), FLayout::ChanceText(0.5f), FString(TEXT("50.0%")));
	TestEqual(TEXT("two below it"), FLayout::ChanceText(0.004f), FString(TEXT("0.40%")));
	TestEqual(TEXT("**'under 0.01%' below 0.005%**"), FLayout::ChanceText(0.00001f), FString(TEXT("under 0.01%")));
	TestEqual(TEXT("the preview's first row"), Screen->Preview().Num() > 0 ? Screen->Preview()[0].Value : FString(),
			  FLayout::BaseNameOf(Stock[0].Item) + TEXT(", revealed in your bag"));
	return true;
}

// ---------------------------------------------------------------------------
// S8. Buy back: newest first
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenBuyBackTest,
	"Cataclysm.MerchantScreen.TheBuyBackTabListsSalesNewestFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two pieces sold through the screen, a +0 and then a +3. Buy back lists the +3 first, "\u00B7 2 OF 12", each at the price
 * it sold for, and its card says "\u00B7 sold". A Shift + click on the first buys back the +3: it is in the bag again and
 * the gold it sold for is paid back.
 */
bool FCataclysmMerchantScreenBuyBackTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	FMerchantScreenScene Scene = MakeScene(0);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.Bag()->AddItem(PieceAt({1}, 0, 0));
	Scene.Bag()->AddItem(PieceAt({1}, 0, 3));
	UCataclysmMerchantWidget* Screen = ScreenIn(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	TestTrue(TEXT("sell the +0"), Screen->Press(TEXT("ShiftPiece:0")));
	TestTrue(TEXT("then the +3"), Screen->Press(TEXT("ShiftPiece:0")));
	const int64 Held = Scene.State->GetOwnGold();
	TestEqual(TEXT("CONTROL: 100 and 700 gold"), Held, static_cast<int64>(800));

	Screen->Press(TEXT("Tab:BuyBack"));
	TestEqual(TEXT("**two kept**"), Screen->ListHeadingText(), FString(TEXT("SOLD SINCE YOUR LAST WALK \u00B7 2 OF 12")));
	if (!TestEqual(TEXT("two rows"), Screen->Entries().Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("**the newest, the +3, first**"), Screen->Entries()[0].Label.EndsWith(TEXT("+3")));
	TestEqual(TEXT("**at the price it sold for**"), Screen->Entries()[0].Price, FString(TEXT("700 gold")));
	TestTrue(TEXT("the +0 second"), Screen->Entries()[1].Label.EndsWith(TEXT("+0")));
	Screen->Press(TEXT("Piece:0"));
	TestTrue(TEXT("the card says sold"), Screen->Card().Sub.EndsWith(TEXT("\u00B7 sold")));
	TestTrue(TEXT("**buy it back with Shift**"), Screen->Press(TEXT("ShiftPiece:0")));
	const FCataclysmItem* Back = Scene.Bag()->ItemAt(0);
	TestTrue(TEXT("**the +3 is in the bag again**"), Back != nullptr && Back->GearLevel == 3);
	TestEqual(TEXT("**its price paid back**"), Scene.State->GetOwnGold(), static_cast<int64>(100));
	TestEqual(TEXT("one sale kept"), Screen->Entries().Num(), 1);
	return true;
}

// ---------------------------------------------------------------------------
// S9. The generated WBP_Merchant
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMerchantScreenGeneratedAssetTest,
	"Cataclysm.MerchantScreen.TheGeneratedScreenFillsItsBoundWidgets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The generated `WBP_Merchant` (`tools/generate_crafting_screen_assets.py`) holds every widget the class binds, at the
 * path the player controller opens, and the class fills them: three tabs, the shown one alone underlined; each piece
 * row draws its price; the confirm's label says the trade; and the preview shows five rows on Sell and four on Buy.
 * Every other test here makes the class with `NewObject`, which has no bound widgets. Prints "GENERATED".
 */
bool FCataclysmMerchantScreenGeneratedAssetTest::RunTest(const FString&)
{
	using namespace CataclysmMerchantScreenTest;
	const TSubclassOf<UCataclysmMerchantWidget> ScreenClass = TSoftClassPtr<UCataclysmMerchantWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_Merchant.WBP_Merchant_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_Merchant loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}
	FMerchantScreenScene Scene = MakeScene(5000);
	ON_SCOPE_EXIT { if (Scene.World) { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); } };
	if (!TestTrue(TEXT("set-up: the scene"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.Bag()->AddItem(TwelveHundred());
	UCataclysmMerchantWidget* Screen = CreateWidget<UCataclysmMerchantWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->SetShiftHeldForTests(false);
	Screen->Refresh();
	TestEqual(TEXT("**the tab row holds the three tabs**"), Screen->TabsInTheRowForTests(), 3);
	TestEqual(TEXT("**Sell, shown first, alone is underlined**"), Screen->UnderlinedTabForTests(), 0);
	TestEqual(TEXT("**the piece row draws its price**"), Screen->PiecePriceForTests(0), FString(TEXT("1,200 gold")));
	TestEqual(TEXT("nothing chosen: no preview rows"), Screen->PreviewRowsShownForTests(), 0);
	Screen->ClickPieceForTests(0);
	const FString Words = Screen->ConfirmLabelForTests();
	TestEqual(TEXT("**the confirm's label**"), Words, FString(TEXT("Shift + click: Sell for 1,200 gold")));
	TestEqual(TEXT("**five preview rows on Sell**"), Screen->PreviewRowsShownForTests(), 5);
	Screen->Press(TEXT("Tab:Buy"));
	TestEqual(TEXT("after Buy is pressed, it alone is underlined"), Screen->UnderlinedTabForTests(), 1);
	Screen->ClickPieceForTests(0);
	TestEqual(TEXT("**four preview rows on Buy**"), Screen->PreviewRowsShownForTests(), 4);
	AddInfo(FString::Printf(TEXT("GENERATED: %d tabs; the confirm's label reads '%s'"), Screen->TabsInTheRowForTests(),
							*Words));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
