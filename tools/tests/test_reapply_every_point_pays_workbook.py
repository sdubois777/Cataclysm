"""The "every point pays" batch (`tools/reapply_every_point_pays_workbook.py`, 2026-12-20).

THE OWNER'S RULE: every point put into a passive node gives something. Section B turns each "for every N points" ladder
into one per-point row with the same total at full points; section A, once its figures are ruled, adds a per-point part
to a node that had none. These tests hold the rule, the totals, the sentences, the tables, and the script's own
behaviour on a copy of the workbook: written once, then nothing, and taken out again exactly.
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
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import reapply_death_trees_workbook as base  # noqa: E402
import reapply_every_point_pays_workbook as batch  # noqa: E402
import without_the_berserker_tree_edit  # noqa: E402
import without_the_bulwark_tree_edit  # noqa: E402
import without_the_every_point_pays_batch as without  # noqa: E402
import without_the_masochist_tree_edit  # noqa: E402
import without_the_necromancer_tree_edit  # noqa: E402

DATA = REPO_ROOT / "game" / "Data"
DOCS = REPO_ROOT / "docs"
WORKBOOK = DOCS / "All_Things_Cataclysm.xlsx"

#: The thresholds the owner keeps ("threshold bonuses are welcome"): Crimson Tide's instant leech at 5 points, and
#: Lingering Rot's ground, a fixed 4 seconds from the first point; Blood Tithe's cheaper cost at 6.
KEPT_THRESHOLDS = {("Berserker_leech_001", "leech_payout_rate"): 5,
                   ("Necromancer_basic_ch_a1", "minion_detonation_rot_seconds"): 1,
                   ("Bulwark_basic_jg_resolve_001", "fervour_lost_to_regeneration"): 6,
                   ("Bulwark_basic_jg_resolve_001", "regeneration_per_fervour_loss"): 6}

#: What section A adds that the node did not have before: Chain Reaction's trap damage, as ruled 2026-12-20.
ADDED = {"Saboteur_basic_trap_qty_002": {("minion_damage", None, None, "Type.Trap", None, None, None)}}


def _max_points() -> dict[str, int]:
    with open(DATA / "PassiveNodes.csv", encoding="utf-8", newline="") as handle:
        return {row["Name"]: int(float(row["MaxPoints"])) for row in csv.DictReader(handle)}


def _paid(row, points: int) -> float:
    """What a row grants at `points`, as `UCataclysmPassiveTree::PointsPaid` reads it: every point with no threshold,
    once from its threshold."""
    if not row.min_points:
        return float(row.value) * points
    return float(row.value) if points >= row.min_points else 0.0


def _totals(rows, points: int) -> dict[tuple, float]:
    totals: dict[tuple, float] = {}
    for row in rows:
        what = (row.stat, row.action, row.event, row.tags, row.cond, row.cond_value, row.scale)
        totals[what] = totals.get(what, 0.0) + _paid(row, points)
    return totals


def test_there_are_thirteen_nodes_in_section_b_and_four_in_section_a():
    assert len(batch.SECTION_B) == 13
    assert [node.label for node in batch.SECTION_A] == ["Shared Leech", "Blood Tithe", "Overkill", "Chain Reaction"]
    assert {node.key for node in batch.NODES} == {each.node for each in batch.SENTENCES}


@pytest.mark.parametrize("node", batch.NODES, ids=lambda node: node.label)
def test_the_first_point_gives_something(node):
    """The rule itself: no row waits for more than one point, other than a threshold the owner keeps, and every node
    has a row that pays from its first point."""
    for row in node.rows:
        if row.min_points and row.min_points > 1:
            assert KEPT_THRESHOLDS.get((node.key, row.stat)) == row.min_points, (node.key, row)
    assert any(_paid(row, 1) > 0 for row in node.rows), node.key


@pytest.mark.parametrize("node", batch.NODES, ids=lambda node: node.label)
def test_each_total_at_full_points_is_what_the_ladder_gave(node):
    """The same total at full points as the rows replaced, stat by stat, and nothing else new but what section A adds.
    Blood Coin's third of a Fervour a point is 0.3333, so 3.9996 at 12 points against 4: the one figure held to a
    thousandth rather than exactly."""
    points = _max_points()[node.key]
    old, new = _totals(node.before[0], points), _totals(node.rows, points)
    assert set(new) - set(old) == ADDED.get(node.key, set()), node.key
    assert set(old) <= set(new), node.key
    for what, total in old.items():
        assert new[what] == pytest.approx(total, abs=0.001), (node.key, what, points)


def test_lingering_rot_ground_outlasts_the_first_damage_sweep():
    """WHY LINGERING ROT IS NOT 0.5 SECONDS A POINT: a ground zone first deals damage one second after it appears
    (`ACataclysmGroundZone::TickSeconds`, the sweep's first delay), so half a second of ground would deal nothing and
    the first point would give nothing."""
    source = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmGroundZone.cpp").read_text(
        encoding="utf-8")
    assert "TickSeconds, /*bLoop=*/true, /*InFirstDelay=*/TickSeconds);" in source
    (rot,) = [node for node in batch.NODES if node.key == "Necromancer_basic_ch_a1"]
    (seconds,) = [row for row in rot.rows if row.stat == "minion_detonation_rot_seconds"]
    assert _paid(seconds, 1) >= 1.0


@pytest.mark.parametrize("sentence", batch.SENTENCES, ids=lambda each: each.node)
def test_the_tree_files_hold_the_new_sentences(sentence):
    text = (DOCS / batch.tree_file(sentence.tree)).read_text(encoding="utf-8")
    # CRIMSON TIDE'S was put in another order by the owner's Berserker tree edit of 2026-12-21, and MANTLE OF BONE'S gained
    # "Your basic attack does not." by the owner's Necromancer tree edit of the same day. THREE OF THE MASOCHIST'S were
    # corrected by the owner's edit of that tree, the same day too.
    now = without_the_necromancer_tree_edit.sentence_now(without_the_berserker_tree_edit.sentence_now(sentence.after))
    now = without_the_masochist_tree_edit.sentence_now(now)
    assert text.count(f'"description": "{now}"') == 1
    assert f'"description": "{sentence.before}"' not in text


def test_the_generated_csv_holds_the_rows():
    with open(DATA / "PassiveEffects.csv", encoding="utf-8", newline="") as handle:
        held = list(csv.DictReader(handle))
    for node in batch.NODES:
        rows = [row for row in held if row["Node"] == node.key]
        assert len(rows) == len(node.rows), node.key
        assert sorted(float(row["ValuePerPoint"]) for row in rows) == sorted(float(row.value) for row in node.rows)
        assert sorted(int(float(row["MinPoints"] or 0)) for row in rows) == sorted(
            int(row.min_points or 0) for row in node.rows), node.key


def test_the_committed_workbook_holds_the_batch():
    """FAILS UNTIL THE BATCH'S WORKBOOK STEP: the design workbook is written once it is this branch's turn."""
    report = batch.apply(WORKBOOK, check_only=True)
    assert report[-1].endswith("nothing written"), "\n".join(report)


def test_the_script_writes_the_batch_once_and_take_out_puts_it_all_back(tmp_path):
    """From the workbook without the batch: every node rewritten, a second run writes nothing, and `take_out` returns
    every row of the sheet to where and what it was, and the tree files' sentences with it."""
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(without.workbook(), copy)
    before = base._snapshot(openpyxl.load_workbook(copy)[base.EFFECTS_SHEET])

    report = batch.apply(copy)
    assert report[-1].startswith(f"wrote {len(batch.NODES)} change(s)"), report
    assert batch.apply(copy)[-1].endswith("nothing written")

    trees = tmp_path / "trees"
    trees.mkdir()
    # THE TREE FILES AS THE BATCH LEFT THEM: with the owner's Bulwark and Berserker tree edits of 2026-12-21, which came
    # after it, taken out.
    as_the_batch_left_them = without_the_bulwark_tree_edit.workbook().parent
    for tree in {each.tree for each in batch.SENTENCES}:
        shutil.copyfile(as_the_batch_left_them / batch.tree_file(tree), trees / batch.tree_file(tree))
    batch.take_out(copy, trees)
    assert base._snapshot(openpyxl.load_workbook(copy)[base.EFFECTS_SHEET]) == before
    for each in batch.SENTENCES:
        text = (trees / batch.tree_file(each.tree)).read_text(encoding="utf-8")
        assert text.count(f'"description": "{each.before}"') == 1, each.node


def test_take_out_refuses_a_workbook_holding_part_of_the_batch(tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(without.workbook(), copy)
    book = openpyxl.load_workbook(copy)
    one = base.plan_effects(book[base.EFFECTS_SHEET], batch.NODES[:1], any_tree=True)
    base._write(book[base.EFFECTS_SHEET], one)
    book.save(copy)
    with pytest.raises(batch.ReapplyError, match="part of the batch"):
        batch.take_out(copy)


def test_the_script_refuses_a_node_somebody_changed_since(tmp_path):
    copy = tmp_path / "workbook.xlsx"
    shutil.copyfile(without.workbook(), copy)
    book = openpyxl.load_workbook(copy)
    sheet = book[base.EFFECTS_SHEET]
    header = [cell.value for cell in sheet[1]]
    node, value = header.index("Node") + 1, header.index("Value Per Point") + 1
    (first,) = [index for index in range(2, sheet.max_row + 1)
                if sheet.cell(index, node).value == "Masochist_basic_bt_stem0"][:1]
    sheet.cell(first, value).value = 7
    book.save(copy)
    with pytest.raises(batch.ReapplyError, match="Masochist_basic_bt_stem0"):
        batch.apply(copy, check_only=True)
