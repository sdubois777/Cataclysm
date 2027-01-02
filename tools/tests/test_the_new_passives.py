"""The owner's new passives and three city upgrades, 2027-01-01: the words the player reads and the figures the code uses.

WHY THIS EXISTS. Fourteen nodes of the empire upgrade tree and three city upgrades added floors, took floors, counted them
or put a stash in a dungeon. The owner asked for other effects in their places (`docs/DECISIONS.md`, 2027-01-01). A figure
a row carries is found in its node's text by `test_empire_tree_effects_match_their_texts.py`. WHAT A TEXT SAYS IN WORDS IS
IN C++, and is found in the text here, as is which node each new effect belongs to and that nothing of the old ones is left.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so `Cataclysm.NewPassives.` never runs on a pull
request.
"""

from __future__ import annotations

import csv
import json
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
SOURCE = REPO_ROOT / "game" / "Source"
TREE_H = SOURCE / "Cataclysm" / "Player" / "CataclysmEmpireTree.h"
MODE_H = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.h"
ON_THE_FLOOR = SOURCE / "Cataclysm" / "Dungeon" / "CataclysmTreeOnTheFloor.cpp"

#: Each node's id, which a saved tree holds and which never changes, its new name, its points and its text.
NODES = {
    "basic_0000002g": ("Crowded Halls", 10,
                       "+2% enemies on every floor per point. The Hollow's waves and the last boss stay as they are."),
    "basic_expl_t2g": ("Architectural Insight", 10,
                       "Dungeons on a city give +1% Loot Quantity per point for each finished upgrade of that city."),
    "basic_expl_t1e": ("Opportunist", 5,
                       "When you clear a dungeon, every other dungeon on that city waits 1 day longer per point."),
    "keystone_0000002d": ("Double Time", 1,
                          "Every floor you leave within 90 seconds gives +10% Loot Quantity for the rest of that dungeon "
                          "(cap 100%)."),
    "keystone_0000002c": ("Marked Prey", 1,
                          "On every floor one Legendary enemy is marked on your map. It drops 2 more items."),
    "basic_0000002f": ("Lessons of War", 10, "Enemies give +3% experience per point for each modifier they carry."),
    "keystone_0000002j": ("Quality over Quantity", 1,
                          "25% fewer enemies on every floor. Each gives 60% more experience and loot. The Hollow's waves "
                          "and the last boss stay as they are."),
    "keystone_0000002n": ("Clean Sweep", 1,
                          "When 80% of a floor's enemies are dead, your map shows the rest. Kill them all and the floor "
                          "drops a bonus item of Superb quality or better. In a Horde the last wave counts."),
    "basic_0000002l": ("Architect of Greed", 20,
                       "Every dungeon is 2% of a tier stronger per point: higher power score, stronger enemies, more "
                       "experience. Its enemies drop 3% more loot per point."),
    "keystone_0000002p": ("The High Roller", 1, "One boss in three drops nothing. The other two drop twice as much."),
    "keystone_0000002t": ("Surveyor's Map", 1, "The stairs of every floor are on your map from the start."),
    "basic_expl_t4f": ("Lords of the Deep", 25,
                       "Every floor has a 2% chance per point to end with a boss. Not in Quest dungeons or Hordes."),
    "basic_expl_t4c": ("Endless Ranks", 10,
                       "An enemy you kill has a 0.5% chance per point, for each active Cataclysm type, to rise again once, "
                       "one rank higher (cap 30%)."),
}
DECREE = ("capstone_0000000n", 2, "The Collector's Decree",
          "Every dungeon has one more modifier, and its last boss drops twice as many items.")

#: The three city upgrades: the row's name, which a saved city holds, its sentence and its three levels.
UPGRADES = {
    "Explorer_Dungeons_here_take_4_less_days_to_beat":
        ("Dungeons here wait 3 days longer before they hit.", "Flat", (3.0, 6.0, 9.0)),
    "Explorer_Dungeons_here_have_5_more_floors":
        ("Dungeons here have 10% more enemies. The Hollow's waves and the last boss stay as they are.", "Percent", (0.10, 0.20, 0.30)),
    "Explorer_Dungeons_here_have_5_fewer_floors_to_a":
        ("Enemies in dungeons here have 5% less health.", "Percent", (0.05, 0.10, 0.15)),
}

#: What the texts called these effects before, none of which the game's data or the tree file holds any more.
GONE = ("Deep Boring", "Tactical Entry", "Field Depot", "Exclusionary Mapping", "Collapsed Passages", "Infinite Depths")


def rows(name: str) -> dict[str, dict]:
    with (DATA / name).open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def constant(path: pathlib.Path, name: str) -> float:
    found = re.search(rf"static constexpr \w+ {name} = (-?[0-9.]+)f?;", path.read_text(encoding="utf-8"))
    assert found, f"{path.name} declares no {name}"
    return float(found.group(1))


def text_of(name: str) -> str:
    return next(text for called, _, text in NODES.values() if called == name)


@pytest.mark.parametrize("node", NODES)
def test_the_node_keeps_its_id_and_reads_as_ordered(node) -> None:
    name, points, text = NODES[node]
    row = rows("EmpireTreeNodes.csv")[node]
    assert (row["NodeName"], int(row["MaxPoints"]), row["Description"]) == (name, points, text)
    tree = json.loads((REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json").read_text(encoding="utf-8"))
    (data,) = [one["data"] for one in tree["nodes"] if one["id"] == node]
    assert (data["name"], data["description"]) == (name, text)


def test_the_decree_reads_as_ordered() -> None:
    node, option, name, text = DECREE
    row = rows("EmpireTreeNodes.csv")[node]
    assert (row[f"Option{option}Name"], row[f"Option{option}Description"]) == (name, text)


@pytest.mark.parametrize("name", UPGRADES)
def test_the_upgrade_keeps_its_row_and_reads_as_ordered(name) -> None:
    text, kind, levels = UPGRADES[name]
    row = rows("CityUpgrades.csv")[name]
    assert row["Effect"] == text
    assert tuple(float(row[f"Tier{tier}Value"]) for tier in (1, 2, 3)) == levels
    assert {row[f"Tier{tier}Kind"] for tier in (1, 2, 3)} == {kind}


def test_what_the_texts_say_in_words_is_what_the_code_counts_with() -> None:
    assert f"within {constant(TREE_H, 'DoubleTimeSeconds'):g} seconds" in text_of("Double Time")
    words = {2: "twice", 3: "three"}
    roller = text_of("The High Roller")
    assert f"One boss in {words[int(constant(TREE_H, 'HighRollerOneIn'))]} drops nothing" in roller
    assert f"drop {words[int(constant(TREE_H, 'HighRollerTimes'))]} as much" in roller
    # Marked Prey's "Legendary": the third rank of `EnemyRarities.csv`, counted from nought.
    ranks = list(rows("EnemyRarities.csv"))
    assert ranks[int(constant(MODE_H, "MarkedPreyRung"))] == "Legendary", ranks
    assert "one Legendary enemy is marked" in text_of("Marked Prey")
    # Clean Sweep's "Superb quality or better" is the lowest rarity its item is rolled from.
    assert "ECataclysmRarity::Superb);" in ON_THE_FLOOR.read_text(encoding="utf-8")


def test_nothing_of_the_old_effects_is_left_in_the_tree_or_the_data() -> None:
    for path in (REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json", DATA / "EmpireTreeNodes.csv",
                 REPO_ROOT / "docs" / "Empire_Skill_Tree_Keystones.md"):
        text = path.read_text(encoding="utf-8")
        assert not [name for name in GONE if name in text], path.name
    for row in rows("EmpireTreeNodes.csv").values():
        said = " ".join([row["Description"]] + [row[f"Option{index}Description"] for index in (1, 2, 3)]).lower()
        assert "floors to dungeons" not in said and "floors to all dungeons" not in said, row["NodeName"]
    for row in rows("EmpireTreeEffects.csv").values():
        assert "Floors" not in row["Effect"], row


def test_the_number_of_enemies_is_changed_at_one_place() -> None:
    """`FCataclysmFloorPopulator::Populate`, for a floor and for a Horde's wave alike, from the brief's figure."""
    readers = [path.name for path in SOURCE.rglob("*.cpp") if "Tests" not in path.parts
               and re.search(r"\bBrief\.EnemiesTimes\)", path.read_text(encoding="utf-8"))]
    assert readers == ["CataclysmFloorPopulation.cpp"], readers


def test_a_floor_holds_between_half_and_half_again() -> None:
    assert (constant(TREE_H, "FewestEnemiesTimes"), constant(TREE_H, "MostEnemiesTimes")) == (0.5, 1.5)
