"""The Avatar of Madness' passive tree and class line: what `tools/reapply_avatar_tree_workbook.py` writes into the workbook.

WHAT IS HELD. Each node the script names has that name in its tree. The workbook holds exactly the script's rows on them, the
class's six stats and the sentence that a madness lasts 3 seconds. The nodes and options of the tree that still wait
(`NO_ROW_YET`) have no row, and no other of its 82 is without one. On a copy the script writes once, and a stat somebody
changed since is refused with nothing saved.

THE GAME'S HALF is in `game/Source/Cataclysm/Tests/CataclysmAvatarTreeTests.cpp` and `CataclysmAvatarNodeTests.cpp`.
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

import reapply_avatar_tree_workbook as script  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
CAPSTONES = tuple(f"capstone_{points}" for points in (25, 50, 100, 200))

#: THE NODES AND OPTIONS THAT DO NOTHING YET: nine keystones and eight choices, steps 3 and 4.
NO_ROW_YET = frozenset(
    [(script.AVATAR + "keystone_spine_003", 0)]
    + [(script.AVATAR + f"keystone_{arm}_k{letter}", 0) for arm in "bcd" for letter in "ABC" if arm + letter != "dA"]
    + [(script.AVATAR + capstone, option) for capstone in CAPSTONES for option in (1, 2, 3)
       if (capstone, option) not in {("capstone_25", 3), ("capstone_50", 2), ("capstone_50", 3), ("capstone_100", 3)}])


def _csv(name: str) -> list[dict[str, str]]:
    with (DATA / name).open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def _names() -> dict[tuple[str, int], str]:
    """The name of every node of this tree, under option 0, and of every option of its capstones."""
    names: dict[tuple[str, int], str] = {}
    for row in _csv("PassiveNodes.csv"):
        if row["Name"].startswith(script.AVATAR):
            options = {number: row[f"Option{number}Name"] for number in (1, 2, 3) if row[f"Option{number}Name"]}
            names.update({(row["Name"], number): name for number, name in options.items()}
                         or {(row["Name"], 0): row["NodeName"]})
    return names


def test_each_node_the_script_names_has_that_name():
    names = _names()
    assert {(node.key, node.option): node.label for node in script.NODES} == {
        (node.key, node.option): names.get((node.key, node.option)) for node in script.NODES}


def test_the_repository_workbook_holds_every_row():
    assert script.apply(check_only=True) == ["every row of the Avatar of Madness is already written; nothing written"]


def test_the_trees_82_lines_have_rows_or_are_listed_as_waiting():
    lines = set(_names())
    held = {(row["Node"], int(row["Option"] or 0)) for row in _csv("PassiveEffects.csv")
            if row["Node"].startswith(script.AVATAR)}
    assert (len(lines), len(held), len(NO_ROW_YET)) == (82, 65, 17)
    assert held == {(node.key, node.option) for node in script.NODES}
    assert lines - held == NO_ROW_YET


def test_the_class_has_the_six_stats_and_the_game_reads_them():
    rows = {row["Stat"]: (float(row["Base"]), float(row["PerLevel"])) for row in _csv("ClassStats.csv")
            if row["ClassName"] == script.CLASS}
    assert rows == {stat: (float(base), float(level)) for _, stat, base, level in script.CLASS_STATS}


# ---- the script on copies ----

@pytest.fixture(scope="module")
def before(tmp_path_factory) -> pathlib.Path:
    """A copy of the workbook without anything the script writes."""
    copy = tmp_path_factory.mktemp("before_the_avatar_tree") / "workbook.xlsx"
    shutil.copyfile(script.WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    sheet = book[script.base.EFFECTS_SHEET]
    emptied = script.base.plan_effects(
        sheet, tuple(script.Node(node.key, node.label, (), node.option, before=(node.rows,)) for node in script.NODES),
        any_tree=True)
    assert emptied.changed == len(script.NODES)
    script.base._write(sheet, emptied)
    stats = book[script.base.CLASS_SHEET]
    mine = [row[0].row for row in stats.iter_rows(min_row=2) if row[0].value == script.CLASS]
    assert len(mine) == len(script.CLASS_STATS)
    for number in reversed(mine):
        stats.delete_rows(number)
    cell = next(c for row in book[script.DEBUFFS_SHEET].iter_rows() for c in row
                if isinstance(c.value, str) and script.MADNESS_NOW in c.value)
    cell.value = cell.value.replace(script.MADNESS_NOW, script.MADNESS_BEFORE)
    book.save(copy)
    return copy


def test_the_script_writes_once(before, tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(before, copy)
    assert script.apply(copy)[-1].startswith(f"wrote {len(script.NODES) + len(script.CLASS_STATS) + 1} change(s)")
    assert script.apply(copy)[-1].endswith("nothing written")


def test_a_stat_somebody_changed_since_is_refused_with_nothing_saved(tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(script.WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    (found,) = [row for row in book[script.base.CLASS_SHEET].iter_rows(min_row=2)
                if (row[0].value, row[1].value) == (script.CLASS, "max_health")]
    found[2].value = 81
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(script.ReapplyError, match="max_health"):
        script.apply(copy)
    assert copy.read_bytes() == held
