"""The forge's Change Base: a piece becomes another base of its kind, and everything else on it is kept.

The owner, 2026-12-30, "Yes, all three", to the page of 126 bases whose third question was whether the forge should turn
a piece into another base of its type for days and gold, with its random stats kept. The Crafting sheet's row,
`game/Data/ForgeOperations.csv`: Change Base, no material, 10 CR, 2 base days, Base Gold 500. `docs/DECISIONS.md` has the
entry, and `Cataclysm.ForgeBaseChange.` the automation tests that play it.

WHAT EACH CHECK HOLDS, and what would go wrong without it:

  1. the sheet's row holds the figures the forge's constants state, and the design document's table states them;
  2. every kind of armour and jewellery has five other bases and every weapon type four, alike in hands and cells, so the screen always lists a choice and
     a piece's cells in the bag never change under it;
  3. the craft writes the base and nothing else, so an affix, a socket or a level cannot be lost to it;
  4. a piece's base changes only through that craft: the bag and the worn gear refuse another base unless asked, and
     only Change Base asks;
  5. the rule refuses in its stated order, gold last, and lets a base of the piece's kind only;
  6. the screen lists the bases under one heading, every one in one pass, and a press on one chooses it.
"""
from __future__ import annotations

import collections
import csv
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

# THE SOCKET CRAFTS' COMMENT STRIPPER, FUNCTION READER AND CONSTANT READER.
import test_the_forge_adds_and_changes_sockets as sockets  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
FORGE_CPP = SOURCE / "Items" / "CataclysmForge.cpp"
ITEM_CPP = SOURCE / "Items" / "CataclysmItem.cpp"
CRAFT_CPP = SOURCE / "Player" / "CataclysmForgeCraft.cpp"
CRAFT_H = SOURCE / "Player" / "CataclysmForgeCraft.h"
LOG_CPP = SOURCE / "Player" / "CataclysmPlayLoopLog.cpp"
BAG_CPP = SOURCE / "Items" / "CataclysmInventoryComponent.cpp"
WORN_CPP = SOURCE / "Items" / "CataclysmEquipmentComponent.cpp"
LAYOUT_CPP = SOURCE / "Interface" / "CataclysmForgeLayout.cpp"
WIDGET_CPP = SOURCE / "Interface" / "CataclysmForgeWidget.cpp"
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"

code = sockets.code
body = sockets.body
constant = sockets.constant


def flat(text: str) -> str:
    return re.sub(r"\s+", " ", text)


def rows(name: str) -> list[dict]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


# --------------------------------------------------------------------------
# 1: the sheet's row, the constants and the design document
# --------------------------------------------------------------------------

def test_the_sheets_row_holds_what_the_constants_state() -> None:
    named = re.search(r'const TCHAR\* UCataclysmForge::ChangeBaseOperationRow = TEXT\("([^"]+)"\);', code(FORGE_CPP))
    assert named, "the forge no longer names Change Base's row"
    row = {each["Name"]: each for each in rows("ForgeOperations.csv")}.get(named.group(1))
    assert row is not None, f"ForgeOperations.csv has no row {named.group(1)}"
    assert row["Action"] == "Change Base"
    assert row["Materials"] == "No material", "the page said days and gold: the craft takes no material"
    assert row["CRImpact"] == "10 CR" and constant("ChangeBaseResidue") == 10
    assert float(row["BaseDays"]) == constant("ChangeBaseBaseDays") == 2
    assert float(row["BaseGold"]) == constant("GoldPerCraftDay") * constant("ChangeBaseBaseDays") == 500


def test_the_design_documents_table_states_the_row() -> None:
    line = next((each for each in GDD.read_text(encoding="utf-8").splitlines() if each.startswith("| Change Base |")), None)
    assert line is not None, "section VII's table has no Change Base row"
    cells = [cell.strip() for cell in line.strip("|").split("|")]
    assert cells[:4] == ["Change Base", "None", "10", "2"], f"the document's row reads {cells[:4]}"
    assert "500 base gold" in cells[4], "the document's row does not state the 500 base gold"


# --------------------------------------------------------------------------
# 2: every kind has a choice, and its bases are alike in hands and cells
# --------------------------------------------------------------------------

def test_every_kind_of_piece_has_its_other_bases_alike_in_hands_and_cells() -> None:
    kinds: dict[tuple[str, str], list[dict]] = collections.defaultdict(list)
    for row in rows("ItemBases.csv"):
        kinds[(row["Slot"], row["WeaponType"])].append(row)
    assert len(kinds) == 24, f"{len(kinds)} kinds of piece; the page has ten slots and fourteen weapon types"
    for kind, bases in kinds.items():
        expected = 5 if kind[1] else 6
        assert len(bases) == expected, f"{kind} has {len(bases)} bases, so its Change Base lists {len(bases) - 1}"
        shapes = {(row["Hands"], row["CellsWide"], row["CellsHigh"]) for row in bases}
        assert len(shapes) == 1, f"the bases of {kind} differ in hands or cells: {sorted(shapes)}"
    # AND THE RULE ASKS EXACTLY THOSE FIVE THINGS, so a base it lets through fits the hand and the cells the piece has.
    same = flat(body(code(ITEM_CPP), "bool UCataclysmItemModifiers::AreBasesOfOneKind("))
    for compared in ("First->Slot.Equals(Second->Slot, ESearchCase::IgnoreCase)",
                     "First->WeaponType.Equals(Second->WeaponType, ESearchCase::IgnoreCase)", "First->Hands == Second->Hands",
                     "First->CellsWide == Second->CellsWide", "First->CellsHigh == Second->CellsHigh"):
        assert compared in same, f"AreBasesOfOneKind no longer asks {compared}"


# --------------------------------------------------------------------------
# 3: the craft writes the base and nothing else
# --------------------------------------------------------------------------

def test_the_craft_writes_the_base_and_nothing_else() -> None:
    craft = flat(body(code(CRAFT_CPP), "ECataclysmForgeResult UCataclysmForgeCraft::ChangeBase("))
    # THE CHANGED PIECE IS NAMED TWICE, as the change's parameter and where its base is written, so nothing else on it
    # is written, by an assignment or by a call.
    assert "Changed.Base = Plan.ToBase;" in craft
    named = re.findall(r"\bChanged\b[.,\w ]{0,24}", craft)
    assert len(named) == 2, f"Change Base touches the piece in {named}; it may write its base only"
    assert "DoItemCraft(" in craft, "Change Base does not go through the one sequence every item craft does"
    # NO MATERIAL OF ITS OWN: the step is made with a material of none and a count of nought.
    assert 'ForgeStepOf(Target, NAME_None, 0, Plan.Gold, Effect, TEXT("Changing the base of"));' in craft
    assert "bTreeAffixNodes" not in craft, (
        "Change Base turns the empire tree's affix nodes off; they act on it as on every other item craft")


# --------------------------------------------------------------------------
# 4: a base changes only through that craft
# --------------------------------------------------------------------------

def test_the_bag_and_the_worn_gear_take_another_base_only_when_asked_and_only_of_the_kind() -> None:
    for path, signature in ((BAG_CPP, "bool UCataclysmInventoryComponent::ReplaceItemAt("),
                            (WORN_CPP, "bool UCataclysmEquipmentComponent::ReplaceEquippedAt(")):
        text = flat(body(code(path), signature))
        refused = re.search(r"if \(Changed\.Base != ([\w\[\]>-]+)\.?Base && !\(bAnotherBaseOfItsKind && "
                            r"UCataclysmItemModifiers::AreBasesOfOneKind\(UCataclysmItemModifiers::LoadBaseTable\(\), "
                            r"[\w\[\]>-]+\.?Base, Changed\.Base\)\)\) \{ return false; \}", text)
        assert refused, f"{signature} no longer refuses another base unless asked, and then one of the piece's kind"
    for header, signature in ((BAG_CPP.with_suffix(".h"), "ReplaceItemAt("), (WORN_CPP.with_suffix(".h"), "ReplaceEquippedAt(")):
        declared = flat(code(header))
        at = declared.find(f"bool {signature}")
        assert at != -1 and "bool bAnotherBaseOfItsKind = false);" in declared[at:at + 200], (
            f"{signature} takes another base unless told not to; every other craft must be refused one")


def test_only_change_base_asks_for_another_base() -> None:
    craft = code(CRAFT_CPP)
    asked = [m.start() for m in re.finditer(r"\bbAnotherBase = true;", craft)]
    assert len(asked) == 1, f"{len(asked)} crafts ask for another base; only Change Base should"
    start = craft.find("ECataclysmForgeResult UCataclysmForgeCraft::ChangeBase(")
    following = craft.find("\nECataclysmForgeResult UCataclysmForgeCraft::", start + 1)
    assert -1 < start < asked[0] < (following if following != -1 else len(craft)), "it is not Change Base that asks"
    assert "bool bAnotherBase = false;" in flat(code(CRAFT_H)), "an item craft keeps the piece's base unless it says so"
    put = flat(body(craft, "ECataclysmForgeResult UCataclysmForgeCraft::DoItemCraft("))
    assert ("Equipment->ReplaceEquippedAt(Step.Target.WornSlot, Item, Step.bAnotherBase) : "
            "Inventory->ReplaceItemAt(Step.Target.CarriedSlot, Item, Step.bAnotherBase);") in put, (
        "the one sequence no longer hands the step's switch to the bag and the worn gear")


# --------------------------------------------------------------------------
# 5: the rule's refusals, in order
# --------------------------------------------------------------------------

def test_the_rule_refuses_in_its_order_and_gold_last() -> None:
    rule = flat(body(code(FORGE_CPP), "FCataclysmForgeBaseChange UCataclysmForge::ChangeBaseOf("))
    steps = ['TEXT("There is nothing there to craft.")', 'TEXT("What that piece is cannot be found.")',
             'TEXT("That base cannot be found.")', 'TEXT("Its base is %s already.")',
             "if (!UCataclysmItemModifiers::AreBasesOfOneKind(BaseTable, Item.Base, ToBase))",
             'GoldRefusal(TEXT("Changing the base"), Out.Gold, Out.GoldHeld);', "Out.bPossible = true;"]
    places = [rule.find(step) for step in steps]
    assert -1 not in places, f"ChangeBaseOf no longer holds {[s for s, p in zip(steps, places, strict=True) if p == -1]}"
    assert places == sorted(places), "ChangeBaseOf no longer refuses in its order, the gold last"
    assert "Out.ResidueAfter = Item.Residue + ChangeBaseResidue;" in rule
    assert "Out.Days = DaysFor(Item.Residue, ChangeBaseBaseDays);" in rule
    assert "Out.Gold = Pricing.Apply(Out.Gold, NAME_None);" in rule, "the empire tree's forge gold nodes no longer act on it"
    assert "bMadeAtCreation" not in rule, "the weapon made at creation is known by its mark and its weapon type; both stay"


# --------------------------------------------------------------------------
# 6: the screen
# --------------------------------------------------------------------------

def test_the_screen_lists_every_base_of_the_kind_under_one_heading() -> None:
    layout = code(LAYOUT_CPP)
    families = flat(body(layout, "TArray<ECataclysmCraftFamily> UCataclysmForgeLayout::FamiliesOn("))
    assert ("return {ECataclysmCraftFamily::ItemLevel, ECataclysmCraftFamily::Affixes, ECataclysmCraftFamily::Residue, "
            "ECataclysmCraftFamily::Base};") in families, "Change Base is no longer the Forge tab's last group"
    assert 'TEXT("CHANGE BASE")' in layout
    listed = flat(body(layout, "TArray<FCataclysmForgeBaseAction> UCataclysmForgeLayout::BaseActionsFor("))
    assert "UCataclysmItemModifiers::BasesOfTheKindOf(BaseTable, Item.Base)" in listed, (
        "the screen no longer lists the bases the rule lets a piece become")
    assert "GearLevel" in listed, "a base's built-in stats are no longer shown at the piece's own level"
    beside = flat(body(layout, "FString UCataclysmForgeLayout::BaseStatsBeside("))
    for word in ('TEXT(", new")', 'TEXT(", as now")', 'TEXT("up")', 'TEXT("down")', 'TEXT("loses ")'):
        assert word in beside, f"the stats beside today's no longer say {word}"


def test_no_text_of_the_craft_puts_an_article_before_a_name() -> None:
    # `Cataclysm.ForgeBaseChange.NoTextPutsAnArticleBeforeABasesName` reads the finished texts over every base. This
    # one also reads the developer's log line, which no automation test can.
    article = re.compile(r"\b[Aa]n? %s")
    assert article.search('TEXT("This piece is a %s.")'), "the search finds no article where one stands"
    for path, signature in ((FORGE_CPP, "FCataclysmForgeBaseChange UCataclysmForge::ChangeBaseOf("),
                            (FORGE_CPP, "FString UCataclysmForge::ChangeBaseQuestion("),
                            (FORGE_CPP, "FString UCataclysmForge::ChangeBaseDoneText("),
                            (LAYOUT_CPP, "FString UCataclysmForgeLayout::BaseTodayLine("),
                            (CRAFT_CPP, "ECataclysmForgeResult UCataclysmForgeCraft::ChangeBase("),
                            (LOG_CPP, "FString FCataclysmPlayLoopLog::ForgeBaseChangeLine(")):
        text = body(code(path), signature)
        assert "TEXT(" in text, f"{signature} holds no text to read"
        assert not article.search(text), f"{signature} puts an article before a name: {article.search(text)}"


def test_a_press_on_a_base_asks_and_the_second_makes_it() -> None:
    widget = code(WIDGET_CPP)
    pressed = flat(body(widget, "void UCataclysmForgeWidget::HandleActionClicked("))
    asked = pressed.find("UCataclysmForge::ChangeBaseQuestion(Plan)")
    made = pressed.find("UCataclysmForgeCraft::ChangeBase(")
    assert -1 < asked < made, "a base's first press no longer asks before the second makes it"
    assert "Message = UCataclysmForge::ChangeBaseDoneText(Done) + WhatTheDaysDid();" in pressed
    said = flat(body(code(FORGE_CPP), "FString UCataclysmForge::ChangeBaseDoneText("))
    assert 'TEXT("Its base is %s now, from %s. It cost %s and %d day%s of the run.")' in said
    shown = flat(body(widget, "void UCataclysmForgeWidget::RefreshDisplay("))
    assert "ShownBaseActions = UCataclysmForgeLayout::BaseActionsFor(" in shown, (
        "the screen no longer reads the bases when it is drawn, so they would not follow the piece")
