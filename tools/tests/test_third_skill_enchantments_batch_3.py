"""The third batch, 2026-12-21: a second enchantment for seven skills whose one enchantment changed nothing about whom
the skill reaches or where it starts.

Seven code-built skill enchantments: Flashpoint (DEM-SW-M-1), Impaler (WAR-SPR-H-2), Impale (DEM-SPR-H-4), Tether
(DEM-WHP-S-2), Quietus (DTH-FST-U-1), Searing Lash (DEM-WHP-H-5) and Armor Piercing Bolt (WAR-XB-H-8). What each does in
play is the Unreal group `Cataclysm.ThirdSkillEnchantment.`; these check what Python can see: each new stat is declared in
code, listed with the player's stats, probed by the stat-exemption table and bounded by the generator; the sentences are
the pool's verbatim; a figure a sentence states and no row can move is the one the code or the skill's own row holds; each
scope reaches one skill; the generator accepts the rows as they will be written; and the three pool lines ruled out say so.
"""

from __future__ import annotations

import csv
import re
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as generator  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ABILITIES = SOURCE / "AbilitySystem"
POOL = REPO_ROOT / "docs" / "Skill_Enchantments.md"

#: Each new stat, the file that declares it, the constant that names it there, and the generator's bound.
STATS = {
    "strike_cracks_back_percent": (
        "CataclysmSkillTemplates.cpp", "StrikeCracksBackPercentStat", generator.CodeBuiltStat(above=0.0)),
    "strike_tears_out_of_pinned_percent": (
        "CataclysmSkillTemplates.cpp", "StrikeTearsOutOfPinnedPercentStat", generator.CodeBuiltStat(above=0.0)),
    "cash_in_dealt_to_struck_percent": (
        "CataclysmSkillTemplates.cpp", "CashInDealtToStruckPercentStat", generator.CodeBuiltStat(above=0.0)),
    "trap_blast_grows_metres_per_second": (
        "CataclysmMinion.cpp", "TrapBlastGrowsMetresPerSecondStat", generator.CodeBuiltStat(above=0.0)),
    "projectile_fired_from_a_gadget": (
        "CataclysmSkillTemplates.cpp", "ProjectileFiredFromAGadgetStat", generator.CodeBuiltStat(exactly=1.0)),
    "tether_most_enemies": (
        "CataclysmSkillTemplates.cpp", "TetherMostEnemiesStat", generator.CodeBuiltStat(above=0.0)),
}

#: The sentences as the pool states them, each the whole sentence cell of its row.
SENTENCES = {
    "DEM-SW-M-1": "Flashpoint carries on through enemies to the next burning enemy within 8 meters, 2-3 more times, "
                  "bursting at each",
    "WAR-SPR-H-2": "Your Impaler's spike circle grows by 0.5 meters for each second it waits armed, up to 5 meters",
    "DEM-SPR-H-4": "Impaling an enemy that is already pinned tears the spear out: it deals 150%-250% weapon damage to "
                   "everything within 3 meters and ends the pin",
    "DEM-WHP-S-2": "Tether binds up to 3-4 enemies into one burning web instead of 2",
    "DTH-FST-U-1": "Quietus's strike also deals the enemy you strike 30%-50% of everything its cash-in dealt; that added "
                   "damage cannot be a critical strike",
    "DEM-WHP-H-5": "Searing Lash cracks behind you as well, for 70% of its damage",
    "WAR-XB-H-8": "Your Armor Piercing Bolt is fired from your gadget nearest your aim, if one stands, and flies 14 meters "
                  "from there",
}

#: Each enchantment's one skill, the tags its rows will name, and its stat lines as they will be written: low and high.
ROWS = {
    "DEM-SW-M-1": ("Flashpoint", "Item.Weapon.Sword, Element.Demonic, Slot.Movement",
                   (("movement_leap_chain_reach_metres", 8, 8), ("movement_leap_chain_leaps", 2, 3))),
    "WAR-SPR-H-2": ("Impaler", "Item.Weapon.Spear, Element.War, Slot.Heavy",
                    (("trap_blast_grows_metres_per_second", 0.5, 0.5),)),
    "DEM-SPR-H-4": ("Impale", "Item.Weapon.Spear, Element.Demonic, Slot.Heavy",
                    (("strike_tears_out_of_pinned_percent", 150, 250),)),
    "DEM-WHP-S-2": ("Tether", "Item.Weapon.Whip, Element.Demonic, Slot.Special",
                    (("tether_most_enemies", 3, 4),)),
    "DTH-FST-U-1": ("Quietus", "Item.Weapon.Fist, Element.Death, Slot.Ultimate",
                    (("cash_in_dealt_to_struck_percent", 30, 50),)),
    "DEM-WHP-H-5": ("Searing Lash", "Item.Weapon.Whip, Element.Demonic, Slot.Heavy",
                    (("strike_cracks_back_percent", 70, 70),)),
    "WAR-XB-H-8": ("Armor Piercing Bolt", "Item.Weapon.Crossbow, Element.War, Slot.Heavy",
                   (("projectile_fired_from_a_gadget", 1, 1),)),
}


def _rows() -> dict[str, list[str]]:
    rows = {}
    for line in POOL.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\| ((?:DEM|WAR|DTH)-[A-Z0-9]+-[A-Z]-\d) \|", line)
        if match:
            rows[match.group(1)] = [cell.strip() for cell in line.strip().strip("|").split("|")]
    return rows


def _tags(text: str) -> set[str]:
    return {tag.strip() for tag in text.split(",") if tag.strip()}


def _skills_reached_by(scope: str) -> list[dict]:
    with (REPO_ROOT / "game" / "Data" / "WeaponSkills.csv").open(encoding="utf-8-sig", newline="") as handle:
        return [row for row in csv.DictReader(handle) if _tags(scope) <= _tags(row["Tags"])]


def _params(row: dict) -> dict[str, str]:
    return dict(part.strip().split("=", 1) for part in row["ShapeParams"].split(";") if part.strip())


def test_each_new_stat_is_declared_listed_probed_and_bounded():
    listed = (SOURCE / "Character" / "CataclysmPlayerClassStats.cpp").read_text(encoding="utf-8")
    probes = (SOURCE / "Tests" / "CataclysmStatExemptionTests.cpp").read_text(encoding="utf-8")
    for stat, (file, constant, bound) in STATS.items():
        declared = (ABILITIES / file).read_text(encoding="utf-8")
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', declared), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == bound, stat


def test_the_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    assert SENTENCES.keys() == ROWS.keys()
    for row_id, sentence in SENTENCES.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_seven_are_code_built_and_name_every_stat_that_gives_them():
    rows = _rows()
    for row_id, (_, _, lines) in ROWS.items():
        # CODE BUILT until a script writes its workbook row, and BUILT after, keeping "(the code 2026-12-21)".
        assert re.search(r"CODE BUILT 2026-12-21 as `|BUILT 20\d\d-\d\d-\d\d as `[^|]*\(the code 2026-12-21\)",
                         rows[row_id][4]), row_id
        for stat, _, _ in lines:
            assert f"`{stat}`" in rows[row_id][4], (row_id, stat)


def test_the_lines_ruled_out_say_so():
    """Ruled by the coordinating session on 2026-12-21: one is a repeat, and two do what a skill already does."""
    rows = _rows()
    for row_id, words in (("DEM-SPR-H-3", "NOT BUILT: ruled a repeat of Nail Down's built row (DEM-SPR-M-3)"),
                          ("DEM-SW-M-4", "NOT BUILT: covered by the skill itself"),
                          ("WAR-SPR-H-5", "NOT BUILT: covered by Proximity Mine's built row (WAR-DAG-S-3)")):
        assert words in rows[row_id][4], row_id


@pytest.mark.parametrize("row_id", sorted(ROWS))
def test_each_scope_reaches_its_one_skill_and_the_generator_accepts_its_rows(row_id):
    skill, scope, lines = ROWS[row_id]
    assert [row["SkillName"] for row in _skills_reached_by(scope)] == [skill]
    written = [{"Name": f"Positive_Test#{number}", "Stat": stat, "ValueKind": "flat", "ValueLow": low, "ValueHigh": high,
                "RequiredTags": scope, "Action": ""} for number, (stat, low, high) in enumerate(lines, start=1)]
    assert generator.refuse_a_code_built_stat_row_the_game_cannot_read("EnchantmentEffects", written) == []


def test_the_figures_held_in_code_are_the_sentences():
    """The metres a sentence states beside its row's own value, which no row can move."""
    for file, constant, value, words, row_id in (
            ("CataclysmSkillTemplates.h", "TearsOutWithinCm", "300.0f", "within 3 meters", "DEM-SPR-H-4"),
            ("CataclysmMinion.h", "TrapBlastGrowsToCm", "500.0f", "up to 5 meters", "WAR-SPR-H-2")):
        header = (ABILITIES / file).read_text(encoding="utf-8")
        assert f"static constexpr float {constant} = {value};" in header, constant
        assert words in SENTENCES[row_id], constant


def test_the_figures_the_skills_own_rows_hold_are_the_sentences():
    """What each sentence takes from its skill's own data row, so a change of that row that makes a sentence false, or
    leaves its stat with nothing to act on, fails here."""
    held = {skill: _params(_skills_reached_by(scope)[0]) for skill, scope, _ in ROWS.values()}

    # "flies 14 meters from there": the bolt's own range. "instead of 2": what Tether binds without the row.
    assert held["Armor Piercing Bolt"]["Range"] == "14" and "flies 14 meters" in SENTENCES["WAR-XB-H-8"]
    assert held["Tether"]["TetherTargets"] == "2" and SENTENCES["DEM-WHP-S-2"].endswith("instead of 2")

    # "the next burning enemy": a charge that arrives once, which is one stating no Duration, and goes to burning enemies.
    flashpoint = held["Flashpoint"]
    assert flashpoint["Mode"] == "Charge" and "Duration" not in flashpoint and flashpoint["Requires"] == "Burning"

    # "its cash-in", and one enemy struck by it. "it waits armed": Impaler places a trap, and one smaller than 5 meters.
    assert float(held["Quietus"]["CashInRadius"]) > 0 and held["Quietus"]["MaxTargets"] == "1"
    assert held["Impaler"]["PlacesTrap"] == "1" and float(held["Impaler"]["Radius"]) < 5.0

    # "cracks behind you as well": an arc that does not already reach behind. "pinned": Impale's own blow pins.
    assert float(held["Searing Lash"]["Angle"]) <= 180.0
    assert "Pin" in held["Impale"]["ForcedMovement"]
