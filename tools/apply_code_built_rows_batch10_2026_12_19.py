"""Write the code-built skill enchantments of War, Death and Demonic that have no workbook row into the design workbook.

    python tools/apply_code_built_rows_batch10_2026_12_19.py
    python tools/apply_code_built_rows_batch10_2026_12_19.py --check

Each of these was built in the game with no workbook row, by the code-only delivery batches of 2026-12-18 and
2026-12-19, so no item could roll it. Each Status cell in `docs/Skill_Enchantments.md` said "CODE BUILT ... its
workbook row waits" (WAR-SPR-M-3, which needed no code, said "DATA ONLY ... Its workbook row waits"). This script
writes the rows, and the cells become BUILT in the same change.

WHAT EACH ROW IS, read rather than chosen: the sentence and the weight are the pool row's own ("Wt"); the stat, the
value and the scope are the ones the row's `docs/DECISIONS.md` entry records in its table. Flat effects, no action and
no condition, except Pall of Ending's width, which its entry records as `area_of_effect` increased 30-50. THE SCOPES
ARE EACH SKILL'S THREE TAGS in `game/Data/WeaponSkills.csv`, weapon, element and slot, and each reaches exactly one
skill row; Pall of Ending's has no weapon tag, being every Death weapon's aura.

TWO ROWS REUSE A STAT ANOTHER ROW ALREADY CARRIES, as ruled: Headlong Charge (WAR-AXE-M-4) has Molten Crush's
`knockback_throws_into_others_percent`, and Grapple (WAR-XB-M-1) has Reel's `movement_hauls_the_enemy_in`. Each is a
row of its own, scoped to its own skill.

IDEMPOTENT AND REFUSING, as the earlier scripts are, whose planners this script uses: a cell already holding the new
value is left alone, an empty one is written, and one holding anything else is refused and nothing is saved. AFTER
SAVING, IT READS THE WORKBOOK BACK and plans again, and refuses unless that plan writes nothing. `--check` writes
nothing and exits 1 when anything would be written; exit 2 is a refusal. It changes no existing row and no existing
cell. AFTERWARDS: run `tools/generate_datatables.py`, then the editor step for the DataTable assets.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

import openpyxl

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

sys.path.insert(0, str(REPO_ROOT / "tools"))

from apply_death_skill_enchantments_slice1_2026_12_05 import (  # noqa: E402
    SkillEnchantment,
    _effects,
    _enchantments,
)
from apply_skill_enchantments_2026_12_04 import (  # noqa: E402
    RulingError,
    _Plan,
    take_out_rows,
)
from apply_war_skill_enchantments_batch1_2026_12_09 import _flat  # noqa: E402

SKILL_ENCHANTMENTS = (
    SkillEnchantment(
        "WAR-2HXB-P-4",
        'Fortify no longer has a duration and no longer stops you moving: it lasts until you move or are moved, by any means, and its cooldown starts when it ends', 2,
        "Item.Weapon.2HCrossbow, Element.War, Slot.Support", (_flat("buff_lasts_until_you_move", 1),)),
    SkillEnchantment(
        "WAR-AXE-P-6",
        'Battle Rage can be used again while it runs: doing so ends it with one axe blow on the nearest enemy within 4 metres, dealing 25% weapon damage for each second the rage had left', 2,
        "Item.Weapon.Axe, Element.War, Slot.Support", (_flat("buff_press_again_blow_percent_per_second", 25),)),
    SkillEnchantment(
        "WAR-AXE-M-4",
        'Enemies your Headlong Charge knocks aside are thrown into one another: each one they land on takes 50% of the hit and is knocked back as well', 3,
        "Item.Weapon.Axe, Element.War, Slot.Movement", (_flat("knockback_throws_into_others_percent", 50),)),
    SkillEnchantment(
        "WAR-XB-P-4",
        'Your Suppressing Fire sweeps forward 8 metres over its 4 seconds', 3,
        "Item.Weapon.Crossbow, Element.War, Slot.Support", (_flat("ground_sweeps_forward_metres", 8),)),
    SkillEnchantment(
        "WAR-XB-M-1",
        'Aimed at an enemy, your Grapple pulls the enemy to you instead, and the trip mine is left where it stood', 3,
        "Item.Weapon.Crossbow, Element.War, Slot.Movement", (_flat("movement_hauls_the_enemy_in", 1),)),
    SkillEnchantment(
        "WAR-DAG-M-6",
        'Your Vanishing Trap leaves a blade trap beside every enemy you passed, up to 4, not only at your start', 1,
        "Item.Weapon.Dagger, Element.War, Slot.Movement", (_flat("movement_traps_beside_passed_enemies", 4),)),
    SkillEnchantment(
        "WAR-FST-P-1",
        'While Iron Skin runs, each time it turns a stagger into its bonus damage, it also releases a 4 metre shockwave that staggers enemies for 1 second', 2,
        "Item.Weapon.Fist, Element.War, Slot.Support", (_flat("buff_stagger_shockwave_metres", 4),)),
    SkillEnchantment(
        "WAR-FST-M-3",
        'When your Bull Rush hits a wall, you rebound and charge 5 metres back in the reflected direction', 2,
        "Item.Weapon.Fist, Element.War, Slot.Movement", (_flat("charge_rebounds_metres", 5),)),
    SkillEnchantment(
        "WAR-GAX-H-1",
        'Using Sundering Arc while your Spinning Axe is in flight pulls the axe back into your hands at once, and the arc reaches as far as the axe was from you, up to 12 metres', 2,
        "Item.Weapon.Greataxe, Element.War, Slot.Heavy", (_flat("strike_recalls_the_thrown_axe_metres", 12),)),
    SkillEnchantment(
        "WAR-GAX-M-1",
        'After landing, your Savage Leap leaps again to the nearest enemy within 8 metres, up to 2 more times, each slam dealing 30% less damage', 1,
        "Item.Weapon.Greataxe, Element.War, Slot.Movement", (_flat("movement_leap_chain_reach_metres", 8), _flat("movement_leap_chain_leaps", 2),)),
    SkillEnchantment(
        "WAR-GAX-U-5",
        "Your Annihilator's final hit lands on every enemy the spin struck, wherever it is within 10 metres, not only those still beside you", 3,
        "Item.Weapon.Greataxe, Element.War, Slot.Ultimate", (_flat("strike_final_hit_reaches_struck_metres", 10),)),
    SkillEnchantment(
        "WAR-SHD-P-2",
        "Your Braced Guard's store is spread over your next 3 non-spell hits, a third on each, instead of riding one", 3,
        "Item.Weapon.Shield, Element.War, Slot.Support", (_flat("buff_store_spread_over_hits", 3),)),
    SkillEnchantment(
        "WAR-SPR-M-3",
        'Your Cavalry Charge impales up to 3 enemies and carries them all', 2,
        "Item.Weapon.Spear, Element.War, Slot.Movement", (_flat("shape_max_targets", 2),)),
    SkillEnchantment(
        "WAR-SPR-U-6",
        'Pressing Iron Fortress again while it stands picks up its ballistas and sets them down where you stand, at full health; its traps stay where they are', 2,
        "Item.Weapon.Spear, Element.War, Slot.Ultimate", (_flat("deployable_press_again_recalls", 1),)),
    SkillEnchantment(
        "WAR-SW-U-1",
        'Each strike of your Bladestorm also throws a blade at the nearest enemy beyond its reach, within 10 meters', 1,
        "Item.Weapon.Sword, Element.War, Slot.Ultimate", (_flat("strike_throws_beyond_reach_metres", 10),)),
    SkillEnchantment(
        "WAR-WHP-P-3",
        'Your Entangle ties its target to the nearest other enemy within 6 meters; both share its Cripple and damage taken', 1,
        "Item.Weapon.Whip, Element.War, Slot.Support", (_flat("debuff_ties_to_nearest_metres", 6),)),
    SkillEnchantment(
        "DTH-ALL-A-4",
        'Your Pall of Ending stands around your nearest permanent minion instead of you, and is 30%-50% wider', 2,
        "Element.Death, Slot.Aura", (_flat("aura_stands_around_permanent_minion", 1), (("Stat", "area_of_effect"), ("Value Kind", "increased"), ("Value Low", 30), ("Value High", 50)),)),
    SkillEnchantment(
        "DTH-XB-S-2",
        'Your Effigy looses a bolt at the nearest enemy within 14 meters every second for 40%-60% weapon damage', 2,
        "Item.Weapon.Crossbow, Element.Death, Slot.Special", (_flat("deployable_shoots_weapon_percent", 40, 60),)),
    SkillEnchantment(
        "DTH-FST-P-3",
        'Hemlock can be flicked onto an enemy within 8 meters instead: for 6 seconds every blow that lands on it, from you, your minions or your allies, rolls 100% Poison chance on it', 2,
        "Item.Weapon.Fist, Element.Death, Slot.Support", (_flat("buff_set_on_enemy_within_metres", 8),)),
    SkillEnchantment(
        "DTH-GAX-S-3",
        "Shallow Graves' husks rise at the feet of the 4 enemies nearest the point, holding each in place for 1 second", 2,
        "Item.Weapon.Greataxe, Element.Death, Slot.Special", (_flat("summon_rises_at_enemies_pin_seconds", 1),)),
    SkillEnchantment(
        "DTH-GS-P-6",
        'Your Grave Muster becomes one call: it Cripples every enemy within 8 meters by 40% for 4 seconds at once, and each minion within it carries the 25% increased damage for 8 seconds wherever it goes', 3,
        "Item.Weapon.Greatsword, Element.Death, Slot.Support", (_flat("aura_becomes_one_call", 1),)),
    SkillEnchantment(
        "DTH-GS-S-5",
        'Shades of your Wailing Host pass through enemies, striking each one they pass, instead of stopping at one', 3,
        "Item.Weapon.Greatsword, Element.Death, Slot.Special", (_flat("summon_passes_through_enemies", 1),)),
    SkillEnchantment(
        "DTH-GS-U-4",
        'Your Barrow Guards charge the farthest enemy within 12 meters as they rise, with 100% Cripple chance against everything in their path', 3,
        "Item.Weapon.Greatsword, Element.Death, Slot.Ultimate", (_flat("summon_charges_farthest_within_metres", 12),)),
    SkillEnchantment(
        "DTH-STF-S-6",
        'Your Grave Mouth opens in your staff instead of on the ground: for 4 seconds each of your hits lets a wisp out at the enemy struck, up to 8', 2,
        "Item.Weapon.Staff, Element.Death, Slot.Special", (_flat("summon_released_by_your_hits", 1),)),
    SkillEnchantment(
        "DTH-STF-U-4",
        'Your Bone Choir calls one mage at your feet and one where you aim, joined by a line of grave-cold that Cripples every enemy crossing it 40% for 2 seconds', 2,
        "Item.Weapon.Staff, Element.Death, Slot.Ultimate", (_flat("summon_joined_by_a_line_cripple_percent", 40),)),
    SkillEnchantment(
        "DTH-SW-S-2",
        'Your Death Warrant is signed on every enemy within 4 meters of its target, up to 4', 2,
        "Item.Weapon.Sword, Element.Death, Slot.Special", (_flat("debuff_signed_on_within_metres", 4), _flat("shape_max_targets", 3),)),
    SkillEnchantment(
        "DTH-SW-U-4",
        'Your minions dance with you: at each arrival one of your minions appears beside the enemy you struck', 2,
        "Item.Weapon.Sword, Element.Death, Slot.Ultimate", (_flat("movement_arrival_brings_a_minion", 1),)),
    SkillEnchantment(
        "DTH-WHP-P-6",
        'While Death Grip lasts, your blows throw what they hit 1 meter away instead, each throw within 5 seconds of the last on the same enemy going half as far, and an enemy thrown into a wall or obstacle takes 100% weapon damage', 3,
        "Item.Weapon.Whip, Element.Death, Slot.Support", (_flat("blows_throw_instead_of_drag_metres", 1), _flat("thrown_into_wall_damage_percent", 100),)),
    SkillEnchantment(
        "DEM-AXE-P-6",
        "During your Butcher's Heat, kills no longer add time by themselves: each drops a burning cut, and walking over one within 5 seconds adds 2 seconds and 1% more", 3,
        "Item.Weapon.Axe, Element.Demonic, Slot.Support", (_flat("kill_drops_a_cut_seconds", 5),)),
    SkillEnchantment(
        "DEM-STF-P-1",
        'Marking a quarry brings every creature you command to its side at once', 2,
        "Item.Weapon.Staff, Element.Demonic, Slot.Support", (_flat("quarry_brings_commanded", 1),)),
    SkillEnchantment(
        "DEM-SW-U-5",
        'Extinction puts every fire out into one enemy: the burning enemy with the most health takes the hit of every burn consumed, and the others take none', 2,
        "Item.Weapon.Sword, Element.Demonic, Slot.Ultimate", (_flat("consumed_into_one_enemy", 1),)),
    SkillEnchantment(
        "DEM-HAM-H-1",
        'Enemies Molten Crush knocks back are thrown into one another: each one they land on takes 50% of the hit and is knocked back as well', 1,
        "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy", (_flat("knockback_throws_into_others_percent", 50),)),
    SkillEnchantment(
        "DEM-WHP-P-6",
        'While Coil of Embers lasts, an enemy projectile that comes within 3 meters of you is caught in the coils and thrown back at the nearest enemy within 15 meters for 40% weapon damage', 2,
        "Item.Weapon.Whip, Element.Demonic, Slot.Support", (_flat("buff_catches_projectiles_metres", 3),)),
)

#: Every row this script writes, in the order it writes them.
ALL_ENCHANTMENTS = SKILL_ENCHANTMENTS


def _plan(book) -> _Plan:
    plan = _Plan()
    _enchantments(book, plan, ALL_ENCHANTMENTS)
    _effects(book, plan, ALL_ENCHANTMENTS)
    return plan


def apply(path: pathlib.Path = WORKBOOK, check_only: bool = False) -> list[str]:
    """Write the rows; return the report. The last line says whether anything was or would be written."""
    book = openpyxl.load_workbook(path)
    plan = _plan(book)
    if plan.writes and not check_only:
        for sheet, row, column, value in plan.writes:
            sheet.cell(row, column).value = value
        book.save(path)
        # READ BACK: a fresh load of the saved file must need nothing more.
        again = _plan(openpyxl.load_workbook(path))
        if again.writes:
            raise RulingError(f"read back after saving, {len(again.writes)} cell(s) still differ from what was "
                              "written")
    if not plan.writes:
        plan.report.append("everything is already written; nothing written")
    elif check_only:
        plan.report.append(f"{len(plan.writes)} cell(s) would be written; nothing written (--check)")
    else:
        plan.report.append(f"{len(plan.writes)} cell(s) written, and read back")
    return plan.report


def take_out(path: pathlib.Path) -> None:
    """Put a workbook back as it stood before this script, for tests. A copy missing the rows is refused."""
    take_out_rows(path, [(each.key, len(each.effects)) for each in ALL_ENCHANTMENTS], "them")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing; exit 1 if anything would be written")
    parser.add_argument("--workbook", type=pathlib.Path, default=WORKBOOK)
    args = parser.parse_args(argv)
    try:
        report = apply(args.workbook, check_only=args.check)
    except RulingError as error:
        print(error)
        return 2
    print("\n".join(report))
    return 1 if report[-1].endswith("(--check)") else 0


if __name__ == "__main__":
    sys.exit(main())
