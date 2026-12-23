"""`tools/reapply_death_trees_workbook.py`, the Death trees' rows and class lines,
checked on the committed workbook and on copies of it.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

THE WORKBOOK IN `docs/` HOLDS THE DEATH ROWS, and the first test says so: if a
branch takes another branch's workbook in a merge without re-running the script,
the rows are missing and this fails before anything else. The rest take the
Death rows OUT of a copy -- the state every workbook was in before 2026-11-24 --
and require the script to put back exactly the committed sheets.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl
import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_death_remains_workbook as remains  # noqa: E402
import reapply_death_finish_soul_collector_workbook as finish_a  # noqa: E402
import reapply_death_finish_b_workbook as finish_b  # noqa: E402
import reapply_death_trees_workbook as reapply  # noqa: E402
import reapply_death_finish_c_workbook as finish_c  # noqa: E402
import reapply_death_finish_e_shadow_workbook as finish_e  # noqa: E402

sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))
import without_the_aura_reservation  # noqa: E402

#: THE SCRIPTS THAT WRITE MORE DEATH ROWS AFTER THIS ONE, in the order the bundle ran them on the committed workbook.
#: Taking every Death row out takes theirs out too, so rebuilding the committed sheets runs each after this script. The
#: finishing of the Death Cataclysm (2026-11-26): each slice owns its own script. AN EXPLICIT LIST IN RUN ORDER, not the
#: scripts' names sorted, which slice E proposed: slice D's script is `reapply_death_remains_workbook.py` and would not
#: match a `reapply_death_finish_*` search, and the order a workbook holds rows in is the order they were written.
#: Each entry is the slice and the call that writes its rows. Slice D's is `base.apply` with its nodes, as slice D's
#: own test called it: its script's `apply` also writes the tag `Minion.RaisedOnRemains` to the Tags sheet, which is
#: not among the sheets compared here and is not taken out with the Death rows.
FOLLOWING = (
    ("C", finish_c.apply),
    ("E", finish_e.apply),
    ("D", lambda path: remains.base.apply(path, nodes=remains.NODES, label=remains.LABEL)),
    ("A", finish_a.apply),
    ("B", finish_b.apply),
)


# COMPARED WITH THE AURA RESERVATION OF 2026-11-27 TAKEN OUT: it came after these scripts and appends its passive
# rows after theirs. `without_the_aura_reservation.py` says why.
WORKBOOK = without_the_aura_reservation.workbook()
def sheet_rows(path: pathlib.Path, title: str) -> list[tuple]:
    sheet = openpyxl.load_workbook(path, read_only=True)[title]
    rows = [tuple(r) for r in sheet.iter_rows(values_only=True)]
    while rows and all(v is None for v in rows[-1]):
        rows.pop()
    return rows


def test_the_committed_workbook_holds_every_death_row():
    book = openpyxl.load_workbook(WORKBOOK)
    effects = reapply.plan_effects(book[reapply.EFFECTS_SHEET])
    classes = reapply.plan_class_stats(book[reapply.CLASS_SHEET])
    assert effects.changed == 0 and classes.changed == 0, (
        "docs/All_Things_Cataclysm.xlsx does not hold the Death trees' rows. If "
        "another branch's workbook was taken in a merge, run "
        "python tools/reapply_death_trees_workbook.py\n"
        + "\n".join(effects.report + classes.report))


def test_it_writes_death_rows_only():
    """A row for another tree, or a line for another class, is refused before
    anything is read, so the script cannot reach past the Death trees."""
    book = openpyxl.load_workbook(WORKBOOK)
    stray = reapply.Node("Ravager_basic_spine_001", "Stray",
                         (reapply.Row("max_health", "increased", 1),))
    with pytest.raises(reapply.ReapplyError, match="not a Death node"):
        reapply.plan_effects(book[reapply.EFFECTS_SHEET], reapply.NODES + (stray,))
    with pytest.raises(reapply.ReapplyError, match="Ravager is not one of Soul Collector, Necromancer, Shadow"):
        reapply.plan_class_stats(book[reapply.CLASS_SHEET],
                                 reapply.CLASS_STATS + (("Ravager", "evasion", 1, 0),))


def test_no_node_or_class_stat_is_listed_twice():
    keys = [(n.key, n.option) for n in reapply.NODES]
    assert len(keys) == len(set(keys))
    lines = [(c, s) for c, s, _, _ in reapply.CLASS_STATS]
    assert len(lines) == len(set(lines))


def test_every_node_named_is_a_node_of_its_tree_and_a_capstone_row_names_an_option():
    """A node key the tree files do not hold would write rows the generator then
    refuses; an option on a node that is not a capstone would never be offered."""
    import generate_datatables as gen

    nodes = {row["Name"]: row for row in gen.passive_nodes()}
    for node in reapply.NODES:
        # A NODE THE TREE NO LONGER HOLDS, NAMED WITH NO ROWS so its old rows are removed: Sidestep, removed by the
        # Shadow tree's slice S3 (2026-12-20). It writes nothing, so nothing is refused.
        if node.key not in nodes and not node.rows:
            assert node.before, f"{node.key} names no rows and no rows to remove"
            continue
        assert node.key in nodes, f"{node.key} is not a node of any tree"
        kind = nodes[node.key]["Kind"]
        if node.option:
            assert kind == "capstone", f"{node.key} names option {node.option}"
            assert nodes[node.key][f"Option{node.option}Name"] == node.label, node.key
        else:
            # A CAPSTONE ROW WITH NO OPTION only where the capstone's own sentence
            # states a clause beside its choice: the coordinating session's ruling
            # 4 of 2026-11-25, the Soul Collector vows' Fervour thresholds.
            assert kind != "capstone" or gen.capstone_states_a_clause(nodes[node.key]["Description"]), (
                f"{node.key} is a capstone and names no option")
            assert nodes[node.key]["NodeName"] == node.label, node.key


def test_an_action_row_reads_back_as_it_was_written():
    """An action row has no stat and no value kind; every action column it states
    comes back from its cells, so a second run finds it unchanged."""
    node = reapply.Node("Shadow_basic_spine_008", "Envenom", ())
    for row in (reapply.A("apply_status", 6, event="critical_strike", ailment="Poison",
                          trigger_cooldown=0),
                reapply.A("execute_target", 100, event="hit_dealt", cond="target_health_below",
                          cond_value=15),
                reapply.R("attack_damage", "increased", 1, scale="own_stacks", step=1, cap=10,
                          event="kill", stack_seconds=2, min_points=2)):
        cells = reapply.cells_from_row(node, row)
        assert reapply.row_from_cells(cells).key() == row.key(), row
