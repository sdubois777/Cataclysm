"""The skill enchantment scripts that append rows to the design workbook, in the order they wrote it.

WHY. Each script's test compares a round trip with the workbook as that script found it, so every script that wrote
after it has to be taken out of a copy first, the latest first: a script appends its rows after the last ones there.
Until 2026-12-10 each test listed the later scripts itself, so a new script meant the same edit in thirteen files
(the earlier scripts' tests and `without_the_war_trees_rows.py`) and a rewritten docstring in each.

A NEW SCRIPT GOES AT THE END OF `APPEND_ORDER`, and nowhere else. Its own test calls `take_out_after` like the others,
and `test_enchantment_scripts_in_order.py` fails until the script is listed, and fails if the list's order is not the
order of the rows in the workbook.
"""

from __future__ import annotations

import importlib
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

#: Module names in `tools/`, the earliest first.
APPEND_ORDER = (
    "apply_skill_enchantments_2026_12_04",
    "apply_death_skill_enchantments_slice1_2026_12_05",
    "apply_death_skill_enchantments_slice2_2026_12_05",
    "apply_shotgun_enchantments_2026_12_05",
    "apply_siege_bolt_end_burst_2026_12_06",
    "apply_conflagration_burn_count_2026_12_06",
    "apply_none_spared_kill_throws_2026_12_09",
    "apply_war_skill_enchantments_batch1_2026_12_09",
    "apply_skill_enchantments_batch2_2026_12_09",
    "apply_skirmish_split_2026_12_09",
    "apply_skill_enchantments_batch3_2026_12_09",
    "apply_thrown_mine_2026_12_10",
    "apply_shield_bash_throw_2026_12_09",
    "apply_ballista_fan_2026_12_10",
    "apply_earthquake_star_2026_12_10",
    "apply_flaying_lash_echo_2026_12_10",
    "apply_rending_strike_line_2026_12_11",
    "apply_code_built_rows_2026_12_11",
)


def after(name: str | None) -> tuple[str, ...]:
    """The scripts that wrote after `name`, the latest first; every one of them for None."""
    later = APPEND_ORDER if name is None else APPEND_ORDER[APPEND_ORDER.index(name) + 1:]
    return tuple(reversed(later))


def take_out_after(name: str | None, workbook: pathlib.Path) -> None:
    """Take every script that wrote after `name` out of `workbook`, the latest first, by each script's own `take_out`,
    which refuses a copy that does not hold what it wrote. None takes every one out."""
    for each in after(name):
        importlib.import_module(each).take_out(workbook)
