"""`tools/apply_war_squads_heavy_share_2026_12_12.py`: the Heavy figures that move when War's six creatures join the
heavily armoured share.

Only tests that need no copy of the workbook, by the owner's choice of 2026-12-11 recorded in `docs/DECISIONS.md`
(the workbook-script tests). The script was run on copies before it was run on the repository's workbook: once to
write, once more to find nothing, and once on a copy with a wrong cell, which it refused with nothing saved.
"""

from __future__ import annotations

import pathlib
import sys
from fractions import Fraction

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_war_squads_heavy_share_2026_12_12 as script  # noqa: E402
import skill_damage  # noqa: E402


def test_the_repository_s_workbook_holds_the_figures_at_five_fourteenths(tmp_path):
    """Against the workbook with `tools/apply_heavy_no_cooldown_2026_12_16.py` taken out, which rewrote every Heavy's
    damage after this script (ruling B of 2026-12-16, `before_heavy_no_cooldown.py`)."""
    from before_heavy_no_cooldown import workbook

    assert script.check(workbook(tmp_path))


def test_it_moves_the_share_from_three_eighths_to_the_figure_skill_damage_holds():
    assert Fraction(script.BEFORE_SHARE).limit_denominator(100) == Fraction(3, 8)
    assert Fraction(script.AFTER_SHARE).limit_denominator(100) == Fraction(5, 14)
    assert skill_damage.HEAVILY_ARMOURED == script.AFTER_SHARE


def test_the_two_shares_give_different_figures_so_the_script_has_something_to_check():
    """A positive control: were the two shares to price every row alike, the check above could not fail."""
    import openpyxl

    import reapply_skill_damage_workbook as base
    from before_heavy_no_cooldown import written_then

    book = openpyxl.load_workbook(script.WORKBOOK, read_only=False)
    _, slots = base.plan_slots(book)
    sheet = book[base.SKILLS_SHEET]
    at = base.header_of(sheet, base.SKILL_COLUMNS)
    rows = []
    for cells in sheet.iter_rows(min_row=2):
        value = {column: cells[at[column] - 1].value for column in base.SKILL_COLUMNS}
        # A HEAVY WRITTEN SINCE IS LEFT OUT: it would move the middle both shares' figures are solved from.
        if base.empty(value[base.NAME]) or not written_then(value[base.SLOT], value[base.NAME]):
            continue
        stated = None if base.empty(value[base.DAMAGE_PERCENT]) else float(value[base.DAMAGE_PERCENT])
        rows.append(skill_damage.Row(str(value[base.NAME]), str(value[base.SLOT] or ""), str(value[base.SHAPE] or ""),
                                     str(value[base.PARAMS] or ""), stated))
    before = script._figures_at(script.BEFORE_SHARE, rows, slots)
    after = script._figures_at(script.AFTER_SHARE, rows, slots)
    moved = sorted(name for name in after if script._moved(before[name]) != script._moved(after[name]))
    # MOLTEN CLEAVE LEFT THIS LIST ON 2026-12-18 (`apply_molten_cleave_line_across_arc_2026_12_18`): with its 1.5 m
    # line across its arc its figure here is 170 under both shares; with its 4 m patch it was 152 and 151. Nine rows
    # still move, so the check above can still fail.
    assert moved == sorted(["Backswing", "Coffin Nail", "Erasure", "Flaying Lash", "Gravepoint", "Gravetouch",
                            "Hungering Soul", "Impale", "Wild Lash"])
