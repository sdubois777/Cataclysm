"""Each named weapon skill's weapon, element and slot tags name that skill alone, and each aura's element names one aura.

Issue #3098, Part 2. WHY IT MATTERS. A skill-specific enchantment reaches a skill because the skill holds every tag in
the enchantment's `RequiredTags` (`UCataclysmStatPipeline::ModifierApplies`), and its rows require the skill's three
tags: one `Item.Weapon.*`, one `Element.*` and one `Slot.*`. An aura's rows require its `Element.*` and `Slot.Aura`.
`UCataclysmDropRoll::EnchantmentScopeOf` reads the same tags to decide which items favour the row (#2882). If two
skills shared the three tags, one row would reach both, and the roll would favour it for both. Nothing else holds this:
`tools/generate_datatables.py` checks only that each `RequiredTags` tag is declared.

WHAT THE SHEET HOLDS, measured 2026-12-05 on `development` `fb7c7f780`: 408 rows, 198 named (38 each of Support, Heavy,
Special, Movement and Ultimate, and 8 Aura, one per element), 0 collisions. The `Slot.*` tag is in the generated `Tags`
column because the generator derives it from the `Slot` column (`tags_with_slot`).

THE RULES ARE ALSO RUN ON HAND-MADE ROWS below, because a check that reads a sheet which already passes cannot show it
would notice one that did not.
"""

from __future__ import annotations

import csv
import pathlib

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
WEAPON_SKILLS_CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

WEAPON = "Item.Weapon."
ELEMENT = "Element."
SLOT = "Slot."
AURA = "Slot.Aura"


def _tags(row: dict[str, str]) -> list[str]:
    return [t.strip() for t in row.get("Tags", "").split(",") if t.strip()]


def _with(prefix: str, tags: list[str]) -> list[str]:
    return [t for t in tags if t.startswith(prefix)]


def skill_tag_problems(rows: list[dict[str, str]]) -> list[str]:
    """One line per broken rule, naming the row, or both rows when two collide.

    A CORRUPTED STALKER'S OWN ROW IS LEFT OUT (Undertow, 2026-12-22): no player has that skill, so no player's
    enchantment can reach it beside the damage type's own aura.
    """
    problems: list[str] = []
    skill_owner: dict[tuple[str, str, str], str] = {}
    aura_owner: dict[str, str] = {}
    for row in rows:
        if not row.get("SkillName", "").strip() or row.get("WeaponType") == "Stalker":
            continue
        name = row.get("Name", "?")
        tags = _tags(row)
        weapons, elements, slots = _with(WEAPON, tags), _with(ELEMENT, tags), _with(SLOT, tags)
        if row.get("Slot", "").strip() == "Aura":
            if weapons or len(elements) != 1 or slots != [AURA]:
                problems.append(f"{name}: an aura must carry one {ELEMENT}* tag, {AURA} and no {WEAPON}* tag; "
                                f"it carries weapons {weapons}, elements {elements}, slots {slots}")
                continue
            element = elements[0]
            if element in aura_owner:
                problems.append(f"{name} and {aura_owner[element]} are both the aura of {element}: "
                                f"an aura enchantment requiring it would reach both")
            else:
                aura_owner[element] = name
            continue
        if len(weapons) != 1 or len(elements) != 1 or len(slots) != 1 or slots == [AURA]:
            problems.append(f"{name}: a named skill must carry exactly one {WEAPON}*, one {ELEMENT}* and one "
                            f"{SLOT}* tag other than {AURA}; it carries weapons {weapons}, elements {elements}, "
                            f"slots {slots}")
            continue
        key = (weapons[0], elements[0], slots[0])
        if key in skill_owner:
            problems.append(f"{name} and {skill_owner[key]} both carry {list(key)}: a skill enchantment "
                            f"requiring those tags would reach both")
        else:
            skill_owner[key] = name
    return problems


def shipped_rows() -> list[dict[str, str]]:
    with WEAPON_SKILLS_CSV.open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def test_the_sheet_has_named_skills_and_auras_to_check():
    """The control. A reader that found no named rows would pass the check below by checking nothing."""
    named = [row for row in shipped_rows() if row["SkillName"].strip()]
    auras = [row for row in named if row["Slot"].strip() == "Aura"]
    assert len(named) >= 190 and len(auras) >= 8, (len(named), len(auras))


def test_each_named_skills_three_tags_name_it_alone_and_each_auras_element_one_aura():
    """The check itself, on the shipped sheet.

    WHAT TO DO WHEN THIS FAILS: correct the rows' `Tags` or `Slot` cells in the Weapon Skills sheet of
    docs/All_Things_Cataclysm.xlsx and regenerate. Do not widen a skill enchantment's tags to tell the two apart:
    the roll and the stat pipeline both read exactly these three.
    """
    problems = skill_tag_problems(shipped_rows())
    assert not problems, (f"{len(problems)} problem(s) in {WEAPON_SKILLS_CSV.name}:\n"
                          + "\n".join(f"  {line}" for line in problems))


def test_the_rules_fire_on_rows_that_break_them():
    """Each rule on a row made to break it, and rows that keep them all."""
    lunge = {"Name": "War_Sword_Movement", "SkillName": "Lunge", "Slot": "Movement",
             "Tags": "Item.Weapon.Sword, Element.War, Type.Melee, Slot.Movement"}
    cleave = {"Name": "War_Sword_Heavy", "SkillName": "Cleave", "Slot": "Heavy",
              "Tags": "Item.Weapon.Sword, Element.War, Slot.Heavy"}
    aura = {"Name": "War_All_Aura", "SkillName": "Warcry", "Slot": "Aura", "Tags": "Element.War, Slot.Aura"}
    unnamed = {"Name": "Void_Sword_Heavy", "SkillName": "", "Slot": "Heavy",
               "Tags": "Item.Weapon.Sword, Element.War, Slot.Heavy"}
    assert skill_tag_problems([lunge, cleave, aura, unnamed]) == []

    twin = dict(lunge, Name="twin", SkillName="Twin")
    problems = skill_tag_problems([lunge, twin])
    assert len(problems) == 1 and "twin" in problems[0] and "War_Sword_Movement" in problems[0], problems

    assert skill_tag_problems([aura, dict(aura, Name="a_stalkers", WeaponType="Stalker")]) == []

    second_aura = dict(aura, Name="second_aura", SkillName="Other")
    problems = skill_tag_problems([aura, second_aura])
    assert len(problems) == 1 and "second_aura" in problems[0] and "War_All_Aura" in problems[0], problems

    for broken in (dict(lunge, Name="no_weapon", Tags="Element.War, Slot.Movement"),
                   dict(lunge, Name="two_elements", Tags="Item.Weapon.Sword, Element.War, Element.Death, "
                                                         "Slot.Movement"),
                   dict(lunge, Name="no_slot", Tags="Item.Weapon.Sword, Element.War"),
                   dict(lunge, Name="aura_slot_on_a_skill", Tags="Item.Weapon.Sword, Element.War, Slot.Aura"),
                   dict(aura, Name="aura_with_weapon", Tags="Item.Weapon.Sword, Element.War, Slot.Aura")):
        problems = skill_tag_problems([broken])
        assert len(problems) == 1 and problems[0].startswith(broken["Name"]), (broken["Name"], problems)
