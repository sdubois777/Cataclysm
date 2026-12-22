"""The Singularity's passive tree, stages 1 and 2: what `tools/reapply_singularity_tree_workbook.py` writes into the design workbook.

WHAT IS HELD. Each node the script names has that name in its tree. The workbook holds exactly the script's rows on them. The
nodes and options of the tree that still wait (`NO_ROW_YET`) have no row, and no other of its 82 is without one. On a
copy the script writes once, its four nodes of other classes can be put back, and a node somebody rewrote since is refused
with nothing saved.

THE REST IS ELSEWHERE: the generator's rules for the event `enemy_moved` in `test_every_move_of_an_enemy_is_noted.py`, the
rule that a sentence about Fervour decay reaches every class's decay in `test_apply_fervour_decay_rows.py`, and the game's
half in `game/Source/Cataclysm/Tests/CataclysmSingularityTreeTests.cpp`.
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

import reapply_singularity_tree_workbook as script  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
SHEET = script.base.EFFECTS_SHEET

#: THE NODES AND OPTIONS THAT DO NOTHING YET, because each needs a mechanism of stage 2 or 3. Take one out with its rows.
NO_ROW_YET = (
    {(f"Singularity_keystone_{each}", 0)
     for each in ("a_kB", "a_kC", "b_kC", "d_kB")}
    | {("Singularity_capstone_25", 3), ("Singularity_capstone_50", 2), ("Singularity_capstone_50", 3),
       ("Singularity_capstone_100", 3), ("Singularity_capstone_200", 3)}
)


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
    assert script.apply(check_only=True) == ["every row of the Singularity's tree is already written; nothing written"]


def test_the_trees_82_lines_have_rows_or_are_listed_as_waiting():
    lines = {line for line in _names() if line[0].startswith(script.SING)}
    held = {(row["Node"], int(row["Option"] or 0)) for row in _csv("PassiveEffects.csv")
            if row["Node"].startswith(script.SING)}
    assert (len(lines), len(held) + len(NO_ROW_YET)) == (82, 82)
    assert held == {(node.key, node.option) for node in script.TREE}
    assert lines - held == NO_ROW_YET


# ---- the script on copies ----

@pytest.fixture(scope="module")
def before(tmp_path_factory) -> pathlib.Path:
    """A copy of the workbook without the script's rows: the tree's own nodes empty, the four of other classes as before."""
    copy = tmp_path_factory.mktemp("before_the_singularity_tree") / "workbook.xlsx"
    shutil.copyfile(script.WORKBOOK, copy)
    script.take_out(copy)
    book = openpyxl.load_workbook(copy)
    emptied = script.base.plan_effects(
        book[SHEET], tuple(script.Node(node.key, node.label, (), node.option, before=(node.rows,)) for node in script.TREE),
        any_tree=True)
    assert emptied.changed == len(script.TREE)
    script.base._write(book[SHEET], emptied)
    book.save(copy)
    return copy


def _rows_of_others(workbook: pathlib.Path) -> list[tuple]:
    """Every row of the sheet but the Singularity's own nodes', in order."""
    sheet = openpyxl.load_workbook(workbook, read_only=True)[SHEET]
    return [row for row in sheet.iter_rows(values_only=True) if not str(row[0]).startswith(script.SING)]


def test_the_script_writes_once_and_take_out_puts_the_other_classes_nodes_back(before, tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(before, copy)
    was = _rows_of_others(copy)

    skills = openpyxl.load_workbook(copy)
    cell = next(c for row in skills[script.SKILLS_SHEET].iter_rows() for c in row
                if isinstance(c.value, str) and script.SNATCH_NOW in c.value)
    cell.value = cell.value.replace(script.SNATCH_NOW, script.SNATCH_BEFORE)
    tags = next(c for row in skills[script.SKILLS_SHEET].iter_rows() for c in row if c.value == script.DARK_STARS_TAGS_NOW)
    tags.value = script.DARK_STARS_TAGS_BEFORE
    skills.save(copy)

    # EVERY NODE, SNATCH'S SENTENCE AND DARK STAR'S TAGS.
    assert script.apply(copy)[-1].startswith(f"wrote {len(script.NODES) + 2} change(s)")
    assert script.apply(copy)[-1].endswith("nothing written")
    added = sum(len(node.rows) - len(node.before[0]) for node in script.ELSEWHERE)
    assert len(_rows_of_others(copy)) == len(was) + added

    script.take_out(copy)
    assert _rows_of_others(copy) == was


def test_a_node_somebody_rewrote_since_is_refused_with_nothing_saved(before, tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(before, copy)
    book = openpyxl.load_workbook(copy)
    header = [cell.value for cell in book[SHEET][1]]
    (found,) = [row for row in book[SHEET].iter_rows(min_row=2)
                if row[header.index("Node")].value == "Berserker_trunk_007"]
    found[header.index("Value Per Point")].value = -0.3
    book.save(copy)
    held = copy.read_bytes()
    with pytest.raises(script.ReapplyError, match="Berserker_trunk_007"):
        script.apply(copy)
    assert copy.read_bytes() == held
