"""What each city node of the empire upgrade tree does must be what its own words say.

WHY THIS EXISTS. Issue #2741 slice 3a makes 31 nodes and capstone options act on the
empire's cities, slice 3b seven more that act at an event, slice 4 nine
(nineteen until the owner's edit of 2026-12-17, seventeen until 2027-01-01) for a dungeon's walk and for a clear, slice 5a
fourteen for the player inside a dungeon, slice 5b four more, the owner's new passives fourteen, and slice 6a eleven for the gold a
kill drops and a city upgrade's price. What each one does is stated once, in `EMPIRE_TREE_EFFECTS` in
`tools/generate_datatables.py`, which becomes `game/Data/EmpireTreeEffects.csv`
and `DT_EmpireTreeEffects`, which `UCataclysmEmpireTree::CityBonusesFor` and
`PlayerBonusesFor` add up.
A value typed there is a copy of a node's text, and this project has recorded
copies drifting before (`CLAUDE.md`).

WHAT IS CHECKED:
  the effect names           the generator's list and the C++ enum agree
  which nodes act            exactly the 31 slice 3a builds, the seven of
                             slice 3b, the nine of slice 4, the fourteen of
                             slice 5a, the four of slice 5b, the eleven of
                             slice 6a, slice 5's experience node of 2026-12-17
                             and the fourteen of 2027-01-01
  every value                found in its own node's or option's text
  the caps                   Golden Age +40% and Bastion Spirit +15 days, the
                             coordinating session's S3 and S4 of 2026-11-18;
                             Global Vigilance's 15%, Sovereign's Haste's 30
    # Slice 5a, D3 of 2026-11-19: Temporal Efficiency +50% in total. Speed Runner's "cap 100%" and Efficiency
    # Premium's "cap 50%" are where their figures end at half the run time, so no cap is held for them since 2027-01-01.
    # Slice 5b, D5 of 2026-11-19: Relentless Pursuit +100% in total. Sovereign's Haste has none (Q2). 2027-01-01: Forced
    # March's own "(cap 100%)" and Endless Ranks' own "(cap 30%)".
  the simulation's preset    the city-health and damage nodes, at full points,
                             for a Sanctuary next to the Pillar, give the
                             simulation's `TREE_ARCHITECT_AS_DESIGNED`

WHAT IS NOT: what the game does with the table. That is the Unreal group
`Cataclysm.EmpireTreeCity.`.
"""

from __future__ import annotations

import csv
import json
import math
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
TREE_FILE = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"
NODES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv"
EFFECTS_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeEffects.csv"
ROWS_HEADER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Data" / "CataclysmDataRows.h"
sys.path.insert(0, str(REPO_ROOT / "tools"))
sys.path.insert(0, str(REPO_ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
from cataclysm_sim.config import TREE_ARCHITECT_AS_DESIGNED  # noqa: E402

#: THE 31 THAT ACT IN SLICE 3A, by name. The owner's edit of 2026-12-17 refused
#: Imperial Command, and that edit's slice 3 built its two more upgrade slots
#: the same day. The coordinating session's S2 of
#: 2026-11-18 split slice 3: these, which act through numbers the run already
#: saves, and seven event rules that need run state (slice 3b).
SLICE_3A = {
    # Maximum defence.
    "Foundation", "Fortified Gates", "Masonry Techniques", "Reinforced Walls",
    "Monument Building", "Beacon of Hope", "Imperial Decree", "The Aegis of Hope",
    "The Royal Engineer's Blessing",
    # Population.
    "Urban Planning", "Imperial Census", "Metropolitan Growth", "Manifest Destiny",
    "Golden Age",
    # Damage taken.
    "Structural Integrity", "Urban Fortification", "Civil Defense", "Supply Lines",
    "Siege Resistance", "Sovereign's Might", "Unyielding Defense", "Fortified Pillar",
    "Iron Will", "The Sentinel",
    # Upgrade slots, since the owner's edit of 2026-12-17.
    "Imperial Command",
    # Days.
    "Border Patrol", "Emergency Shelters", "Strategic Reserve", "Bastion Spirit",
    "Martial Law", "The Flood Barrier",
}

#: SLICE 3B'S SEVEN, which act at an event and need run state: the
#: coordinating session's Q1 to Q8 of 2026-11-19. The owner's edit of
#: 2026-12-17 refused Reclaimer's Resolve until the run counted distinct cities
#: reclaimed, which that edit's slice 3 built the same day.
SLICE_3B = {"Civil Order", "The Mason's Guild", "The Architect's Legacy",
            "Last Stand Protocols", "Enduring Foundations", "Global Vigilance",
            "Reclaimer's Resolve"}

#: GLOBAL VIGILANCE AT ITS 15% CAP, as the simulation's damage product counts it
#: (config.py, the derivation above `TREE_ARCHITECT_AS_DESIGNED`). The game
#: counts it from the clears since the last surge (slice 3b), so the preset
#: check below multiplies the cap in, and `test_the_four_caps...` holds the
#: table's cap to it.
GLOBAL_VIGILANCE_AT_ITS_CAP = 0.85

#: SLICE 4'S NINETEEN, a dungeon's walk and depth and a clear: the
#: coordinating session's W1 to W9 of 2026-11-19. Charted Shortcuts and
#: Collapsed Passages replaced Overclock and Temporal Mastery on 2026-12-06,
#: in the same places, so the count stayed nineteen. SEVENTEEN SINCE THE OWNER'S
#: EDIT OF 2026-12-17: Sovereign's Haste and Exclusionary Mapping became
#: character experience nodes, which the game does not have, and are refused.
#: HUNTING GROUNDS STANDS WHERE CHARTED SHORTCUTS STOOD since 2026-12-30: it
#: raises the rank of a dungeon's Common enemies and takes no floor.
#: NINE SINCE 2027-01-01: no node moves a dungeon's floors any more, and the eight that did are in `NEW_PASSIVES`.
SLICE_4 = {"Pacing", "Hunting Grounds", "Fleet Footed", "The Delver", "Imperial Roads",
           "Rapid Descent", "The Last Stand", "The Warlord", "Veteran's Edge"}

#: THE OWNER'S NEW PASSIVES OF 2027-01-01, numbered 16: thirteen nodes and a capstone option whose old texts added or took
#: floors, counted them, or put a stash in a dungeon (`docs/DECISIONS.md`).
NEW_PASSIVES = {"Crowded Halls", "Architectural Insight", "Opportunist", "Double Time", "Marked Prey",
                "Lessons of War", "Quality over Quantity", "Clean Sweep", "The Collector's Decree",
                "Architect of Greed", "The High Roller", "Surveyor's Map", "Lords of the Deep", "Endless Ranks"}

#: SLICE 5A'S FOURTEEN (fifteen with Quality over Quantity until 2027-01-01), the player inside a dungeon: the coordinating session's
#: D1 to D4 of 2026-11-19.
SLICE_5A = {"Eyes of the Empire", "Bounty", "The Hoarder", "Pathfinding", "Spoils of War",
            "Speed Runner", "Efficiency Premium", "Dungeon Expertise",
            "Manifest Wealth", "Dungeon Legend", "The Cartographer's Blessing",
            "Temporal Efficiency", "One-Day Specialist", "Dungeon Mastery"}

#: SLICE 5'S OF THE OWNER'S EDIT OF 2026-12-17, the character's experience
#: inside a dungeon: the coordinating session's F4, F5 and Q1 to Q4 of that day.
SLICE_5_EXPERIENCE = {"Sovereign's Haste"}

#: SLICE 5B'S FOUR, Relentless Pursuit and the three drop rules: the
#: coordinating session's D5, D6 and E1 to E4 of 2026-11-19, at run record
#: version 11.
SLICE_5B = {"Relentless Pursuit", "Opportunistic Looting", "Plunderer's Eye", "Scavenger"}

#: SLICE 6A'S ELEVEN, the gold a kill drops and a city upgrade's price: the
#: coordinating session's G1 to G3, P1 and P2 of 2026-11-20. Price Controls is
#: 6b's: its P3 reading was withdrawn the same day.
SLICE_6A = {"Coinage", "Minting Rights", "The Midas Touch", "Untouchable Wealth",
            "Wartime Economy", "Profiteering", "Prosperity Index", "Fiscal Policy",
            "Municipal Bonds", "Public Works", "War Funding"}

#: SLICE 6B'S FIVE, on run record version 12: the coordinating session's B1 to
#: B5 of 2026-11-20.
SLICE_6B = {"Price Controls", "Stimulus Package", "Cleanup Crew", "Salvage Rights",
            "Investment Funds"}

#: SLICE 6C'S FIVE, the gold held and the day's income: the coordinating
#: session's B6 to B8 of 2026-11-20.
SLICE_6C = {"The Gilded Path", "Venture Capital", "Imperial Reserve", "Pax Imperialis",
            "Wealth Interest"}

#: SLICE 6D'S TWO, the owner's rulings of 2026-11-20 relayed by the coordinating
#: session (D8, D9). The owner's edit of 2026-12-17 moved Treasury Guard's words
#: to The Gilded Path (slice 6c's) and gave it a defence restore every 30 days,
#: which that edit's slice 3 built the same day.
SLICE_6D = {"Tax Collection", "Treasury Guard"}

#: SLICE 6E'S TWO, the gold debt the owner allowed through them the same day
#: (D1 to D7), on account record version 5 and character record version 11.
SLICE_6E = {"Global Credit", "Sovereign Loans"}

#: SLICE 7'S FOUR, the nodes that read a Treasurer city upgrade (R1 to R4;
#: readings T1 to T4, ruled 2026-11-21).
SLICE_7 = {"Commercial Hubs", "Economic Zones", "Trade Routes", "The Golden Touch"}

#: SLICE 8'S ONE, Imperial Prowess: the project owner's ruling of 2026-11-21 and
#: the coordinating session's J1 to J5 the same day.
SLICE_8 = {"Imperial Prowess"}

#: THE THREE BUILD NODES, issue #2832: a city upgrade's build days and Rapid
#: Funding's Rush, the coordinating session's rulings of 2026-11-21.
SLICE_BUILD_DAYS = {"Scaffolding", "Rapid Renovation", "Rapid Funding"}

#: SLICE 9'S FIVE, ruled by the coordinating session under the owner's delegation on 2026-11-21, and V1 to V20 the
#: next day.
SLICE_9 = {"Civic Pride", "Reinvestment", "Economic Bailout", "Bribery", "Scout Parties"}
#: Issue #2848, slice S2, ruled 2026-11-22: the two dismantle nodes, built outside #2741's slices.
DISMANTLE_NODES = {"Salvage Protocol", "Disassembly Expert"}
#: THE KINDS WHOSE TEXT STATES THE TOTAL AT THE NODE'S FULL POINTS, not the figure a point: Salvage Protocol's "25% more"
#: at its 10 points is 2.5% a point (N6).
TOTAL_AT_FULL_POINTS = {"DismantleMaterialsIncreased": 10}
#: #47 slice F6, the forge: the two crafting options of the centre milestones (2026-11-22, R1 to R8), numbered 10.
SLICE_F6 = {"The Soul Forge", "The Master Tinkerer"}
#: #47 slice F6a, the forge's gold: the five forge gold nodes (2026-11-22, Q1 to Q10, the owner's 30% for Architectural
#: Synergy; 2026-11-24, A and B), numbered 11.
SLICE_F6A = {"Workshop Upgrades", "Apprentice Oversight", "Architectural Synergy", "Treasury Synergy", "Forge Upgrades"}
#: #47 slice F6b, the forge's materials: the three forge material nodes (2026-11-22, Q11 to Q17; 2026-11-25, N1 to N5),
#: numbered 12.
SLICE_F6B = {"Material Conservation", "Resource Management", "Tempting Fate"}
#: #2741's crafting group, slices C1 and C2: a forge craft's residue and days (2026-11-25), numbered 13.
SLICE_C12 = {"Tool Maintenance", "Limited Knowledge", "Heat Shielding", "Stable Compounds", "Master's Touch",
             "Master Craftsman", "Industrial Speed", "Sovereign's Assembly"}
#: #2741's crafting group, slices C3 and C4: a forge craft's affixes (2026-11-25, D1 to D4), numbered 14.
#: Apprentice Smith and Rough Draft were here until the owner's edit of 2026-12-17 refused them; Apprentice Smith is
#: back since crafting slice 3 (issue #2919) built the learned affix tiers its text needs, and Rough Draft since empire
#: tree slices 6 and 7 (2026-12-17) gave its affix the slot of its own its text needs.
SLICE_C34 = {"Precision Crafting", "Master's Workshop", "Quality Materials", "Apprentice Smith", "Rough Draft"}
#: #2741's crafting group, slice C6: Ancient Techniques and Residue Protocols (2026-11-25, R1 and R2), numbered 15.
SLICE_C6 = {"Ancient Techniques", "Residue Protocols"}
#: Empire tree slices 6 and 7 (2026-12-17): the two nodes that give a craft the chance to make the piece Exalted,
#: numbered for issue #2897, which held them, as the dismantle nodes are numbered for issue #2848.
EXALTED_NODES = {"Flawless Production", "Residue Mastery"}
#: Issue #2846, built 2026-12-30: the keystone Auto-Loot's two options, of which the player picks one.
AUTO_LOOT_OPTIONS = {"Auto-Seller", "Auto-Shatter"}

DAY_EFFECTS = {"ResolveDaysAll", "ResolveDaysOutposts", "ResolveDaysPerBranchStep",
               "ResolveDaysBelowTenPercent", "SurgeGapDays",
               "WalkOneDayWithinDaysOfFalling",
               # Opportunist's "waits 1 day longer per point", 2027-01-01.
               "DaysTheOthersWaitAtAClear",
               # Issue #2832: Rapid Renovation's "-1 Day". Rapid Funding's "by 2 days" went with the owner's text of
               # 2026-12-17, "to instantly complete it", which has no figure in days.
               "UpgradeBuildDaysFewer",
               # #2741's crafting group, slice C2: Master Craftsman's "-1 Day to crafting time per point".
               "CraftDaysOff",
               # Slice C6: Ancient Techniques' "-1 Day crafting time per point".
               "CraftDaysOffOnFullItems"}

#: AN EFFECT WHOSE VALUE THE TEXT STATES ANOTHER WAY, with the words it is found
#: in: One-Day Specialist's 1 is its "half its floors in days".
OTHER_WORDS = {"ExplorerLootDoubledAtMinimumWalk": "reduced to half its floors in days",
               # The owner's new passives, 2027-01-01. The value of a node that is held or not is 1.
               "MarkedPreyItems": "drops {:g} more items",
               "ModifiersMore": "one more modifier",
               "LastBossItemsTimes": "twice as many items",
               "BossDropsGambled": "One boss in three drops nothing",
               "StairsShown": "The stairs of every floor are on your map from the start",
               # Slice 6b: Stimulus Package's 1 is its "doubled", and Salvage
               # Rights' 150 is "150 Gold for every" floor.
               "GoldDoubledBelowHalfPopulation": "Gold drops doubled",
               "GoldPerFloorAtClear": "{:g} Gold for every",
               # Slice 6c: Pax Imperialis' 5 is "5 Gold every 1 day".
               "GoldPerThousandCitizensDaily": "{:g} Gold every 1 day",
               # Slice 7: Trade Routes' 50 is "+50 Gold every 20 days".
               "GoldEveryTwentyDaysPerTreasurerCity": "+{:g} Gold every 20 days",
               # Slice 8: Imperial Prowess's 1 is its "an additional keystone".
               "ExtraEarlierMilestoneOption": "an additional keystone",
               # Auto-Shatter's 1 is that a hidden drop is dismantled, whole.
               "HiddenDropsDismantled": "converted into crafting materials upon drop",
               # Issue #2832: Scaffolding's 2 is "take 2x longer".
               "UpgradeBuildDaysMultiplied": "{:g}x longer",
               # Slice 9: Economic Bailout's and Bribery's 1 is that each is held; their fees are the
               # coordinating session's rulings, in C++, and no text states a figure.
               "CityBailout": "prevent it becoming a Fallen City",
               "DungeonBribe": "reset a single dungeon resolution timer",
               # The owner's edit of 2026-12-17: Imperial Command's 2 is two more
               # than the design's 3 slots, its "up to 5 upgrades" (F10).
               "UpgradeSlotsMore": "up to 5 upgrades"}

#: AN EFFECT WHOSE VALUE IS A DEFENCE, found in its text as "at <value>": Last
#: Stand Protocols' "survive at 1".
SURVIVES_AT_EFFECTS = {"SanctuarySurvivesAt"}


@pytest.fixture(scope="module")
def texts() -> dict[str, str]:
    """Every node's and option's own words, by name."""
    tree = json.loads(TREE_FILE.read_text(encoding="utf-8"))
    out = {}
    for node in tree["nodes"]:
        body = node.get("data", {})
        out[gen.clean(body.get("name", ""))] = gen.clean(body.get("description", ""))
        for option in body.get("options", []) or []:
            out[gen.clean(option.get("name", ""))] = gen.clean(option.get("description", ""))
    return out


@pytest.fixture(scope="module")
def max_points() -> dict[str, int]:
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["NodeName"]: int(row["MaxPoints"]) for row in csv.DictReader(handle)}


def test_the_effect_table_is_what_the_generator_writes() -> None:
    with EFFECTS_CSV.open(encoding="utf-8", newline="") as handle:
        written = list(csv.DictReader(handle))
    built = [{key: str(value) for key, value in row.items()} for row in gen.empire_tree_effects()]
    assert written == built, (
        "game/Data/EmpireTreeEffects.csv is not what the generator writes. Run "
        "python tools/generate_datatables.py")


def test_the_effect_names_agree_with_the_cpp_enum() -> None:
    text = ROWS_HEADER.read_text(encoding="utf-8")
    found = re.search(r"enum class ECataclysmEmpireTreeEffect : uint8\s*\{(.*?)\};", text, re.S)
    assert found, "CataclysmDataRows.h has no ECataclysmEmpireTreeEffect enum"
    body = re.sub(r"/\*.*?\*/", "", found.group(1), flags=re.S)
    body = re.sub(r"//[^\n]*", "", body)
    names = [name.strip() for name in body.split(",") if name.strip()]
    assert names[0] == "None", f"the enum's first value is {names[0]!r}, not None"
    assert tuple(names[1:]) == gen.EMPIRE_TREE_EFFECT_KINDS, (
        f"ECataclysmEmpireTreeEffect is {names[1:]} and EMPIRE_TREE_EFFECT_KINDS is "
        f"{list(gen.EMPIRE_TREE_EFFECT_KINDS)}; they must be the same names in the same order")


def test_exactly_the_149_nodes_of_slices_3a_to_9_build_dismantle_f6_to_c6_exalted_auto_loot_and_the_new_act() -> None:
    named = set(gen.EMPIRE_TREE_EFFECTS)
    assert len(SLICE_3A) == 31 and len(SLICE_3B) == 7 and len(SLICE_4) == 9 and len(SLICE_5A) == 14
    assert len(SLICE_5B) == 4 and len(SLICE_6A) == 11 and len(SLICE_6B) == 5 and len(SLICE_6C) == 5
    assert len(SLICE_6D) == 2 and len(SLICE_6E) == 2 and len(SLICE_7) == 4 and len(SLICE_8) == 1
    assert len(SLICE_BUILD_DAYS) == 3
    assert len(SLICE_9) == 5 and len(DISMANTLE_NODES) == 2
    assert len(SLICE_F6) == 2
    assert len(SLICE_F6A) == 5
    assert len(SLICE_F6B) == 3
    assert len(SLICE_C12) == 8
    assert len(SLICE_C34) == 5
    assert len(SLICE_C6) == 2
    assert len(EXALTED_NODES) == 2
    assert len(AUTO_LOOT_OPTIONS) == 2
    assert len(SLICE_5_EXPERIENCE) == 1
    assert len(NEW_PASSIVES) == 14
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A | SLICE_F6B | SLICE_C12 | SLICE_C34 | SLICE_C6) & SLICE_5_EXPERIENCE
    assert not SLICE_3A & SLICE_3B and not (SLICE_3A | SLICE_3B) & SLICE_4
    assert not (SLICE_3A | SLICE_3B | SLICE_4) & SLICE_5A
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A) & SLICE_5B
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B) & SLICE_6A
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A) & SLICE_6B
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B) & SLICE_6C
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C) & SLICE_6D
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D) & SLICE_6E
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E) & SLICE_7
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7) & SLICE_8
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8) & SLICE_BUILD_DAYS
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS) & SLICE_9
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9) & DISMANTLE_NODES
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES) & SLICE_F6
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6) & SLICE_F6A
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A) & SLICE_F6B
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A | SLICE_F6B) & SLICE_C12
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A | SLICE_F6B | SLICE_C12) & SLICE_C34
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A | SLICE_F6B | SLICE_C12 | SLICE_C34) & SLICE_C6
    assert not (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
                | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6
                | SLICE_F6A | SLICE_F6B | SLICE_C12 | SLICE_C34 | SLICE_C6 | SLICE_5_EXPERIENCE) & EXALTED_NODES
    built = (SLICE_3A | SLICE_3B | SLICE_4 | SLICE_5A | SLICE_5B | SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D
             | SLICE_6E | SLICE_7 | SLICE_8 | SLICE_BUILD_DAYS | SLICE_9 | DISMANTLE_NODES | SLICE_F6 | SLICE_F6A
             | SLICE_F6B | SLICE_C12 | SLICE_C34 | SLICE_C6 | SLICE_5_EXPERIENCE | EXALTED_NODES
             | AUTO_LOOT_OPTIONS)
    assert not built & NEW_PASSIVES
    built |= NEW_PASSIVES
    assert named == built, (
        f"EMPIRE_TREE_EFFECTS names {sorted(named - built)} beyond slice 3 and "
        f"leaves out {sorted(built - named)}")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 3 for name in SLICE_3A | SLICE_3B), (
        "every slice 3 node with an effect is one EMPIRE_TREE_BUILT gives to slice 3")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 4 for name in SLICE_4), (
        "every slice 4 node with an effect is one EMPIRE_TREE_BUILT gives to slice 4")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 5 for name in SLICE_5A | SLICE_5B | SLICE_5_EXPERIENCE), (
        "every slice 5a node with an effect is one EMPIRE_TREE_BUILT gives to slice 5")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 6
               for name in SLICE_6A | SLICE_6B | SLICE_6C | SLICE_6D | SLICE_6E
               | SLICE_BUILD_DAYS), (
        "every slice 6a node with an effect is one EMPIRE_TREE_BUILT gives to slice 6")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 7 for name in SLICE_7), (
        "every slice 7 node with an effect is one EMPIRE_TREE_BUILT gives to slice 7")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 8 for name in SLICE_8), (
        "every slice 8 option with an effect is one EMPIRE_TREE_BUILT gives to slice 8")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 9 for name in SLICE_9), (
        "every slice 9 node with an effect is one EMPIRE_TREE_BUILT gives to slice 9")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 2848 for name in DISMANTLE_NODES), (
        "every dismantle node is one EMPIRE_TREE_BUILT gives to issue #2848")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 10 for name in SLICE_F6), (
        "every #47 slice F6 option with an effect is one EMPIRE_TREE_BUILT gives to slice 10")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 11 for name in SLICE_F6A), (
        "every #47 slice F6a forge gold node is one EMPIRE_TREE_BUILT gives to slice 11")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 12 for name in SLICE_F6B), (
        "every #47 slice F6b forge material node is one EMPIRE_TREE_BUILT gives to slice 12")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 13 for name in SLICE_C12), (
        "every #2741 crafting slice C1/C2 node is one EMPIRE_TREE_BUILT gives to slice 13")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 14 for name in SLICE_C34), (
        "every #2741 crafting slice C3/C4 node is one EMPIRE_TREE_BUILT gives to slice 14")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 15 for name in SLICE_C6), (
        "every #2741 crafting slice C6 node is one EMPIRE_TREE_BUILT gives to slice 15")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 16 for name in NEW_PASSIVES), (
        "every one of the owner's new passives is one EMPIRE_TREE_BUILT gives to slice 16")
    assert all(gen.EMPIRE_TREE_BUILT.get(name) == 2897 for name in EXALTED_NODES), (
        "every Exalted node is one EMPIRE_TREE_BUILT gives to issue #2897")


def test_every_value_is_in_its_own_words(texts) -> None:
    wrong = []
    for name, effects in gen.EMPIRE_TREE_EFFECTS.items():
        words = texts[name]
        lowered = words.lower()
        for effect in effects:
            kind, per_point = effect[0], effect[1]
            if kind in DAY_EFFECTS:
                wanted = f"{per_point:g} day"
                if wanted not in lowered:
                    wrong.append(f"{name}: {wanted!r} is not in {words!r}")
            elif kind in SURVIVES_AT_EFFECTS:
                wanted = f"at {per_point:g}"
                if wanted not in words:
                    wrong.append(f"{name}: {wanted!r} is not in {words!r}")
            elif kind in TOTAL_AT_FULL_POINTS:
                wanted = f"{abs(per_point) * TOTAL_AT_FULL_POINTS[kind] * 100:g}%"
                if wanted not in words:
                    wrong.append(f"{name}: {wanted!r} is not in {words!r}")
            elif kind in OTHER_WORDS:
                wanted = OTHER_WORDS[kind].format(per_point)
                if wanted not in words:
                    wrong.append(f"{name}: {wanted!r} is not in {words!r}")
            else:
                wanted = f"{abs(per_point) * 100:g}%"
                if wanted not in words:
                    wrong.append(f"{name}: {wanted!r} is not in {words!r}")
            if len(effect) > 2 and effect[2]:
                step, branch = effect[2], effect[3]
                if f"{step} points" not in words or branch not in words:
                    wrong.append(f"{name}: '{step} points' and {branch!r} are not both in {words!r}")
    assert not wrong, "\n".join(wrong)


def test_the_caps_are_the_rulings_and_nothing_else_is_capped(texts) -> None:
    caps = {name: effect[4]
            for name, effects in gen.EMPIRE_TREE_EFFECTS.items()
            for effect in effects if len(effect) > 4 and effect[4]}
    # S4: Golden Age +40% in total; S3: Bastion Spirit +15 days in total; Global
    # Vigilance's own "15% cap"; Q2 of 2026-11-19 gave Reclaimer's Resolve 15%, kept with its text of 2026-12-17 (R2).
    # Slice 5a, D3 of 2026-11-19: Temporal Efficiency +50% in total. Speed Runner's "cap 100%" and Efficiency
    # Premium's "cap 50%" are where their figures end at half the run time, so no cap is held for them since 2027-01-01.
    # Slice 5b, D5 of 2026-11-19: Relentless Pursuit +100% in total. Sovereign's Haste has none (Q2). 2027-01-01: Forced
    # March's own "(cap 100%)" and Endless Ranks' own "(cap 30%)".
    assert caps == {"Golden Age": 0.40, "Bastion Spirit": 15.0,
                    "Global Vigilance": 0.15, "Reclaimer's Resolve": 0.15,
                    "Temporal Efficiency": 0.50, "Relentless Pursuit": 1.00,
                    "Double Time": 1.00, "Endless Ranks": 0.30,
                    # Slice 6c, each its own text's: Venture Capital's "cap 20%",
                    # Imperial Reserve's "25% cap", Wealth Interest's "capped at
                    # 5,000 gold per tick" (a tier 1 figure, R10).
                    "Venture Capital": 0.20, "Imperial Reserve": 0.25,
                    "Wealth Interest": 5000.0,
                    # Slice 6d, its own text's "20% cap", held apart from
                    # Imperial Reserve's (D9): Treasury Guard's words until the
                    # owner's edit of 2026-12-17 moved them to The Gilded Path.
                    "The Gilded Path": 0.20,
                    # Slice 9, the coordinating session's ruling of 2026-11-21:
                    # Reinvestment's "(Capped)" is 30%, Veteran's Edge at its full
                    # 10 points, held apart from it (V3).
                    "Reinvestment": 0.30,
                    # #47 slice F6a: Architectural Synergy's 30%, the owner's
                    # choice of 2026-11-22, "30% (Recommended)" (Q4); Treasury
                    # Synergy's own "(Cap 30%)" (Q7).
                    "Architectural Synergy": 0.30, "Treasury Synergy": 0.30,
                    # Empire tree slices 6 and 7: Residue Mastery's own "(Cap 20%)", on its share of the Exalted chance
                    # alone, not on Flawless Production's beside it.
                    "Residue Mastery": 0.20}, caps
    assert "(Capped)" in texts["Reinvestment"]
    assert "(cap 100%)" in texts["Double Time"]
    assert "(cap 30%)" in texts["Endless Ranks"]
    assert "(Cap 30%)" in texts["Treasury Synergy"]
    assert "cap 20%" in texts["Venture Capital"]
    assert "20% cap" in texts["The Gilded Path"]
    assert "25% cap" in texts["Imperial Reserve"]
    assert "capped at 5,000 gold per tick" in texts["Wealth Interest"]
    assert "15% cap" in texts["Global Vigilance"]
    assert "cap 100%" in texts["Speed Runner"]
    assert "cap 50%" in texts["Efficiency Premium"]
    assert "(Cap 20%)" in texts["Residue Mastery"]
    # WHAT HALF THE RUN TIME GIVES IS WHAT EACH TEXT CALLS ITS CAP: fifty percent, at 1% and at ten points of 0.2%.
    assert 50 * gen.EMPIRE_TREE_EFFECTS["Efficiency Premium"][0][1] == pytest.approx(0.50)
    assert 50 * 10 * gen.EMPIRE_TREE_EFFECTS["Speed Runner"][0][1] == pytest.approx(1.00)
    assert math.isclose(1.0 - caps["Global Vigilance"], GLOBAL_VIGILANCE_AT_ITS_CAP), (
        "the table's Global Vigilance cap and the one the simulation's preset multiplies in differ")


def test_the_city_health_nodes_give_the_simulations_preset(max_points) -> None:
    """For the preset's scenario, a Sanctuary next to the Pillar, at full points.

    THE ROYAL ENGINEER'S BLESSING IS LEFT OUT, as the preset leaves it out: it
    grows with how many cities hold a defensive upgrade, which a tree does not
    say. Fortified Gates and The Aegis of Hope are for Outposts.
    """
    reaches_a_sanctuary_in_ring_1 = {"MaxDefenceAll", "MaxDefenceBulwarksAndSanctuaries",
                                     "MaxDefenceSanctuaries", "MaxDefenceNearPillar"}
    total = sum(effect[1] * max_points[name]
                for name, effects in gen.EMPIRE_TREE_EFFECTS.items()
                for effect in effects if effect[0] in reaches_a_sanctuary_in_ring_1)
    assert math.isclose(1.0 + total, TREE_ARCHITECT_AS_DESIGNED.city_health_mult, rel_tol=1e-9), (
        f"the table's maximum-defence increases for a Sanctuary next to the Pillar sum to "
        f"x{1.0 + total:.4f}; the simulation's preset says x{TREE_ARCHITECT_AS_DESIGNED.city_health_mult}")


def test_the_damage_nodes_give_the_simulations_preset(max_points) -> None:
    """The ten damage nodes the preset multiplies, at full points, for the same Sanctuary.

    Each at full points; Iron Will at a full empire; Global Vigilance, slice
    3b's, at its cap. Imperial Command left the product on 2026-12-17, when the
    owner's edit made it two more upgrade slots. The Sentinel
    is a capstone option the preset leaves out. Unyielding Defense is the
    preset's per-type field.
    """
    in_the_product = {"DamageTakenCompounded", "PopulationDamageTakenCompounded",
                      "DamageTakenAdjacentToPillarCompounded",
                      "PopulationDamageTakenNearPillarCompounded", "DamageTakenByLivingShare"}
    product = GLOBAL_VIGILANCE_AT_ITS_CAP
    per_type = 1.0
    for name, effects in gen.EMPIRE_TREE_EFFECTS.items():
        for effect in effects:
            if effect[0] in in_the_product:
                product *= (1.0 - effect[1]) ** max_points[name]
            elif effect[0] == "DamageTakenPerActiveTypeCompounded":
                per_type *= (1.0 - effect[1]) ** max_points[name]
    assert math.isclose(product, TREE_ARCHITECT_AS_DESIGNED.city_damage_mult, rel_tol=1e-3), (
        f"the table's damage nodes multiply to {product:.6f}; the simulation's preset says "
        f"{TREE_ARCHITECT_AS_DESIGNED.city_damage_mult:.6f}")
    assert math.isclose(per_type, TREE_ARCHITECT_AS_DESIGNED.city_damage_mult_per_type, rel_tol=1e-9), (
        f"Unyielding Defense gives {per_type:.6f} a type; the preset says "
        f"{TREE_ARCHITECT_AS_DESIGNED.city_damage_mult_per_type:.6f}")
