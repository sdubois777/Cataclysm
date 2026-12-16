"""The Skeletal Mage throws its bolts at 1400 cm/s (2026-12-16): what the generator accepts and still refuses.

`generate_datatables.minion_types` refused a bolt speed on any family but a machine until 2026-12-16 ("only a machine
fires its shot as a bolt"), while `ACataclysmMinion::AttackChosenByItsBrain` fired a bolt for any minion with a speed
above nought. The coordinating session ruled one rule for every minion: any family may state a speed, and a speed
below nought is still refused. The extra-bolt rows (`refuse_a_machine_bolt_row_the_game_cannot_read`) still reach only
a machine that a deployable skill places, so a fan row written for Bone Choir's mages is refused.
"""

from __future__ import annotations

import pathlib
import sys

import openpyxl
import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import generate_datatables as gen  # noqa: E402

HEADERS = ["Minion Type", "Family", "Base Health", "Health Per Level",
           "Base Damage", "Damage Per Level", "Explosion Percent Of Own Damage",
           "Attack Interval Seconds", "Move Speed", "Threat Percent",
           "Reach Cm", "Notice Radius Cm", "Target Mode",
           "Bolt Speed Cm Per Second", "Tags"]

#: The Skeletal Mage's row as `game/Data/MinionTypes.csv` holds it, with the speed this change gives it.
MAGE = ["SkeletalMage", "Creature", 150.0, 67.5, 15.75, 15.75, 300.0, 1.5, 4.4, 40.0,
        900.0, 1500.0, "Nearest", 1400.0, "Type.Minion, Type.Summon, Minion.Creature, Minion.Spell"]

#: Bone Choir, the Staff's Ultimate, as `game/Data/WeaponSkills.csv` holds its shape and tags. A Summon, not a
#: Deployable, so no extra-bolt row reaches what it raises.
BONE_CHOIR = {
    "Name": "Death_Staff_Ultimate", "SkillName": "Bone Choir", "Shape": "Summon",
    "Tags": "Item.Weapon.Staff, Element.Death, Type.Spell, Type.Minion, Type.Summon, Keyword.Summon, "
            "Type.AOE.PointBlank, Type.Debuff, Stat.Resource.ClassResource, Type.Ranged, Keyword.CC, Slot.Ultimate",
    "ShapeParams": "Range=12; Count=2; Radius=5; Minions=SkeletalMage:2; FervourReserve=10; Permanent=1; "
                   "Effect=Cripple; EffectMagnitude=20; EffectDuration=2; MinionsLayEffect=1",
}


def _minion_types(tmp_path: pathlib.Path, row: list) -> list[dict]:
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheet = book.create_sheet("Minion Types")
    sheet.append(HEADERS)
    sheet.append(row)
    tags = book.create_sheet("Tags")
    tags.append(["Tag Name", "Description"])
    path = tmp_path / "mage.xlsx"
    book.save(path)
    return gen.minion_types(openpyxl.load_workbook(path))


def test_a_creature_stating_a_bolt_speed_is_accepted_and_carried_through(tmp_path):
    (row,) = _minion_types(tmp_path, list(MAGE))
    assert row["Name"] == "SkeletalMage"
    assert row["Family"] == "Creature"
    assert row["BoltSpeedCmPerSecond"] == 1400.0


def test_a_bolt_speed_below_nought_is_still_refused(tmp_path):
    """THE CONTROL: the refusal that stays."""
    wrong = list(MAGE)
    wrong[13] = -1.0
    with pytest.raises(gen.DataError, match="less than nothing"):
        _minion_types(tmp_path, wrong)


def test_an_empty_bolt_speed_is_a_blow_that_lands_at_once(tmp_path):
    instant = list(MAGE)
    instant[13] = None
    (row,) = _minion_types(tmp_path, instant)
    assert row["BoltSpeedCmPerSecond"] == 0.0


def test_the_generator_no_longer_names_a_family_in_the_bolt_speed_rule():
    """The refusal's sentence is gone from the generator, so no family check is left behind beside the speed."""
    source = pathlib.Path(gen.__file__).read_text(encoding="utf-8")
    assert "only a machine fires its shot as a bolt" not in source
    assert "fires its bolt at" in source


def test_an_extra_bolt_row_written_for_bone_choirs_mages_is_refused():
    """Bone Choir summons; it does not place a deployable. An extra-bolt row under its tags reaches no machine with a
    bolt speed, so the generator refuses it, with the mage at 1400."""
    tables = {
        "MinionTypes": [{"Name": "SkeletalMage", "Tags": MAGE[-1], "BoltSpeedCmPerSecond": 1400.0}],
        "WeaponSkills": [BONE_CHOIR],
        "EnchantmentEffects": [{
            "Name": "Choir_Fan", "Stat": gen.MACHINE_EXTRA_BOLTS_STAT, "ValueKind": "flat",
            "ValueLow": 2, "ValueHigh": 2, "RequiredTags": "Item.Weapon.Staff, Element.Death, Slot.Ultimate",
            "Action": "",
        }],
    }
    problems = gen.refuse_a_machine_bolt_row_the_game_cannot_read(tables)
    assert len(problems) == 1 and "reach no machine with a bolt speed" in problems[0]


def test_the_shipped_mage_row_and_skill_match_what_these_tests_use():
    """Read out of the repository's CSVs, so the cells above cannot drift from what the game reads, the speed
    included."""
    import csv
    data = pathlib.Path(gen.__file__).resolve().parents[1] / "game" / "Data"
    with open(data / "MinionTypes.csv", encoding="utf-8", newline="") as handle:
        mage = next(row for row in csv.DictReader(handle) if row["Name"] == "SkeletalMage")
    assert mage["Family"] == MAGE[1]
    assert [t.strip() for t in mage["Tags"].split(",")] == [t.strip() for t in MAGE[-1].split(",")]
    assert float(mage["ReachCm"]) == MAGE[10]
    assert float(mage["BoltSpeedCmPerSecond"]) == MAGE[13]
    with open(data / "WeaponSkills.csv", encoding="utf-8", newline="") as handle:
        choir = next(row for row in csv.DictReader(handle) if row["Name"] == BONE_CHOIR["Name"])
    assert choir["Shape"] == BONE_CHOIR["Shape"]
    assert "Minions=SkeletalMage:2" in choir["ShapeParams"]
