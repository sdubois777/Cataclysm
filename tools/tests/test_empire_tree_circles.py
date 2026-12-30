"""The empire tree's circles: which node works in a run of which tier, and the
owner's moves of 2026-12-30.

WHY THIS EXISTS. The owner, 2026-12-30: "You know what, I completely forgot abut
the circles on the tree. Great call on that." A node of the empire tree works
only while the run's open tier (`UCataclysmEmpireRun::OpenTier`) is at least the
tier of the circle it sits in. The tree file draws the circles and says nothing
else, so `tools/generate_datatables.py` reads each node's tier from where it
sits and writes it as the column `WorksFromTier` of `EmpireTreeNodes.csv`.

WHAT WOULD GO WRONG WITHOUT IT, and none of it errors in the game:

  a node on the wrong side of    it works a tier early, or sleeps a tier long
    a circle
  an edge that leads inwards     a node that sleeps is the only way to one that
                                   is awake
  a moved node on its old row    the owner's points in it are refunded on load,
    name                           as a retired node's are
  a moved line left on           Limited Knowledge opens Stable Compounds from
                                   the third circle
"""

from __future__ import annotations

import copy
import csv
import json
import math
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
TREE_FILE = REPO_ROOT / "docs" / "Empire_Development_Tree_Final.json"
NODES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeNodes.csv"
EDGES_CSV = REPO_ROOT / "game" / "Data" / "EmpireTreeEdges.csv"

sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

#: The marks the screen draws, in pixels at a zoom of one: `OrdinaryMarkPx`,
#: `KeystoneMarkPx`, and `VowMarkWidthPx` by `VowMarkHeightPx` in
#: `game/Source/Cataclysm/Interface/CataclysmPassiveTreeLayout.h`.
MARKS = {"basic": (28.0, 28.0), "keystone": (48.0, 48.0), "capstone": (72.0, 40.0)}

#: The owner's moves of 2026-12-30: each moved node, the row name it keeps, and
#: the tier of the circle it stands in now.
MOVED = {
    "Tool Maintenance": ("basic_arts_t1e", 3),
    "Limited Knowledge": ("basic_arts_t1g", 3),
    "Architectural Synergy": ("basic_arts_t3g", 3),
    "Tax Collection": ("basic_tres_t1d", 3),
    "Apprentice Smith": ("basic_0000004y", 2),
    "Heat Shielding": ("basic_0000005f", 1),
    "Forge Upgrades": ("basic_arts_t2e", 1),
}

#: Every line into or out of a moved node, and the points it asks for. Tempting
#: Fate asks for Tool Maintenance in full, 8: a keystone's edge asks for its
#: parent in full, and the coordinating session ruled on 2026-12-30 that the
#: rule stays (the owner's list said 5, which was Heat Shielding's full 5).
#: Master Trader hangs on Minting Rights, the coordinating session's ruling of
#: the same day: from Coinage the line passed over Minting Rights' mark.
MOVED_LINES = {
    ("Heat Shielding", "Stable Compounds"): 4,
    ("Workshop Upgrades", "Forge Upgrades"): 2,
    ("Rough Draft", "Forge Upgrades"): 2,
    ("Forge Upgrades", "Industrial Speed"): 4,
    ("Industrial Speed", "Apprentice Smith"): 1,
    ("Apprentice Smith", "Master Craftsman"): 4,
    ("Stable Compounds", "Tool Maintenance"): 8,
    ("Tool Maintenance", "Residue Protocols"): 4,
    ("Tool Maintenance", "Tempting Fate"): 8,
    ("Tool Maintenance", "Limited Knowledge"): 2,
    ("Stable Compounds", "Architectural Synergy"): 8,
    ("Stable Compounds", "Steady Hands"): 10,
    ("Golden Age", "Tax Collection"): 3,
    ("Minting Rights", "Master Trader"): 2,
}

#: Nodes whose lines changed without the node moving.
REHUNG = ("Steady Hands", "Master Trader")


@pytest.fixture(scope="module")
def tree() -> dict:
    return json.loads(TREE_FILE.read_text(encoding="utf-8"))


@pytest.fixture(scope="module")
def node_rows() -> dict[str, dict]:
    with NODES_CSV.open(encoding="utf-8", newline="") as handle:
        return {row["Name"]: row for row in csv.DictReader(handle)}


@pytest.fixture(scope="module")
def edge_rows() -> list[dict]:
    with EDGES_CSV.open(encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def _radius(node: dict) -> float:
    return math.hypot(node["position"]["x"], node["position"]["y"])


def _at(node: dict) -> tuple[float, float]:
    return (node["position"]["x"], node["position"]["y"])


def _by_name(tree: dict) -> dict[str, dict]:
    return {node["data"]["name"]: node for node in tree["nodes"]}


def _distance_to_line(point, start, end) -> float:
    (px, py), (ax, ay), (bx, by) = point, start, end
    dx, dy = bx - ax, by - ay
    length = dx * dx + dy * dy
    along = 0.0 if length == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / length))
    return math.hypot(px - (ax + along * dx), py - (ay + along * dy))


def _cross(a, b, c, d) -> bool:
    def side(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    return side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0


def _mark_scale(tree: dict) -> float:
    """`UCataclysmEmpireTreeLayout::MarkScaleFor`: the largest scale, at most 1,
    at which no two marks placed by their centres overlap."""
    marks = [(_at(node), MARKS[node["type"]]) for node in tree["nodes"]]
    allowed = 1.0
    for first in range(len(marks)):
        for second in range(first + 1, len(marks)):
            (p, s), (q, t) = marks[first], marks[second]
            allowed = min(allowed, max(abs(p[0] - q[0]) / ((s[0] + t[0]) / 2),
                                       abs(p[1] - q[1]) / ((s[1] + t[1]) / 2)))
    return allowed


# ---------------------------------------------------------------------------
# The circles
# ---------------------------------------------------------------------------

def test_the_circles_are_rings_the_tree_file_draws_with_a_tier_label_in_each(tree) -> None:
    rings = sorted(element["data"]["radius"] for element in tree["uiElements"]
                   if element["data"]["kind"] == "ui_circle")
    for circle in gen.EMPIRE_TREE_CIRCLES:
        assert circle in rings, f"the tree file draws no ring at {circle:g}"

    # EACH LABEL "TIER N" SITS IN THE BAND THE GENERATOR GIVES TIER N.
    labels = {element["data"]["text"]: abs(element["position"]["y"])
              for element in tree["uiElements"]
              if element["data"]["kind"] == "ui_textLabel" and element["data"]["text"].startswith("TIER ")}
    assert sorted(labels) == ["TIER 1", "TIER 2", "TIER 3", "TIER 4"]
    for text, height in labels.items():
        band = 1 + sum(1 for circle in gen.EMPIRE_TREE_CIRCLES if height > circle)
        assert band == int(text.split()[1]), f"{text} is written at {height:g}, in the band of tier {band}"

    assert gen.EMPIRE_TREE_CIRCLES == (280.0, 410.0, 540.0)
    assert gen.EMPIRE_TREE_TIERS == 4


def test_every_node_works_from_the_tier_of_the_circle_it_sits_in(tree, node_rows) -> None:
    """Worked out here a second way, from the radius, and held against the column."""
    seen = set()
    for node in tree["nodes"]:
        row = node_rows[node["id"]]
        if row["Branch"] == "Centre":
            continue
        radius = _radius(node)
        expected = 1 if radius < 280 else 2 if radius < 410 else 3 if radius < 540 else 4
        assert int(row["WorksFromTier"]) == expected, (row["NodeName"], radius)
        seen.add(expected)
    assert seen == {1, 2, 3, 4}, "a circle holds no node at all, so this compared nothing for it"


def test_the_four_centre_picks_follow_their_text_and_not_their_place(tree, node_rows) -> None:
    centre = {row["NodeName"]: int(row["WorksFromTier"]) for row in node_rows.values() if row["Branch"] == "Centre"}
    assert centre == {"Foundations of the Empire": 1, "Edicts of Power": 2,
                      "The Imperial Vanguard": 3, "The Imperial Zenith": 4}

    # THE CONTROL: BY ITS PLACE EACH WOULD BE A TIER LATER, since each sits on the circle that ends its tier. So the
    # column cannot have been read from the radius.
    by_name = _by_name(tree)
    for name, tier in centre.items():
        radius = _radius(by_name[name])
        by_place = 1 + sum(1 for circle in gen.EMPIRE_TREE_CIRCLES if radius > circle)
        assert by_place == min(tier + 1, 4), (name, radius)


def test_the_four_branch_capstones_work_from_tier_four(node_rows) -> None:
    capstones = {row["NodeName"]: int(row["WorksFromTier"]) for row in node_rows.values()
                 if row["Kind"] == "capstone" and row["Branch"] != "Centre"}
    assert len(capstones) == 4
    assert set(capstones.values()) == {4}, capstones


def test_no_edge_of_the_tree_leads_from_an_outer_circle_to_an_inner_one(node_rows, edge_rows) -> None:
    assert len(edge_rows) > 100
    for edge in edge_rows:
        source, target = node_rows[edge["Source"]], node_rows[edge["Target"]]
        assert int(source["WorksFromTier"]) <= int(target["WorksFromTier"]), (
            f"{source['NodeName']} (tier {source['WorksFromTier']}) leads to "
            f"{target['NodeName']} (tier {target['WorksFromTier']})")


def _generate_with(monkeypatch, changed: dict):
    monkeypatch.setattr(gen, "_load_empire_tree", lambda: changed)


def test_the_generator_refuses_an_edge_that_leads_inwards(tree, monkeypatch) -> None:
    changed = copy.deepcopy(tree)
    by_name = _by_name(changed)
    # Stable Compounds (tier 2) to Tool Maintenance (tier 3), turned round.
    turned = [edge for edge in changed["edges"]
              if edge["source"] == by_name["Stable Compounds"]["id"]
              and edge["target"] == by_name["Tool Maintenance"]["id"]]
    assert len(turned) == 1
    turned[0]["source"], turned[0]["target"] = turned[0]["target"], turned[0]["source"]
    _generate_with(monkeypatch, changed)
    with pytest.raises(gen.DataError, match="from an outer circle to an inner one"):
        gen.empire_tree_edges()

    # THE CONTROL: the tree as it is generates.
    _generate_with(monkeypatch, tree)
    assert len(gen.empire_tree_edges()) == len(tree["edges"])


@pytest.mark.parametrize("circle", gen.EMPIRE_TREE_CIRCLES)
@pytest.mark.parametrize("offset", [-0.5, 0.0, 0.5])
def test_the_generator_refuses_a_node_nearer_than_one_unit_to_a_circle(tree, monkeypatch, circle, offset) -> None:
    changed = copy.deepcopy(tree)
    node = _by_name(changed)["Scavenger"]
    radius = _radius(node)
    scale = (circle + offset) / radius
    node["position"] = {"x": node["position"]["x"] * scale, "y": node["position"]["y"] * scale}
    _generate_with(monkeypatch, changed)
    with pytest.raises(gen.DataError, match="nearer than 1 to the circle"):
        gen.empire_tree_nodes()


def test_a_node_two_units_from_a_circle_is_read_on_its_side(tree, monkeypatch) -> None:
    """The control for the refusal above: it is the margin that refuses, not the move."""
    for offset, tier in ((-2.0, 1), (2.0, 2)):
        changed = copy.deepcopy(tree)
        node = _by_name(changed)["Scavenger"]
        scale = (280.0 + offset) / _radius(node)
        node["position"] = {"x": node["position"]["x"] * scale, "y": node["position"]["y"] * scale}
        _generate_with(monkeypatch, changed)
        rows = {row["NodeName"]: row for row in gen.empire_tree_nodes()}
        assert rows["Scavenger"]["WorksFromTier"] == tier


def test_a_centre_capstone_that_names_no_tier_is_refused(tree, monkeypatch) -> None:
    changed = copy.deepcopy(tree)
    node = _by_name(changed)["Edicts of Power"]
    assert "as you enter Tier 2" in node["data"]["description"]
    node["data"]["description"] = node["data"]["description"].replace("as you enter Tier 2", "when you like")
    _generate_with(monkeypatch, changed)
    with pytest.raises(gen.DataError, match="as you enter Tier N"):
        gen.empire_tree_nodes()


# ---------------------------------------------------------------------------
# The owner's moves of 2026-12-30
# ---------------------------------------------------------------------------

def test_each_moved_node_keeps_its_row_name_and_stands_in_its_new_circle(tree, node_rows) -> None:
    """THE ROW NAME IS WHAT A SAVE HOLDS: a node moved onto a new one would have its
    points returned on load, as a retired node's are."""
    by_name = _by_name(tree)
    for name, (row_name, tier) in MOVED.items():
        assert by_name[name]["id"] == row_name, name
        assert node_rows[row_name]["NodeName"] == name
        assert int(node_rows[row_name]["WorksFromTier"]) == tier, name


def test_the_moved_nodes_lines_are_the_owners_and_no_others(tree) -> None:
    by_name = _by_name(tree)
    names = {node["id"]: node["data"]["name"] for node in tree["nodes"]}
    touched = set(MOVED) | set(REHUNG)
    found = {}
    for edge in tree["edges"]:
        source, target = names[edge["source"]], names[edge["target"]]
        if source in touched or target in touched:
            found[(source, target)] = edge["data"]["requiredPoints"]

    # THE LINES THAT WERE THERE BEFORE AND STAY: what Master Trader, Heat Shielding's and Forge Upgrades' neighbours
    # already led to.
    kept = {("Master Trader", "Thrifty"): 8}
    assert found == {**MOVED_LINES, **kept}

    # AND NO LINE ASKS FOR MORE THAN ITS SOURCE CAN HOLD.
    for (source, target), points in found.items():
        assert points <= by_name[source]["data"]["maxPoints"], (source, target, points)


def test_heat_shielding_is_a_starting_node_and_tax_collection_no_longer_is(tree) -> None:
    names = {node["id"]: node["data"]["name"] for node in tree["nodes"]}
    entered = {names[edge["target"]] for edge in tree["edges"]}
    assert "Heat Shielding" not in entered
    assert "Tax Collection" in entered
    assert "Tool Maintenance" in entered


def test_no_node_of_the_first_circle_is_reached_only_through_a_node_that_waits(node_rows, edge_rows) -> None:
    """A node that waits on a system not built cannot be the only way to a node the
    first tier's run can use."""
    can_be_bought = {name for name, row in node_rows.items()
                     if not row["WaitsOn"] and row["Branch"] != "Centre"}
    entered = {edge["Target"] for edge in edge_rows}
    reached = {name for name in can_be_bought if name not in entered}
    assert reached, "no starting node can be bought, so nothing is reached"
    grew = True
    while grew:
        grew = False
        for edge in edge_rows:
            if edge["Source"] in reached and edge["Target"] in can_be_bought and edge["Target"] not in reached:
                reached.add(edge["Target"])
                grew = True

    first = {name for name in can_be_bought if int(node_rows[name]["WorksFromTier"]) == 1}
    assert len(first) > 20
    cut_off = sorted(node_rows[name]["NodeName"] for name in first - reached)
    assert not cut_off, f"reached only through a node that waits: {cut_off}"


def test_the_moves_did_not_make_the_marks_smaller(tree) -> None:
    """The whole tree is drawn at one scale, the largest at which no two marks
    overlap. A node moved too near another would shrink every mark."""
    assert _mark_scale(tree) == pytest.approx(0.69498, abs=0.0001)


def test_no_moved_node_covers_a_line_and_no_moved_line_covers_a_node_or_crosses_a_line(tree) -> None:
    by_id = {node["id"]: node for node in tree["nodes"]}
    names = {node["id"]: node["data"]["name"] for node in tree["nodes"]}
    scale = _mark_scale(tree)
    touched = set(MOVED) | set(REHUNG)

    def reach(node: dict) -> float:
        """How far a node's mark reaches from its centre at the tree's scale: half its diagonal."""
        width, height = MARKS[node["type"]]
        return math.hypot(width, height) * 0.5 * scale

    checked = 0
    for edge in tree["edges"]:
        ends = (edge["source"], edge["target"])
        start, end = _at(by_id[ends[0]]), _at(by_id[ends[1]])
        moved_line = names[ends[0]] in touched or names[ends[1]] in touched
        for node in tree["nodes"]:
            if node["id"] in ends or not (moved_line or node["data"]["name"] in touched):
                continue
            checked += 1
            gap = _distance_to_line(_at(node), start, end)
            assert gap > reach(node), (
                f"{node['data']['name']} is {gap:.1f} from the line {names[ends[0]]} to {names[ends[1]]}, and its "
                f"mark reaches {reach(node):.1f}")

        if not moved_line:
            continue
        for other in tree["edges"]:
            if other is edge or set(ends) & {other["source"], other["target"]}:
                continue
            assert not _cross(start, end, _at(by_id[other["source"]]), _at(by_id[other["target"]])), (
                f"the line {names[ends[0]]} to {names[ends[1]]} crosses "
                f"{names[other['source']]} to {names[other['target']]}")
    assert checked > 1000
