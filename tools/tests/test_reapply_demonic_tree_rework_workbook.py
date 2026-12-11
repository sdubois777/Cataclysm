"""`tools/reapply_demonic_tree_rework_workbook.py`, the Demonic tree rework's
Passive Effects rows, checked on the committed workbook and on copies of it.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

THE WORKBOOK IN `docs/` HOLDS THE REWORK, and the first test says so: if a branch
takes `development`'s workbook without re-running the script, the rows are
missing and this fails before anything else. The rest put a copy BACK to the
rows the rework was approved against -- the script's own changes, read the other
way -- and require the script to turn that back into the committed sheet.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import reapply_demonic_tree_rework_workbook as reapply  # noqa: E402
import without_the_aura_reservation  # noqa: E402

# COMPARED WITH THE AURA RESERVATION OF 2026-11-27 TAKEN OUT: it came after this script and adds rows to its nodes.
# `without_the_aura_reservation.py` says why.
WORKBOOK = without_the_aura_reservation.workbook()


def sheet_rows(path: pathlib.Path) -> list[tuple]:
    sheet = openpyxl.load_workbook(path, read_only=True)[reapply.SHEET]
    rows = [tuple(r) for r in sheet.iter_rows(values_only=True)]
    while rows and all(v is None for v in rows[-1]):
        rows.pop()
    return rows


def reverse(changes=reapply.CHANGES) -> tuple:
    """Every change the other way: from the rows it writes to the first state it
    was approved against."""
    return tuple(reapply.Change(c.node, c.option, (c.after,), c.before[0], None)
                 for c in changes)


def test_the_committed_workbook_holds_every_change():
    book = openpyxl.load_workbook(WORKBOOK, read_only=False)
    plan = reapply.plan(book[reapply.SHEET])
    assert plan.changed == 0 and not plan.add_cap_column, (
        "docs/All_Things_Cataclysm.xlsx does not hold the Demonic tree rework's rows. "
        "If development's workbook was taken in a merge, run "
        "python tools/reapply_demonic_tree_rework_workbook.py\n" + "\n".join(plan.report))


def test_every_for_every_n_points_series_is_whole_and_counts_from_n():
    """The steps helper: one row at each multiple of N up to the node's points."""
    rows = reapply.steps("life_leech", "flat", 1, every=2, most=10)
    assert [r.min_points for r in rows] == [2, 4, 6, 8, 10]
    assert {r.value for r in rows} == {1}
    assert [r.min_points for r in reapply.steps("fervour_per_cast", "flat", 1, every=3,
                                                most=12)] == [3, 6, 9, 12]


def test_no_change_is_listed_twice_and_every_change_alters_something():
    keys = [(c.node, c.option) for c in reapply.CHANGES]
    assert len(keys) == len(set(keys))
    for change in reapply.CHANGES:
        for state in change.before:
            assert reapply._multiset(state) != reapply._multiset(change.after), change.node
