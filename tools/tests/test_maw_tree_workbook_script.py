"""The Maw's passive tree, step 1 of 4: what `tools/reapply_maw_tree_workbook.py` writes into the design workbook.

WHAT IS HELD. Each node the script names has that name in its tree. The workbook holds exactly the script's rows and the
class's stats. The nodes and options that wait for a later step (`NO_ROW_YET`) have no row, and no other of the tree's 82
lines is without one. On a copy the script writes once, Reaper's Edge and the class's stats can be taken out again, and a
node or a stat somebody rewrote since is refused with nothing saved. A row on the event `enemy_eaten` may not ask that
event's own clock, nor strike the enemy it names, which is dead.

THE REST IS ELSEWHERE: that a sentence about Fervour decay reaches hunger in `test_apply_fervour_decay_rows.py`, and the
game's half in `game/Source/Cataclysm/Tests/CataclysmMawTreeTests.cpp`.
"""

from __future__ import annotations

import csv
import pathlib
import shutil
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402
import reapply_maw_tree_workbook as script  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
EFFECTS = script.base.EFFECTS_SHEET
CLASSES = script.base.CLASS_SHEET
MAW = script.MAW

#: THE LINES THAT DO NOTHING YET. Step 2 is the belly: what counts, digests, spits or misses meals.
THE_BELLY = frozenset((MAW + key, 0) for key in (
    "basic_spine_004", "basic_spine_008", "basic_spine_010",  # Full Weight, Warm Meal, Layer of Fat
    "basic_b_stem1", "basic_b_a0", "basic_b_a1", "basic_b_b0", "basic_b_b1", "basic_b_b2",  # Hard to Budge ... Steady Supply
    "basic_d_b0", "basic_d_b1", "basic_d_b2"))  # Nothing to Carry, Thin as a Rail, Hollow
#: Steps 2 and 3 share the keystones and the four choices.
KEYSTONES_AND_CHOICES = frozenset(
    {(MAW + f"keystone_{key}", 0) for key in ("spine_002", "spine_003", "a_kB", "a_kC", "b_kA", "b_kB", "b_kC", "c_kA", "c_kB",
                                              "c_kC", "d_kA", "d_kB", "d_kC")}
    | {(MAW + f"capstone_{points}", option) for points in (25, 50, 100, 200) for option in (1, 2, 3)})
NO_ROW_YET = THE_BELLY | KEYSTONES_AND_CHOICES


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _names() -> dict[tuple[str, int], str]:
    """The name of every node, under option 0, and of every option of every capstone, in all the trees."""
    names: dict[tuple[str, int], str] = {}
    for row in _csv("PassiveNodes.csv"):
        options = {number: row[f"Option{number}Name"] for number in (1, 2, 3) if row[f"Option{number}Name"]}
        names.update({(row["Name"], number): name for number, name in options.items()} or {(row["Name"], 0): row["NodeName"]})
    return names


def test_each_node_the_script_names_has_that_name():
    names = _names()
    assert {(node.key, node.option): node.label for node in script.NODES} == {
        (node.key, node.option): names.get((node.key, node.option)) for node in script.NODES}


def test_the_repository_workbook_holds_every_row():
    assert script.apply(check_only=True) == ["every row of The Maw is already written; nothing written"]


def test_the_trees_82_lines_have_rows_or_are_listed_as_waiting():
    lines = {line for line in _names() if line[0].startswith(MAW)}
    held = {(row["Node"], int(row["Option"] or 0)) for row in _csv("PassiveEffects.csv") if row["Node"].startswith(MAW)}
    assert len(lines) == 82
    assert held == {(node.key, node.option) for node in script.TREE}
    assert lines - held == NO_ROW_YET


def test_the_class_has_its_four_stats():
    held = {(row["Stat"], float(row["Base"]), float(row["PerLevel"]))
            for row in _csv("ClassStats.csv") if row["ClassName"] == script.CLASS}
    assert held == {(stat, float(base), float(level)) for stat, base, level in script.CLASS_STATS}
    # AND THE SIMULATION HOLDS THE SAME.
    sys.path.insert(0, str(REPO_ROOT / "sim"))
    from cataclysm_sim.classes import THE_MAW
    assert held == {(stat, line.base, line.per_level) for stat, line in THE_MAW.overrides.items()}


def test_a_row_on_an_enemy_eaten_may_not_ask_that_events_own_clock_nor_strike_the_enemy():
    row = {"Name": "Probe#1", "Action": "mana", "ActionEvent": script.EATEN, "Condition": "seconds_after_enemy_eaten",
           "ConditionValue": 4.0, "Condition2": "", "Scale": ""}
    assert gen.refuse_a_kill_clock_on_a_kill_action("PassiveEffects", [row])
    assert not gen.refuse_a_kill_clock_on_a_kill_action("PassiveEffects", [{**row, "Condition": "health_below"}])
    assert script.EATEN in gen.action_events()


# ---- the script on copies ----

@pytest.fixture(scope="module")
def before(tmp_path_factory) -> pathlib.Path:
    """A copy of the workbook without the script's rows."""
    copy = tmp_path_factory.mktemp("before_the_maw_tree") / "workbook.xlsx"
    shutil.copyfile(script.WORKBOOK, copy)
    script.take_out(copy)
    book = openpyxl.load_workbook(copy)
    emptied = script.base.plan_effects(
        book[EFFECTS], tuple(script.Node(node.key, node.label, (), node.option, before=(node.rows,)) for node in script.TREE),
        any_tree=True)
    assert emptied.changed == len(script.TREE)
    script.base._write(book[EFFECTS], emptied)
    book.save(copy)
    return copy


def _others(workbook: pathlib.Path) -> list[tuple]:
    """Every row of the two sheets but The Maw's own nodes', in order."""
    book = openpyxl.load_workbook(workbook, read_only=True)
    return [row for title in (EFFECTS, CLASSES) for row in book[title].iter_rows(values_only=True)
            if any(cell is not None for cell in row) and not str(row[0]).startswith(MAW)]


def test_the_script_writes_once_and_take_out_puts_back_what_is_not_the_trees(before, tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(before, copy)
    was = _others(copy)
    # EVERY NODE, REAPER'S EDGE AND THE CLASS'S STATS.
    assert script.apply(copy)[-1].startswith(f"wrote {len(script.NODES) + len(script.CLASS_STATS)} change(s)")
    assert script.apply(copy)[-1].endswith("nothing written")
    assert len(_others(copy)) == len(was) + 1 + len(script.CLASS_STATS)
    script.take_out(copy)
    assert _others(copy) == was


@pytest.mark.parametrize(("sheet", "find", "column", "named"), [
    (EFFECTS, "TheMaw_basic_d_stem0", "Value Per Point", "TheMaw_basic_d_stem0"),
    (CLASSES, "The Maw", "Base", "The Maw max_health"),
])
def test_what_somebody_rewrote_since_is_refused_with_nothing_saved(before, tmp_path, sheet, find, column, named):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(before, copy)
    script.apply(copy)
    book = openpyxl.load_workbook(copy)
    header = [cell.value for cell in book[sheet][1]]
    found = next(row for row in book[sheet].iter_rows(min_row=2) if row[0].value == find)
    found[header.index(column)].value = 7
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(script.ReapplyError, match=named):
        script.apply(copy)
    assert copy.read_bytes() == held
