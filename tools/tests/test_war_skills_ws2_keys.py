"""W11 and the two additions of slice WS2, on the generator's side. Issue #2972.

The War weapon skills plan (`.claude/windows/war_skills_plan.md`), its readings 10 and 11 accepted by the coordinating
session on 2026-11-28:
- W11, `SetsOffTrapsWithin=<metres>` on a Movement row that arrives at once: Cavalry Charge (`War_Spear_Movement`) sets
  off the caster's skill traps within 3 m of the slammed enemy, through the existing forced set-off;
- Haymaker (`War_Fist_Heavy`), `WallImpactPercent=100`: a further hit of that percent of weapon damage when the blow's
  knockback is stopped by a wall or obstacle;
- Sundering Throw (`War_Greatsword_Special`), `DisarmsUntilRecalled` accepted on a Projectile, the sword coming back by
  itself after `GroundDuration`, and `GroundAilment=Bleed`, what the ground round the embedded sword lays.

EACH IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the three cells from `CataclysmWarSkillsTests.cpp`,
compared here with the generated table's.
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
import reapply_war_skills_workbook as war  # noqa: E402

WHERE = "Weapon Skills row (War WS2)"
PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

CAVALRY_CHARGE = ("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag; "
                  "SetsOffTrapsWithin=3")
HAYMAKER = "Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100"
SUNDERING_THROW = ("Range=12; Radius=1.5; Pierce=99; Speed=1800; LandsAtAim=1; GroundRadius=2; GroundDuration=5; "
                   "GroundPercent=20; "
                   "GroundAilment=Bleed; DisarmsUntilRecalled=1")

#: (row name, skill name, shape, cell, the constant in the Unreal tests that holds the cell)
ROWS = (
    ("War_Spear_Movement", "Cavalry Charge", "Movement", CAVALRY_CHARGE, "CavalryChargeCell"),
    ("War_Fist_Heavy", "Haymaker", "Strike", HAYMAKER, "HaymakerCell"),
    ("War_Greatsword_Special", "Sundering Throw", "Projectile", SUNDERING_THROW, "SunderingThrowCell"),
)


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


@pytest.mark.parametrize(("_row", "_name", "shape", "cell", "_constant"), ROWS)
def test_each_rows_cell_is_accepted(_row, _name, shape, cell, _constant):
    params = parse(cell, shape)
    assert params, cell


def test_the_three_cells_read_what_the_sentences_say():
    charge = parse(CAVALRY_CHARGE, "Movement")
    assert (charge["Mode"], charge["Range"], charge["MaxTargets"], charge["ForcedMovement"],
            charge["SetsOffTrapsWithin"]) == ("Charge", "8", "1", "Drag", "3")
    assert "Duration" not in charge, "a charge that walks never arrives at once, which W11 is heard on"
    hook = parse(HAYMAKER, "Strike")
    assert (hook["MaxTargets"], hook["Knockback"], hook["WallImpactPercent"]) == ("1", "4", "100")
    throw = parse(SUNDERING_THROW, "Projectile")
    assert (throw["GroundAilment"], throw["DisarmsUntilRecalled"], throw["GroundDuration"]) == ("Bleed", "1", "5")
    # GroundPercent is 100 divided by GroundDuration, the rule of issue #361.
    assert float(throw["GroundPercent"]) == pytest.approx(100.0 / float(throw["GroundDuration"]))


@pytest.mark.parametrize(("text", "says"), [
    ("Mode=Charge; Range=8; SetsOffTrapsWithin=0", "must be above nought"),
    ("Mode=Charge; Range=8; SetsOffTrapsWithin=-3", "must be above nought"),
    ("Mode=Charge; Range=8; SetsOffTrapsWithin=far", "not a number"),
    ("Mode=Flicker; Range=8; Duration=2; Interval=0.5; SetsOffTrapsWithin=3", "on a flicker"),
    ("Mode=Charge; Range=8; Duration=1; SetsOffTrapsWithin=3", "on a walked charge"),
])
def test_a_bad_trap_reach_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Movement")


def test_a_trap_reach_on_an_arrival_that_happens_at_once_is_accepted():
    """THE CONTROLS of the refusals above: a charge, a leap and a blink that arrive at once."""
    for text in ("Mode=Charge; Range=8; SetsOffTrapsWithin=3",
                 "Mode=Charge; Range=8; Duration=0; SetsOffTrapsWithin=3",
                 "Mode=Leap; Range=8; Radius=3; SetsOffTrapsWithin=3",
                 "Mode=Blink; Range=8; Radius=3; SetsOffTrapsWithin=3"):
        assert parse(text, "Movement")["SetsOffTrapsWithin"] == "3"


@pytest.mark.parametrize(("text", "says"), [
    ("Radius=2.5; WallImpactPercent=100", "no Knockback above nought"),
    ("Radius=2.5; Knockback=0; WallImpactPercent=100", "no Knockback above nought"),
    ("Radius=2.5; Knockback=4; WallImpactPercent=0", "must be above nought"),
    ("Radius=2.5; Knockback=4; WallImpactPercent=lots", "not a number"),
])
def test_a_bad_wall_impact_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Strike")


@pytest.mark.parametrize(("text", "says"), [
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; GroundAilment=Rot",
     "GroundAilment='Rot' is not one of"),
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; GroundAilment=Burn",
     "GroundAilment='Burn' is not one of"),
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; "
     "GroundAilment=Bleed, Poison", "names more than one"),
    ("Range=12; Radius=1; Speed=1800; GroundAilment=Bleed", "leaves no ground"),
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundAilment=Bleed", "leaves no ground"),
])
def test_a_bad_ground_ailment_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Projectile")


@pytest.mark.parametrize(("text", "says"), [
    ("Range=12; Radius=1; Speed=1800; DisarmsUntilRecalled=1", "would never come back"),
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; Returns=1; "
     "DisarmsUntilRecalled=1", "Returns=1"),
    ("Range=12; Radius=1; Speed=1800; GroundRadius=2; GroundDuration=5; GroundPercent=20; Count=3; Duration=3; "
     "Interval=1; DisarmsUntilRecalled=1", "Count=3"),
])
def test_a_thrown_weapon_with_no_way_back_or_no_one_place_is_refused(text, says):
    assert says in refused(text, "Projectile")


def test_a_strike_that_plants_is_unchanged():
    """THE CONTROL: Buried Fire's own cell still reads, and the Projectile's checks are not asked of a Strike."""
    buried = ("Radius=4; Angle=360; Burn=1; GroundRadius=4; GroundDuration=10; GroundPercent=10.0; MoreDamagePer=12; "
              "ScalingSource=Second; DisarmsUntilRecalled=1")
    assert parse(buried, "Strike")["DisarmsUntilRecalled"] == "1"
    assert parse("Radius=4; DisarmsUntilRecalled=1", "Strike")["DisarmsUntilRecalled"] == "1"


@pytest.mark.parametrize(("key", "value", "shapes"), [
    ("SetsOffTrapsWithin", "3", ("Strike", "Projectile", "SelfBuff", "Aura")),
    ("WallImpactPercent", "100", ("Projectile", "Movement", "Aura")),
    ("DisarmsUntilRecalled", "1", ("Movement", "SelfBuff", "Aura")),
])
def test_each_key_is_its_shapes_alone(key, value, shapes):
    """Only the shapes whose template reads a key accept it; elsewhere it would do nothing."""
    for shape in shapes:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; Knockback=2; {key}={value}", shape)


def test_the_ground_ailment_names_are_the_stated_ailments():
    assert gen.TEXT_PARAM_VALUES["GroundAilment"] == gen.SKILL_ROW_AILMENTS
    assert "GroundAilment" in gen.SINGLE_VALUED_TEXT_PARAMS
    assert "GroundAilment" in gen.TEXT_PARAMS


def test_the_cpp_reader_reads_and_refuses_the_three_keys():
    source = PARSER.read_text(encoding="utf-8")
    for key in ("SetsOffTrapsWithin", "WallImpactPercent", "GroundAilment"):
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
    for refusal in ("SetsOffTrapsWithin=%s must be above nought", "WallImpactPercent=%s must be above nought",
                    "GroundAilment=%s names no ailment"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_the_generated_rows_and_the_unreal_tests_state_the_three_cells():
    with WEAPON_SKILLS.open(encoding="utf-8", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, shape, cell, constant in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        # A CELL SPLIT OVER TWO STRING LITERALS INSIDE ONE TEXT() IS JOINED, as the compiler joins it.
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_reapply_script_writes_the_three_rows_whole():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for weapon, slot, shape, cell, piece in (("Spear", "Movement", "Movement", CAVALRY_CHARGE, "W11"),
                                             ("Fist", "Heavy", "Strike", HAYMAKER, "WallImpact"),
                                             ("Greatsword", "Special", "Projectile", SUNDERING_THROW, "ThrownRecall")):
        row = by_place[(weapon, slot)]
        assert (row.shape, row.params, row.needs) == (shape, cell, (piece,))
        assert piece in war.KNOWN_PIECES and piece in war.BUILT
        assert row.works
