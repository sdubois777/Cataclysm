"""The owner's Berserker tree edit of 2026-12-21: its two scripts, what they wrote, and the generator rules it added.

`tools/apply_berserker_tree_edit_2026_12_21.py` writes the sentences and two names, and
`tools/reapply_berserker_tree_edit_workbook.py` the rows. These tests hold that the tree file and the generated tables
hold them, that each script writes once and can be taken out again, that a node somebody rewrote since is refused, that
the three mechanisms the edit left without a row are gone, and the generator's checks on the two new actions, each with
its control. The game's half is `game/Source/Cataclysm/Tests/CataclysmBerserkerTreeEditTests.cpp`.
"""

from __future__ import annotations

import csv
import functools
import pathlib
import shutil
import sys
import tempfile

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_berserker_tree_edit_2026_12_21 as sentences  # noqa: E402
import generate_datatables as gen  # noqa: E402
import reapply_berserker_tree_edit_workbook as rows  # noqa: E402

DOCS = REPO_ROOT / "docs"
DATA = REPO_ROOT / "game" / "Data"
SHEET = rows.base.EFFECTS_SHEET


def _csv(name: str) -> list[dict]:
    with open(DATA / name, encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


@functools.lru_cache(maxsize=1)
def _before() -> pathlib.Path:
    """A folder with the workbook and the tree file as they were before the edit. Made once a run."""
    folder = pathlib.Path(tempfile.mkdtemp(prefix="before_the_berserker_tree_edit_"))
    shutil.copyfile(DOCS / "All_Things_Cataclysm.xlsx", folder / "All_Things_Cataclysm.xlsx")
    shutil.copyfile(DOCS / sentences.TREE, folder / sentences.TREE)
    sentences.take_out(folder / "All_Things_Cataclysm.xlsx", folder)
    return folder


# ---- what is written ----

def test_the_tree_file_holds_every_sentence_and_both_names():
    text = (DOCS / sentences.TREE).read_text(encoding="utf-8")
    for before, after in sentences.SENTENCES:
        assert text.count(after) == 1, after[:80]
        assert before not in text, before[:80]


def test_the_generated_table_holds_the_edits_rows_and_no_other_on_those_nodes():
    held = _csv("PassiveEffects.csv")
    for node in rows.NODES:
        found = sorted((row["Stat"], row["Action"], float(row["ValuePerPoint"]), int(float(row["MinPoints"] or 0)))
                       for row in held if (row["Node"], int(row["Option"] or 0)) == (node.key, node.option or 0))
        wanted = sorted((row.stat or "", row.action or "", float(row.value), int(row.min_points or 0))
                        for row in node.rows)
        assert found == wanted, node.label


def test_weavings_cost_in_frenzy_is_paid_once_whatever_its_points():
    """A row with Min Points and no Per Point From is granted once from that point; one without is multiplied by the
    points held, which made the 3 Fervour of Weaving's sentence 24 at its 8 points."""
    (cost,) = [row for row in _csv("PassiveEffects.csv")
               if row["Node"] == "Berserker_dw_003" and row["Action"] == "class_resource"]
    assert (float(cost["ValuePerPoint"]), int(float(cost["MinPoints"])), float(cost["PerPointFrom"] or 0)) == (-3.0, 1, 0.0)


def test_no_two_berserker_nodes_share_a_name():
    names = [row["NodeName"] for row in _csv("PassiveNodes.csv") if row["Name"].startswith("Berserker_")]
    assert len(names) > 50
    assert sorted({name for name in names if names.count(name) > 1}) == []


# ---- the scripts on copies ----

def test_the_workbook_script_writes_once_and_take_out_puts_it_back(tmp_path):
    copy = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(_before() / copy.name, copy)
    shutil.copyfile(_before() / sentences.TREE, tmp_path / sentences.TREE)
    before = rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET])

    assert rows.apply(copy)[-1].startswith(f"wrote {len(rows.NODES)} change(s)")
    assert rows.apply(copy)[-1].endswith("nothing written")
    assert sentences.apply(tmp_path) is True
    assert sentences.apply(tmp_path) is False
    assert (tmp_path / sentences.TREE).read_bytes() == (DOCS / sentences.TREE).read_bytes()

    sentences.take_out(copy, tmp_path)
    assert rows.base._snapshot(openpyxl.load_workbook(copy)[SHEET]) == before
    assert (tmp_path / sentences.TREE).read_bytes() == (_before() / sentences.TREE).read_bytes()


def test_the_workbook_script_refuses_a_node_somebody_rewrote(tmp_path):
    copy = tmp_path / "All_Things_Cataclysm.xlsx"
    shutil.copyfile(_before() / copy.name, copy)
    book = openpyxl.load_workbook(copy)
    header = [cell.value for cell in book[SHEET][1]]
    (found,) = [row for row in book[SHEET].iter_rows(min_row=2)
                if row[header.index("Node")].value == "Berserker_trunk_011"]
    found[header.index("Value Per Point")].value = 2
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(rows.ReapplyError, match="Berserker_trunk_011"):
        rows.apply(copy)
    assert copy.read_bytes() == held


# ---- the generator ----

HEADERS = ["Node", "Stat", "Value Kind", "Value Per Point", "Required Tags", "Condition",
           "Condition Value", "Scale", "Scale Step", "Option", "Reach Metres", "Min Points",
           "Scale Max Steps", "Action", "Action Event", "Fraction Of", "Stack Seconds",
           "Scale Offset", "Every Seconds", "Every Nth", "Condition 2", "Condition Value 2",
           "Trigger Cooldown", "Event Value", "Ailment", "Damage Share", "Per Point From", "Max Points"]

BARRIER = {"Node": "Berserker_trunk_011", "Value Per Point": 1, "Action": "critical_strike_barrier",
           "Action Event": "critical_strike", "Event Value": 20, "Stack Seconds": 4}
MOVE = {"Node": "Berserker_trunk_011", "Value Per Point": 6, "Action": "move_to_nearest_of_the_slain",
        "Action Event": "kill"}


def _read(tmp_path, cells: dict) -> list[dict]:
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheet = book.create_sheet(SHEET)
    sheet.append(HEADERS)
    sheet.append([cells.get(name) for name in HEADERS])
    path = tmp_path / "passive.xlsx"
    book.save(path)
    return gen.passive_effects(openpyxl.load_workbook(path))


def test_the_control_both_actions_are_read(tmp_path):
    (barrier,) = _read(tmp_path, BARRIER)
    assert (barrier["Action"], barrier["ActionEvent"], float(barrier["EventValue"]), float(barrier["StackSeconds"])) == (
        "critical_strike_barrier", "critical_strike", 20.0, 4.0)
    (move,) = _read(tmp_path, MOVE)
    assert (move["Action"], move["ActionEvent"], float(move["ValuePerPoint"])) == (
        "move_to_nearest_of_the_slain", "kill", 6.0)


@pytest.mark.parametrize("base, change, says", [
    (BARRIER, {"Action Event": "hit_dealt"}, "hit_dealt"),
    (BARRIER, {"Stack Seconds": None}, "states no Stack Seconds"),
    (BARRIER, {"Event Value": None}, "states no Event Value"),
    (BARRIER, {"Value Per Point": 30}, "at least what one critical strike adds"),
    (MOVE, {"Action Event": "critical_strike"}, "critical_strike"),
    (MOVE, {"Value Per Point": 60}, "above 0 and up to 20"),
], ids=["barrier on a hit", "barrier with no seconds", "barrier with no cap", "one strike past the cap",
        "move on a critical strike", "move of 60 metres"])
def test_a_row_the_game_could_not_carry_out_is_refused(tmp_path, base, change, says):
    with pytest.raises(gen.DataError, match=says):
        _read(tmp_path, {**base, **change})


def test_the_three_mechanisms_no_row_uses_are_gone():
    for scale in ("class_resource_held_percent", "increased_max_health"):
        assert scale not in gen.SCALES, scale
    assert "pin_suppressed" not in gen.CONDITIONED_STATS_WITH_AN_ASKER
    # THE CONTROL: the tables these names are looked for in hold what the edit added.
    assert "max_class_resource" in gen.SCALES
    assert "every_blow_is_critical" in gen.CONDITIONED_STATS_WITH_AN_ASKER
