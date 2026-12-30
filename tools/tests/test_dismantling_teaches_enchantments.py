"""Crafting slice 4, issue #2919: dismantling teaches enchantments, and the Enchanter imprints a chosen, learned one.

The coordinating session's rulings of 2026-12-17 are recorded in `docs/DECISIONS.md`, and the owner's change to them of
2026-12-27: a set's enchantment is learned as any other. The Unreal group
`Cataclysm.LearnedEnchantments.` measures them; these checks hold the statements those tests reach, so an edit that
moves one is seen without a build.
"""
from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
FORGE_CPP = SOURCE / "Items" / "CataclysmForge.cpp"
FORGE_H = SOURCE / "Items" / "CataclysmForge.h"
DROP_CPP = SOURCE / "Items" / "CataclysmDropRoll.cpp"
CRAFT_CPP = SOURCE / "Player" / "CataclysmForgeCraft.cpp"
WIDGET_CPP = SOURCE / "Interface" / "CataclysmForgeWidget.cpp"
RECORDS_H = SOURCE / "Save" / "CataclysmSaveRecords.h"
GATHER_CPP = SOURCE / "Save" / "CataclysmSaveGather.cpp"
APPLY_CPP = SOURCE / "Save" / "CataclysmSaveApply.cpp"
FIXTURES = REPO_ROOT / "game" / "Tests" / "SaveFixtures"


def code(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def body(text: str, signature: str) -> str:
    """The braces after `signature`, which must appear once."""
    assert text.count(signature) == 1, f"{signature} appears {text.count(signature)} times"
    start = text.index("{", text.index(signature))
    depth, index = 0, start
    while True:
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        index += 1
        if depth == 0:
            return text[start:index]


def test_a_set_is_learned_by_the_one_row_its_pieces_carry() -> None:
    rule = body(code(FORGE_CPP), "bool UCataclysmForge::IsLearnableEnchantment(")
    assert "UCataclysmDropRoll::IsTheRowASetIsHeldBy(Positive, PositiveTable)" in rule, (
        "a set's enchantment is not learnable, or its 6- and 10-piece rows, which no piece carries, are")
    chosen = body(code(DROP_CPP), "bool UCataclysmDropRoll::DrawChosenPair(")
    assert chosen.find("SetDrawbackFor(") != -1, "a chosen set's enchantment no longer takes the set's own drawback"
    assert chosen.find("SetDrawbackFor(") < chosen.find("DrawNegativeFor("), "a set's drawback is drawn before it is looked up"


def test_the_dismantle_plans_the_enchantments_it_teaches_and_learns_them_once_done() -> None:
    craft = code(CRAFT_CPP)
    # THE PLAN OF A PIECE IS ONE FUNCTION, for the forge's bag and for a drop that Auto-Loot dismantles (2026-12-30).
    assert "return DismantlePlanOf(WorldContext, " in body(
        craft, "FCataclysmForgeDismantle UCataclysmForgeCraft::DismantlePlanFor(")
    plan = body(craft, "FCataclysmForgeDismantle UCataclysmForgeCraft::DismantlePlanOf(")
    assert "Plan.TeachesEnchantments = UCataclysmForge::EnchantmentsTaughtByDismantling(" in plan
    dismantle = body(craft, "ECataclysmForgeResult UCataclysmForgeCraft::Dismantle(")
    learned = dismantle.find("LearnWhatTheForgeTaught(WorldContext, Done.Teaches, Done.TeachesEnchantments);")
    assert learned != -1, "a dismantle no longer learns the enchantments it teaches"
    assert dismantle.find("PutEverythingBack();") < learned, "a dismantle learns before its last way to fail"


def test_the_chosen_craft_reads_the_record_and_the_random_imprint_does_not() -> None:
    craft = code(CRAFT_CPP)
    chosen = body(craft, "FCataclysmForgeEnchantmentWork UCataclysmForgeCraft::ChosenEnchantmentPlanFor(")
    assert "LearnedEnchantmentsFor(WorldContext)" in chosen, "the chosen craft no longer reads what is learned"
    random = body(craft, "FCataclysmForgeEnchantmentWork UCataclysmForgeCraft::ImprintPlanFor(")
    assert "Learned" not in random, "the random Imprint reads what is learned; it draws from every enchantment"
    candidates = body(code(FORGE_CPP), "TArray<FName> UCataclysmForge::ChosenEnchantmentCandidatesFor(")
    assert "UCataclysmDropRoll::EnchantmentRowWeightOn(*Enchantment, Slot, &Favoured) <= 0.0f" in candidates, (
        "a piece is offered a row a drop on it could not roll")


def test_both_imprints_take_the_same_pieces_by_one_check() -> None:
    forge = code(FORGE_CPP)
    for signature in ("FCataclysmForgeEnchantmentWork UCataclysmForge::ImprintOf(",
                      "FCataclysmForgeEnchantmentWork UCataclysmForge::ChosenEnchantmentOf("):
        assert "CataclysmForgeImprintPieces::PieceTakesAnImprint(Item, GearRarityTable, Out)" in body(forge, signature), (
            f"{signature} no longer calls the one piece check both imprints share")


def test_the_chosen_drawback_and_the_changed_drawback_are_drawn_by_one_rule() -> None:
    drop = code(DROP_CPP)
    change = body(drop, "bool UCataclysmDropRoll::DrawReplacementNegative(")
    assert "DrawNegativeFor(" in change, "the Change Enchantment Negative no longer draws by the shared rule"
    chosen = body(drop, "bool UCataclysmDropRoll::DrawChosenPair(")
    assert "DrawNegativeFor(" in chosen, "the chosen craft's drawback is not drawn by the shared rule"
    # THE FLOOR IS `DrawDrawbackFor`'S SINCE SLOT-SPECIFIC ENCHANTMENTS (2026-12-17), which the drop calls too.
    rule = body(drop, "FName UCataclysmDropRoll::DrawNegativeFor(")
    assert "DrawDrawbackFor(PositiveWeight, NegativesByWeight, Weights, Taken, Slot, Stream)" in rule, (
        "the two crafts' drawback is not drawn by the drop's drawback rule")
    floor = body(drop, "FName UCataclysmDropRoll::DrawDrawbackFor(")
    assert "UntakenIn(0, BenefitBand, Options);" in floor and floor.count("UntakenIn(") == 1, (
        "a drawback can be drawn above its benefit's weight")


def test_the_chosen_craft_costs_what_the_ruling_says() -> None:
    header = code(FORGE_H)
    for line in ("static constexpr float ChosenEnchantmentResidue = 10.0f;",
                 "static constexpr int32 ChosenEnchantmentBaseDays = 4;"):
        assert line in header, f"{line} is gone; the slice 4 ruling sets it"
    assert "ChosenEnchantmentBaseGold" not in header, "the chosen craft has a gold of its own again, apart from its days"
    assert 'TEXT("Operation_Chosen_Enchantment")' in code(FORGE_CPP)
    assert "BaseGoldOf(ChosenEnchantmentOperationRow, BaseGoldFor(ChosenEnchantmentBaseDays))" in code(FORGE_CPP), (
        "the chosen craft's gold no longer falls back on its days' price, as every craft's does")


def test_the_enchanter_offers_what_is_learned_and_does_the_chosen_craft() -> None:
    widget = code(WIDGET_CPP)
    assert "OfferedEnchantments = UCataclysmForgeCraft::ChosenEnchantmentsFor(Context(), *Item);" in widget
    assert "UCataclysmForgeCraft::ImprintChosen(Context(), ChosenTarget, EnchantmentWork.Positive" in widget
    assert "UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Context(), ChosenTarget, EnchantmentWork.Positive)" in widget



def test_the_line_of_what_fits_is_in_the_note_the_crafting_screen_draws() -> None:
    """The crafting screen draws `CardNote` in its `DetailLabel`, not `Detail` (crafting screen slice 2a). The line
    saying how many learned enchantments fit the piece, or that none does, must reach it. Since 2026-12-18 the note no longer starts with the forge's sentence about
    raising the piece (the mock comparison took it off the card), so that line is the whole note, not an addition."""
    widget = code(WIDGET_CPP)
    assert "DetailLabel->SetText(FText::FromString(CardNote));" in widget, "the screen no longer draws CardNote"
    refresh = body(widget, "void UCataclysmForgeWidget::RefreshDisplay()")
    assert "CardNote = Fitting;" in refresh, "the line of what fits never reaches the drawn note"

def test_both_records_save_the_enchantments_and_the_character_carries_its_own() -> None:
    records = code(RECORDS_H)
    declared = re.findall(r"UPROPERTY\(SaveGame[^)]*\)\s*TArray<FName> LearnedEnchantments;", records)
    assert len(declared) == 2, f"{len(declared)} records save LearnedEnchantments; the account and the character do"
    assert "Record.LearnedEnchantments = State->GetOwnLearnedEnchantments();" in code(GATHER_CPP)
    assert "State->SetOwnLearnedEnchantments(Record.LearnedEnchantments);" in code(APPLY_CPP)


def test_the_fixtures_hold_the_field_after_the_affix_record() -> None:
    """The engine writes properties in declaration order, and the fixture rule writes a fixture back and compares it
    exactly, so the field follows `LearnedAffixTiers` in both files."""
    for name in ("Account_v8.json", "Character_v19.json"):
        text = (FIXTURES / name).read_text(encoding="utf-8")
        affixes = text.find('"LearnedAffixTiers": {')
        enchantments = text.find('"LearnedEnchantments": [')
        assert affixes != -1 and enchantments != -1, f"{name} lacks one of the two records"
        assert enchantments > affixes, f"{name} holds LearnedEnchantments before LearnedAffixTiers"
        between = text[text.index("}", affixes):enchantments]
        assert between.strip() == "},", f"{name} has something between the two records: {between!r}"
