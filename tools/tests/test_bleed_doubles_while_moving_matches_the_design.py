"""A bleed deals double while its target moves, in the engine as its design row states.

Issue #2929, the owner, 2026-11-25: "Correction, bleeds still tick, their magnitude increases against moving targets
though". `DoT_Bleed` in `game/Data/StatusEffects.csv` says a bleed deals "double damage while the affected target is
moving". The duration and the damage are columns, which `test_status_effect_numbers_match_their_prose.py` checks against
the same sentence. The doubling is not: the table has no column for it, and
`UCataclysmDebuffs::BleedDamageMultiplierWhileMoving` in C++ is what `UCataclysmVitalAttributeSet` reads. So the number
lives in a sentence and in a header, and this checks the two agree. Until 2026-12-23 this file pinned the four seconds of
movement a bleed ticked through (issue #918).

WHICH IS AUTHORITATIVE. The design. The CSV is generated from the DoTs sheet of `docs/All_Things_Cataclysm.xlsx`, so
a change starts in the workbook and `python tools/generate_datatables.py` writes the CSV.

WHY SOURCE TEXT. Continuous integration never builds the C++. The automation tests
`Cataclysm.Ailments.ABleedTicksForItsWholeTimeOnATargetStandingStill` and
`Cataclysm.Ailments.ABleedDealsDoubleAtEachTickItsTargetIsMovingAndDoesNotStop` check what the game does with the
number; this checks the number has not drifted from the sentence, which is what a pull request sees.
"""

from __future__ import annotations

import csv
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
STATUS_EFFECTS = REPO_ROOT / "game" / "Data" / "StatusEffects.csv"
DEBUFFS_HEADER = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
                  / "CataclysmDebuffs.h")
VITAL_SOURCE = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"
                / "CataclysmVitalAttributeSet.cpp")

ROW = "DoT_Bleed"

#: The number, and the row's own words for it, quoted from the workbook exactly.
MULTIPLIER = 2.0
PHRASE = "double damage while the affected target is moving"
#: The rule this replaced, which the row must not state again.
OLD_PHRASE = "only while the affected target is moving"


@pytest.fixture(scope="module")
def description() -> str:
    if not STATUS_EFFECTS.is_file():
        pytest.skip(f"{STATUS_EFFECTS} has not been generated")
    with STATUS_EFFECTS.open(newline="", encoding="utf-8-sig") as handle:
        found = {r["Name"]: r for r in csv.DictReader(handle)}
    assert ROW in found, (
        f"{ROW} is not in {STATUS_EFFECTS.name}. It is a row of the DoTs sheet of "
        "docs/All_Things_Cataclysm.xlsx; regenerate with python tools/generate_datatables.py")
    return found[ROW]["Description"]


def test_the_row_states_the_doubling_and_no_longer_the_gate(description: str) -> None:
    """The sentence is the only design record of the number, so it must keep saying it."""
    assert PHRASE in description, (
        f"the {ROW} description no longer says {PHRASE!r}. It reads:\n  {description}\n"
        "Edit the sentence in the DoTs sheet and this expectation together, or the number it states and the "
        "number the game uses can drift.")
    assert OLD_PHRASE not in description, f"the {ROW} description says again that a bleed needs movement:\n  {description}"


def test_the_multiplier_in_cpp_matches_the_sentence() -> None:
    text = DEBUFFS_HEADER.read_text(encoding="utf-8")
    match = re.search(r"static\s+constexpr\s+float\s+BleedDamageMultiplierWhileMoving\s*=\s*([0-9.]+)f?\s*;", text)
    assert match, (
        f"BleedDamageMultiplierWhileMoving is no longer a constant in {DEBUFFS_HEADER.name}. If it moved or became a row, "
        "rewrite this test to read it there -- do not delete it, because the number still lives in two places.")
    assert float(match.group(1)) == pytest.approx(MULTIPLIER), (
        f"the {ROW} row says {PHRASE!r} and UCataclysmDebuffs::BleedDamageMultiplierWhileMoving is "
        f"{match.group(1)}.")


def test_the_tick_reads_the_constant_rather_than_a_literal() -> None:
    """A 2 typed where a tick lands would leave the check above passing while the constant did nothing."""
    text = VITAL_SOURCE.read_text(encoding="utf-8")
    # COMMENTS OUT FIRST, so a comment naming the constant cannot stand in for code reading it.
    code = re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL))
    assert "UCataclysmDebuffs::BleedDamageMultiplierWhileMoving" in code, (
        f"{VITAL_SOURCE.name} no longer names UCataclysmDebuffs::BleedDamageMultiplierWhileMoving, so a bleed's "
        "tick is not reading the constant this file pins.")
