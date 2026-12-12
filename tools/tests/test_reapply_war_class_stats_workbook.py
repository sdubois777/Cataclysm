"""The War class stat lines script: what it writes, that it writes it once, and that it refuses a changed number.

SINCE 2026-12-11 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history.

Issue #932 (2026-11-27). The numbers are judgements; these tests hold the script's behaviour and the rules the lines must
meet, not the numbers themselves, which the simulation's copy (`sim/cataclysm_sim/classes.py`) is compared against by
`test_class_sheets_match_the_model.py` once the workbook holds them.
"""

from __future__ import annotations

import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import reapply_war_class_stats_workbook as war  # noqa: E402

def test_every_line_is_a_war_class_and_names_each_stat_once():
    seen = set()
    for class_name, stat, _, _ in war.CLASS_STATS:
        assert class_name in war.WAR_CLASSES, class_name
        assert (class_name, stat) not in seen, (class_name, stat)
        seen.add((class_name, stat))
    assert {c for c, _, _, _ in war.CLASS_STATS} == set(war.WAR_CLASSES)


def test_no_war_class_has_an_evasion_base():
    """No class line names evasion: the rule the Shadow's line was held to on 2026-11-24."""
    assert not [line for line in war.CLASS_STATS if line[1] == "evasion"]


def test_the_simulation_holds_the_same_numbers():
    from cataclysm_sim.classes import WAR_CLASSES

    for class_name, stat, base, per_level in war.CLASS_STATS:
        scaling = WAR_CLASSES[class_name].overrides[stat]
        assert (scaling.base, scaling.per_level) == pytest.approx((base, per_level)), (class_name, stat)
    named = {(c, s) for c, s, _, _ in war.CLASS_STATS}
    held = {(c, s) for c, d in WAR_CLASSES.items() for s in d.overrides}
    assert named == held


def test_the_repository_holds_every_war_class_line():
    """The committed workbook already holds every War class line this script writes: the check that still fails if a
    later edit changes one."""
    assert war.apply(war.WORKBOOK, check_only=True) == [
        "every War class line is already as this script writes it; nothing written"]
