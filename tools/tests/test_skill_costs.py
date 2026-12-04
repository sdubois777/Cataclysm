"""Every weapon skill states its own mana cost and cooldown, priced by `tools/skill_costs.py`. Ruled 2026-12-03.

`docs/DECISIONS.md` has the entry: the method, its constants, the judgements on top of it and the research.
"""

from __future__ import annotations

import csv
import pathlib
import shutil
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import skill_costs  # noqa: E402
from skill_costs import round_cooldown, round_mana  # noqa: E402

CSV = REPO_ROOT / "game" / "Data" / "WeaponSkills.csv"

#: The six cooldowns ruled before the method, which the method keeps because a row stating a figure keeps it.
KEPT_COOLDOWNS = {"Cold Blood": 10.0, "Grave Muster": 10.0, "Hemlock": 10.0, "Death Grip": 10.0,
                  "Carrion Crows": 10.0, "Mercy Stroke": 4.0}


def named_rows() -> list[dict[str, str]]:
    """The named rows outside the Aura slot, which reserves mana and has neither a cost nor a cooldown."""
    with CSV.open(encoding="utf-8", newline="") as handle:
        return [row for row in csv.DictReader(handle) if row["SkillName"] and row["Slot"] != "Aura"]


def method_price(row: dict[str, str]) -> skill_costs.Price:
    damage = float(row["DamagePercent"])
    price = skill_costs.price(row["SkillName"], row["Slot"], row["Shape"], damage if damage >= 0.0 else None,
                              row["ShapeParams"], skill_costs.slot_damage_percents())
    assert price is not None
    return price


def test_every_named_skill_outside_the_aura_slot_states_its_own_cost_and_cooldown():
    rows = named_rows()
    assert len(rows) == 190, "the count this was ruled on; a new skill must state its own figures too"
    unstated = [row["SkillName"] for row in rows if float(row["ManaCost"]) < 0.0 or float(row["Cooldown"]) < 0.0]
    assert unstated == [], "these still take their slot's figure, which the ruling of 2026-12-03 ended"


def test_no_skill_costs_less_than_one_mana_or_comes_back_sooner_than_half_a_second():
    # The floor keeps every skill in the pool a triggered-skill enchantment draws from: held skills with a cooldown.
    cheap = [(row["SkillName"], row["ManaCost"], row["Cooldown"]) for row in named_rows()
             if float(row["ManaCost"]) < 1.0 or float(row["Cooldown"]) < 0.5]
    assert cheap == []


def test_every_figure_is_the_methods_but_the_six_ruled_cooldowns():
    wrong = []
    for row in named_rows():
        price = method_price(row)
        name = row["SkillName"]
        cooldown = KEPT_COOLDOWNS.get(name, price.cooldown)
        if float(row["ManaCost"]) != price.mana or float(row["Cooldown"]) != cooldown:
            wrong.append((name, row["ManaCost"], row["Cooldown"], price.mana, cooldown))
    assert wrong == [], "the CSV and the method disagree; rerun tools/reapply_skill_costs_workbook.py"


def test_the_six_ruled_cooldowns_are_kept_and_differ_from_the_method():
    # If one of these came to equal the method's figure, the keep would be proving nothing for it.
    held = {row["SkillName"]: (float(row["Cooldown"]), method_price(row).cooldown) for row in named_rows()
            if row["SkillName"] in KEPT_COOLDOWNS}
    assert {name: cooldown for name, (cooldown, _) in held.items()} == KEPT_COOLDOWNS
    assert all(cooldown != method for cooldown, method in held.values())


@pytest.mark.parametrize(("name", "rule", "mana", "cooldown"), [
    # Worked by hand in the decisions entries. DAMAGE: 0.05 x V and V / 200. A HEAVY STRIKE OR PROJECTILE is priced
    # from its budget since the per-skill damage ruling (ruled Q3): V = 250% x (S / 1.125) ** 0.5 x K x 1.3067.
    ("Quench", "damage", 16, 1.6),            # S 1.125 (3 m, 90 degrees): 250 x 1 x 1.3067 = 326.7
    ("Siege Bolt", "damage", 19, 1.9),        # S 1.5 (Pierce=2): 250 x 1.1547 x 1.3067 = 377.2
    ("Marrow Lance", "damage", 27, 2.7),      # S 3 (Pierce=99 counted 4 times): 250 x 1.633 x 1.3067 = 533.5
    # MOVEMENT: 8 + 0.05 x V, and 2 + Range / 5.
    ("Grapple", "movement", 16, 4.8),         # 8 + 7.5 = 15.5, halves up
    ("Vanishing Trap", "movement", 13, 4.4),  # the slot's 100%
    # BUFF, DEBUFF, SUMMON.
    ("Ashen Edge", "buff", 30, 10.0),
    ("Death Rattle", "debuff", 36, 8.0),      # 3 x 8 s x 1.5 over an area
    ("Grasping Dead", "debuff", 9, 2.0),      # no damage, so a debuff over its 2 s pin
    ("Wailing Host", "summon", 40, 6.0),      # 20 + 4 x 5 shades
    # A machine that stands until destroyed states no Duration and waits its slot's 5 s (judgement 9), not the floor.
    ("Bolt Turret", "summon", 24, 5.0),
    ("Ballista", "summon", 24, 5.0),
    # ULTIMATE: 150 x V / 800, and 20 x V / 800 held to 12 to 40 s.
    ("Extinction", "ultimate", 164, 21.9),
    ("Butcher's Bill", "ultimate", 79, 12.0),
    ("Pandemic", "ultimate", 300, 40.0),      # mana held at the 40 s share
    ("Fortress", "ultimate", 150, 20.0),      # no damage of its own: the slot's reference
    # A spin swings at the press and each 0.5 s after: 7 swings in 3 s (`RepeatsInTheSpin`, plus the press).
    # Its ground counts at half its 8 s since the per-skill damage ruling (ruled Q4): V 1,457, where it was 1,514.
    ("Pyroclasm", "ultimate", 273, 36.4),     # 57.14% x 7 x 2 (3.5 m) + 300% x 2 + half its ground
    ("Annihilator", "ultimate", 262, 35.0),
    ("Bladestorm", "ultimate", 112, 15.0),
    # THE ROWS SIX UNREAL TESTS READ AS THEIR EXPECTED FIGURE, pinned here as literals so a wrong figure in the row is
    # caught (the coordinating session, 2026-12-03): the skill gadget and Tyrant ten-piece tests hold the Demonic Whip,
    # and the Corrupted Stalker test the Demonic Greataxe, whose Ultimate, Pyroclasm, is above.
    ("Searing Lash", "damage", 16, 1.6),      # Heavy, S 1.125: as Quench
    ("The Gathering", "ultimate", 205, 27.3),
    ("Molten Cleave", "damage", 18, 1.8),     # Heavy, S 1.333 (4 m, 120 degrees): its budget, 355.6, with no ground term
    ("Emberhurl", "damage", 28, 2.8),         # Special: Pierce=99 counted 4 times, and half its ground, V 562.5
    ("Infernal Plunge", "movement", 23, 4.0),  # 8 + 0.05 x 300, half its ground
    # TRAPS: the War session's figures.
    ("Proximity Mine", "trap", 8, 0.5),
    ("Gut Wire", "trap", 6, 0.5),
    ("Impaler", "trap", 8, 1.0),
    ("Bolt Trap", "trap", 10, 1.0),
    ("Snare Line", "trap", 10, 2.0),
])
def test_a_sample_of_rows_prices_as_worked_by_hand(name, rule, mana, cooldown):
    [row] = [row for row in named_rows() if row["SkillName"] == name]
    price = method_price(row)
    assert (price.rule, price.mana, price.cooldown) == (rule, mana, cooldown)
    assert (float(row["ManaCost"]), float(row["Cooldown"])) == (mana, cooldown)


def test_damage_skills_pressed_on_cooldown_spend_ten_mana_a_second():
    # The design's "affordable from mana regeneration alone": the Heavy slot's 15 mana every 1.5 s.
    assert skill_costs.DAMAGE_MANA_PER_VALUE / skill_costs.DAMAGE_SECONDS_PER_VALUE == pytest.approx(10.0)


def test_rounding_is_halves_up_with_a_floor():
    assert (round_mana(15.5), round_mana(14.49), round_mana(0.2)) == (16, 14, 1)
    assert (round_cooldown(1.45), round_cooldown(1.449), round_cooldown(0.2)) == (1.5, 1.4, 0.5)


def test_the_aura_slot_is_not_priced():
    assert skill_costs.price("Any", "Aura", "Aura", 25.0, "Radius=6", {"Aura": 25.0}) is None


def test_the_death_scripts_rows_carry_the_methods_figures():
    pytest.importorskip("openpyxl")
    import reapply_death_skills_workbook as death

    slot_damage = skill_costs.slot_damage_percents()
    wrong = []
    for row in death.ROWS:
        price = skill_costs.price(row.name, row.slot, row.shape, row.damage, row.params, slot_damage)
        cooldown = KEPT_COOLDOWNS.get(row.name, price.cooldown)
        if (row.mana, row.cooldown) != (price.mana, cooldown):
            wrong.append((row.name, row.mana, row.cooldown, price.mana, cooldown))
    assert wrong == []


@pytest.fixture(scope="module")
def workbook_script():
    pytest.importorskip("openpyxl")
    import reapply_skill_costs_workbook as script
    return script


def test_the_committed_workbook_holds_the_edit(workbook_script):
    import openpyxl

    writes, kept = workbook_script.plan(openpyxl.load_workbook(workbook_script.WORKBOOK))
    assert writes == []
    assert {(item.name, item.value) for item in kept} == set(KEPT_COOLDOWNS.items())


def test_the_script_fills_an_empty_cell_keeps_a_stated_one_and_refuses_text(workbook_script, tmp_path):
    import openpyxl

    copy = tmp_path / "book.xlsx"
    shutil.copyfile(workbook_script.WORKBOOK, copy)
    book = openpyxl.load_workbook(copy)
    sheet = book[workbook_script.SHEET]
    at = workbook_script.header_of(sheet)
    rows = {sheet.cell(row, at["Skill Name"]).value: row for row in range(2, sheet.max_row + 1)}
    sheet.cell(rows["Grapple"], at["Mana Cost"]).value = None
    sheet.cell(rows["Quench"], at["Cooldown"]).value = 3
    book.save(copy)

    written = workbook_script.apply(copy)
    assert [write.label for write in written] == ["Grapple, Mana Cost"]
    after = openpyxl.load_workbook(copy)[workbook_script.SHEET]
    assert after.cell(rows["Grapple"], at["Mana Cost"]).value == 16
    assert after.cell(rows["Quench"], at["Cooldown"]).value == 3
    assert workbook_script.apply(copy) == []

    book = openpyxl.load_workbook(copy)
    book[workbook_script.SHEET].cell(rows["Quench"], at["Cooldown"]).value = "soon"
    book.save(copy)
    with pytest.raises(workbook_script.ApplyError, match="not a number"):
        workbook_script.apply(copy)


def test_a_spin_counts_the_swing_at_the_press_and_a_pulse_does_not():
    spin = skill_costs.value_of("Heavy", "Strike", 100.0, {"Duration": "3", "Interval": "0.5"}, {})
    pulses = skill_costs.value_of("Heavy", "Aura", 100.0, {"Duration": "3", "Interval": "0.5"}, {})
    assert (spin, pulses) == (700.0, 600.0)
