"""How far each basic attack reaches, and what a struck enemy does, are the same in the design, the data and the game.

Issues #2948 and #3188, 2026-12-23. A longer reach without the enemy's answer lets a player kill enemies that never move.
"""

from __future__ import annotations

import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DESIGN = (ROOT / "docs" / "Cataclysm_GDD_v2.md").read_text(encoding="utf-8")
CONTROLLER = (ROOT / "game/Source/Cataclysm/Character/CataclysmEnemyController.h").read_text(encoding="utf-8")

#: The farthest any BASIC attack reaches, in metres; four skills reach 15. The design's own words are checked below.
LONGEST_M = 14.0


def stated_reaches() -> dict[str, float]:
    """The design's table, "How far a basic attack reaches": the weapon type and its metres."""
    section = DESIGN.split("### **How far a basic attack reaches**", 1)[1].split("\n## ", 1)[0]
    rows = re.findall(r"^\| ([^|]+?) \| (?:Strike|Projectile) \| ([0-9.]+) m \|", section, flags=re.M)
    return {weapon: float(metres) for weapon, metres in rows}


def built_reaches() -> dict[str, float]:
    """What `game/Data/ItemBases.csv` gives each weapon type that has a basic attack."""
    with (ROOT / "game/Data/ItemBases.csv").open(encoding="utf-8-sig", newline="") as handle:
        rows = [row for row in csv.DictReader(handle) if row["BasicShape"]]
    found = {}
    for row in rows:
        key = "Range" if row["BasicShape"] == "Projectile" else "Radius"
        found[row["WeaponType"]] = float(re.search(rf"\b{key}=([0-9.]+)", row["BasicShapeParams"]).group(1))
    return found


def test_the_design_and_the_data_give_every_weapon_the_same_reach():
    stated = stated_reaches()
    assert len(stated) == 13
    assert built_reaches() == stated


def test_the_four_ranged_weapons_reach_twelve_and_fourteen_metres():
    built = built_reaches()
    ranged = {weapon: built[weapon] for weapon in ("Staff", "Wand", "Crossbow", "2H Crossbow")}
    assert ranged == {"Staff": 12.0, "Wand": 12.0, "Crossbow": 14.0, "2H Crossbow": 14.0}
    assert max(built.values()) == LONGEST_M
    assert "**14 metres**. No basic attack of the player reaches farther" in DESIGN


def constant(name: str) -> float:
    found = re.search(rf"static constexpr float {name} = ([0-9.]+)f;", CONTROLLER)
    assert found, f"{name} is not where this reads it"
    return float(found.group(1))


def test_a_struck_enemy_calls_and_forgets_as_the_design_says():
    section = DESIGN.split("### **How an enemy notices the player**", 1)[1].split("\n### ", 1)[0]
    seconds = re.search(r"in its line of sight for (\d+) seconds", section)
    metres = re.search(r"calls the enemies within (\d+) metres of it", section)
    assert seconds and metres
    assert constant("ForgetsAfterSeconds") == float(seconds.group(1))
    assert constant("CallsWithinCm") == 100.0 * float(metres.group(1))
