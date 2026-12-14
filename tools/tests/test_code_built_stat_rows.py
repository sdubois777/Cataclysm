"""`CODE_BUILT_STATS` in `tools/generate_datatables.py`: one table of what a row may state for each code-built skill
enchantment stat, and its one refusal. Ruled by the coordinating session on 2026-12-14, in place of a refusal function
per stat.

TWO KINDS OF TEST. One case per table entry, so a new entry is tested by being added: a row as allowed passes, and a row
in the wrong bucket, with an action, with no Required Tags, or at a figure outside what is allowed is refused. And a
coverage test: every code-built stat that a shipped row states has an entry, or a refusal of its own, so a new stat
cannot be written into the workbook without one.

WHICH STATS ARE CODE BUILT is read from `docs/Skill_Enchantments.md`, where each is recorded: a Status cell saying
"CODE BUILT <date> as `<stat>`", or, once its row is written, "BUILT <date> as `<stat>` ... (the code ...)". The stats
are the names in backticks straight after "as" or "and" that are in `StatsWithNoAttribute`. A name after "with" is a
second row on a stat the game read before, such as Sundering Throw's `persistent_area_duration`, and is not one.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as generator  # noqa: E402

#: A cell recording a stat built in code, before its row and after it.
CODE_BUILT_CELL = re.compile(r"CODE BUILT 20\d\d-\d\d-\d\d as [^;|]*|BUILT 20\d\d-\d\d-\d\d as [^|]*?\(the code[^)]*\)")
SCOPE = "Item.Weapon.Wand, Element.Death, Slot.Movement"


def _row(stat: str, value: float, kind: str = "flat", action: str = "", tags: str = SCOPE) -> dict:
    return {"Name": f"Positive_Test#{stat}", "Stat": stat, "ValueKind": kind, "ValueLow": value,
            "ValueHigh": value, "RequiredTags": tags, "Action": action}


def _allowed_figure(allowed: generator.CodeBuiltStat) -> float:
    return allowed.exactly if allowed.exactly is not None else allowed.above + 1.0


def _wrong_figure(allowed: generator.CodeBuiltStat) -> float:
    return allowed.exactly + 1.0 if allowed.exactly is not None else allowed.above


def _refused(row: dict) -> list[str]:
    return generator.refuse_a_code_built_stat_row_the_game_cannot_read("EnchantmentEffects", [row])


@pytest.mark.parametrize("stat", sorted(generator.CODE_BUILT_STATS))
def test_each_entry_passes_an_allowed_row_and_refuses_each_wrong_one(stat):
    allowed = generator.CODE_BUILT_STATS[stat]
    good = _allowed_figure(allowed)
    assert _refused(_row(stat, good)) == []
    wrong = {
        "a 'more' row": _row(stat, good, kind="more"),
        "an action row": _row(stat, good, action="hit_dealt"),
        "an unscoped row": _row(stat, good, tags=""),
        f"a row at {_wrong_figure(allowed):g}": _row(stat, _wrong_figure(allowed)),
    }
    passed = [name for name, row in wrong.items() if not _refused(row)]
    assert not passed, f"{stat}: {passed} were not refused"
    for name, row in wrong.items():
        assert stat in " ".join(_refused(row)), name


def test_a_stat_outside_the_table_is_left_to_the_other_checks():
    """CONTROL: the refusal reads only its own stats."""
    assert _refused(_row("attack_damage", 40.0, kind="more", tags="")) == []


def test_the_shipped_rows_pass():
    with (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv").open(encoding="utf-8-sig", newline="") as handle:
        rows = list(csv.DictReader(handle))
    assert generator.refuse_a_code_built_stat_row_the_game_cannot_read("EnchantmentEffects", rows) == []


def _code_built_stats() -> set[str]:
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    named = {name for cell in CODE_BUILT_CELL.findall(pool) for name in re.findall(r"\b(?:as|and) `([a-z_]+)`", cell)}
    return named & generator.stats_with_no_attribute()


def test_every_code_built_stat_a_shipped_row_states_has_an_entry():
    with (REPO_ROOT / "game" / "Data" / "EnchantmentEffects.csv").open(encoding="utf-8-sig", newline="") as handle:
        shipped = {row["Stat"] for row in csv.DictReader(handle)}
    code_built = _code_built_stats()
    # CONTROL: the pool reader finds the stats it is meant to, so the test cannot pass by finding none.
    assert {"movement_return_carries_metres", "projectile_seeks_cursed_metres"} <= code_built, sorted(code_built)
    covered = set(generator.CODE_BUILT_STATS) | generator.CODE_BUILT_STATS_WITH_THEIR_OWN_REFUSAL
    missing = sorted((code_built & shipped) - covered)
    assert not missing, (
        f"{missing}: a shipped row states each and CODE_BUILT_STATS in tools/generate_datatables.py has no entry for "
        f"it. Add one saying what a row may state.")


def test_every_entry_is_a_code_built_stat():
    """An entry for a stat the pool does not record as built in code is a stat this table should not govern."""
    stray = sorted(set(generator.CODE_BUILT_STATS) - _code_built_stats())
    assert not stray, stray
