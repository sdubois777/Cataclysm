"""Slot-specific enchantments: each enchantment rolls on the gear slots of the affix that changes the same thing.

The project owner, 2026-12-17: "evasion stuff should roll on chest/boots/helm/shoulders/gloves. Damage stuff should
roll on weapons/gloves/rings." `tools/enchantment_slots.py` derives the `Item.Slot.*` tags and
`tools/generate_datatables.py` appends them; these tests read the generated tables the game reads, check the rules
the coordinating session accepted on 2026-12-17 one example each, and prove the generator refuses a row no rule
places.
"""

from __future__ import annotations

import csv
import pathlib
import shutil

import openpyxl
import pytest

import enchantment_slots as es
import generate_datatables as gen
import reapply_slot_enchantments_workbook_edit as edit

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"


def read(name: str) -> list[dict]:
    with (DATA / f"{name}.csv").open(encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


@pytest.fixture(scope="module")
def rows() -> dict[str, list[dict]]:
    return {name: read(name) for name in es.ENCHANTMENT_TABLES}


def slots_of(row: dict) -> set[str]:
    return {t[len(es.SLOT_TAG_PREFIX):] for t in es.tags_of(row) if t.startswith(es.SLOT_TAG_PREFIX)}


def one_row(rows: dict[str, list[dict]], table: str, opening: str) -> dict:
    """The one row of `table` whose effect text opens with `opening`; refused if there is not exactly one."""
    found = [row for row in rows[table] if row["Effect"].startswith(opening)]
    assert len(found) == 1, f"{table}: {len(found)} rows open with {opening!r}"
    return found[0]


class TestTheGeneratedTables:
    def test_the_eleven_slots_are_the_slots_the_item_bases_occupy(self):
        assert {row["Slot"] for row in read("ItemBases")} == set(es.GEAR_SLOTS)

    def test_every_ordinary_row_names_the_slots_it_rolls_on(self, rows):
        """Every row that is neither a set nor a skill or aura row carries at least one slot tag, and only real
        slots. Before 2026-12-17, all but four of the 736 rows carried none and rolled everywhere."""
        counted = 0
        for table in es.ENCHANTMENT_TABLES:
            for row in rows[table]:
                if es.is_set_row(row) or es.scope_of(es.tags_of(row)) != "generic":
                    continue
                counted += 1
                assert slots_of(row), f"{table}/{row['Name']} names no slot"
                assert slots_of(row) <= set(es.GEAR_SLOTS), f"{table}/{row['Name']}: {slots_of(row)}"
        assert counted > 500, f"only {counted} ordinary rows were read, so the table did not load as expected"

    def test_a_skill_row_gains_no_slot_tag(self, rows):
        """The game already holds a skill or aura row to weapons and rings (the owner, 2026-12-03); a slot tag
        on it would be a second statement of the same rule."""
        skills = [row for row in rows["EnchantmentsPositive"] if es.scope_of(es.tags_of(row)) != "generic"]
        assert len(skills) > 100
        assert [row["Name"] for row in skills if slots_of(row)] == []

    def test_a_set_row_gains_no_slot_tag(self, rows):
        """Ruled 2026-12-17: sets stay as they are."""
        sets = [row for table in es.ENCHANTMENT_TABLES for row in rows[table] if es.is_set_row(row)]
        assert len(sets) > 40
        assert [row["Name"] for row in sets if slots_of(row)] == []


class TestTheOwnersTwoExamples:
    def test_evasion_rolls_on_chest_boots_helm_shoulders_and_gloves(self, rows):
        row = one_row(rows, "EnchantmentsPositive", "Your evasiveness is increased by")
        assert {"Chest", "Boots", "Head", "Shoulders", "Gloves"} <= slots_of(row)
        assert "Weapon" not in slots_of(row)

    def test_damage_rolls_on_weapons_gloves_and_rings(self, rows):
        row = one_row(rows, "EnchantmentsPositive", "While stationary, your damage is increased by")
        assert {"Weapon", "Gloves", "Ring"} <= slots_of(row)
        assert not slots_of(row) & {"Head", "Chest", "Pants", "Boots"}


class TestTheAcceptedRules:
    """One row for each kind of placement the coordinating session accepted on 2026-12-17."""

    @pytest.mark.parametrize(("table", "opening", "group"), [
        ("EnchantmentsPositive", "Energy shield regeneration begins immediately", "ENERGY_SHIELD"),
        ("EnchantmentsPositive", "Unaffected by bleeding", "DEFENSE"),
        ("EnchantmentsPositive", "Strike skills reduce enemy armor", "WEAPON"),
        ("EnchantmentsPositive", "Strike skills have a 10%-20% chance to execute", "OFFENSE"),
        ("EnchantmentsNegative", "Every 5th hit you take", "DEFENSE"),
        ("EnchantmentsPositive", "Your movement ability has 1-2 additional charges", "MOVEMENT_SKILL"),
        ("EnchantmentsNegative", "Cooldowns are increased by", "UTILITY"),
        ("EnchantmentsPositive", "Skills can spend HP instead of mana", "MANA"),
        ("EnchantmentsPositive", "When your health falls below 25%, all your active traps", "SKILL"),
        ("EnchantmentsPositive", "When you dodge an attack your next skill", "EVASION"),
        ("EnchantmentsPositive", "While below 30% HP you are immune to crowd control", "CC_RESIST"),
        ("EnchantmentsNegative", "Can’t use a basic attack", "OFFENSE"),
        ("EnchantmentsNegative", "You take 10%-20% of the damage you reflect", "RETALIATION"),
    ])
    def test_a_row_of_each_kind_rolls_on_its_groups_slots(self, rows, table, opening, group):
        assert slots_of(one_row(rows, table, opening)) == set(es.GROUPS[group])

    def test_a_block_or_dodge_row_stays_on_that_defence_whatever_it_does(self):
        """The judgement: a row that fires on the wearer's dodge never fires without evasion, so it goes with
        evasion even when what it gives is damage."""
        row = {"Name": "Positive_Made_up", "Tags": "Trigger.OnDodge, Stat.Offense.Global", "SetId": "0"}
        effects = [{"Enchantment": "Positive_Made_up", "Stat": "", "Action": "next_skill_damage"}]
        assert es.place(row, effects, {}).slots == es.GROUPS["EVASION"]


class TestTheAnyGemSocket:
    def test_the_any_gem_socket_rolls_on_every_slot(self, rows):
        """The owner, 2026-12-17: the socket that fits any gem rolls on any piece, where it was weapons only."""
        row = one_row(rows, "EnchantmentsPositive", "Sockets on this equipment fit any gem type")
        assert slots_of(row) == set(es.GEAR_SLOTS)

    def test_the_workbook_no_longer_holds_it_to_weapons(self):
        """The edit is the workbook's, not an override in the generator: running the edit again finds all three
        cells already set. A positive control for the edit script, which writes nothing here."""
        book = openpyxl.load_workbook(edit.WORKBOOK, read_only=False)
        ws = book[edit.SHEET]
        for column, text, _old, new in edit.EDITS:
            assert edit.same(edit.find_tags_cell(ws, column, text).value, new), text


class TestTheFloorSlots:
    """`FLOOR_SLOTS` adds slots to named weight 1 drawbacks so every slot holds four, Weapon three (the coordinating session,
    2026-12-17). A renamed row would drop out of it without the generator noticing, so each name is checked here."""

    @pytest.mark.parametrize("name", sorted(es.FLOOR_SLOTS))
    def test_each_named_row_is_a_weight_1_drawback_that_holds_its_added_slots(self, rows, name):
        found = [row for row in rows["EnchantmentsNegative"] if row["Name"] == name]
        assert len(found) == 1, f"FLOOR_SLOTS names {name}, and the drawback table holds {len(found)} rows of that name"
        assert float(found[0]["Weight"]) == 1.0, f"{name} is weight {found[0]['Weight']}, not a weight 1 drawback"
        assert set(es.FLOOR_SLOTS[name]) <= slots_of(found[0]), f"{name} rolls on {sorted(slots_of(found[0]))}"

    def test_the_no_mana_drawback_rolls_where_mana_does_and_on_weapon_and_gloves(self, rows):
        """A control on the addition: its own rule gives it the mana slots, and FLOOR_SLOTS adds the two."""
        row = one_row(rows, "EnchantmentsNegative", "Your maximum mana is reduced to zero")
        assert slots_of(row) == set(es.GROUPS["MANA"]) | {"Weapon", "Gloves"}


def tables_with(row: dict, slots=es.GEAR_SLOTS) -> dict[str, list[dict]]:
    return {"EnchantmentsPositive": [row], "EnchantmentsNegative": [], "EnchantmentEffects": [],
            "Affixes": [], "ItemBases": [{"Slot": s} for s in slots]}


class TestARowNoRulePlacesIsRefused:
    UNPLACED = {"Name": "Positive_Made_up_row", "Effect": "Made up", "Tags": "", "SetId": "0"}

    def test_the_placer_names_the_row(self):
        tables = tables_with(dict(self.UNPLACED))
        problems = es.place_enchantment_slots(tables)
        assert len(problems) == 1 and "EnchantmentsPositive/Positive_Made_up_row" in problems[0]
        assert tables["EnchantmentsPositive"][0]["Tags"] == ""

    def test_the_control_one_tag_places_it(self):
        tables = tables_with(dict(self.UNPLACED, Tags="Stat.Offense.Global"))
        assert es.place_enchantment_slots(tables) == []
        assert slots_of(tables["EnchantmentsPositive"][0]) == set(es.GROUPS["OFFENSE"])

    def test_a_slot_the_rules_do_not_know_is_refused(self):
        tables = tables_with(dict(self.UNPLACED, Tags="Stat.Offense.Global"), es.GEAR_SLOTS + ("Cape",))
        problems = es.place_enchantment_slots(tables)
        assert len(problems) == 1 and "'Cape'" in problems[0]

    def test_the_generator_refuses_an_untagged_row_in_the_workbook(self, tmp_path, capsys):
        """End to end, on a copy of the real workbook with one of this change's tags taken back off: the
        reflect drawback, which has no effect stat and no other tag. The generator writes nothing and names it."""
        copy = tmp_path / "book.xlsx"
        shutil.copyfile(edit.WORKBOOK, copy)
        book = openpyxl.load_workbook(copy)
        column, text, old, _new = edit.EDITS[2]
        edit.find_tags_cell(book[edit.SHEET], column, text).value = old
        book.save(copy)

        assert gen.main(["--check", "--workbook", str(copy), "--output-dir", str(tmp_path)]) == 1
        err = capsys.readouterr().err
        assert "EnchantmentsNegative/Negative_You_take_10_20_of_the_damage_you_reflect" in err
        assert "no slot rule places this enchantment" in err
