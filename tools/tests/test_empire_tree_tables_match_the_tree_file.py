"""The generated empire tree tables must say what the tree file says, and say
which nodes can be bought.

WHY THIS EXISTS. Issue #2741, slice 1a. `docs/Empire_Development_Tree_Final.json`
is the empire upgrade tree (the owner, 2026-08-05, #260). The game cannot read
`docs/`, so `tools/generate_datatables.py` turns it into
`game/Data/EmpireTreeNodes.csv` and `game/Data/EmpireTreeEdges.csv`, which become
DataTable assets. That is a copy, and `CLAUDE.md` records a copy in this project
drifting silently twice.

WHAT THE TABLES ADD THAT THE FILE DOES NOT SAY, and what each check here holds:

  a branch for every node        read from where the node sits; held equal to the
                                 file's own metadata, its node identifiers and the
                                 survey's point totals
  a threshold for the four       200 points in the branch (the coordinating
  branch capstones               session, Q2, 2026-11-18)
  which nodes can be bought      the owner's scope ruling of 2026-11-18; every
                                 node and option classified, the totals pinned

WHAT WOULD GO WRONG WITHOUT IT, and none of it errors in the game:

  a node dropped                 the tree the game draws has a hole in it
  an edge's requirement lost     a node opens with nothing invested in it
  a node put in the wrong        a cross-branch node such as Architectural
    branch                         Insight counts the wrong points
  a refused node left buyable    a player spends a point on a node that does
                                   nothing and never will until its system exists
"""

from __future__ import annotations

import collections
import csv
import json
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
TREE_FILE = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"
NODES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv"
EDGES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeEdges.csv"

# THE CLASSIFICATION IS THE GENERATOR'S, imported rather than written out a
# second time here, so the checks below are about the generator's lists.
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

#: The four tier-milestone capstones' thresholds, from the file and the design
#: document's Empire-Wide Upgrades section.
CENTRE_THRESHOLDS = {"Foundations of the Empire": 25, "Edicts of Power": 50,
                     "The Imperial Vanguard": 100, "The Imperial Zenith": 200}

#: Each branch's points, the branch capstone's 1 included. The survey of
#: 2026-11-18 (#2741, first comment) gives 325, 316, 312 and 287 without it.
BRANCH_POINTS = {"Architect": 326, "Explorer": 317, "Treasury": 313,
                 "Artisan": 288, "Centre": 4}


@pytest.fixture(scope="module")
def tree() -> dict:
    return json.loads(TREE_FILE.read_text(encoding="utf-8"))


@pytest.fixture(scope="module")
def node_rows() -> dict[str, dict]:
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


@pytest.fixture(scope="module")
def edge_rows() -> dict[str, dict]:
    with EDGES_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


def _centre(node: dict) -> bool:
    return node["data"]["kind"] == "capstone" and bool(node["data"].get("options"))


# ---------------------------------------------------------------------------
# What the file says arrives intact
# ---------------------------------------------------------------------------

def test_the_tables_are_the_generators_output() -> None:
    """The CSV files on disk are what the generator writes now. Without this every
    check below could be passing against a file nobody regenerated."""
    # READ WITH LINE ENDINGS TRANSLATED. A Windows checkout holds the file with
    # CRLF and git stores it with LF; the generator renders LF.
    assert NODES_CSV.read_text(encoding="utf-8") == gen.render_csv(
        gen.empire_tree_nodes()), (
        "game/Data/EmpireTreeNodes.csv is not what the generator writes. Run "
        "python tools/generate_datatables.py")
    assert EDGES_CSV.read_text(encoding="utf-8") == gen.render_csv(
        gen.empire_tree_edges()), (
        "game/Data/EmpireTreeEdges.csv is not what the generator writes. Run "
        "python tools/generate_datatables.py")


def test_every_node_has_a_row_named_for_its_identifier(tree, node_rows) -> None:
    ids = {node["id"] for node in tree["nodes"]}
    assert len(ids) == 159
    assert set(node_rows) == ids


def test_every_node_carries_its_words_its_kind_its_cap_and_its_place(
        tree, node_rows) -> None:
    for node in tree["nodes"]:
        row = node_rows[node["id"]]
        body = node["data"]
        assert row["NodeName"] == body["name"].strip()
        assert row["Description"] == " ".join(body["description"].split())
        assert row["Kind"] == node["type"]
        assert int(row["MaxPoints"]) == body["maxPoints"]
        assert float(row["PositionX"]) == pytest.approx(node["position"]["x"])
        assert float(row["PositionY"]) == pytest.approx(node["position"]["y"])


def test_a_centre_capstone_carries_its_three_options(tree, node_rows) -> None:
    centre = [node for node in tree["nodes"] if _centre(node)]
    assert len(centre) == 4
    for node in centre:
        row = node_rows[node["id"]]
        options = node["data"]["options"]
        assert len(options) == 3
        for index, option in enumerate(options, start=1):
            assert row[f"Option{index}Name"] == option["name"]
            assert row[f"Option{index}Description"] == option["description"]


def test_auto_loot_carries_its_two_options_and_no_other_node_has_any(tree, node_rows) -> None:
    """Auto-Loot, a keystone, has two options in the file. THEY WERE NOT CARRIED
    until 2026-12-30, so its point could be bought and nothing chosen. The owner,
    2026-12-27: "Auto loot doesn't let you pick between dismantle or gold? Does
    it work?" """
    for node in tree["nodes"]:
        if _centre(node):
            continue
        row = node_rows[node["id"]]
        if row["NodeName"] == "Auto-Loot":
            options = node["data"]["options"]
            assert [option["name"] for option in options] == ["Auto-Seller", "Auto-Shatter"]
            for index, option in enumerate(options, start=1):
                assert row[f"Option{index}Name"] == option["name"]
                assert row[f"Option{index}Description"] == option["description"]
                assert row[f"Option{index}WaitsOn"] == ""
            assert row["Option3Name"] == ""
            continue
        assert all(not row[f"Option{index}{part}"]
                   for index in (1, 2, 3)
                   for part in ("Name", "Description", "WaitsOn")), row["NodeName"]


def test_the_thresholds_are_the_files_and_the_rulings(tree, node_rows) -> None:
    for node in tree["nodes"]:
        row = node_rows[node["id"]]
        name = row["NodeName"]
        if _centre(node):
            assert int(row["Threshold"]) == CENTRE_THRESHOLDS[name]
            assert int(row["Threshold"]) == node["data"]["threshold"]
        elif row["Kind"] == "capstone":
            assert int(row["Threshold"]) == 200, name
        else:
            assert int(row["Threshold"]) == 0, name


def test_every_edge_is_carried_with_its_requirement(tree, edge_rows) -> None:
    """Every edge joins two nodes of the file, no two join the same pair, and the
    table carries each one with its requirement.

    THIS USED TO ASSERT ONE EDGE FEWER THAN NODES, "the tree is a tree", and that
    was never a rule. On 2026-12-09 the file held 159 nodes, 20 of them roots (no
    edge into them) and 19 with two parents, so 159 - 20 + 19 = 158 edges: one
    fewer than the nodes only because 20 and 19 differ by one. The owner's second
    route to Exclusionary Mapping (Lessons of War since 2027-01-01), from Bounty, made it the twentieth node with two
    parents. The two checks below hold whatever the tree's size.
    """
    node_ids = {node["id"] for node in tree["nodes"]}
    for edge in tree["edges"]:
        assert edge["source"] in node_ids, f"{edge['id']} leaves no node: {edge['source']}"
        assert edge["target"] in node_ids, f"{edge['id']} enters no node: {edge['target']}"
    pairs = [(edge["source"], edge["target"]) for edge in tree["edges"]]
    assert len(pairs) == len(set(pairs)), "two edges join the same pair of nodes"
    assert set(edge_rows) == {edge["id"] for edge in tree["edges"]}
    for edge in tree["edges"]:
        row = edge_rows[edge["id"]]
        assert row["Source"] == edge["source"]
        assert row["Target"] == edge["target"]
        assert int(row["RequiredPoints"]) == edge["data"]["requiredPoints"]


def test_a_keystones_edge_asks_for_its_parent_in_full(tree, node_rows,
                                                      edge_rows) -> None:
    """The rule the buying code relies on rather than restating: a keystone needs
    its parent full, and the file already writes that into the edge."""
    for edge in edge_rows.values():
        target = node_rows[edge["Target"]]
        if target["Kind"] == "keystone":
            source = node_rows[edge["Source"]]
            assert int(edge["RequiredPoints"]) == int(source["MaxPoints"]), (
                target["NodeName"])


# ---------------------------------------------------------------------------
# The branch, which the file does not state
# ---------------------------------------------------------------------------

def test_the_file_names_the_quadrants_the_generator_reads(tree) -> None:
    assert ("Branches: Architect (NE), Explorer (SE), Treasury (SW), Artisan (NW)"
            in tree["metadata"]["description"])


def test_every_identifier_that_names_a_branch_agrees(node_rows) -> None:
    prefixes = {"_arch_": "Architect", "_expl_": "Explorer",
                "_tres_": "Treasury", "_arts_": "Artisan"}
    checked = 0
    for name, row in node_rows.items():
        for prefix, branch in prefixes.items():
            if prefix in name:
                assert row["Branch"] == branch, row["NodeName"]
                checked += 1
    # A check that read no row would pass on any branch at all. 64 of the 159
    # identifiers named a branch, counted on 2026-11-18; 66 since 2026-12-06,
    # when Overclock and Temporal Mastery (basic_0000002m and basic_0000002r)
    # became Charted Shortcuts and Collapsed Passages (Hunting Grounds and
    # Lords of the Deep since) on the keys
    # basic_expl_t3g and basic_expl_t4f.
    assert checked == 66


def test_no_edge_crosses_from_one_branch_to_another(node_rows, edge_rows) -> None:
    for edge in edge_rows.values():
        assert (node_rows[edge["Source"]]["Branch"]
                == node_rows[edge["Target"]]["Branch"]), edge


def test_each_branch_holds_the_points_the_survey_counted(node_rows) -> None:
    points = collections.Counter()
    for row in node_rows.values():
        points[row["Branch"]] += int(row["MaxPoints"])
    assert dict(points) == BRANCH_POINTS
    assert sum(points.values()) == 1248


def test_each_branch_has_one_capstone_at_its_end(node_rows) -> None:
    capstones = collections.Counter(row["Branch"] for row in node_rows.values()
                                    if row["Kind"] == "capstone")
    assert capstones == {"Centre": 4, "Architect": 1, "Explorer": 1,
                         "Treasury": 1, "Artisan": 1}


def test_a_node_on_an_axis_is_refused_rather_than_guessed() -> None:
    node = {"position": {"x": 0.0, "y": -50.0},
            "data": {"kind": "basic", "name": "On the line"}}
    with pytest.raises(gen.DataError, match="sits on an axis"):
        gen._empire_branch(node)


# ---------------------------------------------------------------------------
# Which nodes can be bought: the owner's scope ruling of 2026-11-18
# ---------------------------------------------------------------------------

def _classified(node_rows) -> dict[str, tuple[str, str]]:
    """Every node and centre option by name: (its branch, what it waits on)."""
    out = {}
    for row in node_rows.values():
        if row["Branch"] == gen.EMPIRE_CENTRE:
            for index in (1, 2, 3):
                out[row[f"Option{index}Name"]] = (row["Branch"],
                                                  row[f"Option{index}WaitsOn"])
        else:
            out[row["NodeName"]] = (row["Branch"], row["WaitsOn"])
            # AND AUTO-LOOT'S TWO OPTIONS, beside itself (2026-12-30).
            for index in (1, 2, 3):
                if row[f"Option{index}Name"]:
                    out[row[f"Option{index}Name"]] = (row["Branch"], row[f"Option{index}WaitsOn"])
    return out


def test_every_node_and_option_is_classified_once(node_rows) -> None:
    names = set(_classified(node_rows))
    assert len(names) == 155 + 12 + 2  # The centre's options, and Auto-Loot's two.
    built = set(gen.EMPIRE_TREE_BUILT)
    refused = set(gen.EMPIRE_TREE_REFUSED)
    assert not built & refused
    assert built | refused == names


def test_a_centre_capstone_itself_waits_on_nothing(node_rows) -> None:
    """It is bought by taking an option, and the options carry the refusal."""
    for row in node_rows.values():
        if row["Branch"] == gen.EMPIRE_CENTRE:
            assert row["WaitsOn"] == ""


def test_a_refused_node_says_what_it_waits_on_and_a_built_one_says_nothing(
        node_rows) -> None:
    for name, (_, waits_on) in _classified(node_rows).items():
        if name in gen.EMPIRE_TREE_BUILT:
            assert waits_on == "", name
        else:
            system = gen.EMPIRE_TREE_REFUSED[name]
            assert waits_on == gen.EMPIRE_TREE_SYSTEMS[system], name


def test_every_system_named_is_one_some_node_waits_on() -> None:
    assert set(gen.EMPIRE_TREE_REFUSED.values()) == set(gen.EMPIRE_TREE_SYSTEMS)


def test_a_built_node_names_one_of_the_thirteen_slices_or_the_dismantling_issue_that_make_it_act() -> None:
    # 10 IS #47 SLICE F6's: The Soul Forge and The Master Tinkerer, the forge's two options (2026-11-22). 11 IS #47 SLICE
    # F6a's: the five forge gold nodes (2026-11-24). 12 IS #47 SLICE F6b's: the three forge material nodes (2026-11-25). 13
    # IS #2741's CRAFTING SLICES C1 AND C2: a forge craft's residue and days (2026-11-25). 14 IS ITS SLICES C3 AND C4: a
    # forge craft's affixes (2026-11-25). 15 IS ITS SLICE C6: Ancient Techniques and Residue Protocols (2026-11-25). AND
    # ISSUE #2848, whose slice S2 built the two dismantle nodes outside #2741's slices (2026-11-22), AND ISSUE #2897,
    # whose Exalted item empire tree slices 6 and 7 built for Flawless Production and Residue Mastery (2026-12-17). AND ISSUE
    # #2846, the loot filter, whose keystone Auto-Loot was built on 2026-12-30. 16 IS THE OWNER'S NEW PASSIVES of 2027-01-01.
    assert set(gen.EMPIRE_TREE_BUILT.values()) == {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 2846, 2848, 2897}


def test_the_points_that_can_be_bought_and_the_points_that_wait(node_rows) -> None:
    """Pinned so that moving a node between the lists is a decision a reviewer
    sees. A node that gains its system moves out of the refused list and these
    figures move with it. Gold gained its system in #2742: slice 6 of #2741
    (2026-11-20) split the 303 points "gold" and "upgrade cost" held into the
    reason each node really waits on: 189 of them the gold rules slice 6 builds,
    92 of those built in slice 6a, 42 in 6b and 47 in 6c. The owner's rulings
    of 2026-11-20 built Treasury Guard's 10 and Tax Collection's 8 in 6d, and
    Global Credit's and Sovereign Loans' 10 with the debt in 6e. Slice 7
    (2026-11-21) built the 17 that waited on a Treasurer city upgrade: Economic
    Zones' 10, Trade Routes' 5, Commercial Hubs' 1 and The Golden Touch's 1.
    Issue #2832 built the 5 that waited on a city upgrade's build time into
    slice 6: Scaffolding's 1, Rapid Renovation's 3 and Rapid Funding's 1.
    Slice 9 (2026-11-22) built the 21 of the five the coordinating session ruled
    under the owner's delegation: Civic Pride's 10, which waited on a population
    growth rate, Scout Parties' 8 on bonus dungeons, Bribery's 1 and Economic
    Bailout's 1 on a fee figure, and Reinvestment's 1 on a cap figure. Issue
    #2848's slice S2 (2026-11-22) built 11 of crafting's: Salvage Protocol's 10
    and Disassembly Expert's 1, which waited on dismantling. #47 slice F6a
    (2026-11-24) built 25 more of crafting's, the forge's gold: Workshop
    Upgrades' 8, Apprentice Oversight's 1, Forge Upgrades' 5, Architectural
    Synergy's 10 and Treasury Synergy's 1. #47 slice F6b (2026-11-25) built 31
    more, the forge's materials: Material Conservation's 10, Resource
    Management's 20 and Tempting Fate's 1. #2741's crafting slices C1 and C2
    (2026-11-25) built 50 more, a forge craft's residue and days: Tool
    Maintenance's 8, Limited Knowledge's 10, Heat Shielding's 5, Stable
    Compounds' 10, Master's Touch's 1, Master Craftsman's 10, Industrial
    Speed's 5 and Sovereign's Assembly's 1. Its slices C3 and C4 (2026-11-25)
    built 58 more, a forge craft's affixes: Precision Crafting's 15, Master's
    Workshop's 15, Quality Materials' 10, Apprentice Smith's 10 and Rough
    Draft's 8. The 103 of crafting's that still wait were split the same day
    (G4) by what each waits on: a crafting station's 11, a double craft's 10,
    an Exalted item's 35, an item tier's 10, the owner's question's 36 and
    residue held over between crafts' 1. The rulings on the owner's questions,
    made by the coordinating session the same day under the owner's
    delegation, moved Refining Techniques' 15 to an item tier, Ancient
    Techniques' and Residue Protocols' 20 to a later slice of #2741, and The
    Alchemist's Transmutation's 1 to the mark a crafted affix needs. Its slice
    C6 (2026-11-25) built those 20: Ancient Techniques' 10 and Residue
    Protocols' 10. THE OWNER'S EDIT OF THE TREE (2026-12-17) refused five built
    nodes whose new text needs a system not built yet: Imperial Command's 1
    (more upgrade slots) and Reclaimer's Resolve's 10 (distinct cities
    reclaimed) out of slice 3, Treasury Guard's 10 (a defence restore) out of
    slice 6, and Apprentice Smith's 10 (learned affix tiers) and Rough Draft's
    8 (a fifth affix) out of slice 14. War Chest's 20 lost their gold loss on
    death and now wait on the gold cap alone. The same edit made Sovereign's
    Haste's 10 and Exclusionary Mapping's 10 character experience nodes, which
    the game does not have: 20 out of slice 4. That edit's slice 3 (the same
    day) built three of the five back: Imperial Command's 1 and Reclaimer's
    Resolve's 10 into slice 3, Treasury Guard's 10 into slice 6. Its slice 5
    (the same day) built the two experience nodes into slice 5: Sovereign's
    Haste's 10 and Exclusionary Mapping's 10. Crafting slice 3 (issue #2919,
    the same day) built Apprentice Smith's 10 back into slice 14 with the
    learned affix tiers its text needs. Empire tree slices 6 and 7 (the
    same day) built Rough Draft's 8 back into slice 14 with the slot of its
    own its affix needs, and Flawless Production's 25 and Residue Mastery's
    10, which waited on the Exalted item, numbered for issue #2897. 2026-12-30 built
    Auto-Loot's 1, which waited on a loot filter, numbered for issue #2846.
    2027-01-01 gave thirteen nodes and The Collector's Decree other effects,
    numbered 16: out of slice 4 the 81 points of Deep Boring, Architect of Greed,
    Collapsed Passages, Infinite Depths, Architectural Insight, Opportunist and
    Tactical Entry, out of slice 5 the 12 of Exclusionary Mapping, Quality over
    Quantity and The High Roller, and the 3 of the three stash keystones, which
    nothing waits on any more."""
    points = collections.Counter()
    options = collections.Counter()
    for row in node_rows.values():
        if row["Branch"] == gen.EMPIRE_CENTRE:
            for index in (1, 2, 3):
                name = row[f"Option{index}Name"]
                options[gen.EMPIRE_TREE_REFUSED.get(name)
                        or f"slice {gen.EMPIRE_TREE_BUILT[name]}"] += 1
            continue
        name = row["NodeName"]
        points[gen.EMPIRE_TREE_REFUSED.get(name)
               or f"slice {gen.EMPIRE_TREE_BUILT[name]}"] += int(row["MaxPoints"])

    assert dict(points) == {
        "slice 3": 315, "slice 4": 61, "slice 5": 160, "slice 6": 214,
        "slice 7": 17, "slice 9": 21, "slice 2848": 11, "slice 11": 25, "slice 12": 31, "slice 13": 50,
        "slice 14": 58, "slice 15": 20, "slice 2897": 35, "slice 2846": 1,
        "slice 16": 96,
        "market": 44, "gold cap": 25,
        "crafting station": 11, "double craft": 10, "item tier": 25,
        "crafted-affix mark": 1, "held-over residue": 1, "loot chest": 8,
        "modifier reroll": 3,
        "destroy upgrade": 1,
    }
    assert sum(points[f"slice {n}"] for n in (3, 4, 5, 6, 7, 9, 16)) == 884
    # Imperial Prowess waited on a ruling until the project owner's of 2026-11-21; slice 8 builds it. The Soul Forge and
    # The Master Tinkerer waited on crafting until #47 slice F6 (2026-11-22), numbered 10.
    assert dict(options) == {"slice 3": 3, "slice 4": 3, "slice 5": 1, "slice 16": 1,
                             "slice 10": 2, "slice 6": 1, "slice 8": 1}


@pytest.mark.parametrize("name, slice_", [
    # The coordinating session's rulings of 2026-11-18.
    ("Veteran's Edge", 4),      # C4: "Empire XP" is empire upgrade points
    ("Urban Fortification", 3),  # C4: "surge damage" is a resolving dungeon's
    ("Civil Defense", 3),
    ("Dungeon Mastery", 5),     # Q7: "dungeon type" is the design's four
    ("Bastion Spirit", 3),      # Q1: built, and capped in slice 3
    ("Temporal Efficiency", 5),
    ("Golden Age", 3),
    # The owner's rulings of 2026-11-20, relayed by the coordinating session.
    ("Tax Collection", 6),      # "we can adjust the gold prices ... later" (D8)
    # "no gold debt unless there's an option for it in the empire tree": these two.
    ("Global Credit", 6),       # D2, D3
    ("Sovereign Loans", 6),     # D2, D4
    # Slice 7: R1 to R4, a Treasurer city upgrade, which #2781 made buyable.
    ("Commercial Hubs", 7),     # R1
    ("Economic Zones", 7),      # R2
    ("Trade Routes", 7),        # R3
    ("The Golden Touch", 7),    # R4
    # Slice 8: the project owner, 2026-11-21, "Imperial prowess lets you pick an
    # additional keystone from a previous tier".
    ("Imperial Prowess", 8),
    # #47 slice F6a: the owner's ruling 2 of 2026-11-18 left Architectural Synergy's cap to the building session, and
    # the owner chose 30% on 2026-11-22 (Q4); it is built with the forge's gold.
    ("Architectural Synergy", 11),
])
def test_a_ruled_node_is_built_in_its_slice(name, slice_) -> None:
    assert gen.EMPIRE_TREE_BUILT.get(name) == slice_


@pytest.mark.parametrize("name, system", [
    ("Scorched Earth", "destroy upgrade"),    # Q6
    ("Explorer Synergy", "double craft"),     # Q8: its cap waits on crafting; G4 (2026-11-25): on a double craft
])
def test_a_ruled_node_is_refused_for_its_reason(name, system) -> None:
    assert gen.EMPIRE_TREE_REFUSED.get(name) == system


def test_a_name_in_neither_list_stops_generation(monkeypatch) -> None:
    monkeypatch.delitem(gen.EMPIRE_TREE_BUILT, "Foundation")
    with pytest.raises(gen.DataError, match="'Foundation' is in neither"):
        gen.empire_tree_nodes()


def test_a_name_in_both_lists_stops_generation(monkeypatch) -> None:
    monkeypatch.setitem(gen.EMPIRE_TREE_REFUSED, "Foundation", "market")
    with pytest.raises(gen.DataError, match="'Foundation' is in both"):
        gen.empire_tree_nodes()


def test_a_name_no_node_is_called_stops_generation(monkeypatch) -> None:
    monkeypatch.setitem(gen.EMPIRE_TREE_BUILT, "A Node Nobody Drew", 3)
    with pytest.raises(gen.DataError, match="A Node Nobody Drew"):
        gen.empire_tree_nodes()
