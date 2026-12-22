"""The owner's Masochist tree edit of 2026-12-21: its two scripts, what they wrote, and what the edit left without a row.

`tools/apply_masochist_tree_edit_2026_12_21.py` writes the sentences and `tools/reapply_masochist_tree_edit_workbook.py` the
rows. These tests hold that the two tree files and the generated tables hold them, that each script writes once and can be
taken out again, that a node somebody rewrote since is refused, that every number a new row carries is one its sentence
states, and that the mechanics the edit left without a row are gone from the code. The game's half is
`game/Source/Cataclysm/Tests/CataclysmMasochistTreeEditTests.cpp`.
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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_masochist_tree_edit_2026_12_21 as sentences  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_masochist_tree_edit_workbook as rows  # noqa: E402

DOCS = REPO_ROOT / "docs"
DATA = REPO_ROOT / "game" / "Data"
SHEET = rows.base.EFFECTS_SHEET
BOOK = "All_Things_Cataclysm.xlsx"


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the two tree files as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_masochist_tree_edit_"))
    for name in (BOOK, *sentences.WORDS):
        shutil.copyfile(DOCS / name, folder / name)
    sentences.take_out(folder / BOOK, folder)
    return folder


# ---- what is written ----

def test_the_tree_files_hold_every_sentence_and_none_it_replaced():
    assert {tree: len(pairs) for tree, pairs in sentences.WORDS.items()} == {
        sentences.MASOCHIST: 26, sentences.RITUALIST: 1}
    for tree, pairs in sentences.SENTENCES.items():
        text = (DOCS / tree).read_text(encoding="utf-8")
        for before, after in pairs:
            assert text.count(after) == 1, after[:80]
            assert before not in text, before[:80]


def test_the_generated_tables_hold_every_sentence():
    held = set()
    for row in _csv("PassiveNodes.csv"):
        held.update((row["Description"], row["Option1Description"], row["Option2Description"], row["Option3Description"]))
    missing = [after for pairs in sentences.WORDS.values() for _, after in pairs if after not in held]
    assert not missing, missing


def test_the_generated_table_holds_the_edits_rows_and_no_other_on_those_nodes():
    held = _csv("PassiveEffects.csv")
    for node in rows.NODES:
        found = sorted((row["Stat"], row["ValueKind"], float(row["ValuePerPoint"]), row["RequiredTags"], row["Condition"],
                        float(row["ConditionValue"]), row["Scale"], float(row["ScaleStep"]))
                       for row in held if (row["Node"], int(row["Option"] or 0)) == (node.key, node.option or 0))
        wanted = sorted((row.stat, row.kind, float(row.value), row.tags or "", row.cond or "", float(row.cond_value or 0),
                         row.scale or "", float(row.step or 0)) for row in node.rows)
        assert found == wanted, f"{node.key} option {node.option}"


# ---- the numbers ----

#: A number a sentence writes as a word, and the row's figure for it.
WORDS_FOR = {("melee_hits_return_damage_taken_percent", 25.0): "a quarter",
             ("deferred_health_cost_share", 50.0): "Half of every health cost"}

#: The rows that are a switch, whose 1 stands for the whole sentence.
SWITCHES = {"retaliation_strikes_as_your_own_hits", "debuff_spent_on_a_big_hit", "health_owed_counts_as_missing",
            "ultimate_fervour_shortfall_paid_from_health", "leech_restored_harms_enemies_near",
            "damage_over_time_dealt_at_once_when_it_would_kill"}


def test_every_number_of_a_new_row_stands_in_its_sentence():
    said = {}
    for row in _csv("PassiveNodes.csv"):
        said[(row["Name"], 0)] = row["Description"]
        for option in (1, 2, 3):
            said[(row["Name"], option)] = row[f"Option{option}Description"]
    checked = 0
    for node in rows.NODES:
        sentence = said[(node.key, node.option or 0)]
        numbers = {float(each) for each in re.findall(r"\d+(?:\.\d+)?", sentence)}
        for row in node.rows:
            if row.stat in SWITCHES:
                assert (row.kind, row.value) == ("flat", 1), row.stat
                continue
            for value in (row.value, row.cond_value, row.step):
                if value is None:
                    continue
                word = WORDS_FOR.get((row.stat, float(value)))
                assert (word in sentence) if word else (float(value) in numbers), (node.label, row.stat, value, sentence)
                checked += 1
    assert checked == 14, checked


# ---- the scripts on copies ----

def test_the_workbook_script_writes_once_and_take_out_puts_it_back(tmp_path):
    for name in (BOOK, *sentences.WORDS):
        shutil.copyfile(_before() / name, tmp_path / name)
    copy = tmp_path / BOOK
    before = rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET])

    assert rows.apply(copy)[-1].startswith(f"wrote {len(rows.NODES)} change(s)")
    assert rows.apply(copy)[-1].endswith("nothing written")
    assert sentences.apply(tmp_path) is True
    assert sentences.apply(tmp_path) is False
    for tree in sentences.WORDS:
        assert (tmp_path / tree).read_bytes() == (DOCS / tree).read_bytes(), tree

    sentences.take_out(copy, tmp_path)
    assert rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET]) == before
    for tree in sentences.WORDS:
        assert (tmp_path / tree).read_bytes() == (_before() / tree).read_bytes(), tree


def test_the_workbook_script_refuses_a_node_somebody_rewrote(tmp_path):
    copy = tmp_path / BOOK
    shutil.copyfile(_before() / BOOK, copy)
    book = openpyxl.load_workbook(copy)
    header = [cell.value for cell in book[SHEET][1]]
    (found,) = [row for row in book[SHEET].iter_rows(min_row=2)
                if row[header.index("Node")].value == "Masochist_keystone_fc_kC"]
    found[header.index("Value Per Point")].value = 20
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match="Masochist_keystone_fc_kC"):
        rows.apply(copy)
    assert copy.read_bytes() == held


def test_a_sentence_somebody_reworded_leaves_both_tree_files_as_they_were(tmp_path):
    for tree in sentences.WORDS:
        shutil.copyfile(_before() / tree, tmp_path / tree)
    ritualist = tmp_path / sentences.RITUALIST
    text = ritualist.read_bytes().decode("utf-8")
    assert "each debuff it carries has a 50% chance" in text
    ritualist.write_bytes(text.replace("each debuff it carries has a 50% chance",
                                       "each debuff it carries has a 60% chance").encode("utf-8"))
    held = {tree: (tmp_path / tree).read_bytes() for tree in sentences.WORDS}
    with pytest.raises(sentences.EditError, match="Ritualist_Class_Tree_Final.*and found 0"):
        sentences.apply(tmp_path)
    assert {tree: (tmp_path / tree).read_bytes() for tree in sentences.WORDS} == held


# ---- what the edit left without a row ----

def test_the_stats_no_row_uses_are_gone():
    known = gen.stats_with_an_attribute() | gen.stats_with_no_attribute()
    assert not known & {"fervour_floor_against_healing", "nova_damage_of_missing_health"}
    # THE CONTROL: the two lists hold what the edit reads in their place.
    assert known >= {"ultimate_fervour_shortfall_paid_from_health", "nova_damage_of_weapon_damage"}


def test_only_the_edge_keeps_fervour_from_healing():
    held = [(row["Node"], row["RequiredTags"], row["Condition"], float(row["ConditionValue"]))
            for row in _csv("PassiveEffects.csv") if row["Stat"] == "fervour_loss_suppressed"]
    assert held == [("Masochist_keystone_ll_kA", "", "health_at_or_below", 20.0)]
