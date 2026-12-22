"""The fourth batch, accepted 2026-12-21: a second enchantment for ten Heavy skills that had one.

Ten code-built skill enchantments: Sundering Arc (WAR-GAX-H-6), Gut Wire (WAR-DAG-H-2), Molten Crush (DEM-HAM-H-5),
Emberpierce (DEM-DAG-H-1), Molten Cleave (DEM-GAX-H-6), Searing Hook (DEM-FST-H-1), Soul Lash (DTH-WHP-H-7), Backswing
(DEM-GS-H-2), Compel (DEM-STF-H-2) and Marrow Lance (DTH-STF-H-1). What each does in play is the Unreal group
`Cataclysm.FourthSkillEnchantment.`; these check what Python can see: each new stat is declared in code, listed with the
player's stats, probed by the stat-exemption table and bounded by the generator; the sentences are the pool's verbatim; a
figure a sentence states and no row can move is the one the code or the skill's own row holds; each scope reaches one skill;
and the generator accepts the rows as they are written.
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

#: Each new stat, the file that declares it and the constant that names it there. The generator asks each for more than
#: nought.
STATS = {
    "strike_onto_one_armoured_percent_per_other": (
        "CataclysmSkillTemplates.cpp", "StrikeOntoOneArmouredPercentPerOtherStat"),
    "trap_cuts_each_for_seconds": ("CataclysmSkillTemplate.cpp", "TrapCutsEachForSecondsStat"),
    "strike_more_to_the_downed_percent": ("CataclysmSkillTemplates.cpp", "StrikeMoreToTheDownedPercentStat"),
    "strike_keeps_down_longer_seconds": ("CataclysmSkillTemplates.cpp", "StrikeKeepsDownLongerSecondsStat"),
    "strike_wound_bursts_percent": ("CataclysmSkillTemplates.cpp", "StrikeWoundBurstsPercentStat"),
    "strike_wound_burst_metres": ("CataclysmSkillTemplates.cpp", "StrikeWoundBurstMetresStat"),
    "strike_from_own_ground_metres": ("CataclysmSkillTemplates.cpp", "StrikeFromOwnGroundMetresStat"),
    "strike_from_own_ground_percent": ("CataclysmSkillTemplates.cpp", "StrikeFromOwnGroundPercentStat"),
    "strike_carries_you_to_last_striker_metres": (
        "CataclysmSkillTemplates.cpp", "StrikeCarriesYouToLastStrikerMetresStat"),
    "strike_moves_necrosis_metres": ("CataclysmSkillTemplates.cpp", "StrikeMovesNecrosisMetresStat"),
    "hold_walk_speed_percent": ("CataclysmSkillTemplates.cpp", "HoldWalkSpeedPercentStat"),
    "projectile_arcs_on_to": ("CataclysmSkillTemplates.cpp", "ProjectileArcsOnToStat"),
    "projectile_arcs_on_metres": ("CataclysmSkillTemplates.cpp", "ProjectileArcsOnMetresStat"),
    "detonated_minions_lance_metres": ("CataclysmSkillTemplates.cpp", "DetonatedMinionsLanceMetresStat"),
}

#: The sentences as the pool states them, each the whole sentence cell of its row.
SENTENCES = {
    "WAR-GAX-H-6": "When a heavily armoured enemy stands in your Sundering Arc, the arc strikes only that enemy, for 25% more "
                   "damage for each other enemy in it",
    "WAR-DAG-H-2": "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds",
    "DEM-HAM-H-5": "Molten Crush on an enemy that is knocked down does not knock it back: it deals 60% more damage and keeps "
                   "it down 2 seconds longer, once each time it is knocked down",
    "DEM-DAG-H-1": "The wound Emberpierce leaves bursts 2 seconds later for 60%-80% of the stab's damage in a 2.5 meter "
                   "radius",
    "DEM-GAX-H-6": "Molten Cleave also swings from every patch of its own slag within 8 meters, dealing 50% damage to enemies "
                   "the cleave itself did not reach",
    "DEM-FST-H-1": "Searing Hook strikes the enemy that last hit you, if you can see it within 10 meters, carrying you to it",
    "DTH-WHP-H-7": "Your Soul Lash tears your Necrosis out of the first enemy it strikes and lays one twice as strong as the "
                   "lash's own on the nearest other enemy within 4 meters",
    "DEM-GS-H-2": "You can walk at 30% speed while holding Backswing, but a full hold takes 3 seconds",
    "DEM-STF-H-2": "Compel's lance arcs on to 2-3 more enemies within 6 meters, and your minions split their strike between "
                   "all of them",
    "DTH-STF-H-1": "Every minion your Marrow Lance detonates drives an 8 meter bone lance of its own at the nearest enemy no "
                   "lance has struck; those lances detonate no more minions",
}

#: Each enchantment's one skill, the tags its rows name, and its stat lines as they are written: low and high.
ROWS = {
    "WAR-GAX-H-6": ("Sundering Arc", "Item.Weapon.Greataxe, Element.War, Slot.Heavy",
                    (("strike_onto_one_armoured_percent_per_other", 25, 25),)),
    "WAR-DAG-H-2": ("Gut Wire", "Item.Weapon.Dagger, Element.War, Slot.Heavy", (("trap_cuts_each_for_seconds", 5, 5),)),
    "DEM-HAM-H-5": ("Molten Crush", "Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy",
                    (("strike_more_to_the_downed_percent", 60, 60), ("strike_keeps_down_longer_seconds", 2, 2))),
    "DEM-DAG-H-1": ("Emberpierce", "Item.Weapon.Dagger, Element.Demonic, Slot.Heavy",
                    (("strike_wound_bursts_percent", 60, 80), ("strike_wound_burst_metres", 2.5, 2.5))),
    "DEM-GAX-H-6": ("Molten Cleave", "Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy",
                    (("strike_from_own_ground_metres", 8, 8), ("strike_from_own_ground_percent", 50, 50))),
    "DEM-FST-H-1": ("Searing Hook", "Item.Weapon.Fist, Element.Demonic, Slot.Heavy",
                    (("strike_carries_you_to_last_striker_metres", 10, 10),)),
    "DTH-WHP-H-7": ("Soul Lash", "Item.Weapon.Whip, Element.Death, Slot.Heavy", (("strike_moves_necrosis_metres", 4, 4),)),
    "DEM-GS-H-2": ("Backswing", "Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy",
                   (("hold_walk_speed_percent", 30, 30), ("shape_charge_time", 1, 1))),
    "DEM-STF-H-2": ("Compel", "Item.Weapon.Staff, Element.Demonic, Slot.Heavy",
                    (("projectile_arcs_on_to", 2, 3), ("projectile_arcs_on_metres", 6, 6))),
    "DTH-STF-H-1": ("Marrow Lance", "Item.Weapon.Staff, Element.Death, Slot.Heavy",
                    (("detonated_minions_lance_metres", 8, 8),)),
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
    named = {stat for _, _, lines in ROWS.values() for stat, _, _ in lines}
    assert named - set(STATS) == {"shape_charge_time"}, "the one stat of the batch that existed"
    for stat, (file, constant) in STATS.items():
        declared = (ABILITIES / file).read_text(encoding="utf-8")
        assert re.search(rf'::{constant} =\s+TEXT\("{stat}"\);', declared), stat
        assert f'TEXT("{stat}"),' in listed, stat
        assert re.search(rf'\{{TEXT\("{stat}"\), &Probe\w+\}}', probes), stat
        assert generator.CODE_BUILT_STATS.get(stat) == generator.CodeBuiltStat(above=0.0), stat


def test_the_sentences_are_the_pool_s_verbatim():
    rows = _rows()
    assert SENTENCES.keys() == ROWS.keys()
    for row_id, sentence in SENTENCES.items():
        assert rows[row_id][1] == sentence, row_id


def test_the_ten_are_built_and_name_every_stat_that_gives_them():
    rows = _rows()
    for row_id, (_, _, lines) in ROWS.items():
        assert re.search(r"BUILT 20\d\d-\d\d-\d\d as `[^|]*\(the code 2026-12-21\)", rows[row_id][4]), row_id
        for stat, _, _ in lines:
            assert f"`{stat}`" in rows[row_id][4], (row_id, stat)


@pytest.mark.parametrize("row_id", sorted(ROWS))
def test_each_scope_reaches_its_one_skill_and_the_generator_accepts_its_rows(row_id):
    skill, scope, lines = ROWS[row_id]
    assert [row["SkillName"] for row in _skills_reached_by(scope)] == [skill]
    written = [{"Name": f"Positive_Test#{number}", "Stat": stat, "ValueKind": "flat", "ValueLow": low, "ValueHigh": high,
                "RequiredTags": scope, "Action": ""} for number, (stat, low, high) in enumerate(lines, start=1)]
    assert generator.refuse_a_code_built_stat_row_the_game_cannot_read("EnchantmentEffects", written) == []


def test_the_figures_held_in_code_are_the_sentences():
    """The figures a sentence states beside its row's own value, which no row can move."""
    header = (ABILITIES / "CataclysmSkillTemplates.h").read_text(encoding="utf-8")
    for constant, value, words, row_id in (
            ("WoundBurstsAfterSeconds", "2.0f", "bursts 2 seconds later", "DEM-DAG-H-1"),
            ("MovedNecrosisTimes", "2.0f", "twice as strong as the lash's own", "DTH-WHP-H-7")):
        assert f"static constexpr float {constant} = {value};" in header, constant
        assert words in SENTENCES[row_id], constant


def test_the_figures_the_skills_own_rows_hold_are_the_sentences():
    """What each sentence takes from its skill's own data row, so a change of that row that makes a sentence false, or
    leaves its stat with nothing to act on, fails here."""
    held = {skill: _params(_skills_reached_by(scope)[0]) for skill, scope, _ in ROWS.values()}

    # "a full hold takes 3 seconds": Backswing's own two and the row's one.
    assert float(held["Backswing"]["ChargeTime"]) + 1 == 3 and SENTENCES["DEM-GS-H-2"].endswith("takes 3 seconds")

    # Gut Wire places a trap, and one that goes off when an enemy comes near rather than when its user says so.
    assert held["Gut Wire"]["PlacesTrap"] == "1" and float(held["Gut Wire"]["TriggerRadius"]) > 0

    # "the arc strikes only that enemy": an arc that otherwise strikes everyone in it.
    assert "MaxTargets" not in held["Sundering Arc"] and float(held["Sundering Arc"]["Angle"]) < 360

    # "does not knock it back": Molten Crush does otherwise. "its own slag": Molten Cleave leaves ground that lasts.
    assert float(held["Molten Crush"]["Knockback"]) > 0
    assert float(held["Molten Cleave"]["GroundDuration"]) > 0 and float(held["Molten Cleave"]["GroundRadius"]) > 0

    # One enemy is stabbed, and one is hooked; Soul Lash and Marrow Lance lay Necrosis.
    assert held["Emberpierce"]["MaxTargets"] == "1" and held["Searing Hook"]["MaxTargets"] == "1"
    assert held["Soul Lash"]["Ailment"] == "Necrosis" and held["Marrow Lance"]["Ailment"] == "Necrosis"

    # "your minions split their strike": Compel orders one, and puts nothing in the air. "your Marrow Lance detonates".
    assert held["Compel"]["CommandStrike"] == "1" and float(held["Compel"]["Speed"]) == 0
    assert held["Marrow Lance"]["Detonates"] == "1" and float(held["Marrow Lance"]["Speed"]) > 0
