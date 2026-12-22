"""A row of the Enchantment Effects sheet may add tags to, and remove tags from, the skills it reaches.

Ruled by the owner 2026-12-09: an enchantment can add or remove a skill's tags; "a tag-change row matches the skill's
ROW tags only"; modifiers gather against the EFFECTIVE tags. The coordinating session's rulings of 2026-12-10 gave the
row its shape: two columns, `Adds Tags` and `Removes Tags`; a removal wins over another row's addition; `Type.*` and
`Keyword.*` tags only; no condition; and projectiles and ground already made keep the tags they were made with.

Shield Bash's throw has the first row (-Melee -Strike +Projectile +Ranged), the throw's third effect row, written into
the workbook on 2026-12-10 by `tools/apply_shield_bash_throw_2026_12_09.py` with the sheet's two columns. Most rows here
are on a made-up sheet, and the checks that need the skills run on hand-made skill rows and on the shipped Weapon Skills
table; the last test reads the shipped tag rows themselves.

WHAT IS HELD:
  - a tag row comes out with every column of a stat row, its stat and action empty, and its tags as written;
  - a stat row comes out with the two columns empty;
  - a tag row writing any column a stat or action row reads is refused, and so are: no Required Tags, a tag outside
    `Type.*` and `Keyword.*`, `Type.Channel`, and one tag both added and removed;
  - `refuse_a_tag_row_that_changes_nothing` refuses a row reaching no skill, a row changing none it reaches, and one
    leaving a skill carrying `Type.Projectile` without `Type.Ranged` or `Type.Strike` without `Type.Melee`;
  - Shield Bash's row, as ruled, passes against the shipped Weapon Skills table;
  - the shipped Enchantment Effects table holds exactly the tag rows the last test lists, as ruled, and they pass;
  - `validate_enchantment_effects` checks a tag row's tags and does not ask it for a stat.

The game side is `Cataclysm.SkillTagChange.` in `CataclysmSkillTagChangeTests.cpp`.
"""

from __future__ import annotations

import csv
import pathlib
import sys

import openpyxl
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

SKILLS_CSV = ROOT / "game" / "Data" / "WeaponSkills.csv"
EFFECTS_CSV = ROOT / "game" / "Data" / "EnchantmentEffects.csv"

ENCHANTMENTS = [
    ["Positives", "Type", "Weight", "Column 4", None, "Negatives", "Type", "Weight", "Tags", None,
     "Positive Set", "Negative Set"],
    ["Double your energy shield", "Generic", 1, "Stat.Defense.EnergyShield", None,
     "You have 20% less hp.", "Generic", 3, "Stat.Defense.Life"],
]
HEADER = ["Enchantment", "Effect", "Stat", "Value Kind", "Value Low", "Value High", "Required Tags", "Condition",
          "Condition Value", "Scale", "Scale Step", "Action", "Action Event", "Fraction Of", "Scale Max Steps",
          "Stack Seconds", "Scale Offset", "Every Seconds", "Every Nth", "Scale Step High", "Stack Seconds High",
          "Condition 2", "Condition Value 2", "Condition Value High", "Trigger Cooldown", "Event Value", "Ailment",
          "Damage Share", "Adds Tags", "Removes Tags", "Event Tags"]
SHIELD = "Positive_Double_your_energy_shield"
SHIELD_WORDS = "Double your energy shield"

#: Shield Bash's row, as the coordinating session ruled it on 2026-12-10.
SHIELD_BASH = {"Required Tags": "Item.Weapon.Shield, Slot.Heavy",
               "Adds Tags": "Type.Projectile, Type.Ranged", "Removes Tags": "Type.Melee, Type.Strike"}


def _effects(tmp_path, *changes: dict) -> list[dict]:
    rows = []
    for change in changes:
        values = {"Enchantment": SHIELD, "Effect": SHIELD_WORDS}
        values.update(change)
        rows.append([values.get(column) for column in HEADER])
    book = openpyxl.Workbook()
    book.active.title = "Enchantments"
    for row in ENCHANTMENTS:
        book.active.append(row)
    sheet = book.create_sheet("Enchantment Effects")
    for row in [HEADER, *rows]:
        sheet.append(row)
    path = tmp_path / "tag_rows.xlsx"
    book.save(path)
    return gen.enchantment_effects(openpyxl.load_workbook(path))


def test_a_tag_row_comes_out_with_every_column_and_its_tags(tmp_path):
    out = _effects(tmp_path, SHIELD_BASH)
    assert len(out) == 1
    row = out[0]
    assert row["AddsTags"] == "Type.Projectile, Type.Ranged"
    assert row["RemovesTags"] == "Type.Melee, Type.Strike"
    assert row["RequiredTags"] == "Item.Weapon.Shield, Slot.Heavy"
    assert row["Stat"] == "" and row["Action"] == ""
    # EVERY COLUMN OF THE SHIPPED TABLE, IN ITS ORDER, so the row is a row of the same table.
    with EFFECTS_CSV.open(encoding="utf-8", newline="") as handle:
        columns = next(csv.reader(handle))
    assert list(row) == columns


def test_a_stat_row_comes_out_with_the_tag_columns_empty(tmp_path):
    row = _effects(tmp_path, {"Stat": "max_energy_shield", "Value Kind": "more", "Value Low": 100})[0]
    assert row["Stat"] == "max_energy_shield"
    assert row["AddsTags"] == "" and row["RemovesTags"] == ""


def test_the_shipped_table_carries_the_two_columns_last():
    """Last but for `EventTags`, the column added after them on 2026-12-16 for the Heavy cooldown rows."""
    with EFFECTS_CSV.open(encoding="utf-8", newline="") as handle:
        columns = next(csv.reader(handle))
    assert columns[-3:] == ["AddsTags", "RemovesTags", "EventTags"]


@pytest.mark.parametrize("column, value", [
    ("Stat", "max_energy_shield"), ("Value Kind", "more"), ("Value Low", 5), ("Condition", "health_below"),
    ("Action", "health"), ("Scale", "own_stacks"), ("Trigger Cooldown", 1)])
def test_a_tag_row_writing_another_effect_is_refused(tmp_path, column, value):
    with pytest.raises(gen.DataError, match=f"also writes {column}"):
        _effects(tmp_path, dict(SHIELD_BASH, **{column: value}))


def test_a_tag_row_with_no_required_tags_is_refused(tmp_path):
    with pytest.raises(gen.DataError, match="names no Required Tags"):
        _effects(tmp_path, dict(SHIELD_BASH, **{"Required Tags": None}))


@pytest.mark.parametrize("tag", ["Slot.Heavy", "Element.War", "Item.Weapon.Shield", "Stat.Defense.Block"])
def test_a_tag_outside_type_and_keyword_is_refused(tmp_path, tag):
    with pytest.raises(gen.DataError, match="Type.\\* and Keyword.\\* tags only"):
        _effects(tmp_path, dict(SHIELD_BASH, **{"Adds Tags": f"Type.Ranged, {tag}"}))
    with pytest.raises(gen.DataError, match="Type.\\* and Keyword.\\* tags only"):
        _effects(tmp_path, dict(SHIELD_BASH, **{"Removes Tags": tag}))


def test_a_keyword_tag_is_carried(tmp_path):
    """The control for the refusal above: the other allowed family."""
    row = _effects(tmp_path, dict(SHIELD_BASH, **{"Removes Tags": "Type.Melee, Type.Strike, Keyword.CC"}))[0]
    assert row["RemovesTags"] == "Type.Melee, Type.Strike, Keyword.CC"


def test_type_channel_is_refused(tmp_path):
    with pytest.raises(gen.DataError, match="Type.Channel, which no tag row may"):
        _effects(tmp_path, dict(SHIELD_BASH, **{"Adds Tags": "Type.Channel"}))


def test_one_tag_added_and_removed_by_one_row_is_refused(tmp_path):
    with pytest.raises(gen.DataError, match="both adds and removes Type.Melee"):
        _effects(tmp_path, dict(SHIELD_BASH, **{"Adds Tags": "Type.Melee", "Removes Tags": "Type.Melee"}))


def _skill(name: str, tags: str, shape: str = "Strike") -> dict:
    return {"Name": name, "SkillName": name, "Shape": shape, "Tags": tags}


def _tag_row(required: str, adds: str = "", removes: str = "", name: str = "Row#1") -> dict:
    return {"Name": name, "RequiredTags": required, "AddsTags": adds, "RemovesTags": removes}


BASH = _skill("War_Shield_Heavy", "Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC, Slot.Heavy")
CHARGE = _skill("War_Shield_Movement", "Item.Weapon.Shield, Type.Strike, Type.Melee, Slot.Movement", "Movement")


def _refused(*rows: dict) -> list[str]:
    return gen.refuse_a_tag_row_that_changes_nothing(
        {"WeaponSkills": [BASH, CHARGE], "EnchantmentEffects": list(rows)})


def test_shield_bashs_row_as_ruled_is_accepted():
    assert _refused(_tag_row("Item.Weapon.Shield, Slot.Heavy", "Type.Projectile, Type.Ranged",
                             "Type.Melee, Type.Strike")) == []


def test_a_tag_row_reaching_no_skill_is_refused():
    assert any("reach no weapon skill" in p for p in _refused(_tag_row("Item.Weapon.Bow", "Type.Ranged")))


def test_a_tag_row_changing_nothing_is_refused():
    problems = _refused(_tag_row("Item.Weapon.Shield", "Type.Melee", "Type.Projectile"))
    assert problems == [
        "EnchantmentEffects/Row#1: changes none of the 2 skill(s) it reaches: each already carries every tag it adds "
        "and none it removes"]


def test_a_tag_row_changing_one_of_two_skills_is_accepted():
    """The control for the refusal above: a change to either skill it reaches is a change."""
    assert _refused(_tag_row("Item.Weapon.Shield", "Keyword.Stagger")) == []


@pytest.mark.parametrize("adds, removes, broken", [
    ("Type.Projectile", "Type.Melee, Type.Strike", "Type.Projectile without Type.Ranged"),
    ("Type.Projectile, Type.Ranged", "Type.Melee", "Type.Strike without Type.Melee"),
])
def test_a_result_no_skill_row_may_carry_is_refused(adds, removes, broken):
    problems = _refused(_tag_row("Item.Weapon.Shield, Slot.Heavy", adds, removes))
    assert any(f"leaves War_Shield_Heavy carrying {broken}" in p for p in problems), problems


def test_each_row_is_judged_alone_against_the_row_tags():
    """A row is not reached by what another row adds: the game matches the ROW tags only (the owner, 2026-12-09). A row
    requiring `Type.Projectile` reaches neither shield skill, whatever Shield Bash's row adds."""
    problems = _refused(
        _tag_row("Item.Weapon.Shield, Slot.Heavy", "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike"),
        _tag_row("Type.Projectile, Item.Weapon.Shield", "Keyword.Stagger", name="Row#2"))
    assert problems == [
        "EnchantmentEffects/Row#2: changes a skill's tags and its Required Tags Type.Projectile, Item.Weapon.Shield "
        "reach no weapon skill"]


def test_shield_bashs_row_passes_against_the_shipped_skills():
    with SKILLS_CSV.open(encoding="utf-8", newline="") as handle:
        skills = list(csv.DictReader(handle))
    reached = [s["Name"] for s in skills
               if s["Shape"] and gen._reaches(["Item.Weapon.Shield", "Slot.Heavy"],
                                              [t.strip() for t in s["Tags"].split(",")])]
    assert reached == ["War_Shield_Heavy"]
    assert gen.refuse_a_tag_row_that_changes_nothing({"WeaponSkills": skills, "EnchantmentEffects": [
        _tag_row("Item.Weapon.Shield, Slot.Heavy", "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike")]}) == []


def test_the_validator_checks_a_tag_rows_tags_and_asks_it_for_no_stat():
    row = {"Name": "Row#1", "Enchantment": SHIELD, "Stat": "", "ValueKind": "", "RequiredTags": "Item.Weapon.Shield",
           "AddsTags": "Type.Ranged, Type.Nonsense", "RemovesTags": "", "Action": ""}
    known = {"Item", "Item.Weapon", "Item.Weapon.Shield", "Type", "Type.Ranged"}
    problems = gen.validate_enchantment_effects({"EnchantmentEffects": [row], "WeaponSkills": [BASH]}, known)
    assert problems == ["EnchantmentEffects/Row#1: undefined tag Type.Nonsense"]


def test_the_shipped_table_holds_its_ten_tag_rows_and_they_pass():
    """The first tag row in the workbook, the Shield Bash throw's third effect row, as the coordinating session ruled it on
    2026-12-10: -Melee -Strike +Projectile +Ranged, scoped to Shield Bash's own three tags. A second shipped tag row
    shows here, as issue #3265's batch will, and then this list grows with it. It grew on 2026-12-12 with Gravepoint's
    throw (DTH-DAG-H-6), which the coordinating session ruled takes Shield Bash's tag row unchanged; the test was
    named for Shield Bash's row alone until then. It grew again on 2026-12-13 with Cleaving Blow's throw (WAR-AXE-H-7),
    which takes the same row, and Cinder Rush's wave (DEM-FST-M-4), which also removes `Keyword.Charge`: the wave is no
    longer a charge. And again later that day with Infernal Plunge's thrown greataxe (DEM-GAX-M-6), a ranged projectile
    and no longer a point-blank melee slam, and Gallows Chain's swing (DTH-WHP-S-6), the reverse. And on 2026-12-21 with
    issue #3265's four, which each add the point-blank tag to a skill their enchantment makes strike an area."""
    with EFFECTS_CSV.open(encoding="utf-8", newline="") as handle:
        effects = list(csv.DictReader(handle))
    tag_rows = [row for row in effects if row["AddsTags"] or row["RemovesTags"]]
    assert [(row["Name"], row["RequiredTags"], row["AddsTags"], row["RemovesTags"], row["Stat"], row["Action"])
            for row in tag_rows] == [
        ("Positive_Your_Shield_Bash_throws_your_shield_up_to_8_mete#3", "Item.Weapon.Shield, Element.War, Slot.Heavy",
         "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike", "", ""),
        ("Positive_Gravepoint_can_be_thrown_at_an_enemy_up_to_10_me#3", "Item.Weapon.Dagger, Element.Death, Slot.Heavy",
         "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike", "", ""),
        ("Positive_Your_Cleaving_Blow_is_thrown_the_axe_flies_up_t#3", "Item.Weapon.Axe, Element.War, Slot.Heavy",
         "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike", "", ""),
        ("Positive_Cinder_Rush_no_longer_moves_you_you_stand_and_s#2", "Item.Weapon.Fist, Element.Demonic, Slot.Movement",
         "Type.Projectile, Type.Ranged", "Type.Melee, Type.Strike, Keyword.Charge", "", ""),
        ("Positive_Infernal_Plunge_throws_the_greataxe_instead_of_y#3",
         "Item.Weapon.Greataxe, Element.Demonic, Slot.Movement",
         "Type.Projectile, Type.Ranged", "Type.Melee, Type.AOE.PointBlank", "", ""),
        ("Positive_Your_Gallows_Chain_is_swung_once_around_you_inst#3", "Item.Weapon.Whip, Element.Death, Slot.Special",
         "Type.Melee, Type.AOE.PointBlank", "Type.Projectile, Type.Ranged", "", ""),
        ("Positive_Your_Snare_Line_seizes_every_enemy_within_4_mete#2", "Item.Weapon.Whip, Element.War, Slot.Special",
         "Type.AOE.PointBlank", "", "", ""),
        ("Positive_Your_Gut_Wire_cuts_every_enemy_within_1_meter_of#2", "Item.Weapon.Dagger, Element.War, Slot.Heavy",
         "Type.AOE.PointBlank", "", "", ""),
        ("Positive_Quench_cuts_a_full_circle_around_you_but_deals#4", "Item.Weapon.Sword, Element.Demonic, Slot.Heavy",
         "Type.AOE.PointBlank", "", "", ""),
        ("Positive_Your_Flaying_Lash_cracks_through_every_enemy_in#2", "Item.Weapon.Whip, Element.War, Slot.Heavy",
         "Type.AOE.PointBlank", "", "", "")]
    with SKILLS_CSV.open(encoding="utf-8", newline="") as handle:
        skills = list(csv.DictReader(handle))
    assert gen.refuse_a_tag_row_that_changes_nothing({"WeaponSkills": skills, "EnchantmentEffects": effects}) == []
