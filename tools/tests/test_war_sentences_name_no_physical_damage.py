"""No War skill sentence names "physical damage", a damage type the game does not have. Issue #3042.

Decision #1001 left the game with no physical damage type, and Armor Piercing Bolt's and Fortify's sentences were
reworded for it in slice WS4a. The coordinating session confirmed ten more on 2026-12-02 (Impaler, Vanishing Trap,
Catapult Stone, Bolt Turret, Proximity Mine, Bolas, Ballista, Skirmish, Snare Line and Artillery Strike), each losing the
word "physical" and nothing else, written through `tools/reapply_war_skills_workbook.py` (`PHYSICAL_DROPPED`).

WHAT IS FORBIDDEN IS "physical damage", in any case, and not the word "physical" alone: Shield Wall's "a physical
barrier" is kept by the same ruling, because there the word means a solid wall that blocks bodies, not a damage type.

THE CONTROL: the check reads every War row of the generated table, 61 of them, so a table that failed to load, or a
filter that matched nothing, cannot pass it by finding no sentence at all.
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_war_skills_workbook as war  # noqa: E402

WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

#: Every War row of the weapon skill table, counted 2026-12-02 (issue #2972's 61, all shaped).
WAR_ROWS = 61

#: The phrase no War sentence may hold, compared in lower case.
FORBIDDEN = "physical damage"


def war_rows() -> list[dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return [row for row in csv.DictReader(handle) if row["DamageType"] == "War"]


def test_the_check_reads_every_war_row():
    rows = war_rows()
    assert len(rows) == WAR_ROWS, f"expected {WAR_ROWS} War rows in {WEAPON_SKILLS.name}, read {len(rows)}"
    assert all(row["SkillDescription"].strip() for row in rows), "a War row has no sentence to check"


def test_no_war_sentence_names_physical_damage():
    naming = [(row["Name"], row["SkillDescription"]) for row in war_rows()
              if FORBIDDEN in row["SkillDescription"].lower()]
    assert not naming, (f"these War sentences name {FORBIDDEN!r}, a damage type the game does not have "
                        f"(issue #3042): {naming}")


def test_shield_walls_physical_barrier_is_kept_as_ruled():
    """The control of the narrower rule: the one War sentence that says "physical" is Shield Wall's, about a wall."""
    saying_physical = sorted(row["SkillName"] for row in war_rows() if "physical" in row["SkillDescription"].lower())
    assert saying_physical == ["Shield Wall"], saying_physical
    shield_wall = next(row for row in war_rows() if row["Name"] == "War_Shield_Special")
    assert "a physical barrier" in shield_wall["SkillDescription"]


def test_the_reapply_script_writes_the_ten_and_none_of_its_sentences_name_physical_damage():
    assert len(war.PHYSICAL_DROPPED) == 10
    for place, (before, after) in war.PHYSICAL_DROPPED.items():
        assert FORBIDDEN in before.lower(), place
        assert FORBIDDEN not in after.lower(), place
        # THE WORD AND NOTHING ELSE: the fragment after is the fragment before with "physical " taken out once.
        assert before.replace("physical ", "", 1) == after, place
    for row in war.ROWS:
        if row.reword:
            dropped = war.PHYSICAL_DROPPED.get((row.weapon, row.slot))
            written = row.reword[1].replace(*dropped) if dropped else row.reword[1]
            assert FORBIDDEN not in written.lower(), (row.weapon, row.slot)
