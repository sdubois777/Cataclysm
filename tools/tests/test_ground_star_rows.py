"""Earthquake's star, WAR-HAM-H-1 (2026-12-10): the rows the generator accepts and refuses.

`UCataclysmSkillTemplate::LeaveGroundStarAt` reads `ground_star_fissures` and `ground_star_length_metres` with the
skill's tags where a Strike leaves its own ground, and opens nothing unless both are above nought.
`refuse_a_ground_star_row_the_game_cannot_read` refuses a row the reader would take as nothing, or as less than it says.
"""

import csv
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import generate_datatables as g  # noqa: E402

EARTHQUAKE = {
    "Name": "War_Warhammer_Heavy", "SkillName": "Earthquake", "Shape": "Strike",
    "Tags": "Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Type.AOE.Persistent, Type.Melee, Slot.Heavy",
    "ShapeParams": "Radius=6; Angle=360; GroundRadius=2; GroundDuration=5; GroundPercent=20; Stagger=0.5",
}
#: A Warhammer Strike in another slot that leaves no ground: a row reaching only it opens nothing.
GROUNDLESS = {
    "Name": "War_Warhammer_Light", "SkillName": "A swing", "Shape": "Strike",
    "Tags": "Item.Weapon.Warhammer, Element.War, Type.Melee, Slot.Light",
    "ShapeParams": "Radius=3; Angle=120",
}
#: A Warhammer skill that is not a Strike and leaves ground: a row reaching only it opens nothing either.
NOT_A_STRIKE = {
    "Name": "War_Warhammer_Special", "SkillName": "A thrown stone", "Shape": "Projectile",
    "Tags": "Item.Weapon.Warhammer, Element.War, Type.Projectile, Slot.Special",
    "ShapeParams": "Range=12; GroundRadius=2; GroundDuration=5; GroundPercent=20",
}

SCOPE = "Item.Weapon.Warhammer, Element.War, Slot.Heavy"


def _tables(*rows: dict) -> dict:
    return {"WeaponSkills": [EARTHQUAKE, GROUNDLESS, NOT_A_STRIKE], "EnchantmentEffects": list(rows)}


def _row(stat: str, low: float, high: float, *, kind: str = "flat", tags: str = SCOPE, action: str = "",
         enchantment: str = "Positive_Your_Earthquake_opens_3_fissures") -> dict:
    return {"Name": f"{enchantment}#{stat}", "Enchantment": enchantment, "Stat": stat, "ValueKind": kind,
            "ValueLow": low, "ValueHigh": high, "RequiredTags": tags, "Action": action}


def _both(**changes) -> tuple[dict, dict]:
    """The row as written: three fissures of eight metres, with any change made to both lines."""
    return (_row(g.GROUND_STAR_FISSURES_STAT, 3, 3, **changes), _row(g.GROUND_STAR_LENGTH_STAT, 8, 8, **changes))


def test_the_star_as_written_is_accepted():
    assert g.refuse_a_ground_star_row_the_game_cannot_read(_tables(*_both())) == []


def test_a_row_that_is_not_flat_is_refused():
    problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(
        _row(g.GROUND_STAR_FISSURES_STAT, 3, 3, kind="increased"), _row(g.GROUND_STAR_LENGTH_STAT, 8, 8)))
    assert len(problems) == 1 and "must be 'flat'" in problems[0], problems


def test_a_row_on_an_action_is_refused():
    problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(
        _row(g.GROUND_STAR_FISSURES_STAT, 3, 3), _row(g.GROUND_STAR_LENGTH_STAT, 8, 8, action="burst")))
    assert len(problems) == 1 and "action" in problems[0], problems


def test_a_fraction_of_a_fissure_or_none_is_refused():
    for low, high in ((2.5, 3), (0, 3), (3, 3.5)):
        problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(
            _row(g.GROUND_STAR_FISSURES_STAT, low, high), _row(g.GROUND_STAR_LENGTH_STAT, 8, 8)))
        assert len(problems) == 1 and "whole number" in problems[0], (low, high, problems)


def test_a_length_at_or_below_nought_is_refused():
    for value in (0, -2):
        problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(
            _row(g.GROUND_STAR_FISSURES_STAT, 3, 3), _row(g.GROUND_STAR_LENGTH_STAT, value, value)))
        assert len(problems) == 1 and "more than nought metres" in problems[0], (value, problems)


def test_a_count_without_a_length_and_a_length_without_a_count_are_refused():
    alone = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(_row(g.GROUND_STAR_FISSURES_STAT, 3, 3)))
    assert len(alone) == 1 and f"not {g.GROUND_STAR_LENGTH_STAT!r}" in alone[0], alone
    alone = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(_row(g.GROUND_STAR_LENGTH_STAT, 8, 8)))
    assert len(alone) == 1 and f"not {g.GROUND_STAR_FISSURES_STAT!r}" in alone[0], alone


def test_the_two_stats_are_paired_within_one_enchantment_not_across_two():
    """A count on one enchantment and a length on another are two refusals: each enchantment opens nothing alone."""
    problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(
        _row(g.GROUND_STAR_FISSURES_STAT, 3, 3, enchantment="One"),
        _row(g.GROUND_STAR_LENGTH_STAT, 8, 8, enchantment="Another")))
    assert len(problems) == 2, problems


def test_a_row_whose_tags_reach_only_a_strike_with_no_ground_or_a_skill_that_is_not_a_strike_is_refused():
    for scope in ("Item.Weapon.Warhammer, Element.War, Slot.Light", "Item.Weapon.Warhammer, Element.War, Slot.Special",
                  "Item.Weapon.Sword, Element.War, Slot.Heavy"):
        problems = g.refuse_a_ground_star_row_the_game_cannot_read(_tables(*_both(tags=scope)))
        assert len(problems) == 2 and all("reach no Strike that leaves ground" in p for p in problems), (scope, problems)


def test_a_passive_node_row_is_left_alone():
    row = _row(g.GROUND_STAR_FISSURES_STAT, 0.5, 0.5, kind="increased")
    row["Node"] = "Some_Node"
    assert g.refuse_a_ground_star_row_the_game_cannot_read(_tables(row)) == []


def test_the_refusal_is_wired_into_the_enchantment_check():
    source = Path(g.__file__).read_text(encoding="utf-8")
    body = source[source.index("def validate_enchantment_effects("):]
    body = body[:body.index("\ndef ")]
    assert "problems.extend(refuse_a_ground_star_row_the_game_cannot_read(tables))" in body


def test_both_stats_are_read_by_the_game_with_no_attribute():
    assert set(g.GROUND_STAR_STATS) <= set(g.stats_with_no_attribute())


def test_the_designed_earthquake_row_leaves_ground_and_carries_the_rows_scope():
    """The check reads the real WeaponSkills table: Earthquake is one of the Strikes it finds, and the row's scope
    reaches it."""
    with (Path(g.__file__).resolve().parents[1] / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    assert any(row["Name"] == "War_Warhammer_Heavy" for row in rows)
    strikes = g._strike_ground_tags({"WeaponSkills": rows})
    assert any(g._reaches([t.strip() for t in SCOPE.split(",")], tags) for tags in strikes)
