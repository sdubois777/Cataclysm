"""`tools/apply_imp_snare_reaping_2026_12_13.py`, run on copies of the real workbook.

SINCE 2026-12-13 ONLY THE TESTS THAT NEED NO COPY OF THE WORKBOOK ARE KEPT HERE, among them the check that the
repository's own workbook already holds what this script writes. That one still fails if a later edit changes a
row this script wrote. The script's pull request has merged and nothing runs the script again, so the tests that
ran it on a copy were removed, by the owner's choice recorded in `docs/DECISIONS.md` (2026-12-11, the
workbook-script tests). THE PARAGRAPHS BELOW DESCRIBE THIS FILE AS IT WAS BEFORE THAT; the removed tests are in
git history. They were removed when `apply_orbit_ring_sink_2026_12_13` became the newest script in
`tools/tests/enchantment_scripts_in_order.py`, so this one is no longer the newest.

WHAT IS HELD, as `test_apply_code_built_rows.py` held its three. The repository's workbook holds the three. Taken out by
the script's own `take_out`, `--check` reports work pending and writes nothing; a run writes them back, reproducing the
repository's two sheets value for value; a second run writes nothing; a cell holding some third value is refused with
nothing saved; rows moved by another branch are still found by their keys. And the four effect rows are written out
below: four flat stat rows with no action and no tag row, each enchantment scoped to its one skill, at the pool's
weights of 3, 2 and 2.

THE SCOPE TEST READS THE SCOPE FROM THE SCRIPT, not from a tag list of its own, so a change to the script's scope
reaches it.

THE SCRIPTS THAT WROTE AFTER THIS ONE are taken out of a copy first, the latest first, from the one list in
`tools/tests/enchantment_scripts_in_order.py`, so this round trip compares with the workbook as this script
found it.
"""

from __future__ import annotations

import csv
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "tools" / "tests"))

import apply_imp_snare_reaping_2026_12_13 as script  # noqa: E402
import generate_datatables as generator  # noqa: E402

def test_the_repository_holds_the_three():
    assert script.apply(script.WORKBOOK, check_only=True)[-1] == "everything is already written; nothing written"


def test_the_stats_are_the_ones_the_generator_refuses_bad_rows_of():
    """The new stats' rows as the generator reads them pass the refusals that name them. All four are new."""
    rows = [{"Name": f"{each.key}#{index}", "Stat": dict(effect).get("Stat", ""),
             "ValueKind": dict(effect).get("Value Kind", ""),
             "ValueLow": float(dict(effect).get("Value Low", 0)), "ValueHigh": float(dict(effect).get("Value High", 0)),
             "RequiredTags": each.skill_tags, "Action": ""}
            for each in script.SKILL_ENCHANTMENTS for index, effect in enumerate(each.effects, 1)
            if dict(effect).get("Stat")]
    assert generator.SUMMON_THROWN_METRES_STAT == "summon_thrown_metres"
    assert generator.SUMMON_ARRIVAL_DAMAGE_PERCENT_STAT == "summon_arrival_damage_percent"
    assert generator.TRAP_WORN_REARM_SECONDS_STAT == "trap_worn_rearm_seconds"
    assert generator.STRIKE_CAST_ON_AIMED_ENEMY_METRES_STAT == "strike_cast_on_aimed_enemy_metres"
    assert {row["Stat"] for row in rows} == {generator.SUMMON_THROWN_METRES_STAT,
                                             generator.SUMMON_ARRIVAL_DAMAGE_PERCENT_STAT,
                                             generator.TRAP_WORN_REARM_SECONDS_STAT,
                                             generator.STRIKE_CAST_ON_AIMED_ENEMY_METRES_STAT}
    assert generator.refuse_a_thrown_summon_row_the_game_cannot_read("EnchantmentEffects", rows) == []
    assert generator.refuse_a_summon_arrival_damage_row_the_game_cannot_read("EnchantmentEffects", rows) == []
    assert generator.refuse_a_worn_trap_row_the_game_cannot_read("EnchantmentEffects", rows) == []
    assert generator.refuse_a_strike_cast_on_an_enemy_row_the_game_cannot_read("EnchantmentEffects", rows) == []


def test_they_are_the_pool_s_sentences_and_weights():
    """`docs/Skill_Enchantments.md` gives each of the three this sentence and its "Wt": 3, 2 and 2."""
    assert [each.weight for each in script.SKILL_ENCHANTMENTS] == [3, 2, 2]
    pool = (REPO_ROOT / "docs" / "Skill_Enchantments.md").read_text(encoding="utf-8")
    for each in script.SKILL_ENCHANTMENTS:
        (line,) = [one for one in pool.splitlines() if one.startswith(f"| {each.pool_id} |")]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        assert cells[1] == each.sentence, each.pool_id
        assert cells[6] == str(each.weight), (each.pool_id, cells)


@pytest.mark.parametrize("index, skill", [(0, "Summon Imp"), (1, "Snare Line"), (2, "Reaping Hour")])
def test_each_scope_names_its_one_skill(index, skill):
    """The script's own scope, read against `game/Data/WeaponSkills.csv`: every skill carrying all its tags is the one
    named. Another skill of the same weapon and element lacks the slot, and another of the same weapon and slot lacks
    the element."""
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        skills = list(csv.DictReader(handle))
    required = {tag.strip() for tag in script.SKILL_ENCHANTMENTS[index].skill_tags.split(",")}
    reached = [row["SkillName"] for row in skills if required <= {tag.strip() for tag in row["Tags"].split(",")}]
    assert reached == [skill], reached
