"""The rest of the War weapon skills' slice WS3, on the generator's side. Issue #2972.

The owner's rulings of 2026-11-28 on the two Crossbow trap rows: Grapple (`War_Crossbow_Movement`), "Pull + mine
(Rec.)", and Artillery Barrage (`War_Crossbow_Ultimate`), "Build as written". Three pieces, keyed as follows:

- SHARED PIECE A, a trap a row leaves beside what it does: `LeavesTrapAtDeparture=1` on a Movement (Grapple's trip mine
  at its departure point), `LeavesTrapWhereItLands=1` on a scattered Projectile rack (a mine where each bolt lands), each
  with `TrapBlastRadius=<metres>`, the blast the trap casts. W8's `TriggerRadius` and `ArmingSeconds` are read beside it.
- SHARED PIECE B, a delayed cast at a distant point: `CastDelay=<seconds>` on a Projectile. The point is the aim
  clamped to the row's `Range`, marked at the press.
- A scattered rack: `ScatterRadius=<metres>` on a Projectile rack, each throw landing at once on its own point of the
  marked area.

EACH KEY IS SHOWN BOTH WAYS, accepted and refused. The Unreal tests read the two cells from
`CataclysmWarSkillsTests.cpp`, compared here with the generated table's, and the two reworded sentences are compared
with the reapply script's and the table's, verbatim.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
import reapply_war_skills_workbook as war  # noqa: E402
from cataclysm_sim import enemy_abilities  # noqa: E402

WHERE = "Weapon Skills row (War WS3)"
PARSER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillShape.cpp"
UNREAL_TESTS = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Tests" / "CataclysmWarSkillsTests.cpp"
WEAPON_SKILLS = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

GRAPPLE = "Mode=Charge; Range=14; Radius=1.5; LeavesTrapAtDeparture=1; TrapBlastRadius=3; PassesThroughEnemies=1"
BARRAGE = ("Range=14; Radius=1.5; Speed=0; CastDelay=1; Count=18; Duration=3; Interval=0.166; ScatterRadius=6; "
           "LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0")

#: THE OWNER'S WORDS FOR GRAPPLE, 2026-11-28, with the strike on the way named since 2026-12-23 (docs/DECISIONS.md).
GRAPPLE_SENTENCE = ("Fire a grappling bolt at a location within 14 meters and pull yourself there, striking every enemy on "
                    "your way and leaving a trip mine at your departure point.")
#: ARTILLERY BARRAGE AS WRITTEN, with 20 m read as 14 m and its last sentence the earlier ruling's, and since 2026-12-14
#: a sentence saying attack speed adds bolts (tools/apply_attack_speed_intervals_2026_12_14.py).
BARRAGE_SENTENCE = ("Mark a target location up to 14 meters away. After a 1 second delay, rain down 18 explosive bolts "
                    "on the marked area over 3 seconds, each bolt deploying a proximity mine on landing. All mines are "
                    "fully armed immediately. Mines from this ability reserve no Fervour. A higher attack speed rains "
                    "down more in that time.")

#: (row name, skill name, shape, cell, the constant in the Unreal tests, (weapon, slot), sentence, damage percent)
ROWS = (
    ("War_Crossbow_Movement", "Grapple", "Movement", GRAPPLE, "GrappleCell", ("Crossbow", "Movement"),
     GRAPPLE_SENTENCE, -1.0),
    ("War_Crossbow_Ultimate", "Artillery Barrage", "Projectile", BARRAGE, "ArtilleryBarrageCell",
     ("Crossbow", "Ultimate"), BARRAGE_SENTENCE, 22.0),
)

#: The keys this part of the slice added, and the shapes allowed to state each.
NEW_KEYS = {
    "LeavesTrapAtDeparture": {"Movement"},
    "LeavesTrapWhereItLands": {"Projectile"},
    # AND A SELF BUFF'S RING SINCE SLICE WS4c (Death by a Thousand Cuts, `test_war_skills_ws4c.py`).
    "TrapBlastRadius": {"Movement", "Projectile", "SelfBuff"},
    "CastDelay": {"Projectile"},
    "ScatterRadius": {"Projectile"},
}


def parse(text: str, shape: str) -> dict[str, str]:
    return gen.parse_shape_params(text, shape, WHERE)


def refused(text: str, shape: str) -> str:
    with pytest.raises(gen.DataError) as raised:
        parse(text, shape)
    return str(raised.value)


def generated_rows() -> dict[str, dict[str, str]]:
    with WEAPON_SKILLS.open(encoding="utf-8-sig", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def test_the_two_cells_are_accepted_and_say_what_the_sentences_say():
    grapple = parse(GRAPPLE, "Movement")
    assert (grapple["Mode"], grapple["Range"], grapple["LeavesTrapAtDeparture"], grapple["TrapBlastRadius"]) == (
        "Charge", "14", "1", "3")
    assert "Duration" not in grapple, "a walked charge leaves no departure trap; Grapple arrives at once"
    barrage = parse(BARRAGE, "Projectile")
    assert (barrage["Range"], barrage["CastDelay"], barrage["Count"], barrage["ScatterRadius"]) == ("14", "1", "18", "6")
    assert (barrage["LeavesTrapWhereItLands"], barrage["TrapBlastRadius"], barrage["ArmingSeconds"]) == ("1", "3", "0")
    # "OVER 3 SECONDS": the last of the 18 is thrown seventeen intervals after the first.
    assert float(barrage["Interval"]) * 17 <= float(barrage["Duration"]) == 3.0
    assert float(barrage["Speed"]) == 0.0, "a scattered rack's bolts land at once on their points"


@pytest.mark.parametrize(("text", "says"), [
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=0; TrapBlastRadius=3", "LeavesTrapAtDeparture=0 must be 1"),
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=2; TrapBlastRadius=3", "LeavesTrapAtDeparture=2 must be 1"),
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=yes; TrapBlastRadius=3", "not a number"),
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=0", "TrapBlastRadius=0 must be above"),
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=-2", "must be above nought"),
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1", "no TrapBlastRadius"),
    ("Mode=Leap; Range=10; Radius=1; TrapBlastRadius=3", "leaves no trap"),
    ("Mode=Flicker; Range=10; Duration=4; Interval=0.33; LeavesTrapAtDeparture=1; TrapBlastRadius=3", "a flicker"),
    ("Mode=Charge; Range=10; Radius=2; Duration=1; LeavesTrapAtDeparture=1; TrapBlastRadius=3", "a walked charge"),
    # A MOVEMENT ROW READS W8'S TWO FIGURES SINCE SLICE WS4c (Vanishing Trap), so this cell, refused until then for
    # stating `TriggerRadius`, is refused now only when the figure is bad.
    ("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=3; TriggerRadius=0",
     "TriggerRadius=0 must be above nought"),
])
def test_a_bad_departure_trap_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Movement")


@pytest.mark.parametrize(("text", "says"), [
    ("Range=14; Radius=1; Speed=0; CastDelay=0", "CastDelay=0 must be above nought"),
    ("Range=14; Radius=1; Speed=0; CastDelay=-1", "must be above nought"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=0", "ScatterRadius=0 must be above nought"),
    ("Range=14; Radius=1; ScatterRadius=6", "ScatterRadius needs a rack"),
    ("Range=14; Radius=1; Count=4; ScatterRadius=6", "ScatterRadius needs a rack"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; Speed=2000", "states no Speed=2000"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; Arc=0.25", "states no Arc=0.25"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; Pierce=2", "states no Pierce=2"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; TargetMode=All", "states no TargetMode=All"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; LeavesTrapWhereItLands=1; TrapBlastRadius=3",
     "needs a ScatterRadius"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; LeavesTrapWhereItLands=0; TrapBlastRadius=3",
     "LeavesTrapWhereItLands=0 must be 1"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; LeavesTrapWhereItLands=1", "no TrapBlastRadius"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; TrapBlastRadius=3", "leaves no trap"),
    ("PlacesTrap=1; Range=14; Radius=0.5; Speed=3000; LeavesTrapWhereItLands=1; TrapBlastRadius=3",
     "cannot also leave one"),
    ("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; ArmingSeconds=0",
     "not PlacesTrap=1 or a trap the row leaves"),
])
def test_a_bad_delay_scatter_or_landing_trap_is_refused_with_the_reason(text, says):
    assert says in refused(text, "Projectile")


def test_the_controls_of_the_refusals_are_accepted():
    """A delay alone, a scatter with no trap, a landing trap with W8's figures, a leap leaving a trap, all read."""
    assert parse("Range=14; Radius=1; Speed=0; CastDelay=1.5", "Projectile")["CastDelay"] == "1.5"
    assert parse("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6", "Projectile")["ScatterRadius"] == "6"
    landing = parse("Range=14; Radius=1; Count=4; Interval=0.5; ScatterRadius=6; LeavesTrapWhereItLands=1; "
                    "TrapBlastRadius=2; TriggerRadius=1.5; ArmingSeconds=0.5", "Projectile")
    assert (landing["TriggerRadius"], landing["ArmingSeconds"]) == ("1.5", "0.5")
    assert parse("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=2",
                 "Movement")["LeavesTrapAtDeparture"] == "1"
    assert parse("Mode=Charge; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=2",
                 "Movement")["Mode"] == "Charge", "a charge that arrives at once may leave one"


@pytest.mark.parametrize("key", sorted(NEW_KEYS))
@pytest.mark.parametrize("shape", sorted(gen.SHAPE_PARAMS))
def test_each_key_is_its_own_shapes_alone(key, shape):
    """Where a key is not listed it is refused by name, before any check of what it says."""
    if shape in NEW_KEYS[key]:
        assert key in gen.SHAPE_PARAMS[shape]
    else:
        assert f"has no parameter '{key}'" in refused(f"Radius=3; {key}=1", shape)


def test_the_simulation_mirror_holds_each_key_on_the_same_shapes():
    for key, shapes in NEW_KEYS.items():
        holding = {shape for shape, params in enemy_abilities.SHAPE_PARAMS.items() if key in params}
        assert holding == shapes, key


def test_the_cpp_reader_reads_and_refuses_each_key():
    source = PARSER.read_text(encoding="utf-8")
    for key in sorted(NEW_KEYS):
        assert f'Key.Equals(TEXT("{key}")' in source, f"{PARSER.name} does not read {key}"
    for refusal in ("LeavesTrapAtDeparture=%s must be 1", "LeavesTrapWhereItLands=%s must be 1",
                    "TrapBlastRadius=%s must be above nought", "CastDelay=%s must be above nought",
                    "ScatterRadius=%s must be above nought",
                    "a trap the row leaves needs a TrapBlastRadius above nought",
                    "TrapBlastRadius needs LeavesTrapAtDeparture=1 or LeavesTrapWhereItLands=1",
                    "a row that places a trap instead of acting cannot also leave one",
                    "ScatterRadius needs a rack", "LeavesTrapWhereItLands needs a ScatterRadius"):
        assert refusal in source, f"{PARSER.name} no longer refuses with '{refusal}'"


def test_each_new_key_is_read_in_the_second_half_of_the_chain():
    """MSVC's C1061 split the chain in two; every key added since goes in the second half (the parser says so)."""
    source = PARSER.read_text(encoding="utf-8")
    second_half = source.index("if (!bKeyStillUnread)")
    for key in sorted(NEW_KEYS):
        assert source.index(f'Key.Equals(TEXT("{key}")') > second_half, key


def test_the_generated_rows_and_the_unreal_tests_state_the_two_cells():
    rows = generated_rows()
    source = UNREAL_TESTS.read_text(encoding="utf-8")
    for row_name, skill, shape, cell, constant, _place, sentence, damage in ROWS:
        row = rows[row_name]
        assert (row["SkillName"], row["Shape"], row["ShapeParams"]) == (skill, shape, cell), row_name
        assert row["SkillDescription"] == sentence, row_name
        assert float(row["DamagePercent"]) == damage, row_name
        assert "Type.Trap" in row["Tags"], row_name
        stated = re.search(rf'{constant}\s*=\s*TEXT\(((?:\s*"[^"]*")+)\s*\)', source)
        assert stated, f"{constant} was not found in {UNREAL_TESTS.name}"
        joined = "".join(re.findall(r'"([^"]*)"', stated.group(1)))
        assert joined == cell, f"{constant} holds {joined!r}; the table holds {cell!r}"


def test_the_reapply_script_writes_the_two_rows_and_their_sentences_verbatim():
    by_place = {(row.weapon, row.slot): row for row in war.ROWS}
    for piece in ("LeftTrap", "CastDelay", "Scatter"):
        assert piece in war.BUILT and piece in war.KNOWN_PIECES, piece
    for _row_name, _skill, shape, cell, _constant, place, sentence, damage in ROWS:
        row = by_place[place]
        assert (row.shape, row.params) == (shape, cell), place
        assert row.works, place
        assert row.reword is not None and row.reword[1] == sentence, place
        if damage == -1.0:
            assert row.damage is None, place
        else:
            assert row.damage == (None, damage), place


def test_the_barrage_bolts_together_are_the_ultimate_slots_figure():
    """22% a bolt, a judgement: 18 of them come to about the Ultimate slot's 400%, as Butcher's Bill's 30 of 14% do."""
    with (REPO_ROOT / "game" / "Data" / "SkillSlots.csv").open(encoding="utf-8-sig", newline="") as handle:
        slots = {row["Slot"]: row for row in csv.DictReader(handle)}
    ultimate = float(slots["Ultimate"]["DamagePercent"])
    barrage = parse(BARRAGE, "Projectile")
    total = 22.0 * int(barrage["Count"])
    assert abs(total - ultimate) / ultimate < 0.05, (total, ultimate)
