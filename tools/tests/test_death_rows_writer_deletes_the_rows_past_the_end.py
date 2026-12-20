"""`tools/reapply_death_trees_workbook.py`'s `_write` deletes the rows past the new end when a sheet shrinks.

A node rewritten in place with fewer rows than it held (`Node.before`) makes the Passive Effects sheet shorter. Until
the Soul Collector tree edit of 2026-12-19 the writer wrote only the new rows, so the old last rows stayed below them as
copies of rows already written; `_read_back` refused the result, but only after the workbook was saved. That edit was
the first rewrite to shrink the sheet (1231 rows to 1213) and found it on a copy.

This builds a small sheet in memory: three rows on one Death node, rewritten to one, with a row of another tree after
them. The sheet must end up holding exactly the two rows the plan intends, and no row after them, empty or not.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_death_trees_workbook as base  # noqa: E402

NODE = base.SC + "basic_c_c0"
OTHER = "Ravager_basic_spine_001"


def a_sheet_with_three_rows_on_one_node():
    book = openpyxl.Workbook()
    sheet = book.active
    sheet.title = base.EFFECTS_SHEET
    header = list(base.EFFECT_COLUMNS) + [column for column, _ in base.OPTIONAL_EFFECT_COLUMNS]
    sheet.append(header)
    for points in (4, 8, 12):
        sheet.append([NODE, "siphon_linger_seconds", "flat", 1, None, None, None, None, None, None,
                      "Lingering Pull", None, points])
    sheet.append([OTHER, "max_health", "increased", 1, None, None, None, None, None, None, "Stray", None, None])
    return book, sheet


def rows_of(sheet) -> list[tuple]:
    rows = [tuple(row) for row in sheet.iter_rows(min_row=2, values_only=True)]
    while rows and all(value is None for value in rows[-1]):
        rows.pop()
    return rows


def test_a_rewrite_that_shrinks_the_sheet_leaves_no_row_past_its_end():
    book, sheet = a_sheet_with_three_rows_on_one_node()
    before = tuple(base.Row("siphon_linger_seconds", "flat", 1, min_points=points) for points in (4, 8, 12))
    node = base.Node(NODE, "Lingering Pull", (base.Row("siphon_linger_seconds", "flat", 0.5),), before=(before,))

    plan = base.plan_effects(sheet, (node,))
    assert plan.changed == 1 and len(plan.new) == 2, plan.report
    base._write(sheet, plan)

    written = rows_of(sheet)
    assert len(written) == 2, (
        f"the sheet holds {len(written)} rows after a rewrite from 4 to 2; the rows past the new end were not "
        f"emptied: {written[2:]}")
    assert written[0][0] == NODE and written[0][3] == 0.5
    assert written[1][0] == OTHER
    assert sheet.max_row == 3, f"the sheet still runs to row {sheet.max_row}: the rows past the end were not deleted"
    base._read_back(book, plan, base.EFFECTS_SHEET)
