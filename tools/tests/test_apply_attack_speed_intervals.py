"""`tools/apply_attack_speed_intervals_2026_12_14.py`: Butcher's Bill's rack re-stated and four descriptions corrected.

The repository's workbook holds the five cells (`--check` plans no write), and the exported `WeaponSkills.csv` holds
them too, so a later edit that undoes one fails here. The figures are the ones the coordinating session ruled on
2026-12-14 (docs/DECISIONS.md, attack speed's intervals).
"""

from __future__ import annotations

import csv
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import apply_attack_speed_intervals_2026_12_14 as script  # noqa: E402


def _skills() -> dict[str, dict[str, str]]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def test_the_repository_workbook_holds_every_cell():
    assert script.apply(script.WORKBOOK, check_only=True) == []


def test_butchers_bill_throws_thirty_every_0_2664_seconds_for_8():
    params = _skills()["Demonic_Axe_Ultimate"]["ShapeParams"]
    assert "Count=30; Duration=8; Interval=0.2664;" in params
    # THE OLD BASELINE'S FIGURES, which the re-stated row reproduces for an axe pair: 0.333 / 1.25 and 10 / 1.25.
    assert round(0.333 / 1.25, 4) == 0.2664
    assert 10 / 1.25 == 8


def test_no_description_of_a_rack_says_its_count_is_fixed():
    skills = _skills()
    assert "over 8 seconds" in skills["Demonic_Axe_Ultimate"]["SkillDescription"]
    assert "empties the rack sooner" not in skills["Demonic_Axe_Ultimate"]["SkillDescription"]
    assert "all twelve" not in skills["Death_Crossbow_Ultimate"]["SkillDescription"]
    for name, sentence in (("Demonic_Axe_Ultimate", "A higher attack speed throws more of them in that time."),
                           ("Death_Wand_Special", "A higher attack speed lets more loose in that time."),
                           ("War_Crossbow_Ultimate", "A higher attack speed rains down more in that time."),
                           ("Death_Crossbow_Ultimate", "A higher attack speed looses more in that time.")):
        assert skills[name]["SkillDescription"].endswith(sentence), name
