"""The 2026-12-02 rulings on how far a shot flies and what a charge passes, as the data and the generator hold them.

THE OWNER, after "Armor piercing bolt seems to have an incredibly short range": "Every straight-flying player
projectile flies its full range in the aimed direction, piercing ones included ... Lobbed shots, traps and placed areas
still land at the cursor." The five rows whose sentences send them to a point state `LandsAtAim=1`
(`FCataclysmSkillShapeParams::FliesItsWholeRange`). THE COORDINATING SESSION, on the owner's "Grapple doesn't let you
move past enemies": Grapple, Reel, Retch Rush and Severing Rush state `PassesThroughEnemies=1`, which an instant charge
reads since then. What the engine does with them is measured by the Unreal tests in `CataclysmWarSkillsTests.cpp`.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402
import reapply_lands_at_aim_and_passes_through_workbook_edit as reapply  # noqa: E402

WHERE = "Weapon Skills row (full range, 2026-12-02)"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"
SHAPE_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.h"
SHAPE_PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
PROJECTILE = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmProjectile.cpp"

#: The rows the coordinating session ruled placed areas, by skill name: their sentences send them "at a point" or "at a
#: target location".
LANDS_AT_AIM = frozenset({"Dark Star", "Bile Flask", "Nightshade", "Blood Pyre", "Sundering Throw"})
#: The charges ruled to pass through enemy bodies, Wraithwalk, which stated it before, and Slip Out, the Void Dagger's
#: run straight through enemies, since 2026-12-22. AND NAIL DOWN AND CAVALRY CHARGE since
#: 2026-12-23: each runs on past its enemy and carries it.
PASSES_THROUGH = frozenset({"Cavalry Charge", "Grapple", "Nail Down", "Reel", "Retch Rush", "Severing Rush", "Slip Out", "Wraithwalk"})


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def generated_rows() -> list[dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def test_a_straight_shot_may_state_that_it_lands_at_its_aim():
    assert parse("Range=12; Radius=3; Speed=1400; LandsAtAim=1", "Projectile")["LandsAtAim"] == "1"


@pytest.mark.parametrize("text, why", [
    ("Range=12; Radius=4; Speed=1400; Arc=0.25; LandsAtAim=1", "a lob"),
    ("Range=14; Radius=5; Speed=0; LandsAtAim=1", "a beam, with no speed"),
])
def test_a_shot_that_already_ends_at_its_aim_may_not_state_it(text, why):
    assert "only a projectile that flies straight reads" in refused(text, "Projectile"), why


def test_the_five_rows_ruled_placed_areas_and_no_other_state_it_in_the_generated_table():
    stating = {row["SkillName"] for row in generated_rows() if "LandsAtAim=1" in row["ShapeParams"]}
    assert stating == LANDS_AT_AIM


def test_the_charges_ruled_to_pass_through_enemies_and_no_other_state_it_in_the_generated_table():
    stating = {row["SkillName"] for row in generated_rows() if "PassesThroughEnemies=1" in row["ShapeParams"]}
    assert stating == PASSES_THROUGH


def test_the_charges_left_stopping_at_their_enemy_do_not_state_it():
    """The coordinating session's ruling: these five stop at the enemy they were sent at, and keep doing so."""
    kept = {"Flashpoint", "Pale Stride", "Emberhaul", "Lean Lunge", "Lunge"}
    rows = {row["SkillName"]: row["ShapeParams"] for row in generated_rows() if row["SkillName"] in kept}
    assert set(rows) == kept
    assert not [name for name, params in rows.items() if "PassesThroughEnemies" in params]


def test_a_movement_skill_whose_words_name_one_enemy_strikes_one():
    """Lunge and Emberhaul struck everybody on their line until 2026-12-23. "The enemy nearest your cursor" since
    2026-12-30; Flashpoint goes to one too and is left out, because it bursts round it."""
    named = {row["SkillName"]: row["ShapeParams"].split("; ") for row in generated_rows()
             if row["Slot"] == "Movement" and re.search("first enemy|the enemy nearest your cursor", row["SkillDescription"])}
    assert {"Lunge", "Emberhaul", "Nail Down", "Pale Stride"} <= set(named)
    assert not [name for name, params in named.items() if "MaxTargets=1" not in params]


def test_the_reapply_script_adds_one_key_to_each_of_its_five_cells_and_changes_nothing_else():
    assert {name for name, _, _ in reapply.EDITS} == {"Dark Star", "Bile Flask", "Blood Pyre", "Retch Rush", "Reel"}
    for name, before, after in reapply.EDITS:
        restored = after.replace("LandsAtAim=1; ", "").replace("; PassesThroughEnemies=1", "")
        assert restored == before, name
        assert after != before, name


def test_the_engines_reading_of_straight_names_the_generators_five_conditions():
    """`FliesItsWholeRange` is what the engine reads; `check_a_shot_that_lands_at_its_aim` refuses the key where it
    would say nothing. Both must name the same conditions, or the generator would refuse a row the engine reads."""
    header = SHAPE_HEADER.read_text(encoding="utf-8")
    body = re.search(r"bool FliesItsWholeRange\(\) const\s*\{(.*?)\}", header, re.S)
    assert body, "FliesItsWholeRange is not in CataclysmSkillShape.h"
    for condition in ("SpeedCmPerSecond > 0.0f", "ArcHeightFraction <= 0.0f", "!bPlacesTrap",
                      "CastDelaySeconds <= 0.0f", "ScatterRadiusCm <= 0.0f", "!bLandsAtAim"):
        assert condition in body.group(1), condition


def test_the_parser_reads_the_key():
    parser = SHAPE_PARSER.read_text(encoding="utf-8")
    assert re.search(r'Key\.Equals\(TEXT\("LandsAtAim"\), ESearchCase::IgnoreCase\)\)\s*\{[^}]*bLandsAtAim\s*=', parser)


def test_the_line_a_finished_shot_logs_is_written_in_a_packaged_game():
    """Log and not Verbose: the owner's packaged log is what answers the next report of a short shot."""
    source = PROJECTILE.read_text(encoding="utf-8")
    assert re.search(r'UE_LOG\(LogCataclysm, Log,\s*TEXT\("Projectile of ', source)
