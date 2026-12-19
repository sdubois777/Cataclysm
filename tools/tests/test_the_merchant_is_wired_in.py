"""The merchant sells through the bag's own functions, pays before it takes, and its button and screen are wired in.

WHY THIS EXISTS. Issue #48, slice S1. The automation tests `Cataclysm.Merchant.` drive the price, the sale and the
screen's presses. What no test that runs can see is:
  - the map's button and the screen's Close reaching the player controller, since a headless test has no controller;
  - the merchant reading the bag only through the inventory component's functions. The coordinating session asked for
    that on 2026-11-22, so that the inventory tabs being planned (#2849) have one place to change.

WHAT IS CHECKED:

  1. `UCataclysmMerchant::Sell` banks the gold (`AddGoldFor`) before it takes the piece (`RemoveItemAt`), and takes the
     gold back if the piece cannot be taken;
  2. neither the merchant nor its screen reads the bag's slot array: no `GetSlots`, no `.Slots`, only `ItemAt`,
     `RemoveItemAt` and `SlotCount`;
  3. the price is the same at every difficulty tier, by the owner's ruling of 2026-12-17: `SellValueOf` takes only the
     piece, and neither it, the sale nor the screen reads a difficulty tier or a gold pile;
  4. the empire map's "Merchant" button and the screen's Close call `ToggleMerchant`, and the controller counts the
     merchant's screen among the full screens.

CRAFTING SLICE 5, buying and buying back (approved by the owner on 2026-12-17). The automation tests
`Cataclysm.MerchantStock.`, `Cataclysm.MerchantBuy.`, `Cataclysm.MerchantBuyBack.` and `Cataclysm.MerchantSave.` drive
the stock, the purchases and their saving as functions. What they cannot reach is the walk's end and start in a real
level, and the order of each step against the record's writing, which the save writer gathers at the moment the bag
changes. So:

  5. a walk's end restocks before the trip to the capital, which writes the character record, at the tier the walk
     was played at;
  6. a walk's start empties the buy back list before the walk is entered and its record written;
  7. buying and buying back refuse a full bag and too little gold before any gold moves, pay before the piece moves,
     mark the stock or the list before the bag changes, and undo both if the bag refuses the piece;
  8. a sale puts itself on the buy back list before the piece leaves the bag, and puts the list back if it cannot.

THE SCREEN'S SHIFT GATE, the owner's ruling of 2026-12-17: Shift + click trades, a plain click only chooses. The
automation tests `Cataclysm.MerchantScreen.` press the screen's commands and call its click handlers with Shift
answered for them. What they cannot reach is a real Shift key, so:

  9. the screen trades in one place, `TradeChosen`, which returns before any trade when Shift is not held; the buttons'
     handlers read Shift from Slate at the click; a plain piece click and a plain confirm pass "not held".
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
MERCHANT = SOURCE / "Items" / "CataclysmMerchant.cpp"
SCREEN = SOURCE / "Interface" / "CataclysmMerchantWidget.cpp"
LAYOUT = SOURCE / "Interface" / "CataclysmMerchantLayout.cpp"
DUNGEON = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"


def code(path: pathlib.Path) -> str:
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return re.sub(r"\s+", " ", text[opening:index + 1])
    raise AssertionError(f"{signature!r} is not closed")


def test_a_sale_pays_before_it_takes_the_piece() -> None:
    sell = body(code(MERCHANT), "bool UCataclysmMerchant::Sell(")
    paid = sell.find("UCataclysmGameInstance::EarnGoldFor(WorldContext, Price, bIntoTheCharacter, Paid)")
    taken = sell.find("Bag->RemoveItemAt(CarriedSlot)")
    assert paid != -1 and taken != -1 and paid < taken, "the gold must be banked before the piece is taken"
    after = sell[taken:]
    assert "UCataclysmGameInstance::SpendGoldFor(WorldContext, Paid, bFromTheCharacter);" in after, (
        "if the piece cannot be taken, the gold must be taken back")


def test_the_bag_is_read_only_through_the_inventory_components_functions() -> None:
    for path in (MERCHANT, SCREEN):
        text = code(path)
        assert "GetSlots" not in text, f"{path.name} reads the slot array"
        assert not re.search(r"(->|\.)Slots\b", text), f"{path.name} reads the slot array"
        assert "ItemAt(" in text, f"{path.name} reads no cell through ItemAt"
    pieces = body(code(MERCHANT), "TArray<int32> UCataclysmMerchant::CarriedPiecesOf(")
    assert "UCataclysmInventoryComponent::SlotCount" in pieces and "Bag->ItemAt(Cell)" in pieces


def test_the_price_is_the_same_at_every_difficulty_tier() -> None:
    price = body(code(MERCHANT), "int64 UCataclysmMerchant::SellValueOf(const FCataclysmItem& Item)")
    sell = body(code(MERCHANT), "bool UCataclysmMerchant::Sell(")
    assert "const int64 Price = SellValueOf(Item);" in sell, "the sale must charge the price SellValueOf gives"
    for name, text in (("SellValueOf", price), ("Sell", sell), (SCREEN.name, code(SCREEN)),
                       (LAYOUT.name, code(LAYOUT))):
        for tiered in ("DifficultyTier", "TierIn(", "GoldPile", "PileGold", "GoldScaleFor"):
            assert tiered not in text, f"{name} reads {tiered}: the price is the same at every difficulty tier"
    # THE SELL PRICE IS SHOWN IN THREE PLACES, EACH FROM `SellValueOf` (crafting slice 5): the list's row
    # (`SellEntryFor`), the breakdown's sum (`SellLinesFor`), and the price the screen keeps for the preview and the
    # confirm's words.
    layout = code(LAYOUT)
    for signature in ("FCataclysmForgeEntry UCataclysmMerchantLayout::SellEntryFor(",
                      "TArray<FCataclysmCraftLine> UCataclysmMerchantLayout::SellLinesFor("):
        assert "UCataclysmMerchant::SellValueOf(" in body(layout, signature), f"{signature} does not use SellValueOf"
    # THE SCREEN ASKS WHAT THE SALE PAYS (drawbacks slice 2, 2026-12-18): `SalePayOf`, which is `SellValueOf` after the
    # character's `gold_gain`.
    assert code(SCREEN).count("UCataclysmMerchant::SalePayOf(") == 1, "the screen keeps the price in one place"
    pays = body(code(MERCHANT), "int64 UCataclysmMerchant::SalePayOf(")
    assert "SellValueOf(Item)" in pays and "GoldAfterGain(" in pays, "SalePayOf is not SellValueOf after gold_gain"
    for tiered in ("DifficultyTier", "TierIn(", "GoldPile", "PileGold", "GoldScaleFor"):
        assert tiered not in pays, f"SalePayOf reads {tiered}: the price is the same at every difficulty tier"


def test_the_button_and_the_close_reach_the_controller() -> None:
    handler = body(code(SOURCE / "Interface" / "CataclysmEmpireMapWidget.cpp"),
                   "void UCataclysmEmpireMapWidget::HandleCityClicked(")
    branch = handler[handler.find("if (Value == MerchantButtonName())"):]
    assert branch.startswith("if (Value == MerchantButtonName())"), "the click handler has no merchant branch"
    assert "Controller->ToggleMerchant();" in branch[:400]
    press = body(code(SCREEN), "bool UCataclysmMerchantWidget::Press(")
    close = press[press.find('Command == TEXT("Close")'):]
    assert "Controller->ToggleMerchant();" in close[:400]
    full = body(code(SOURCE / "Player" / "CataclysmPlayerController.cpp"),
                "bool ACataclysmPlayerController::IsAFullScreenOpen(")
    assert "MerchantScreen" in full


def in_order(text: str, *pieces: str) -> list[int]:
    """Where each piece is in `text`, after asserting each is there once and they come in this order."""
    places = []
    for piece in pieces:
        assert text.count(piece) == 1, f"expected {piece!r} once, found it {text.count(piece)} times"
        places.append(text.index(piece))
    assert places == sorted(places), f"expected in this order: {pieces!r}"
    return places


def test_a_walks_end_restocks_before_the_trip_writes_the_records() -> None:
    back = body(code(DUNGEON), "bool ACataclysmDungeonGameMode::ReturnToTheCapital()")
    in_order(back, "UCataclysmMerchant::RestockAfterAWalk(this, DifficultyTierIn(this));",
             "TravelTo(UCataclysmCharacterSelectWidget::CapitalMap)")


def test_entering_a_walk_empties_the_buy_back_list_before_the_record_is_written() -> None:
    enter = body(code(DUNGEON), "bool ACataclysmDungeonGameMode::EnterThePendingWalkIfReady()")
    in_order(enter, "UCataclysmMerchant::ForgetSalesAtAWalksStart(",
             "if (!EnterEmpireDungeon(DungeonId))",
             "Writer->NoteTrigger(ECataclysmSaveTrigger::ChangedFloor);")


def test_buying_and_buying_back_pay_before_the_piece_moves() -> None:
    text = code(MERCHANT)
    carry = body(text, "bool UCataclysmMerchant::PayAndCarry(")
    in_order(carry, "UCataclysmGameInstance::SpendGoldFor(WorldContext, Price, bFromTheCharacter)", "Commit();",
             "Bag->AddItem(Item) == INDEX_NONE", "Undo();",
             "UCataclysmGameInstance::AddGoldFor(WorldContext, Price, bIntoTheCharacter);")
    refusal = body(text, "FString UCataclysmMerchant::PaymentRefusal(")
    in_order(refusal, "Bag->IsFull()", "Held < Price")
    for signature in ("bool UCataclysmMerchant::Buy(", "bool UCataclysmMerchant::BuyBack("):
        trade = body(text, signature)
        in_order(trade, "RefusalNow(WorldContext)", "PaymentRefusal(WorldContext,", "PayAndCarry(WorldContext,")


def test_a_sale_goes_on_the_buy_back_list_before_the_piece_leaves_the_bag() -> None:
    sell = body(code(MERCHANT), "bool UCataclysmMerchant::Sell(")
    in_order(sell, "RememberSale(*State, Item, Paid);", "Bag->RemoveItemAt(CarriedSlot)",
             "State->SetMerchantBuyBack(SalesBefore);")


def test_every_trade_on_the_screen_goes_through_the_shift_gate() -> None:
    screen = code(SCREEN)
    trades = ("UCataclysmMerchant::Sell(", "UCataclysmMerchant::Buy(", "UCataclysmMerchant::BuyBack(")
    for trade in trades:
        assert screen.count(trade) == 1, f"the screen calls {trade} {screen.count(trade)} times; once, in TradeChosen"
    gate = body(screen, "bool UCataclysmMerchantWidget::TradeChosen(bool bShiftHeld)")
    shift = gate.find("if (!bShiftHeld)")
    assert shift != -1, "TradeChosen does not check Shift"
    refused = gate[shift:]
    assert refused.find("return false;") < min(refused.find(trade) for trade in trades), (
        "TradeChosen must return before any trade when Shift is not held")
    held = body(screen, "bool UCataclysmMerchantWidget::IsShiftHeld() const")
    assert "FSlateApplication::Get().GetModifierKeys().IsShiftDown()" in held, "Shift is not read from Slate"
    for handler in ("void UCataclysmMerchantWidget::HandlePieceClicked(", "void UCataclysmMerchantWidget::HandleConfirmClicked("):
        assert "IsShiftHeld()" in body(screen, handler), f"{handler} does not read Shift at the click"
    press = body(screen, "bool UCataclysmMerchantWidget::Press(const FString& Command)")
    # `code()` strips comments, so the `/*bShiftHeld*/` labels are not here: the bare true and false are.
    for command, call in (('TEXT("ShiftPiece:")', "RightChop(11)), true)"), ('TEXT("Piece:")', "RightChop(6)), false)"),
                          ('Command == TEXT("ShiftConfirm")', "TradeChosen( true)"),
                          ('Command == TEXT("Confirm")', "TradeChosen( false)")):
        at = press.find(command)
        assert at != -1 and call in press[at:at + 120], f"{command} does not pass {call}: {press[at:at + 120]}"
