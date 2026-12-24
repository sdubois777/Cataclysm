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

#: The cooldowns ruled before the method, which the method keeps because a row stating a figure keeps it. FIVE SINCE
#: 2026-12-16: Mercy Stroke's 4 s went with every Heavy's cooldown (the owner: "No cooldown, slower swing
#: (Recommended)"); `KEPT_BEFORE_HEAVY` is the six the scripts written before that still hold.
KEPT_COOLDOWNS = {"Cold Blood": 10.0, "Grave Muster": 10.0, "Hemlock": 10.0, "Death Grip": 10.0,
                  "Carrion Crows": 10.0}
KEPT_BEFORE_HEAVY = {**KEPT_COOLDOWNS, "Mercy Stroke": 4.0}
#: The skill whose mana and cooldown the owner's accepted list states above the method's figures (2026-12-21): the method
#: does not count the health Rip Away gives back. Its mana and its seconds.
STATED_ABOVE_THE_METHOD = {"Rip Away": (15.0, 1.5)}
#: The skill whose mana and cooldown stay below the method's (2026-12-23, #3019): Requiem deals 400% since then and keeps
#: the price of its former 250%, because it also spends all the Fervour its user holds, which the method does not count.
STATED_BELOW_THE_METHOD = {"Requiem": (117.0, 15.6)}
#: Each weapon type's base attacks per second, which turn a Heavy's Use Time into seconds.
RATES = skill_costs.weapon_attacks_per_second()


def named_rows() -> list[dict[str, str]]:
    """The named rows outside the Aura slot, which reserves mana and has neither a cost nor a cooldown."""
    with CSV.open(encoding="utf-8", newline="") as handle:
        return [row for row in csv.DictReader(handle) if row["SkillName"] and row["Slot"] != "Aura"]


def method_price(row: dict[str, str]) -> skill_costs.Price:
    """The method's figures for a row, given its Use Time and its weapon's rate, as the generator's rows are priced
    since 2026-12-16; a row stating no Use Time (-1) is priced without one."""
    damage = float(row["DamagePercent"])
    use_time = float(row["UseTime"]) if float(row["UseTime"]) > 0.0 else None
    price = skill_costs.price(row["SkillName"], row["Slot"], row["Shape"], damage if damage >= 0.0 else None,
                              row["ShapeParams"], skill_costs.slot_damage_percents(), use_time=use_time,
                              attacks_per_second=RATES.get(row["WeaponType"]))
    assert price is not None
    return price


def test_every_named_skill_outside_the_aura_slot_states_its_own_cost_and_cooldown():
    rows = named_rows()
    assert len(rows) == 225, "the ruling's 190 and the Void's thirty-five; a new skill must state its own figures too"
    unstated = [row["SkillName"] for row in rows if float(row["ManaCost"]) < 0.0 or float(row["Cooldown"]) < 0.0]
    assert unstated == [], "these still take their slot's figure, which the ruling of 2026-12-03 ended"


def test_no_skill_costs_less_than_one_mana_or_comes_back_sooner_than_half_a_second():
    # The floor kept every skill in the pool a triggered-skill enchantment draws from, which until 2026-12-16 was held
    # skills with a cooldown. A Heavy has no cooldown since then (0, which is none and not one under the floor), its two
    # traps included, and that pool holds every skill but the basic attack and an aura.
    cheap = [(row["SkillName"], row["ManaCost"], row["Cooldown"]) for row in named_rows()
             if float(row["ManaCost"]) < 1.0
             or (float(row["Cooldown"]) < 0.5 and not (row["Slot"] == "Heavy" and float(row["Cooldown"]) == 0.0))]
    assert cheap == []


def test_every_heavy_and_only_a_heavy_has_no_cooldown():
    """The other half of the exception above: the rows at 0 are exactly the Heavies, the two Heavy traps among them
    since the owner's "Players shouldn't have to test and figure out every little thing" (2026-12-16)."""
    none = {row["SkillName"] for row in named_rows() if float(row["Cooldown"]) == 0.0}
    heavies = {row["SkillName"] for row in named_rows() if row["Slot"] == "Heavy"}
    assert none == heavies
    assert len(heavies) == 45
    assert {"Gut Wire", "Impaler"} <= heavies


def test_every_figure_is_the_methods_but_the_five_ruled_cooldowns_and_the_two_accepted_beside_it():
    wrong = []
    for row in named_rows():
        price = method_price(row)
        name = row["SkillName"]
        mana, cooldown = {**STATED_ABOVE_THE_METHOD, **STATED_BELOW_THE_METHOD}.get(
            name, (price.mana, KEPT_COOLDOWNS.get(name, price.cooldown)))
        if float(row["ManaCost"]) != mana or float(row["Cooldown"]) != cooldown:
            wrong.append((name, row["ManaCost"], row["Cooldown"], mana, cooldown))
    assert wrong == [], "the CSV and the method disagree; rerun tools/reapply_skill_costs_workbook.py"


def test_the_five_ruled_cooldowns_are_kept_and_differ_from_the_method():
    # If one of these came to equal the method's figure, the keep would be proving nothing for it.
    held = {row["SkillName"]: (float(row["Cooldown"]), method_price(row).cooldown) for row in named_rows()
            if row["SkillName"] in KEPT_COOLDOWNS}
    assert {name: cooldown for name, (cooldown, _) in held.items()} == KEPT_COOLDOWNS
    assert all(cooldown != method for cooldown, method in held.values())


def test_the_skill_accepted_above_the_method_is_above_it_in_both_figures():
    # THE CONTROL of the exception: were the method to reach its figures, the exception would prove nothing.
    above = {row["SkillName"]: method_price(row) for row in named_rows() if row["SkillName"] in STATED_ABOVE_THE_METHOD}
    assert above.keys() == STATED_ABOVE_THE_METHOD.keys()
    for name, price in above.items():
        mana, cooldown = STATED_ABOVE_THE_METHOD[name]
        assert price.mana < mana and price.cooldown < cooldown, name


def test_the_skill_that_kept_its_price_is_below_the_method_in_both_figures():
    [requiem] = [method_price(row) for row in named_rows() if row["SkillName"] == "Requiem"]
    assert (requiem.mana, requiem.cooldown) == (188, 25.0)
    mana, cooldown = STATED_BELOW_THE_METHOD["Requiem"]
    assert mana < requiem.mana and cooldown < requiem.cooldown


@pytest.mark.parametrize(("name", "rule", "mana", "cooldown"), [
    # Worked by hand in the decisions entries. DAMAGE: 0.05 x V and V / 200. A HEAVY that is not a trap is priced by
    # the HEAVY rule since 2026-12-16: no cooldown, and 10 x Use Time / its weapon's attacks per second.
    ("Quench", "heavy", 11, 0.0),             # Sword 1.3, Use Time 1.4: 10.77 (it was 16 mana and 1.6 s)
    ("Siege Bolt", "heavy", 14, 0.0),         # 2H Crossbow 1.3, Use Time 1.8: 13.85 (it was 19 and 1.9 s)
    ("Marrow Lance", "heavy", 17, 0.0),       # Staff 1.3, Use Time 2.2: 16.92 (it was 27 and 2.7 s)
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
    ("Fortress", "ultimate", 150, 20.0),      # no damage of its own: the slot's reference
    # THE ULTIMATES THAT KEEP THEIR USER FROM ATTACKING ARE PRICED AS ONE HIT OF 400% (`PRICED_AS_ONE_HIT`, the owner,
    # 2026-12-21), however often they strike. Many Arms: 400% x 2.5 (8 m) x 1.25 (it drags what it hits) is V 1,250, so
    # 150 x 1,250 / 800 = 234.4 mana and 20 x 1,250 / 800 = 31.25 s.
    ("Many Arms", "ultimate", 234, 31.3),
    ("Annihilator", "ultimate", 150, 20.0),   # 400% x 2 (3.5 m) = V 800
    ("Pyroclasm", "ultimate", 178, 23.8),     # the same, and half its ground's 8 s: V 950
    ("Pandemic", "ultimate", 178, 23.8),
    ("Bladestorm", "ultimate", 113, 15.0),    # 400% x 1.5 (3 m) = V 600: 112.5, halves up
    ("Whirlwind of Steel", "ultimate", 188, 25.0),  # 400% x 2.5 (7 m) = V 1,000
    ("Everywhere at Once", "ultimate", 75, 12.0),   # 400% to one enemy = V 400, and 10 s held up to 12
    ("Danse Macabre", "ultimate", 75, 12.0),
    # THE ROWS SIX UNREAL TESTS READ AS THEIR EXPECTED FIGURE, pinned here as literals so a wrong figure in the row is
    # caught (the coordinating session, 2026-12-03): the skill gadget and Tyrant ten-piece tests hold the Demonic Whip,
    # and the Corrupted Stalker test the Demonic Greataxe, whose Ultimate, Pyroclasm, is above.
    ("Searing Lash", "heavy", 9, 0.0),        # Whip 1.4, Use Time 1.3: 9.29 (it was 16 and 1.6 s)
    ("The Gathering", "ultimate", 205, 27.3),
    ("Molten Cleave", "heavy", 14, 0.0),      # Greataxe 1.28, Use Time 1.8: 14.06 (it was 18 and 1.8 s)
    ("Emberhurl", "damage", 28, 2.8),         # Special: Pierce=99 counted 4 times, and half its ground, V 562.5
    ("Infernal Plunge", "movement", 23, 4.0),  # 8 + 0.05 x 300, half its ground
    # TRAPS: the War session's figures, but for the two Heavy traps, priced by the HEAVY rule since 2026-12-16.
    ("Proximity Mine", "trap", 8, 0.5),
    ("Gut Wire", "heavy", 8, 0.0),            # Dagger 1.5, Use Time 1.2: 8.0 (it was the trap's 6 and 0.5 s)
    ("Impaler", "heavy", 12, 0.0),            # Spear 1.35, Use Time 1.6: 11.85 (it was the trap's 8 and 1 s)
    ("Bolt Trap", "trap", 10, 1.0),
    ("Snare Line", "trap", 10, 2.0),
])
def test_a_sample_of_rows_prices_as_worked_by_hand(name, rule, mana, cooldown):
    [row] = [row for row in named_rows() if row["SkillName"] == name]
    price = method_price(row)
    assert (price.rule, price.mana, price.cooldown) == (rule, mana, cooldown)
    assert (float(row["ManaCost"]), float(row["Cooldown"])) == (mana, cooldown)


def test_damage_skills_pressed_on_cooldown_spend_ten_mana_a_second():
    # The design's "affordable from mana regeneration alone": the Heavy slot's 15 mana every 1.5 s until 2026-12-16,
    # and since then a Heavy held at its weapon's own speed, 10 mana for every second of its use.
    assert skill_costs.DAMAGE_MANA_PER_VALUE / skill_costs.DAMAGE_SECONDS_PER_VALUE == pytest.approx(10.0)
    assert skill_costs.HEAVY_MANA_PER_SECOND_OF_USE == pytest.approx(10.0)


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
        # PRICED WITHOUT A USE TIME, as the rows were written before 2026-12-16, with the six cooldowns kept then.
        price = skill_costs.price(row.name, row.slot, row.shape, row.damage, row.params, slot_damage)
        cooldown = KEPT_BEFORE_HEAVY.get(row.name, price.cooldown)
        if (row.mana, row.cooldown) != STATED_BELOW_THE_METHOD.get(row.name, (price.mana, cooldown)):
            wrong.append((row.name, row.mana, row.cooldown, price.mana, cooldown))
    assert wrong == []


@pytest.fixture(scope="module")
def workbook_script():
    pytest.importorskip("openpyxl")
    import reapply_skill_costs_workbook as script
    return script


def test_the_committed_workbook_holds_the_edit(workbook_script, tmp_path):
    """Against the workbook with `tools/apply_heavy_no_cooldown_2026_12_16.py` taken out, which rewrote every Heavy's
    cooldown and mana after this script (ruling B of 2026-12-16, `before_heavy_no_cooldown.py`)."""
    import openpyxl
    from before_heavy_no_cooldown import workbook

    writes, kept = workbook_script.plan(openpyxl.load_workbook(workbook(tmp_path)))
    assert writes == []
    beside = {(name, figure) for name, figures in (*STATED_ABOVE_THE_METHOD.items(), *STATED_BELOW_THE_METHOD.items())
              for figure in figures}
    assert {(item.name, item.value) for item in kept} == set(KEPT_BEFORE_HEAVY.items()) | beside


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


def test_an_ultimate_that_keeps_its_user_busy_costs_what_one_hit_of_the_slots_damage_over_its_reach_costs():
    """The owner's ruling of 2026-12-21, for an Ultimate that strikes many times and keeps its user from attacking."""
    import apply_many_hit_ultimates_2026_12_22 as script

    assert skill_costs.PRICED_AS_ONE_HIT == {"Many Arms", "Under Its Skin"} | {skill.name for skill in script.SKILLS}
    slots = skill_costs.slot_damage_percents()
    [row] = [row for row in named_rows() if row["SkillName"] == "Many Arms"]
    once = skill_costs.price("Any", "Ultimate", "Strike", 400.0, "Radius=8; Angle=360; ForcedMovement=Pull", slots)
    assert method_price(row) == once
    # THE CONTROL: with each lash counted, as in a row not named there, it stands at the method's limits.
    lashes = skill_costs.price("Any", row["Slot"], row["Shape"], float(row["DamagePercent"]), row["ShapeParams"], slots)
    assert (lashes.value, lashes.mana, lashes.cooldown) == (9 * 200.0 * 2.5 * 1.25, 300, 40.0)


def test_many_arms_deals_450_percent_for_every_second_and_its_sentence_counts_its_lashes():
    """The same ruling's damage, and its text: "9 times in 4 seconds"."""
    [row] = [row for row in named_rows() if row["SkillName"] == "Many Arms"]
    params = skill_costs.shape_params(row["ShapeParams"])
    seconds, interval = float(params["Duration"]), float(params["Interval"])
    lashes = 1 + int(seconds / interval)
    assert lashes * float(row["DamagePercent"]) == 450.0 * seconds
    assert f" {lashes} times in {seconds:g} seconds," in row["SkillDescription"]


def test_a_spin_counts_the_swing_at_the_press_and_a_pulse_does_not():
    spin = skill_costs.value_of("Heavy", "Strike", 100.0, {"Duration": "3", "Interval": "0.5"}, {})
    pulses = skill_costs.value_of("Heavy", "Aura", 100.0, {"Duration": "3", "Interval": "0.5"}, {})
    assert (spin, pulses) == (700.0, 600.0)
