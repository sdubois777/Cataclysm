"""The owner's Saboteur tree edit of 2026-12-21: its two scripts, and what they wrote.

`tools/apply_saboteur_tree_edit_2026_12_21.py` writes the sentences of two tree files and
`tools/reapply_saboteur_tree_edit_workbook.py` the rows and two enchantments. These tests hold that the tree files and the
generated tables hold them, that each script writes once and can be taken out again, that a node, a sentence or a cell of an
enchantment somebody rewrote since is refused with nothing written, that no row of the Ritualist's tree counts traps and
gadgets as minions, and that the two stats, the condition and the two actions the edit left without a row are gone. The nodes
whose sentence changed and whose rows did not are named here as well. The game's half is
`game/Source/Cataclysm/Tests/CataclysmSaboteurTreeEditTests.cpp`, which writes its rows by hand.
"""

from __future__ import annotations

import csv
import functools
import pathlib
import re
import shutil
import sys
import tempfile

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_saboteur_tree_edit_2026_12_21 as sentences  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_saboteur_tree_edit_workbook as rows  # noqa: E402

DOCS = REPO_ROOT / "docs"
DATA = REPO_ROOT / "game" / "Data"
SHEET = rows.base.EFFECTS_SHEET
BOOK = "All_Things_Cataclysm.xlsx"
SAB = rows.SAB
RIT = rows.RIT


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the two tree files as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_saboteur_tree_edit_"))
    for name in (BOOK, *sentences.TREES):
        shutil.copyfile(DOCS / name, folder / name)
    sentences.take_out(folder / BOOK, folder)
    return folder


def _sheets(path: pathlib.Path) -> dict[str, dict]:
    return {sheet.title: rows.base._snapshot(sheet) for sheet in openpyxl.load_workbook(path).worksheets}


def _as_table(node: str, option: int, wanted) -> list[tuple]:
    """Rows of the script's kind, in the columns the generated table states them in."""
    return sorted((node, option, row.stat or "", row.kind or "", float(row.value), row.tags or "", row.cond or "",
                   float(row.cond_value or 0), row.scale or "", float(row.step or 0), float(row.reach or -1),
                   int(row.min_points or 0), int(row.cap or 0), row.action or "", row.event or "", row.fraction_of or "",
                   float(row.stack_seconds or 0), float(row.trigger_cooldown or 0), float(row.event_value or 0),
                   int(row.per_point_from or 0)) for row in wanted)


def _held(node: str, option: int = 0) -> list[tuple]:
    """The generated table's rows of one node, or of one capstone option."""
    return sorted((row["Node"], int(row["Option"] or 0), row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]),
                   row["RequiredTags"], row["Condition"], float(row["ConditionValue"]), row["Scale"],
                   float(row["ScaleStep"]), float(row["ReachMetres"]), int(row["MinPoints"]), int(row["ScaleMaxSteps"]),
                   row["Action"], row["ActionEvent"], row["FractionOf"], float(row["StackSeconds"]),
                   float(row["TriggerCooldown"]), float(row["EventValue"]), int(row["PerPointFrom"]))
                  for row in _csv("PassiveEffects.csv")
                  if (row["Node"], int(row["Option"] or 0)) == (node, option))


# ---- what is written ----

def test_the_tree_files_hold_every_sentence_and_none_they_replaced():
    assert {name: len(pairs) for name, pairs in sentences.TREES.items()} == {
        "Saboteur_Class_Tree_Final.json": 26, "Ritualist_Class_Tree_Final.json": 8}
    for name, pairs in sentences.TREES.items():
        text = (DOCS / name).read_text(encoding="utf-8")
        for before, after in pairs:
            assert text.count(after) == 1, after[:80]
            assert before not in text, before[:80]


def test_the_generated_node_table_holds_every_sentence():
    held = set()
    for row in _csv("PassiveNodes.csv"):
        held.update((row["Description"], row["Option1Description"], row["Option2Description"], row["Option3Description"]))
    missing = [after for _, after in sentences.WORDS if after not in held]
    assert not missing, missing


@pytest.mark.parametrize("node", rows.NODES, ids=lambda node: node.label)
def test_the_generated_table_holds_the_edits_rows_and_no_other_on_that_node(node):
    assert _held(node.key, node.option) == _as_table(node.key, node.option, node.rows)


def test_a_row_the_edit_kept_keeps_its_number():
    """A row's number is part of its name, and Unreal tests read a node's older rows by it, so a new row comes after them."""
    kept = 0
    for node in rows.NODES:
        now = [row.key() for row in node.rows]
        for number, row in enumerate(node.before[0]):
            if row.key() in now:
                assert now.index(row.key()) == number, node.label
                kept += 1
    # THE CONTROL: the edit keeps rows, so the assertion above was reached.
    assert kept >= 10


def test_the_enchantments_shot_says_and_has_the_limit_the_node_has():
    (row,) = [row for row in _csv("EnchantmentEffects.csv") if row["Name"] == rows.SHOT_ENCHANTMENT + "#1"]
    assert (row["Action"], row["ActionEvent"], float(row["TriggerCooldown"])) == (
        "gadget_fires_at_trap_enemy", "trap_triggered", rows.ONCE_A_SECOND)
    (said,) = [row for row in _csv("EnchantmentsPositive.csv") if row["Name"] == rows.SHOT_ENCHANTMENT]
    assert said["Effect"] == rows.SHOT_SENTENCE
    (node,) = [row for row in _held(SAB + "basic_gadget_mid_003") if row[13] == "gadget_fires_at_trap_enemy"]
    assert float(row["TriggerCooldown"]) == node[17]


def test_the_rearm_enchantment_says_how_long_a_kept_trap_waits():
    """The seconds of the sentence are the game's: `TriggerSkillTrap` arms every trap it keeps again after them."""
    (said,) = [row for row in _csv("EnchantmentsPositive.csv") if row["Name"] == rows.REARM_ENCHANTMENT]
    assert said["Effect"] == rows.REARM_SENTENCE
    (row,) = [row for row in _csv("EnchantmentEffects.csv") if row["Enchantment"] == rows.REARM_ENCHANTMENT]
    assert (row["Stat"], float(row["ValueLow"]), float(row["ValueHigh"])) == ("trap_rearm_chance", 25.0, 50.0)
    source = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmMinion.h"
    (seconds,) = re.findall(r"float SkillTrapKeptSeconds = ([0-9.]+)f;", source.read_text(encoding="utf-8"))
    assert f"rearm after {float(seconds):g} seconds instead" in rows.REARM_SENTENCE


#: The nodes and options whose sentence changed and whose rows did not, with the stats of their rows.
ONLY_THE_SENTENCE = {
    ("basic_trap_qty_004", 0): {"trap_copy_on_place_chance"},
    ("keystone_trap_ql", 0): {"trap_most_active", "minion_damage", "area_of_effect"},
    ("basic_trap_ql_002", 0): {"trap_reuse_fervour_cost", "trap_reuse_fervour_cost_less", "trap_reuse_more_percent"},
    ("capstone_100", 2): {"gadget_bolt_reach_metres", "bolted_more_percent_per_gadget"},
    ("basic_gadget_mid_007", 0): {"gadget_survives_lethal_once", "minion_attack_speed", "attack_damage", "spell_damage"},
    ("basic_gadget_mid_002", 0): {"evasion"},
    ("basic_trunk_000", 0): {"fervour_per_trap_placed", "fervour_per_gadget_placed", "fervour_per_trap_triggered",
                             "fervour_per_device_hit"},
}


def test_every_node_whose_sentence_changed_has_its_rows_rewritten_or_is_named_here():
    """Scattershot, Precision Placement, Reinforced Housing, Bolted Together, Jury Rigged, Overcautious and the Saboteur's
    Fervour changed their sentences and not their rows: their new sentences are held to those rows. Every other sentence of
    the edit is on a node or option whose rows the edit rewrote."""
    for (node, option), stats in ONLY_THE_SENTENCE.items():
        assert {row[2] for row in _held(SAB + node, option)} == stats, node
    after = {words for _, words in sentences.WORDS}
    said = set()
    for row in _csv("PassiveNodes.csv"):
        for option, column in enumerate(("Description", "Option1Description", "Option2Description", "Option3Description")):
            if row[column] in after:
                said.add((row["Name"], option))
    assert len(said) == len(after)
    rewritten = {(node.key, node.option) for node in rows.NODES}
    assert said - rewritten == {(SAB + node, option) for node, option in ONLY_THE_SENTENCE}
    # AND THE NODES WHOSE ROWS CHANGED UNDER THE SENTENCE THEY HAD: the lines 5 and 20 of the page.
    assert rewritten - said == {(SAB + "basic_gadget_sus_004", 0), (SAB + "basic_gadget_sus_002", 0),
                                (SAB + "basic_gadget_stem_002", 0)}


def _counting_devices(table: list[dict]) -> list[str]:
    """The Ritualist's rows that grow with every minion held, traps and gadgets among them."""
    return [row["Name"] for row in table if row["Node"].startswith(RIT) and row["Scale"] == rows.base.MINIONS]


def test_no_row_of_the_ritualists_tree_counts_a_trap_or_a_gadget_as_a_minion():
    table = _csv("PassiveEffects.csv")
    assert _counting_devices(table) == []
    # THE CONTROL: the same check on the rows before the edit names its eight nodes and options.
    old = [{"Name": node.label, "Node": node.key, "Scale": row.scale} for node in rows.NODES for row in node.before[0]]
    assert set(_counting_devices(old)) == {node.label for node in rows.RITUALIST}
    assert len(rows.RITUALIST) == 8
    # AND THE COUNT THAT KEEPS THEM IS STILL ASKED, by the Necromancer's rows.
    assert any(row["Scale"] == rows.base.MINIONS for row in table)


# ---- the scripts on copies ----

def test_the_scripts_write_once_and_take_out_puts_everything_back(tmp_path):
    """Written a second time, neither script changes anything; and taken out, the files are as they were, byte for byte."""
    names = (BOOK, *sentences.TREES)
    for name in names:
        shutil.copyfile(_before() / name, tmp_path / name)
    copy = tmp_path / BOOK
    before = _sheets(copy)

    wrote = rows.apply(copy)[-1]
    assert wrote.startswith(f"wrote {len(rows.NODES) + len(rows.ENCHANTMENT_CELLS)} change(s)"), wrote
    assert rows.apply(copy)[-1].endswith("nothing written")
    assert sentences.apply(tmp_path) is True
    assert sentences.apply(tmp_path) is False
    assert _sheets(copy) != before
    for name in sentences.TREES:
        assert (tmp_path / name).read_bytes() == (DOCS / name).read_bytes()

    sentences.take_out(copy, tmp_path)
    assert _sheets(copy) == before
    for name in sentences.TREES:
        assert (tmp_path / name).read_bytes() == (_before() / name).read_bytes()


def _changed(folder: pathlib.Path, title: str, find_by: str, value: str, column: str, to) -> pathlib.Path:
    """A copy of the workbook before the edit, with one cell of the row that says `value` changed."""
    copy = folder / BOOK
    shutil.copyfile(_before() / BOOK, copy)
    book = openpyxl.load_workbook(copy)
    sheet = book[title]
    header = [cell.value for cell in sheet[1]]
    found = next(row for row in sheet.iter_rows(min_row=2) if row[header.index(find_by)].value == value)
    found[header.index(column)].value = to
    book.save(copy)
    return copy


@pytest.mark.parametrize("title, find_by, value, column, to, says", [
    (SHEET, "Node", SAB + "basic_gadget_deep_002", "Trigger Cooldown", 2, "Saboteur_basic_gadget_deep_002"),
    (SHEET, "Node", RIT + "basic_b_a2", "Value Per Point", 3, "Ritualist_basic_b_a2"),
    (rows.ENCHANTMENT_EFFECTS_SHEET, "Enchantment", rows.SHOT_ENCHANTMENT, "Trigger Cooldown", 2, "Trigger Cooldown"),
    (rows.ENCHANTMENT_EFFECTS_SHEET, "Enchantment", rows.SHOT_ENCHANTMENT, "Effect", "Other words.", "Other words"),
    (rows.ENCHANTMENTS_SHEET, "Positives", rows.SHOT_SENTENCE_BEFORE, "Positives", "Other words.", "0 rows"),
    (rows.ENCHANTMENTS_SHEET, "Positives", rows.REARM_SENTENCE_BEFORE, "Positives", "Other words.", "0 rows"),
], ids=["a node", "a ritualist node", "the enchantment's wait", "the enchantment's row", "the enchantment",
        "the other enchantment"])
def test_a_row_somebody_rewrote_is_refused_and_nothing_is_written(tmp_path, title, find_by, value, column, to, says):
    copy = _changed(tmp_path, title, find_by, value, column, to)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match=says):
        rows.apply(copy)
    assert copy.read_bytes() == held


@pytest.mark.parametrize("name, words", [
    (sentences.TREE, "+4% evasion chance per point while any of your gadgets are under attack."),
    (sentences.RITUALIST_TREE, "+1% increased Minion Damage per point for each minion you have."),
])
def test_a_sentence_somebody_reworded_leaves_both_tree_files_as_they_were(tmp_path, name, words):
    for each in sentences.TREES:
        shutil.copyfile(_before() / each, tmp_path / each)
    text = (tmp_path / name).read_bytes().decode("utf-8")
    assert text.count(words) == 1
    (tmp_path / name).write_bytes(text.replace(words, "Other words.").encode("utf-8"))
    held = {each: (tmp_path / each).read_bytes() for each in sentences.TREES}
    with pytest.raises(sentences.EditError, match="found 0"):
        sentences.apply(tmp_path)
    assert {each: (tmp_path / each).read_bytes() for each in sentences.TREES} == held


# ---- the generator's rules for the copy of the last trap ----

#: The three rows that leave a copy, as the workbook's columns state them.
COPIES = {
    "saturation": {"Node": SAB + "basic_trap_qty_003", "Value Per Point": 4, "Action": "copy_last_trap",
                   "Action Event": "dodge", "Trigger Cooldown": 1},
    "trail_of_wire": {"Node": SAB + "capstone_50", "Option": 1, "Value Per Point": 4, "Action": "copy_last_trap",
                      "Action Event": "movement_skill"},
    "where_they_fall": {"Node": SAB + "capstone_200", "Option": 1, "Value Per Point": 4, "Action": "copy_last_trap",
                        "Action Event": "kill", "Event Value": 10},
}


def _read(tmp_path, cells: dict) -> list[dict]:
    """The generator's reading of a workbook whose Passive Effects sheet holds one row."""
    header = [cell.value for cell in openpyxl.load_workbook(_before() / BOOK, read_only=True)[SHEET][1]]
    assert set(cells) <= set(header)
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheet = book.create_sheet(SHEET)
    sheet.append(header)
    sheet.append([cells.get(name) for name in header])
    path = tmp_path / "one_row.xlsx"
    book.save(path)
    return gen.passive_effects(openpyxl.load_workbook(path))


@pytest.mark.parametrize("cells", COPIES.values(), ids=COPIES)
def test_the_control_each_copy_is_read_as_it_is_written(tmp_path, cells):
    (got,) = _read(tmp_path, cells)
    assert (got["Action"], got["ActionEvent"], got["ValuePerPoint"], got["EventValue"], got["TriggerCooldown"],
            got["FractionOf"]) == ("copy_last_trap", cells["Action Event"], 4.0, float(cells.get("Event Value", 0)),
                                   float(cells.get("Trigger Cooldown", 0)), "")


@pytest.mark.parametrize("row, change, says", [
    ("saturation", {"Action Event": "hit_taken"}, "It is ruled on dodge, movement_skill, kill only"),
    ("saturation", {"Value Per Point": 0}, "lasting 0 to 0 seconds"),
    ("saturation", {"Value Per Point": 31}, "lasting 31 to 31 seconds"),
    ("saturation", {"Event Value": 10}, "Event Value"),
    ("trail_of_wire", {"Event Value": 10}, "Event Value"),
    ("where_they_fall", {"Event Value": None}, "states no Event Value. It is the metres from a device"),
    ("where_they_fall", {"Event Value": 21}, "reaches 21 metres from a device"),
    ("where_they_fall", {"Fraction Of": "points"}, "states Fraction Of 'points', which means nothing to it"),
], ids=["another event", "no time", "too long", "metres on an evaded hit", "metres on a movement skill", "no metres",
        "too far", "a fraction"])
def test_a_copy_the_game_cannot_read_is_refused(tmp_path, row, change, says):
    with pytest.raises(gen.DataError, match=says):
        _read(tmp_path, {**COPIES[row], **change})


# ---- what nothing uses any more ----

def test_the_stats_the_condition_and_the_actions_no_row_uses_are_gone():
    known = gen.stats_with_an_attribute() | gen.stats_with_no_attribute()
    old = [row for node in rows.NODES for row in node.before[0]]
    gone = {"traps_arm_instantly", "trap_arming_seconds_less_per_other_trap"}
    assert gone <= {row.stat for row in old}
    assert not gone & known
    assert "no_room_for_a_trap" in {row.cond for row in old}
    assert "no_room_for_a_trap" not in gen.CONDITIONS
    actions = {"place_last_trap_again", "copy_last_trap_at_kill"}
    assert actions <= {row.action for row in old}
    stated = {value for name, value in vars(gen).items() if name.endswith("_ACTION")}
    assert not actions & stated
    # THE CONTROL: the lists hold what the edit reads in their place, and its other stats, scale and action.
    assert known >= {row.stat for node in rows.NODES for row in node.rows if row.stat}
    assert "copy_last_trap" in stated
    assert "minions_held_besides_devices" in gen.SCALES
